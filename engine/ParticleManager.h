#pragma once

#include <vector>
#include <cstdlib>
#include <cmath>

#include "MathUtil.h"
#include "SpriteManager.h"
#include <SFML/Graphics/Sprite.hpp>

namespace ECSEngine {

    struct Particle {
        Point2D position;
        Point2D velocity;
        float life;
        float maxLife;
        uint8_t layer = 127;  // just in front of gameplay (layer 128)
    };

    class ParticleManager {
        public:
            SpriteID textureID;

            void Burst(Point2D pt, int count) {
                // burst at point pt for count number of particles
                for (int i = 0; i < count; ++i) {
                    float angle = (std::rand() % 360) * 3.14159f / 180.0f;  // random angle converted to radians
                    float speed = 60.0f + std::rand() % 120;  // random speed so each particle moves differently
                    // particle starting at point pt with calculared velocity, and 0.7 seconds of time + maxTime
                    mParticles.push_back({pt, {std::cos(angle) * speed, std::sin(angle) * speed}, 0.7f, 0.7f});
                }
            };

            void Update(float dt) {
                for (auto& particle : mParticles) {
                    particle.velocity.y = std::fma(400.0f, dt, particle.velocity.y);  // 400 * dt + vel (gravity)
                    particle.position.x = std::fma(particle.velocity.x, dt, particle.position.x);
                    particle.position.y = std::fma(particle.velocity.y, dt, particle.position.y);
                    particle.life -= dt;
                }

                for (size_t i = 0; i < mParticles.size();) {
                    if (mParticles[i].life <= 0) {
                        // if the particle is dead, send it to the back then pop
                        mParticles[i] = mParticles.back();
                        mParticles.pop_back();
                    }
                    else {
                        // Only increment if the current particle is still alive
                        // If the current particle dies, a new particle is put in position i
                        i++;
                    }
                }
            };

            std::vector<Particle>& GetParticles() { return mParticles; }

        private:
            std::vector<Particle> mParticles;
    };
}