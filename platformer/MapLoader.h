#pragma once

#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include "CollisionComponent.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "Scene.h"
#include "SpawnComponent.h"
#include "SpriteComponent.h"
#include "SpriteManager.h"

namespace ECSEngine {
template <typename SceneT>
void AddFloatingAcorn(SceneT& scene, const std::string& path, Point2D loc) {
    // Adapted from main
    auto& em = scene.GetEntityManager();
    auto& spm = scene.GetSpriteManager();

    EntityID id = em.CreateEntity("Star");
    em.AddComponent(id, LocationComponent{loc});
    em.AddComponent(id, MovementComponent{});  // no gravity or velocity - floats

    SpriteComponent sprite{};
    sprite.textureID = spm.RegisterTexture(path + "ACORN.png", Rect{{0, 0}, 64, 64});
    sprite.bounds = Rect{{0, 0}, 64, 64};
    sprite.worldSpace = true;
    em.AddComponent(id, sprite);

    CollisionComponent collision{};
    collision.collisionBox = Rect{{0, 0}, 64, 64};
    collision.previousLocation = loc;
    em.AddComponent(id, collision);
}

template <typename... Components>
void LoadMap(SceneView<Components...>& scene, const std::string& path, const std::string& file, uint8_t layer = 128) {
    // open the file
    std::ifstream in(path + file);
    if (!in) {
        throw std::runtime_error("Cant open map:" + path + file);
    }

    auto& em = scene.GetEntityManager();
    auto& spm = scene.GetSpriteManager();
    auto& shm = scene.GetShaderManager();

    // One entry of the tile dictionary: what a map character stands for
    struct Tile {
        SpriteID sprite;
        Rect draw; // where the sprite is drawn, relative to the location
        Rect bounds; // collision box, relative to the location
    };
    std::unordered_map<char, Tile> dict;

    // read the header
    std::string label;
    int dictType;
    in >> label;
    in >> dictType;

    //  read dictionary lines until we reach the word "map"
    while (in >> label && label != "map") {
        char key = label[0]; // the character used in the map grid
        std::string texture;
        float sx, sy, sw, sh; // source rectangle inside the texture file
        Tile tile;

        in >> texture >> sx >> sy >> sw >> sh;

        // Copy this piece of the texture into the sprite manager
        tile.sprite = spm.RegisterTexture(path + texture, Rect{{sx, sy}, sw, sh});
        tile.bounds = Rect{{0, 0}, sw, sh}; // correct for dictType 1
        tile.draw = Rect{{0, 0}, sw, sh};

        // Gameplay dictionaries also list a custom collision box
        if (dictType == 2) {
            float bx, by, bw, bh;
            in >> bx >> by >> bw >> bh;
            tile.bounds = Rect{{bx, by}, bw, bh};
        }
        dict[key] = tile;
    }

    // read the grid settings
    float ox, oy, tw, th; // origin, tile width and height
    int gw, gh; // grid width and height (in tiles)
    in >> label >> ox >> oy;
    in >> label >> tw >> th;
    in >> label >> gw >> gh;

    std::string line;
    std::getline(in, line); // finish the header line

    // walk the grid, one entity per known character
    for (int row = 0; row < gh && std::getline(in, line); row++) {
        for (int col = 0; col < gw && col < (int)line.size(); col++) {
            // Single floating acorn
            if (line[col] == '*') {
                AddFloatingAcorn(scene, path, Point2D(col * 64.0f, row * 64.0f));
                continue;  // no tile, no dictionary entry needed
            }

            auto found = dict.find(line[col]);
            if (found == dict.end()) {
                continue; // space or unknown character: empty tile
            }
            const Tile& tile = found->second;

            EntityID id = em.CreateEntity(std::string("Tile-") + line[col]);

            // Location: the tile's top-left corner in the world
            LocationComponent location{{ox + (col * tw), oy + (row * th)}};
            em.AddComponent(id, location);

            SpriteComponent sprite{};
            sprite.textureID = tile.sprite;
            sprite.bounds = tile.draw;
            sprite.worldSpace = true;
            sprite.layer = layer;

            // Goal: the goal needs a particular shader
            if (line[col] == 'e' || line[col] == 'E') {
                sf::Shader* doorShader = shm.GetShader("door");
                doorShader->setUniform("texture", sf::Shader::CurrentTexture);
                doorShader->setUniform("tint", 0.0f);
                sprite.shader = doorShader;
            }

            em.AddComponent(id, sprite);

            // Collision: gameplay tiles are solid, except 'S' (the star spawner)
            if (dictType == 2 && line[col] != 'S') {
                CollisionComponent collision{};
                collision.staticEntity = 1;
                collision.doesDamage = (line[col] == 'x');  // 'x' is the spike tile
                collision.collisionBox = tile.bounds;
                collision.previousLocation = location.loc;
                em.AddComponent(id, collision);
            }

            // Spawner: periodically creates acorns
            if (line[col] == 'S') {
                SpawnComponent spawn;
                spawn.entityID = id;
                spawn.spawnType = "Star";
                spawn.spawnTextureID = spm.RegisterTexture(
                    path + "ACORN.png", Rect{{0, 0}, 64, 64});
                spawn.timeToNextSpawn = 0; // spawn immediately
                spawn.timeBetweenSpawns = 120; // 2 seconds at 60 fps
                spawn.totalSpawns = 5;
                em.AddComponent(id, spawn);
            }
        }
    }
}
}