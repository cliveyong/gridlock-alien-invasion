#include "world_init.hpp"
#include "tinyECS/registry.hpp"
#include <iostream>

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// !!! A1: implement grid lines as gridLines with renderRequests and colors
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
Entity createGridLine(vec2 start_pos, vec2 end_pos, vec3 color)
{
	Entity entity = Entity();

	// TODO A1: create gridLine
	GridLine& gridLine = registry.gridLines.emplace(entity);
	gridLine.start_pos = start_pos;
	gridLine.end_pos = end_pos;

	// re-use the "DEBUG_LINE"
	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::EGG,
			GEOMETRY_BUFFER_ID::DEBUG_LINE
		}
	);

	// A2: use the supplied color
	vec3& lineColor = registry.colors.emplace(entity);
	lineColor = color;

	return entity;
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// !!! TODO A2: add filled tiles
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
Entity createFilledTile(RenderSystem* renderer, vec2 position, vec2 size, vec3 color)
{
	// reserve an entity
	auto entity = Entity();

	// A2: add a FilledTile component
	FilledTile filled_tile;
	filled_tile.color = color;
	filled_tile.pos = position;
	filled_tile.size = size;
	registry.filledTiles.emplace(entity, filled_tile);

	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::EGG,
			GEOMETRY_BUFFER_ID::DEBUG_LINE
		}
	);

	vec3& fillColor = registry.colors.emplace(entity);
	fillColor = color;

	return entity;
}

