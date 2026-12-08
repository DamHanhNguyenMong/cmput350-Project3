#pragma once

#include <bitset>
#include <unordered_map>
#include <vector>

#include "MathUtil.h"
#include "SpriteManager.h"
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

// The sprite rectangle is relative to the entity location in the world
// This is only defined if an entity also has a LocationComponent.
class SpriteComponent {
public:
    SpriteID textureID;  // this is the default texture
    Rect bounds;
    bool worldSpace;  // If false, this sprite is drawn in screen space instead of world space
    uint8_t layer = 128;
    sf::Shader *shader = nullptr;  // owned by ShaderManager
    bool animated = false;
    std::vector<SpriteID> animationFrames;
    int nextFrame = 0;
    int frameCount = 0;
    int maxFrame = 10;
    float shaderTime = 0.0f;  // For tracking shaders that fade
private:
};

}  // namespace ECSEngine
