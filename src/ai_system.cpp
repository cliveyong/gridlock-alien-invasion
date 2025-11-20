#include <iostream>
#include "ai_system.hpp"
#include "world_init.hpp"

void AISystem::step(float elapsed_ms)
{
	(void)elapsed_ms; // placeholder to silence unused warning until implemented

	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// !!! TODO A1: scan for invaders and shoot at them
	// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	// invader detection system for towers
	// - for each tower, scan its row:
	//   - if an invader is detected and the tower's shooting timer has expired,
	//     then shoot (create a projectile) and reset the tower's shot timer
	for (const Entity& tower_entity : registry.towers.entities) {
		Tower& tower = registry.towers.get(tower_entity);
		Motion& tower_motion = registry.motions.get(tower_entity);

        tower.timer_ms -= static_cast<int>(elapsed_ms);

        // get closest invader
        Entity closest_invader;
        float min_dist = 5 * GRID_CELL_WIDTH_PX;
        bool found_invader = false;
        for (const Entity& invader_entity : registry.invaders.entities) {
            Motion& invader_motion = registry.motions.get(invader_entity);
            float dist = length(invader_motion.position - tower_motion.position);
            if (dist < min_dist && dist <= tower.range * (float)GRID_CELL_WIDTH_PX) {
                min_dist = dist;
                closest_invader = invader_entity;
                found_invader = true;
            }
        }
        if (!found_invader) {
            continue;
        }

        Motion& invader_motion = registry.motions.get(closest_invader);  

        // desired angle (in degrees) toward the player
        float desiredAngle = -glm::degrees(atan2(invader_motion.position.y - tower_motion.position.y,
                invader_motion.position.x - tower_motion.position.x));
        float currentAngle = tower_motion.angle;
        float deltaAngle = desiredAngle - currentAngle;
       
        while (deltaAngle > 180.f) {
             deltaAngle -= 360.f;
        }
        while (deltaAngle < -180.f) {
            deltaAngle += 360.f;
        }

        float turnSpeed = tower.turn_speed;
        float maxTurn = turnSpeed * (elapsed_ms / 1000.f);

        // limit the angle change
        if (fabs(deltaAngle) < maxTurn) {
            tower_motion.angle = desiredAngle;
        }
        else {
            tower_motion.angle += (deltaAngle > 0 ? maxTurn : -maxTurn);
        }  

        if (tower.timer_ms <= 0) {
            vec2 shoot_direction = normalize(invader_motion.position - tower_motion.position);
            float projectile_speed = 800.f;
            vec2 projectile_velocity = shoot_direction * projectile_speed;
            
            createProjectile(tower_motion.position, vec2(10, 10), projectile_velocity);

            tower.timer_ms = 1000;
        }
  
	}
}