// A2: Add level tiles
Entity createLevelTile(RenderSystem* renderer, vec2 position, TEXTURE_ASSET_ID new_tile_id)
{
	// reserve an entity
	auto entity = Entity();

	// tile
	int tile_x = (int)(position.x / GRID_CELL_WIDTH_PX);
	int tile_y = (int)(position.y / GRID_CELL_HEIGHT_PX);

	// A2: create Tile
	auto& tile = registry.tiles.emplace(entity);
	tile.tile_id = new_tile_id;
	tile.tx = tile_x;
	tile.ty = tile_y;

	float center_x = tile_x * GRID_CELL_WIDTH_PX + GRID_CELL_WIDTH_PX / 2.0f;
	float center_y = tile_y * GRID_CELL_HEIGHT_PX + GRID_CELL_HEIGHT_PX / 2.0f;

	// store a reference to the potentially re-used mesh object
	Mesh& mesh = renderer->getMesh(GEOMETRY_BUFFER_ID::SPRITE);
	registry.meshPtrs.emplace(entity, &mesh);

	// initialize the position, scale, and physics components
	auto& motion = registry.motions.emplace(entity);
	motion.angle = 0.f;
	motion.velocity = { 0, 0 };

	// TODO: normalize the position to the cell plus 1/2 height/width, using the original mouse position
	motion.position = vec2(center_x, center_y);
	motion.scale = vec2({ TILE_BB_WIDTH, TILE_BB_HEIGHT });

	registry.renderRequests.insert(
		entity,
		{
			new_tile_id,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE
		}
	);

	return entity;
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// TODO A2: create a selectable tile for the tile-selector screen
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
Entity createSelectableTile(RenderSystem* renderer, vec2 position, TEXTURE_ASSET_ID new_tile_id)
{
	// A2: create a new (level) tile entity
	auto entity = Entity(); // Entity(); needs to be replaced, used here to quell compiler warning

	// add the extra "selectable" component
	registry.selectables.emplace(entity);

	Mesh& mesh = renderer->getMesh(GEOMETRY_BUFFER_ID::SPRITE);
	registry.meshPtrs.emplace(entity, &mesh);

	auto& motion = registry.motions.emplace(entity);
	motion.angle = 0.f;
	motion.velocity = { 0.f, 0.f };
	motion.position = position;
	motion.scale = vec2({ TILE_BB_WIDTH, TILE_BB_HEIGHT });

	registry.renderRequests.insert(
		entity,
		{
			new_tile_id,               
			EFFECT_ASSET_ID::TEXTURED, 
			GEOMETRY_BUFFER_ID::SPRITE 
		}
	);

	return entity;
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// !!! createInvader
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
Entity createInvader(RenderSystem* renderer, vec2 position, int invader_type)
{
	// reserve an entity
	auto entity = Entity();

	// invader
	Invader& invader = registry.invaders.emplace(entity);
	if (invader_type == 0) {
		invader.type = 0;
		invader.health = 2;      
		invader.speed = 50.f;
	}
	else if (invader_type == 1) {
		invader.type = 1;
		invader.health = 3;      
		invader.speed = 30.f;   
	}
	else if (invader_type == 2) {
		invader.type = 2;
		invader.health = 1;     
		invader.speed = 80.f;  
	}
	else {
		invader.health = INVADER_HEALTH;	// fallback 
		invader.speed = BLUE_INVADER_SPEED;
	}

	// random points
	invader.points = 1 + (rand() % 5);
	std::cout << invader.points << std::endl;

	Mesh& mesh = renderer->getMesh(GEOMETRY_BUFFER_ID::SPRITE);
	registry.meshPtrs.emplace(entity, &mesh);

	auto& motion = registry.motions.emplace(entity);
	motion.angle = 0.f;
	motion.velocity = { 0, 0 };
	motion.position = position;

	motion.scale = vec2({ INVADER_BB_WIDTH, INVADER_BB_HEIGHT });

	// create an (empty) Bug component to be able to refer to all bug
	registry.eatables.emplace(entity);

	if (invader_type == 0) {
		registry.renderRequests.insert(
			entity,
			{
				TEXTURE_ASSET_ID::INVADER,
				EFFECT_ASSET_ID::TEXTURED,
				GEOMETRY_BUFFER_ID::SPRITE
			}
		);
	}
	else if (invader_type == 1) {
		registry.renderRequests.insert(
			entity,
			{
				TEXTURE_ASSET_ID::INVADER_FLOATER,
				EFFECT_ASSET_ID::TEXTURED,
				GEOMETRY_BUFFER_ID::SPRITE
			}
		);
	}
	else if (invader_type == 2) {
		registry.renderRequests.insert(
			entity,
			{
				TEXTURE_ASSET_ID::INVADER_FLYER,
				EFFECT_ASSET_ID::TEXTURED,
				GEOMETRY_BUFFER_ID::SPRITE
			}
		);
	} 
	else {
		registry.renderRequests.insert(
			entity,
			{
				TEXTURE_ASSET_ID::INVADER,
				EFFECT_ASSET_ID::TEXTURED,
				GEOMETRY_BUFFER_ID::SPRITE
			}
		);
	}

	return entity;
}

void removeTower(vec2 position) {
	// remove any towers at this position
	for (Entity& tower_entity : registry.towers.entities) {
		// get each tower's position to determine it's row
		const Motion& tower_motion = registry.motions.get(tower_entity);
		
		if (tower_motion.position.y == position.y) {
			// remove this tower
			registry.remove_all_components_of(tower_entity);
			std::cout << "tower removed" << std::endl;
		}
	}
}

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// !!! TODO A1: create a new projectile w/ pos, size, & velocity
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
Entity createProjectile(vec2 pos, vec2 size, vec2 velocity)
{
	auto entity = Entity();

	// TODO: projectile
	auto& projectile = registry.projectiles.emplace(entity);
	projectile.damage = PROJECTILE_DAMAGE;
	// TODO: motion
	auto& motion = registry.motions.emplace(entity);
	motion.position = pos;
	motion.angle = 0.f;
	motion.velocity = velocity;
	motion.scale = size;
	// TODO: renderRequests
	registry.renderRequests.insert(entity,
		{
			 TEXTURE_ASSET_ID::PROJECTILE, // Use the projectile texture.
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE
		}
	);

	return entity;
}

Entity createLine(vec2 position, vec2 scale)
{
	Entity entity = Entity();

	// Store a reference to the potentially re-used mesh object (the value is stored in the resource cache)
	registry.renderRequests.insert(
		entity,
		{
			// usage TEXTURE_COUNT when no texture is needed, i.e., an .obj or other vertices are used instead
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::EGG,
			GEOMETRY_BUFFER_ID::DEBUG_LINE
		}
	);

	// Create motion
	Motion& motion = registry.motions.emplace(entity);
	motion.angle = 0.f;
	motion.velocity = { 0, 0 };
	motion.position = position;
	motion.scale = scale;

	registry.debugComponents.emplace(entity);
	return entity;
}

// LEGACY
Entity createChicken(RenderSystem* renderer, vec2 pos)
{
	auto entity = Entity();

	// Store a reference to the potentially re-used mesh object
	Mesh& mesh = renderer->getMesh(GEOMETRY_BUFFER_ID::CHICKEN);
	registry.meshPtrs.emplace(entity, &mesh);

	// Setting initial motion values
	Motion& motion = registry.motions.emplace(entity);
	motion.position = pos;
	motion.angle = 0.f;
	motion.velocity = { 0.f, 0.f };
	motion.scale = mesh.original_size * 300.f;
	motion.scale.y *= -1; // point front to the right

	// create an (empty) Chicken component to be able to refer to all towers
	registry.players.emplace(entity);
	registry.renderRequests.insert(
		entity,
		{
			// usage TEXTURE_COUNT when no texture is needed, i.e., an .obj or other vertices are used instead
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::CHICKEN,
			GEOMETRY_BUFFER_ID::CHICKEN
		}
	);

	return entity;
}