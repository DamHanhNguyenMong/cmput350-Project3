#include "SpriteManager.h"

#include <string>
#include <stdexcept>
#include <cassert>

#include <SFML/Graphics/Image.hpp>

namespace ECSEngine {

SpriteManager::SpriteManager() : mRowMinY(0), mRowMaxY(0), mColMinX(0) {
    if (!mTexture.resize({2048, 2048})) 
        throw std::runtime_error("Failed to create sprite sheet.");
}

SpriteID SpriteManager::RegisterTexture(const std::string& texturePath, const Rect& sourceRect) {
    // Rect dimensions for sourceRect
    int x = static_cast<int>(sourceRect.topLeft.x);
    int y = static_cast<int>(sourceRect.topLeft.y);
    int w = static_cast<int>(sourceRect.width);
    int h = static_cast<int>(sourceRect.height);

    // key is texturePath:x,y,w,h
    std::string key = texturePath + ":" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(w) + "," + std::to_string(h);

    auto it = mSpriteMap.find(key);
    if (it != mSpriteMap.end())
        return it->second;  // Textures already registered

    sf::Image source;
    if (!source.loadFromFile(texturePath)) {
        throw std::runtime_error("Failed to load texture: " + texturePath);
    }

    // copy source rect section into its own image
    sf::Image section(sf::Vector2u(w, h), sf::Color::Transparent);
    if (!section.copy(source, {0,0}, sf::IntRect({x, y}, {w, h}))) {
        throw std::runtime_error("Failed to load from source rect.");
    }

    // Packing
    if (mColMinX + w > 2048) {
        // Start a new row
        mColMinX = 0;
        mRowMinY = mRowMaxY;
    }
    if (mRowMinY + h > 2048) {
        throw std::runtime_error("Sprite sheet is full.");
    }

    sf::Vector2u pos(mColMinX, mRowMinY);
    mTexture.update(section, pos);  // Update relevant section of sprite sheet

    mColMinX += w;
    if (mRowMinY + h > mRowMaxY) {
        mRowMaxY = mRowMinY + h;
    }

    // Get sprite to point to relevant section in sheet
    SpriteID id = mSprites.size();
    mSprites.emplace_back(mTexture, sf::IntRect(sf::Vector2i(pos), {w, h}));
    mSpriteMap.emplace(key, id);
    
    return id;
}

sf::Sprite& SpriteManager::GetSprite(SpriteID id) {
    assert(id < mSprites.size());
    return mSprites[id];
}

}  // namespace ECSEngine
