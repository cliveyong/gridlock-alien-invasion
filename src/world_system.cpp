// Header
#include "world_system.hpp"
#include "world_init.hpp"

// stlib
#include <cassert>
#include <sstream>		// string-stream for splitting lines
#include <iostream>
#include <map>
#include <vector>

// for A2 level loading
#include <fstream>

#include "physics_system.hpp"
#include "tiles.hpp"
#include "pathing.hpp"

#include <queue>
#include <unordered_map>
#include <algorithm>
#include <unordered_set>


// create the world
WorldSystem::WorldSystem() :
	points(0),
	max_towers(MAX_TOWERS_START),
	next_invader_spawn(0),
	invader_spawn_rate_ms(INVADER_SPAWN_RATE_MS),
	game_screen(GAME_SCREEN_ID::INTRO_SCREEN),
	// default tile
	current_drawing_tile(TEXTURE_ASSET_ID::MAPTILE_121)
{
	// seeding rng with random device
	rng = std::default_random_engine(std::random_device()());
}

WorldSystem::~WorldSystem() {
	// Destroy music components
	if (background_music != nullptr)
		Mix_FreeMusic(background_music);
	if (chicken_dead_sound != nullptr)
		Mix_FreeChunk(chicken_dead_sound);
	if (chicken_eat_sound != nullptr)
		Mix_FreeChunk(chicken_eat_sound);
	Mix_CloseAudio();

	// Destroy all created components
	registry.clear_all_components();

	// Close the window
	glfwDestroyWindow(window);
}

// Debugging
namespace {
	void glfw_err_cb(int error, const char *desc) {
		std::cerr << error << ": " << desc << std::endl;
	}
}

// call to close the window, wrapper around GLFW commands
void WorldSystem::close_window() {
	glfwSetWindowShouldClose(window, GLFW_TRUE);
}

// World initialization
// Note, this has a lot of OpenGL specific things, could be moved to the renderer
GLFWwindow* WorldSystem::create_window() {

	///////////////////////////////////////
	// Initialize GLFW
	glfwSetErrorCallback(glfw_err_cb);
	if (!glfwInit()) {
		std::cerr << "ERROR: Failed to initialize GLFW in world_system.cpp" << std::endl;
		return nullptr;
	}

	//-------------------------------------------------------------------------
	// If you are on Linux or Windows, you can change these 2 numbers to 4 and 3 and
	// enable the glDebugMessageCallback to have OpenGL catch your mistakes for you.
	// GLFW / OGL Initialization
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
#if __APPLE__
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
	glfwWindowHint(GLFW_RESIZABLE, GL_FALSE);
	// CK: setting GLFW_SCALE_TO_MONITOR to true will rescale window but then you must handle different scalings
	// glfwWindowHint(GLFW_SCALE_TO_MONITOR, GL_TRUE);		// GLFW 3.3+
	glfwWindowHint(GLFW_SCALE_TO_MONITOR, GL_FALSE);		// GLFW 3.3+

	// Create the main window (for rendering, keyboard, and mouse input)
	window = glfwCreateWindow(WINDOW_WIDTH_PX, WINDOW_HEIGHT_PX, "Towers vs Invaders Assignment", nullptr, nullptr);
	if (window == nullptr) {
		std::cerr << "ERROR: Failed to glfwCreateWindow in world_system.cpp" << std::endl;
		return nullptr;
	}

	// Setting callbacks to member functions (that's why the redirect is needed)
	// Input is handled using GLFW, for more info see
	// http://www.glfw.org/docs/latest/input_guide.html
	glfwSetWindowUserPointer(window, this);
	auto key_redirect = [](GLFWwindow* wnd, int _0, int _1, int _2, int _3) { ((WorldSystem*)glfwGetWindowUserPointer(wnd))->on_key(_0, _1, _2, _3); };
	auto cursor_pos_redirect = [](GLFWwindow* wnd, double _0, double _1) { ((WorldSystem*)glfwGetWindowUserPointer(wnd))->on_mouse_move({ _0, _1 }); };
	auto mouse_button_pressed_redirect = [](GLFWwindow* wnd, int _button, int _action, int _mods) { ((WorldSystem*)glfwGetWindowUserPointer(wnd))->on_mouse_button_pressed(_button, _action, _mods); };
	
	glfwSetKeyCallback(window, key_redirect);
	glfwSetCursorPosCallback(window, cursor_pos_redirect);
	glfwSetMouseButtonCallback(window, mouse_button_pressed_redirect);

	return window;
}

bool WorldSystem::start_and_load_sounds() {
	
	//////////////////////////////////////
	// Loading music and sounds with SDL
	if (SDL_Init(SDL_INIT_AUDIO) < 0) {
		fprintf(stderr, "Failed to initialize SDL Audio");
		return false;
	}

	if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) == -1) {
		fprintf(stderr, "Failed to open audio device");
		return false;
	}

	background_music = Mix_LoadMUS(audio_path("music.wav").c_str());
	chicken_dead_sound = Mix_LoadWAV(audio_path("chicken_dead.wav").c_str());
	chicken_eat_sound = Mix_LoadWAV(audio_path("chicken_eat.wav").c_str());

	if (background_music == nullptr || chicken_dead_sound == nullptr || chicken_eat_sound == nullptr) {
		fprintf(stderr, "Failed to load sounds\n %s\n %s\n %s\n make sure the data directory is present",
			audio_path("music.wav").c_str(),
			audio_path("chicken_dead.wav").c_str(),
			audio_path("chicken_eat.wav").c_str());
		return false;
	}

	return true;
}

void WorldSystem::init(RenderSystem* renderer_arg) {

	this->renderer = renderer_arg;

// CK: disabled starting music for A2
#if 0
	// start playing background music indefinitely
	std::cout << "Starting music..." << std::endl;
	Mix_PlayMusic(background_music, -1);
#endif

	// Set all states to default
    restart_game();
}

