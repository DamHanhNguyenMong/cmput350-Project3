#pragma once

#include <algorithm>
#include <bitset>
#include <unordered_map>
#include <cmath>
#include <vector>
#include <map>

#include "CameraComponent.h"
#include "EntityManager.h"
#include "MathUtil.h"
#include "SpriteManager.h"
#include "SystemManager.h"

#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <SFML/Graphics/VertexArray.hpp>
#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

template <typename... Components>
class SpriteSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("SpriteSystem");
        return name;
    }

    float dt = 1.0f / 60.0f;

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        (void)engine;
        auto& em = scene->GetEntityManager();
        auto& sm = scene->GetSpriteManager();
        auto& wm = scene->GetWindowManager();
        auto& pm = scene->GetParticleManager();
        auto& shm = scene->GetShaderManager();

        std::map<uint8_t, std::map<sf::Shader*, sf::VertexArray>> parallaxLayers;

        // Go through each entity to check we need to render a sprite for it
        for (const Entity& entity : em) {
            EntityID id = entity.GetID();
            if (!em.IsValid(id)) { continue; }
            if (!em.template HasComponent<SpriteComponent>(id)) { continue; }
            if (!em.template HasComponent<LocationComponent>(id)) { continue; }

            // Entity has a valid sprite component, and a location component
            auto& spriteComponent = em.template GetComponent<SpriteComponent>(id);
            auto& locationComponent = em.template GetComponent<LocationComponent>(id);

            sf::Sprite sprite = sm.GetSprite(spriteComponent.textureID);

            // Check if needs to be animated
            if (spriteComponent.animated) {
                int next = spriteComponent.nextFrame;
                int max = spriteComponent.maxFrame;

                sprite = sm.GetSprite(spriteComponent.animationFrames[next]);
                ++spriteComponent.frameCount;
                if (spriteComponent.frameCount > max) {
                    spriteComponent.frameCount = 0;
                    next++;
                    if (next >= int(spriteComponent.animationFrames.size())) {
                        next = 0;
                    }
                }
                spriteComponent.nextFrame = next;
            }

            // Handle the sprite's shader if it has one
            if (spriteComponent.shader == shm.GetShader("collect")) {
                spriteComponent.shaderTime = std::max(0.0f, spriteComponent.shaderTime - dt);  // using 1/60 as change in time
                spriteComponent.shader->setUniform("glow", spriteComponent.shaderTime / 0.5f);
            }

            Point2D location(locationComponent.loc.x + spriteComponent.bounds.topLeft.x,
                            locationComponent.loc.y + spriteComponent.bounds.topLeft.y);  // if sprite is not in worldspace
            if (spriteComponent.worldSpace) {
                // Sprite is in world space, need to convert location and scale
                location = wm.WorldToWindow(location, spriteComponent.layer);
                float scale = 1.0f / wm.GetWorldScale();
                sprite.setScale({scale, scale});
            }
            location.x = std::round(location.x);
            location.y = std::round(location.y);
            sprite.setPosition({location.x, location.y});
            
            auto &vertArr = parallaxLayers[spriteComponent.layer][spriteComponent.shader];  // inserts new key when needed
            vertArr.setPrimitiveType(sf::PrimitiveType::Triangles);
            sf::FloatRect local = sprite.getLocalBounds();
            sf::IntRect tex = sprite.getTextureRect();
            const sf::Transform &transform = sprite.getTransform();

            // Corners of the sprite on screen
            sf::Vector2f corners[4] = {
                transform.transformPoint({0,0}),  // top left
                transform.transformPoint({local.size.x, 0}),  // top right
                transform.transformPoint({local.size.x, local.size.y}),  // bottom right
                transform.transformPoint({0, local.size.y})  // bottom left
            };

            // Same corners mapped to the sprite sheet
            float left = tex.position.x;
            float right = left + tex.size.x;
            float top = tex.position.y;
            float bottom = top + tex.size.y;
            sf::Vector2f texCorners[4] = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};

            // Sprite is made from 2 traingles (tl, tr, br) and (tl, br, bl)
            vertArr.append(sf::Vertex{corners[0], sf::Color::White, texCorners[0]});  // tl
            vertArr.append(sf::Vertex{corners[1], sf::Color::White, texCorners[1]});  // tr
            vertArr.append(sf::Vertex{corners[2], sf::Color::White, texCorners[2]});  // br 
            vertArr.append(sf::Vertex{corners[0], sf::Color::White, texCorners[0]});  // tl
            vertArr.append(sf::Vertex{corners[2], sf::Color::White, texCorners[2]});  // br
            vertArr.append(sf::Vertex{corners[3], sf::Color::White, texCorners[3]});  // bl
        }

        pm.Update(dt);
        sf::IntRect tex = sm.GetSprite(pm.textureID).getTextureRect();
        float left = tex.position.x;
        float right = left + tex.size.x;
        float top = tex.position.y;
        float bottom = top + tex.size.y;
        sf::Vector2f texCorners[4] = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
        float size = 6.0f / wm.GetWorldScale();

        // Draw particles
        for (auto& particle : pm.GetParticles()) {
            Point2D s = wm.WorldToWindow(particle.position, particle.layer);  // s = side
            sf::Vector2f corners[4] = {{s.x, s.y}, {s.x + size, s.y}, {s.x + size, s.y + size}, {s.x, s.y + size}};

            auto alpha = static_cast<std::uint8_t>(255 * particle.life / particle.maxLife);
            sf::Color color(255, 230, 120, alpha);  // yellow tint, fades over time

            auto& vertArr = parallaxLayers[particle.layer][nullptr];
            vertArr.setPrimitiveType(sf::PrimitiveType::Triangles);
            int order[6] = {0, 1, 2, 0, 2, 3};  // same two triangles as sprites
            for (int i : order) {
                vertArr.append(sf::Vertex{corners[i], color, texCorners[i]});
            }
        }

        // Go through parallax layers and draw
        for (auto it = parallaxLayers.rbegin(); it != parallaxLayers.rend(); ++it) {
            for (auto &[shader, vertArr] : it->second) {
                sf::RenderStates states;
                states.texture = &sm.GetTexture();
                states.shader = shader;
                if (shader) {
                    shader->setUniform("texture", sf::Shader::CurrentTexture);
                }
                wm.GetWindow()->draw(vertArr, states);
            }
        }
        
        return kContinue;
    }
};

}  // namespace ECSEngine
