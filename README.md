# Gridlock: Alien Invasion Video Game (C++, OpenGL)

A grid-based tower defense game where you design the road that invading aliens must follow. Build paths for each level, place towers along the way, and hold back the invasion before the aliens reach your base. Originally developed as an assignment for CPSC 427 (Video Game Programming). Hi Chris!

## Key Technical Accomplishments

- **Custom ECS game engine in modern C++**  
    Built my own entity–component–system architecture by implementing an Entity ID type, templated component containers, and various game systems (AI, physics, rendering) that operate on entities with specific component sets that enables data-oriented, composable game objects and efficient per-frame updates.

- **OpenGL rendering pipeline with post-processing**
    Used OpenGL + GLM to create a rendering pipeline with textured sprites, gridlines, and off-screen framebuffer rendering, then composited to screen with a vignette post-processing effect and HUD text rendering.

- **Invader A\* Pathfinding and visualization**
    Designed and implemented A* pathfinding on a 2D tile map, encoding directional connectivity for each road tile, finding valid paths from start to exit. Whenever the player edits the road layout, invaders automatically recompute their path, and a debug overlay visualizes the visited nodes and final path with tile coloring.

- **Real-time tower AI and projectile system**  
    Each tower scans active invaders, selects the closest one inside a configurable range, rotates toward the target and fires projectiles on a cooldown timer. Projectiles and explosions are entities in the ECS and are removed via death timers after their animations complete.

- **In-game level editor and debugging tools**  
  Built an editor mode that lets the player paint road, start and exit tiles directly on the grid with the mouse, validates that the map has a working path, and shares the same ECS/rendering systems as gameplay. Added hotkeys to toggle pathfinding debug view, remove towers, restart levels, and quickly switch between predefined test maps.

- **Frame-rate independent physics and collision handling**  
  Update all entities using deltatime so movement is consistent across frame rates, then ran collision tests between circular invaders/projectiles and rectangular hitboxes. Collisions are written into an ECS “event” container, which other systems use to apply damage, spawn explosions, update score, and trigger game-over.

## Tech Stack

- Language: C++
- Graphics: OpenGL, custom 2D renderer
- Windowing and Input: GLFW
- Fonts: FreeType
- Audio: SDL_mixer
- Architecture: Custom ECS

## Screenshots

<img src="./screenshots/mainmenu.png" alt="Main menu screen" width="49%">
<img src="./screenshots/gameplay.png" alt="Main gameplay screen" width="49%">
<img src="./screenshots/pathfinding.png" alt="Pathfinding view" width="49%">
<img src="./screenshots/gameover.png" alt="Game over screen" width="49%">

## Gameplay Overview

- The playfield is a **grid**.
- You **lay down road tiles** to create a continuous path from the alien spawn to your base.
- Aliens automatically find the shortest route along your road network.
- You place **towers** beside the road to attack aliens as they walk past.
- If the aliens reach the base, it’s game over.

## Core Features

- **Grid-based road building**  
  - Place and remove road tiles to determine the alien path.
  - Ensure there is always a valid path from spawn to base (no hard blocking).

- **Dynamic alien pathfinding**  
  - Aliens recompute their routes as you modify the road.
  - Optional debug mode to visualize the current path (toggled with `O`).

- **Wave system & scoring**
  - Each level spawns a fixed number of aliens (shown on the HUD at the top of the screen).
  - Score increases as you defeat aliens.
  - Game over screen when too many aliens reach the base.

- **Simple UI & HUD**
  - Title / intro screen with instructions.
  - In-game HUD: score, remaining aliens, level index.
  - Game over + restart / return to main menu.

## Controls

_Main menu / editor:_

- `SPACE` – Start game / level.
- `0–9` – Change level (load predefined layouts).
- `E` – Toggle tile selector.
  - **In tile selector:**  
    - Left click: choose tile type.  
    - `E` again: return to level view.
- **Mouse – Left click** – Place the currently selected tile.
- **Mouse – Right click** – Delete tile.
- `O` – Toggle alien pathfinding debug view.
- `ESC` – Return to intro / exit game.

_In game (during a running wave):_

- `P` – Start level / unpause.
- **Mouse – Left click** – Place towers on valid tiles.
- `P` – Pause game and resume game.
- `R` – Restart current level.
- `ESC` – Return to main menu.

## How to Build & Run

### Requirements

- C++17 or later
- Visual Studio, CMake + Make

### Building (example: Visual Studio project)

1. Open the provided project in Visual Studio or your IDE of choice.
2. Build with CMake.
3. Set configuration to `x64_debug` or `x64_release`.
4. Run the game. The window should open to the title screen.

## Attribution

This game was originally built on top of starter code provided for a CPSC 427 assignment at the University of British Columbia. I do not claim ownership over any starter code. This repository is provided for personal portfolio and educational review only. No permission is granted to reuse, modify, or redistribute this codebase, in whole or in part. All assets used belong to their respective creators.