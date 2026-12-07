#pragma once

#include <cassert>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

class ShaderManager
{
    public:
        ShaderManager() = default;
        ~ShaderManager() = default;

        void RegisterShader(const std::string &shaderPath, const std::string &shaderName) {
            if (mShaders.count(shaderName) > 0) {
                throw std::logic_error("Shader already registered: " + shaderName);
            }
            
            // Create and load shader
            sf::Shader newShader;
            if (!newShader.loadFromFile(shaderPath, sf::Shader::Type::Fragment)) {
                throw std::runtime_error("Failed to load shader: " + shaderPath);
            }

            mShaders.emplace(shaderName, std::move(newShader));
        }

        sf::Shader *GetShader(const std::string &shaderName) {
            auto it = mShaders.find(shaderName);
            assert(it != mShaders.end() && "Shader not registered");  // Check its valid 
            return &it->second;
        }

    private:
        std::unordered_map<std::string, sf::Shader> mShaders;
};

}  // namespace ECSEngine