// A2: separated from WorldSystem::step for screens that do not use ::step
void WorldSystem::update_window_caption() {

	// update window title with various state variables
	std::stringstream title_ss;
	title_ss << "Level: " << world_level_filename;
	title_ss << " | " << "Screen: " << GAME_SCREEN_ID_NAMES[(int)game_screen];
	title_ss << " | " << "Points: " << points;
	title_ss << " | " << "Max Towers: " << max_towers;
	title_ss << " | " << "Debug: " << (debugging.in_debug_mode ? "true" : "false");
	glfwSetWindowTitle(window, title_ss.str().c_str());
}

// Update our game world
bool WorldSystem::step(float elapsed_ms_since_last_update) {

	// Remove debug info from the last step
	while (registry.debugComponents.entities.size() > 0)
	    registry.remove_all_components_of(registry.debugComponents.entities.back());

	// Removing out of screen entities
	auto& motions_registry = registry.motions;
	for (Entity e : registry.texts.entities) {
		registry.remove_all_components_of(e);
	}
	registry.texts.clear();


	// Remove entities that leave the screen on the left side
	// Iterate backwards to be able to remove without unterfering with the next object to visit
	// (the containers exchange the last element with the current)
	for (int i = (int)motions_registry.components.size()-1; i>=0; --i) {
	    Motion& motion = motions_registry.components[i];
		if (motion.position.x + abs(motion.scale.x) < 0.f) {
			if(!registry.players.has(motions_registry.entities[i])) // don't remove the player
				registry.remove_all_components_of(motions_registry.entities[i]);
		}
	}

	// print intro screen menu text
	if (game_screen == GAME_SCREEN_ID::INTRO_SCREEN) {
		gameOver = false;
		victory = false;

		for (Entity e : registry.deathTimers.entities) {
			registry.remove_all_components_of(e);
		}
		registry.deathTimers.clear();

		create_text("TOTALLY UNIQUE TOWER DEFENSE", { 0,0,0 }, { 100, 100 }, { 0.5,0.5 });
		create_text("BY CLIVE YONG", { 0,0,0 }, { 100, 130 }, { 0.5,0.5 });
		create_text("CURRENT GAME LEVEL: " + std::to_string(registry.current_level), {0,0,0}, {100, 180}, {0.5,0.5});
		if (isValidLevel == false) {
			create_text("ERROR: LEVEL " + std::to_string(registry.current_level) + " IS NOT A VALID MAP TRY ANOTHER", { 1,0,0 }, { 100, 200 }, { 0.5,0.5 });
		}
		create_text("PRESS \"SPACE \" TO START GAME", {0,0,0}, {100, 230}, {0.5,0.5});
		create_text("HELP:", { 0,0,0 }, { 100, 280 }, { 0.5,0.5 });
		create_text("ZERO to NINE CHANGES LEVEL", { 0,0,0 }, { 100, 310 }, { 0.5,0.5 });
		//create_text("G GENERATE RANDOM LEVEL AND START GAME", { 0,0,0 }, { 100, 340 }, { 0.5,0.5 });
		create_text("E TO SHOW TILE SELECTOR LEFT CLICK TO SELECT TILE E TO RETURN TO LEVEL", { 0,0,0 }, { 100, 340 }, { 0.5,0.5 });
		create_text("LEFT CLICK TO PLACE TILES RIGHT CLICK TO DELETE TILES", { 0,0,0 }, { 100, 370 }, { 0.5,0.5 });
		create_text("o TO SHOW ALIEN PATHFINDING", { 0,0,0 }, { 100, 400 }, { 0.5,0.5 });

		create_text("P TO START LEVEL LEFT CLICK TO PLACE TOWERS P TO PAUSE GAME (WHEN PLAYING)", { 0,0,0 }, { 100,460 }, { 0.5,0.5 });
		create_text("R TO RESTART CURRENT LEVEL (WHEN PLAYING)", { 0,0,0 }, { 100, 490 }, { 0.5,0.5 });
		
		create_text("ESC RETURN TO INTRO OR EXIT GAME", { 0,0,0 }, { 100, 550 }, { 0.5,0.5 });
	}


	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// TODO A2: spawn invaders in playing mode
	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	if (game_screen == GAME_SCREEN_ID::PLAYING) {
		next_invader_spawn -= elapsed_ms_since_last_update * current_speed;

		create_text("Score: " + std::to_string(points), vec3(0, 0, 0),
			vec2(20, 50), vec2(0.5, 0.5));
		create_text("Unspawned: " + std::to_string(invadersToSpawn), vec3(0, 0, 0),
			vec2(500, 50), vec2(0.5, 0.5));

		// A2: spawn only a single invader for A2 (for A3 we will change this)
		if (next_invader_spawn < 0.f && invadersToSpawn > 0) {
			// reset timer
			next_invader_spawn = (INVADER_SPAWN_RATE_MS / 2) + uniform_dist(rng) * (INVADER_SPAWN_RATE_MS / 2);

			// A2: create invader if we have a start position
			ivec2 start_pos;
			if (find_first_start_tile(start_pos)) {
				// pixel center of start tile
				float px = start_pos.x * GRID_CELL_WIDTH_PX + GRID_CELL_WIDTH_PX / 2.f;
				float py = start_pos.y * GRID_CELL_HEIGHT_PX + GRID_CELL_HEIGHT_PX / 2.f;

				// get walking path
				// - use find_path(...) to find a path
				std::vector<ivec2> invader_path;
				if (find_path(invader_path)) {
					// create the invader
					int invader_type = rand() % 3;  // 0, 1, or 2
					Entity invader = createInvader(renderer, vec2(px, py), invader_type);

					// attach walking path to component
					// - attach the path and set the invader to the starting position
					registry.walkingPaths.emplace(invader, WalkingPath{ invader_path });

					invadersToSpawn--;
					std::cout << "invaders left: " << invadersToSpawn << std::endl;
				}
				else {
					std::cout << "No valid path found; invader not spawned.\n";
				}
			}
		}

		for (Entity invader : registry.invaders.entities) {
			Motion& invMotion = registry.motions.get(invader);
			// top left corner of bounding box
			vec2 pointsPos = invMotion.position - vec2(invMotion.scale.x / 2.f, invMotion.scale.y / 2.f);

			if (!registry.pointsDisplays.has(invader)) {
				Entity ptsEntity = create_text(std::to_string(registry.invaders.get(invader).points),
					vec3(0, 0, 0), pointsPos, {0.5, 0.5});
				PointsDisplay pd;
				pd.textEntity = ptsEntity;
				registry.pointsDisplays.emplace(invader, pd);
			}
			else {
				PointsDisplay& pd = registry.pointsDisplays.get(invader);
				Entity ptsEntity = create_text(std::to_string(registry.invaders.get(invader).points),
					vec3(0, 0, 0), pointsPos, { 0.5, 0.5 });
			}
		}
		
		// create floating text that moves upward
		if (!registry.floatingTexts.entities.empty()) {
			for (auto& text_entity : registry.floatingTexts.entities) {
				if (!registry.motions.has(text_entity)) {
					continue;
				}
				auto& text = registry.floatingTexts.get(text_entity);
				if (text.floating == true) {
					auto& text_motion = registry.motions.get(text_entity);
					create_text(std::to_string(text.points), vec3(0, 0, 0), text_motion.position, vec2(0.5, 0.5));
					auto& text_x = text_motion.position.x;
					auto& text_y = text_motion.position.y;

					text_motion.position = { text_x, text_y - 1 };
					if (text_motion.position.y <= 10) {
						registry.remove_all_components_of(text_entity);
					}
				}
			}
		}
		
	}

	// update explosion animations
	for (Entity e : registry.explosionAnimations.entities) {
		ExplosionAnimation& expAnim = registry.explosionAnimations.get(e);

		expAnim.frameTimer -= elapsed_ms_since_last_update;

		// go to the next frame once timer reaches zero
		if (expAnim.frameTimer <= 0.f) {
			expAnim.currentFrame++;
			// reset timer for next frame
			expAnim.frameTimer = 333.3f;

			if (expAnim.currentFrame == 1) {
				if (registry.renderRequests.has(e)) {
					RenderRequest& req = registry.renderRequests.get(e);
					req.used_texture = TEXTURE_ASSET_ID::EXPLOSION2;
				}
			}
			else if (expAnim.currentFrame == 2) {
				if (registry.renderRequests.has(e)) {
					RenderRequest& req = registry.renderRequests.get(e);
					req.used_texture = TEXTURE_ASSET_ID::EXPLOSION3;
				}
			}
			else {
				registry.remove_all_components_of(e);
			}
		}
	}

	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// TODO A1: game over fade out (not used in A2)
	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	assert(registry.screenStates.components.size() <= 1);
    ScreenState &screen = registry.screenStates.components[0];

    float min_counter_ms = 3000.f;
	for (Entity entity : registry.deathTimers.entities) {

		// progress timer
		DeathTimer& counter = registry.deathTimers.get(entity);
		counter.counter_ms -= elapsed_ms_since_last_update;
		if(counter.counter_ms < min_counter_ms){
		    min_counter_ms = counter.counter_ms;
		}

		/* for A1, let the user press "R" to restart instead
		// restart the game once the death timer expires
		if (counter.counter_ms < 0) {
			registry.deathTimers.remove(entity);
			screen.darken_screen_factor = 0;
            restart_game();
			return true;
		}
		*/
	}

	// reduce window brightness if any of the present chickens is dying
	screen.darken_screen_factor = 1 - min_counter_ms / 3000;

	if (!gameOver) {
		// check that defeat triggered
		if (registry.defeatTriggered) {
			gameOver = true;
			victory = false;
			std::cout << "DEFEAT YOU LOSE AHAHA" << std::endl;
			Entity e = Entity();
			registry.deathTimers.emplace(e, DeathTimer{ 1000.f });
			for (Entity e : registry.texts.entities) {
				registry.remove_all_components_of(e);
			}
			registry.texts.clear();
		}
		// check victory
		else if (registry.invaders.entities.empty() && invadersToSpawn <= 0) {
			gameOver = true;
			victory = true;
			std::cout << "victory sucker" << std::endl;
			Entity e = Entity();
			registry.deathTimers.emplace(e, DeathTimer{ 1000.f });
			for (Entity e : registry.texts.entities) {
				registry.remove_all_components_of(e);
			}
			registry.texts.clear();
		}
	}

	if (gameOver) {
		ScreenState& screen = registry.screenStates.components[0];

		if (victory) {
			create_text("GAME OVER: VICTORY! YOU WON!", vec3(0, 1, 0), vec2(100, WINDOW_HEIGHT_PX / 2), vec2(1.0, 1.0));
			create_text("ESC TO RETURN TO MAIN MENU", vec3(1, 1, 1), vec2(100, WINDOW_HEIGHT_PX / 2 + 100), vec2(.5, .5));
		}
		else {
			create_text("GAME OVER: DEFEAT! YOU LOST!", vec3(1, 0, 0), vec2(100, WINDOW_HEIGHT_PX / 2), vec2(1.0, 1.0));
			create_text("ESC TO RETURN TO MAIN MENU", vec3(1,1, 1), vec2(100, WINDOW_HEIGHT_PX / 2 + 100), vec2(.5, .5));
		}
	}

	return true;
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// TODO A2: find first start tile and return true if found with location set in start_tile param
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
bool WorldSystem::find_first_start_tile(glm::ivec2& start_tile)
{
	// iterate over all motion entities with a render request, skipping selectable tiles. this should
	// hopefully get the first one placed
	for (Entity e : registry.motions.entities) {
		// skip selectable tiles
		if (registry.selectables.has(e)) {
			continue;
		}
		// only entities that have render requests
		if (!registry.renderRequests.has(e)) {
			continue;
		}

		// actually get the entity
		auto& entity = registry.renderRequests.get(e);

		// check that texture entity is actually one of the start tiles
		//if yes, return grid coords
		// set start_tile var to this vector coord
		// return true
		if (entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_155 || 
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_156 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_159 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_160 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_161 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_162 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_163 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_164 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_172 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_173 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_176 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_177 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_178 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_180 ||
			entity.used_texture == TEXTURE_ASSET_ID::MAPTILE_181 ) {
			// retun start tile grid coords
			Motion& motion = registry.motions.get(e);
			int tile_x = int(motion.position.x / GRID_CELL_WIDTH_PX);
			int tile_y = int(motion.position.y / GRID_CELL_HEIGHT_PX);
			start_tile = ivec2(tile_x, tile_y);
			//std::cout << "start tile found at: " << tile_x << " and " << tile_y << std::endl;
			return true;
		}
	}
	return false;
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// A2: find first exit tile and return true if found with location set in exit_tile param
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
bool WorldSystem::find_first_exit_tile(glm::ivec2& exit_tile)
{
	for (Entity e : registry.motions.entities) {
		if (registry.selectables.has(e))
			continue;
		if (!registry.renderRequests.has(e))
			continue;
		auto& req = registry.renderRequests.get(e);
		if (EXIT_TILES.find(req.used_texture) != EXIT_TILES.end()) {
			Motion& m = registry.motions.get(e);
			exit_tile.x = static_cast<int>(m.position.x / GRID_CELL_WIDTH_PX);
			exit_tile.y = static_cast<int>(m.position.y / GRID_CELL_HEIGHT_PX);
			return true;
		}
	}
	return false;
}

// Reset the world state to its initial state
void WorldSystem::restart_game() {

	registry.defeatTriggered = false;
	std::cout << "Restarting..." << std::endl;

	// debugging for memory/component leaks
	std::cout << "Current registry Entities, before restart" << std::endl;
	registry.list_all_components();

	// reset the game speed
	current_speed = 1.f;

	points = 0;
	max_towers = MAX_TOWERS_START;
	next_invader_spawn = 0;
	invader_spawn_rate_ms = INVADER_SPAWN_RATE_MS;

	// remove all motion entities
	while (registry.motions.entities.size() > 0)
	    registry.remove_all_components_of(registry.motions.entities.back());

	// A2: remove the filled tiles too (b/c they do not have motion)
	//     legacy - only motion elements were removed, but we need to remove other things too
	while (registry.filledTiles.entities.size() > 0)
		registry.remove_all_components_of(registry.filledTiles.entities.back());

	// debugging for memory/component leaks
	std::cout << "Registry Entities after restart" << std::endl;
	registry.list_all_components();

	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// A1: create grid lines (fixed in A2 template)
	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// 
	// create grid lines if they do not already exist
	// NOTE: grid lines 'grow' from the center of their location, so must center lines
	//       move center 1/2 cell height so we can remove the top row
	int center_vertical = (WINDOW_HEIGHT_PX / 2) + (GRID_CELL_HEIGHT_PX / 2);

	if (game_screen != GAME_SCREEN_ID::INTRO_SCREEN) {
		if (grid_lines.size() == 0) {
			vec3 grid_line_color = { 0.5f, 0.5f, 0.5f };

			// vertical lines
			for (int col = 1; col < NUM_GRID_CELLS_WIDE; col++) {
				grid_lines.push_back(createGridLine(
					vec2(col * GRID_CELL_WIDTH_PX, center_vertical),
					vec2(GRID_LINE_WIDTH_PX, WINDOW_HEIGHT_PX - GRID_CELL_HEIGHT_PX), // remove the top row
					grid_line_color)
				);
			}
			// horizontal lines (from row 1, not row 0)
			for (int row = 1; row < NUM_GRID_CELLS_HIGH + 1; row++) {
				grid_lines.push_back(createGridLine(
					vec2(0, row * GRID_CELL_HEIGHT_PX),
					vec2(2 * WINDOW_WIDTH_PX, GRID_LINE_WIDTH_PX),
					grid_line_color)
				);
			}
		}
	}

	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// TODO A2: create the selectable tiles unless we have already done so
	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	
	// only create the selectable tiles once
	int tx = 0;
	int ty = 1;

	int firstID = (int)TEXTURE_ASSET_ID::MAPTILE_121;
	int lastID = (int)TEXTURE_ASSET_ID::MAPTILE_281;

	if (registry.selectables.size() == 0) {
		// create the selectable tiles for the tile-selector screen
		int tilesPerRow = 21;
	/*	int startTileId = (int)TEXTURE_ASSET_ID::MAPTILE_121;*/
		int xOffset = GRID_CELL_WIDTH_PX / 2;  // margin from left
		int yOffset = GRID_CELL_HEIGHT_PX * 1.5;  // margin from top (skip row 0)
		//int count = 0;
		for (int i = 0; i < lastID - firstID + 1; i++) {
			TEXTURE_ASSET_ID tileID = (TEXTURE_ASSET_ID)(i + firstID);
			int row = i / tilesPerRow;
			int col = i % tilesPerRow;

			float pos_x = xOffset + col * (TILE_BB_WIDTH);
			float pos_y = yOffset + row * (TILE_BB_HEIGHT);
			createSelectableTile(renderer, vec2(pos_x, pos_y), tileID);
			//std::cout << "tile created in tile selector screen" << std::endl;
			//count++;
		}
		//std::cout << count << std::endl;
	}

	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// A2: automatically load current level, if it exists, at restart
	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	std::cout << "INFO: Reloading level file: " << world_level_filename << std::endl;
	if (!load_level(world_level_filename)) {
		std::cout << "ERROR: failed to load level file: " << world_level_filename << std::endl;
	}
	// reset invader spawn counter: 10 x (current level + 1)
	invadersToSpawn = 10 * (registry.current_level + 1);
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
//	   A2: search for a path from start to exit, only on the yellow tile lines
//     If a path is found, return true and store it in reverse order from
//     exit to start in the vector of ivec2 tile coordinates.
//     If a path is not found, return false.
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
bool WorldSystem::find_path(std::vector<ivec2> & path)
{
	// grid for textures of each cell
	std::vector<std::vector<TEXTURE_ASSET_ID>> grid(
		NUM_GRID_CELLS_HIGH,
		std::vector<TEXTURE_ASSET_ID>(NUM_GRID_CELLS_WIDE, TEXTURE_ASSET_ID::TEXTURE_COUNT)
	);

	// fill grid with non selectable tiles
	for (auto& tile : registry.tiles.components) {
			grid[tile.ty][tile.tx] = tile.tile_id;
	}

	// find start and exit
	ivec2 start, exit;
	if (!find_first_start_tile(start) || !find_first_exit_tile(exit)) {
		std::cout << "ERROR: Missing start or exit tile.\n";
		return false;
	}

	// we set up A* using VECTORS
	auto cmp = [](const Node& a, const Node& b) { return a.get_score() > b.get_score(); };
	std::vector<Node> openList;
	std::vector<Node> closedList;

	Node startNode(start, start, 0, manhattan_distance(start, exit));
	openList.push_back(startNode);

	bool found = false;
	Node current(start, start, 0, manhattan_distance(start, exit));

	// the big boy
	while (!openList.empty()) {

		// since using vectors, need to find lowest F value element first and use that element
		int minIndex = 0;
		for (int i = 1; i < openList.size(); i++) {
			if (openList[i].get_score() < openList[minIndex].get_score())
				minIndex = i;
		}
		// moves the current element from open to closed list
		current = openList[minIndex];
		openList.erase(openList.begin() + minIndex);
		closedList.push_back(current);

		if (current.position == exit) {
			found = true;
			break;
		}

		// build neighbors
		std::vector<Node> neighbors;
		tile_dir currentDirections = TILE_DIRECTIONS[grid[current.position.y][current.position.x]];

		// if statements to check if the neighboring tile actually has a connecting pipe
		// top neighbor
		if (currentDirections.top == true) {
			int x = current.position.x;
			int y = current.position.y - 1;
			// check that the tile above us is within bounds
			if (x > 0 && x < NUM_GRID_CELLS_WIDE && y >= 0 && y < NUM_GRID_CELLS_HIGH) {
				TEXTURE_ASSET_ID tid = grid[y][x];
				// get new tiles directions
				tile_dir newDirections = TILE_DIRECTIONS[tid];
				// check if new tile direction has a bottom
				if (newDirections.bottom == true) { // the  neighboring tile has a bottom entry
					unsigned int newCost = current.G + 1;
					unsigned int h = manhattan_distance(ivec2(x,y), exit);
					Node neighbor(ivec2(x,y), current.position, newCost, h);
					// add neighbor to vector of nodes
					neighbors.push_back(neighbor);
				}
			}
		}
		// right neighbor
		if (currentDirections.right) {
			int nx = current.position.x + 1;
			int ny = current.position.y;
			if (nx < NUM_GRID_CELLS_WIDE) {
				tile_dir neighborDir = TILE_DIRECTIONS[grid[ny][nx]];
				if (neighborDir.left) {
					unsigned int newG = current.G + 1;
					unsigned int h = manhattan_distance(ivec2(nx, ny), exit);
					Node neighbor(ivec2(nx, ny), current.position, newG, h);
					neighbors.push_back(neighbor);
				}
			}
		}
		// bottom neighbor
		if (currentDirections.bottom) {
			int nx = current.position.x;
			int ny = current.position.y + 1;
			if (ny < NUM_GRID_CELLS_HIGH) {
				tile_dir neighborDir = TILE_DIRECTIONS[grid[ny][nx]];
				if (neighborDir.top) {
					unsigned int newG = current.G + 1;
					unsigned int h = manhattan_distance(ivec2(nx, ny), exit);
					Node neighbor(ivec2(nx, ny), current.position, newG, h);
					neighbors.push_back(neighbor);
				}
			}
		}
		// LEFT neighbor:
		if (currentDirections.left) {
			int nx = current.position.x - 1;
			int ny = current.position.y;
			if (nx >= 0) {
				tile_dir neighborDir = TILE_DIRECTIONS[grid[ny][nx]];
				if (neighborDir.right) {
					unsigned int newG = current.G + 1;
					unsigned int h = manhattan_distance(ivec2(nx, ny), exit);
					Node neighbor(ivec2(nx, ny), current.position, newG, h);
					neighbors.push_back(neighbor);
				}
			}
		}
		
		// A*
		for (auto& neighbor : neighbors) {
			// if neighbor in closed list, do nothing
			if (std::find(closedList.begin(), closedList.end(), neighbor) != closedList.end()) {
				continue;
			}

			auto openIt = std::find(openList.begin(), openList.end(), neighbor);

			// if neighbor is not in the open list, add the neighbor to the open list
			if ((std::find(openList.begin(), openList.end(), neighbor) == openList.end())) {
				openList.push_back(neighbor);
			}
			else {
				if (openIt->G >= neighbor.G) {
					openIt->parent = current.position;
					openIt->G = neighbor.G;
					openIt->F = neighbor.G + openIt->H;
				}
			}
		}
		// visited cells colored blue
		colorTileCell(current.position, vec3(0, 0, 1));
	}

	if (!found) {
		std::cout << "ERROR: No valid path found.\n";
		colorTileCell(start, vec3(0, 1, 0)); // green for start.
		return false;
	}

	if (found) {
		// get the path from exit back to start
		path.clear();
		ivec2 cur = exit;
		while (!(cur == start)) {
			path.push_back(cur);
			bool foundParent = false;
			for (auto& node : closedList) {
				if (node.position == cur) {
					cur = node.parent;
					foundParent = true;
					break;
				}
			}
			if (!foundParent) {
				break; // this should never be called
			}
		}
		path.push_back(start);
		std::reverse(path.begin(), path.end());

		// final path colored magenta
		for (auto& cell : path) {
			colorTileCell(cell, vec3(1, 0, 1)); 
			//std::cout << "coloring tile\n";
		}
		colorTileCell(exit, vec3(1, 0, 0));  // exit tile colored red
	}
	return true;
}

// Compute collisions between entities
void WorldSystem::handle_collisions() {

	ComponentContainer<Collision>& collision_container = registry.collisions;
	for (uint i = 0; i < collision_container.components.size(); i++) {
		Entity a = collision_container.entities[i];
		Entity b = collision_container.components[i].other;
		bool aProjectile = registry.projectiles.has(a);
		bool aInvader = registry.invaders.has(a);
		bool bProjectile = registry.projectiles.has(b);
		bool bInvader = registry.invaders.has(b);

		if (aProjectile && bInvader) {
			Projectile& proj = registry.projectiles.get(a);
			Invader& inv = registry.invaders.get(b);
			inv.health -= proj.damage;
			registry.remove_all_components_of(a); 
			
			if (inv.health <= 0) {
				Motion& invMotion = registry.motions.get(b);
				points += inv.points;
				vec2 pointsPos = invMotion.position - vec2(invMotion.scale.x / 2.f, invMotion.scale.y / 2.f);
				
				createExplosion(invMotion.position);
				createFloatingScore(pointsPos, inv.points);

				if (registry.pointsDisplays.has(b)) {
					Entity ptsEntity = registry.pointsDisplays.get(b).textEntity;
					registry.remove_all_components_of(ptsEntity);
				}

				registry.remove_all_components_of(b);
				
			}
		}
		// same thing here for collisions
		else if (bProjectile && aInvader) {
			Projectile& proj = registry.projectiles.get(b);
			Invader& inv = registry.invaders.get(a);
			inv.health -= proj.damage;

			registry.remove_all_components_of(b);

			if (inv.health <= 0) {
				Motion& invMotion = registry.motions.get(a);
				points += inv.points;
				vec2 pointsPos = invMotion.position - vec2(invMotion.scale.x / 2.f, invMotion.scale.y / 2.f);

				createExplosion(invMotion.position);
				createFloatingScore(pointsPos, inv.points);

				if (registry.pointsDisplays.has(a)) {
					Entity ptsEntity = registry.pointsDisplays.get(a).textEntity;
					registry.remove_all_components_of(ptsEntity);
				}

				registry.remove_all_components_of(a);
				
			}
		}
	}
}

// Should the game be over ?
bool WorldSystem::is_over() const {
	return bool(glfwWindowShouldClose(window));
}

// on key callback
void WorldSystem::on_key(int key, int, int action, int mod) {

	// ESC - exit game
	if (action == GLFW_RELEASE && key == GLFW_KEY_ESCAPE) {
		if (game_screen != GAME_SCREEN_ID::INTRO_SCREEN) {
			for (Entity gridEntity : grid_lines) {
				registry.remove_all_components_of(gridEntity);
			}
			grid_lines.clear();
			game_screen = GAME_SCREEN_ID::INTRO_SCREEN;
			restart_game();
		}
		else {
			close_window();
		}

	}

	// SHIFT - record whether the SHIFT key is depressed or not to support macOS "right-click" --> SHIFT + left-click
	if (key == GLFW_KEY_LEFT_SHIFT || key == GLFW_KEY_RIGHT_SHIFT) {
		if (action == GLFW_RELEASE)
			shift_key_pressed = false;
		else
			shift_key_pressed = true;
	}

	// D - Debugging - not used in A1, but left intact for the debug lines
	if (key == GLFW_KEY_D) {
		if (action == GLFW_RELEASE) {
			if (debugging.in_debug_mode) {
				debugging.in_debug_mode = false;
				std::cout << "INFO: debug_mode disabled" << std::endl;
			}
			else {
				debugging.in_debug_mode = true;
				std::cout << "INFO: debug_mode enabled" << std::endl;
			}
		}
	}

	// A2: E - tile selector toggle
	if (key == GLFW_KEY_E) {
		if (action == GLFW_RELEASE) {

			// toggle between the drawing screen and the tile selector screen
			if (game_screen == GAME_SCREEN_ID::DRAWING) {
				game_screen = GAME_SCREEN_ID::TILE_SELECTOR;
				std::cout << "tile-selector screen" << std::endl;
			}
			else if (game_screen == GAME_SCREEN_ID::TILE_SELECTOR) {
				game_screen = GAME_SCREEN_ID::DRAWING;
				std::cout << "level drawing screen" << std::endl;
			}
		}
	}

	// A2: K - save your level map
	if (key == GLFW_KEY_K) {
		if (action == GLFW_RELEASE) {
			if (save_level(world_level_filename)) {
				std::cout << "INFO: level saved to: " << world_level_filename << std::endl;
			}
			else {
				std::cout << "ERROR: failed to save level: " << world_level_filename << std::endl;
			}
		}
	}

	// A2: L - load level map
	if (key == GLFW_KEY_L) {
		if (action == GLFW_RELEASE) {
			if (load_level(world_level_filename)) {
				std::cout << "INFO: level loaded: " << world_level_filename << std::endl;
			}
			else {
				std::cout << "ERROR: failed to load level: " << world_level_filename << std::endl;
			}
		}
	}

	// A2: O - calculate path manually
	if (action == GLFW_RELEASE && key == GLFW_KEY_O) {
		std::vector<ivec2> invader_path;
		if (!find_path(invader_path)) {
			std::cout << "ERROR: failed to find path." << std::endl;
		}
	/*	if (find_path(invader_path)) {
			std::cout << "FOUND A PATH!" << std::endl;
		}*/
	}

	// A2: P - switch to playing mode
	if (key == GLFW_KEY_P) {
		if (action == GLFW_RELEASE) {

			// toggle between playing and drawing modes
			if (game_screen == GAME_SCREEN_ID::DRAWING) {
				game_screen = GAME_SCREEN_ID::PLAYING;
				while (registry.filledTiles.entities.size() > 0)
					registry.remove_all_components_of(registry.filledTiles.entities.back());
				std::cout << "playing screen" << std::endl;
			}
			else if (game_screen == GAME_SCREEN_ID::PLAYING) {
				game_screen = GAME_SCREEN_ID::DRAWING;
				while (registry.filledTiles.entities.size() > 0)
					registry.remove_all_components_of(registry.filledTiles.entities.back());
				std::cout << "level drawing screen" << std::endl;
			}

		}
	}

	//A3: space - start the game using current game level
	if (key == GLFW_KEY_SPACE) {
		if (game_screen != GAME_SCREEN_ID::PLAYING && isValidLevel) {
			std::cout << "space pressed" << std::endl;
			game_screen = GAME_SCREEN_ID::DRAWING;
			restart_game();
		}
	}

	//A3: g to get random level. only workjs on intro screen
	if (key == GLFW_KEY_G) {
		if (game_screen == GAME_SCREEN_ID::INTRO_SCREEN) {
			// todo: generate procedural level
			game_screen = GAME_SCREEN_ID::DRAWING;
			restart_game();
		}
	}

	// R - Resetting game
	if (action == GLFW_RELEASE && key == GLFW_KEY_R && game_screen == GAME_SCREEN_ID::PLAYING) {
		int w, h;
		glfwGetWindowSize(window, &w, &h);
		restart_game();
	}

	// A2: number keys for different levels
	if (action == GLFW_RELEASE && (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)) {

		int key_num = key - GLFW_KEY_0;
		world_level_filename = "level" + std::to_string(key_num) + ".txt";
		registry.current_level = key_num;

		std::string path = std::string(PROJECT_SOURCE_DIR) + "data/levels/" + world_level_filename;
		std::ifstream testFile(path);
		isValidLevel = testFile.is_open();

		restart_game();
	}

}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// A2: load a level file
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
bool WorldSystem::load_level(const std::string& filename) {

	std::cout << "Loading level file: " << filename << std::endl;

	// TODO: clear the current (non-selectable) tile Entities
	// TODO: open the file, read each line, and create a level tile
	// FORMAT: tile <tile-x> <tile-y> <TEXTURE_ASSET_ID>

	std::ifstream ifs(std::string(PROJECT_SOURCE_DIR) + "data/levels/" + filename);
	if (!ifs.is_open()) {
		std::cout << "ERROR: Could not open file: " << filename << std::endl;
		return false;
	}

	// remove old stuff
	std::vector<Entity> toRemove = registry.motions.entities;
	for (Entity e : toRemove) {
		if (!registry.selectables.has(e)) {
			registry.remove_all_components_of(e);
		}
	}

	// reading file
	std::string line;
	while (std::getline(ifs, line)) {
		std::stringstream ss(line);
		std::string token;
		ss >> token;
		if (token == "tile") {
			int tx, ty, tex_id;
			ss >> tx >> ty >> tex_id;
			float px = tx * GRID_CELL_WIDTH_PX + GRID_CELL_WIDTH_PX / 2.f;
			float py = ty * GRID_CELL_HEIGHT_PX + GRID_CELL_HEIGHT_PX / 2.f;
			createLevelTile(renderer, vec2(px, py), (TEXTURE_ASSET_ID)tex_id);
		}
	}

	ifs.close();
	std::cout << "INFO: Level loaded from " << filename << std::endl;
	return true;
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// A2: save a level file
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
bool WorldSystem::save_level(const std::string& filename) {

	std::cout << "Saving level file: " << filename << std::endl;

	// save the non-selectable tiles using the correct format for loading
	std::ofstream ofs(std::string(PROJECT_SOURCE_DIR) + "data/levels/" + filename);
	if (!ofs.is_open()) {
		std::cout << "ERROR: Could not open file for saving: " << filename << std::endl;
		return false;
	}

	for (Entity e : registry.motions.entities) {
		// don't care about selectable tiles
		if (registry.selectables.has(e))
			continue;

		Motion& motion = registry.motions.get(e);
		if (!registry.renderRequests.has(e))
			continue;

		RenderRequest& req = registry.renderRequests.get(e);
		// skip top row
		int tile_x = int(motion.position.x / GRID_CELL_WIDTH_PX);
		int tile_y = int(motion.position.y / GRID_CELL_HEIGHT_PX);
		if (tile_y == 0)
			continue;

		if (req.used_texture == TEXTURE_ASSET_ID::TEXTURE_COUNT)
			continue;

		ofs << "tile " << tile_x << " " << tile_y << " " << (int)req.used_texture << "\n";
	}

	ofs.close();
	std::cout << "INFO: Level saved to " << filename << std::endl;
	return true;
}

void WorldSystem::on_mouse_move(vec2 mouse_position) {

	// record the current mouse position
	mouse_pos_x = mouse_position.x;
	mouse_pos_y = mouse_position.y;
}

void WorldSystem::on_mouse_button_pressed(int button, int action, int mods) {

	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// TODO A1: Handle mouse clicking for invader and tower placement.
	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!

	// on button press
	if (action == GLFW_PRESS) {

		int tile_x = (int)(mouse_pos_x / GRID_CELL_WIDTH_PX);
		int tile_y = (int)(mouse_pos_y / GRID_CELL_HEIGHT_PX);

		std::cout << "mouse position: " << mouse_pos_x << ", " << mouse_pos_y << std::endl;
		std::cout << "mouse tile position: " << tile_x << ", " << tile_y << std::endl;

		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		// TODO A1: place invaders on the left, except top left spot
		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!

		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		// TODO A1: place a tower on the right, except top right spot
		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		
			// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
			// TODO A1: right-click removes towers
			// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
			
			// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
			// TODO A1: left-click adds new tower (removing any existing towers), up to max_towers
			// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!

		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		// A2: left-click adds a tile (or cycles to next tile if already occupied)
		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		if (button == GLFW_MOUSE_BUTTON_LEFT) {
			// on the drawing screen
			if (game_screen == GAME_SCREEN_ID::DRAWING) {
				// not row zero
				if (tile_y > 0) {
					// remove any existing tile at the location
					removeLevelTileAt(tile_x, tile_y);
					// new level tile using drawing_tile
					vec2 mousePos(mouse_pos_x, mouse_pos_y);
					createLevelTile(renderer, mousePos, current_drawing_tile);
				}
			}

			// on the tile-selector screen:
			else if (game_screen == GAME_SCREEN_ID::TILE_SELECTOR) {
				for (Entity e : registry.selectables.entities) {
					Motion& m = registry.motions.get(e);
					float halfWidth = m.scale.x / 2.0f;
					float halfHeight = m.scale.y / 2.0f;

					if (mouse_pos_x >= m.position.x - halfWidth &&
						mouse_pos_x <= m.position.x + halfWidth &&
						mouse_pos_y >= m.position.y - halfHeight &&
						mouse_pos_y <= m.position.y + halfHeight) {
						// - set the selected tile as the drawing_tile
						RenderRequest& req = registry.renderRequests.get(e);
						current_drawing_tile = req.used_texture;
						//std::cout << "Selected tile: " << (int)current_drawing_tile << std::endl;
						break;
					}
				}
			}

			// A3: spawn towers
			else if (game_screen == GAME_SCREEN_ID::PLAYING) {
				if (tile_y > 0) {
					bool towerExists = false;
					for (Entity e : registry.towers.entities) {
						Motion& m = registry.motions.get(e);
						// grid position
						int ex = (int)(m.position.x / GRID_CELL_WIDTH_PX);
						int ey = (int)(m.position.y / GRID_CELL_HEIGHT_PX);
						if (ex == tile_x && ey == tile_y) {
							towerExists = true;
							break;
						}
					}
					// no level tile exists in the cell
					bool tileExists = false;
					for (Entity e : registry.tiles.entities) {
						Tile& t = registry.tiles.get(e);
						if (t.tx == tile_x && t.ty == tile_y) {
							tileExists = true;
							break;
						}
					}
					// check if tower placement allowed
					if (!towerExists && !tileExists && registry.towers.size() < 5) {
						// center position of the grid cell
						vec2 pos(tile_x * GRID_CELL_WIDTH_PX + GRID_CELL_WIDTH_PX / 2.f,
							tile_y * GRID_CELL_HEIGHT_PX + GRID_CELL_HEIGHT_PX / 2.f);
						createTower(renderer, pos);
					}
				}
			}
		}

		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		// A2: right-click (or shift+left-click) removes a tile
		// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		if (button == GLFW_MOUSE_BUTTON_RIGHT
			|| (button == GLFW_MOUSE_BUTTON_LEFT && shift_key_pressed)) {

			// calc tile coordinates
			int tile_x = (int)(mouse_pos_x / GRID_CELL_WIDTH_PX);
			int tile_y = (int)(mouse_pos_y / GRID_CELL_HEIGHT_PX);

			if (game_screen == GAME_SCREEN_ID::DRAWING) {
				// on the drawing screen, remove any tiles at the clicked location
				removeLevelTileAt(tile_x, tile_y);
			}
			else if (game_screen == GAME_SCREEN_ID::PLAYING) {
				vec2 pos(tile_x * GRID_CELL_WIDTH_PX + GRID_CELL_WIDTH_PX / 2.f,
					tile_y * GRID_CELL_HEIGHT_PX + GRID_CELL_HEIGHT_PX / 2.f);
				removeTower(pos);
			}
			
		}
	}
}

void WorldSystem::removeLevelTileAt(int tile_x, int tile_y) {
	std::vector<Entity> entitiesToCheck = registry.motions.entities;
	for (Entity e : entitiesToCheck) {
		// skip selectable tiles
		if (registry.selectables.has(e))
			continue;

		Motion& m = registry.motions.get(e);
		// grid coords of tile position
		int ex = (int)(m.position.x / GRID_CELL_WIDTH_PX);
		int ey = (int)(m.position.y / GRID_CELL_HEIGHT_PX);

		// if entity on selected tile, remove
		if (ex == tile_x && ey == tile_y) {
			registry.remove_all_components_of(e);
		}
	}
}

inline unsigned int WorldSystem::manhattan_distance(ivec2 a, ivec2 b) {
	return static_cast<unsigned int>(abs(a.x - b.x) + abs(a.y - b.y));
}

void WorldSystem::colorTileCell(ivec2 cell, vec3 color) {
	float px = cell.x * GRID_CELL_WIDTH_PX + GRID_CELL_WIDTH_PX / 2.f;
	float py = cell.y * GRID_CELL_HEIGHT_PX + GRID_CELL_HEIGHT_PX / 2.f;
	createFilledTile(renderer, vec2(px, py), vec2(GRID_CELL_WIDTH_PX, GRID_CELL_HEIGHT_PX), color);
}

Entity WorldSystem::create_text(std::string content, vec3 color, vec2 position, vec2 scale) {
	Entity e = Entity();
	Text& text = registry.texts.emplace(e);
	Motion& motion = registry.motions.emplace(e);
	text.content = content;
	text.color = color;
	motion.position = position;
	motion.scale = scale;
	glm::mat3 projection = glm::mat3(1.0f);
	renderer->renderText(text, motion, projection);
	return e;
}

//  new tower
Entity WorldSystem::createTower(RenderSystem* renderer, vec2 position) {
	auto entity = Entity();
	Tower& t = registry.towers.emplace(entity);
	t.range = 5 * GRID_CELL_WIDTH_PX;  
	t.timer_ms = TOWER_TIMER_MS;

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.angle = 180.f; 
	motion.velocity = { 0, 0 };
	motion.scale = vec2({ -TOWER_BB_WIDTH, TOWER_BB_HEIGHT });

	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::TOWER,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE
		}
	);

	std::cout << "Tower created at (" << position.x << ", " << position.y << ")" << std::endl;

	return entity;
}

void WorldSystem::removeTower(vec2 position) {
	for (Entity& tower_entity : registry.towers.entities) {
		const Motion& m = registry.motions.get(tower_entity);
		int ex = (int)(m.position.x / GRID_CELL_WIDTH_PX);
		int ey = (int)(m.position.y / GRID_CELL_HEIGHT_PX);
		int tile_x = (int)(position.x / GRID_CELL_WIDTH_PX);
		int tile_y = (int)(position.y / GRID_CELL_HEIGHT_PX);
		if (ex == tile_x && ey == tile_y) {
			registry.remove_all_components_of(tower_entity);
			std::cout << "Tower removed at (" << position.x << ", " << position.y << ")" << std::endl;
		}
	}
}

Entity WorldSystem::createExplosion(vec2 pos) {
	auto entity = Entity();

	Motion& motion = registry.motions.emplace(entity);
	motion.position = pos;
	motion.scale = vec2(60.f, 60.f);
	motion.angle = 0.f;
	motion.velocity = vec2(0.f, 0.f);

	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::EXPLOSION1,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE
		}
	);

	ExplosionAnimation& expAnim = registry.explosionAnimations.emplace(entity);
	expAnim.currentFrame = 0;
	expAnim.frameTimer = 333.3f;

	return entity;
}

Entity WorldSystem::createFloatingScore(vec2 pos, int score)
{
	auto entity = Entity();
	floatingText& text = registry.floatingTexts.emplace(entity);
	text.content = std::to_string(score);
	text.color = vec3(0, 0, 0);
	text.floating = true;
	Motion& motion = registry.motions.emplace(entity);
	motion.position = pos;
	motion.scale = vec2(0.5, 0.5);
	text.points = score;
	//create_text(std::to_string(score), text.color, motion.position, motion.scale);
	return entity;
}