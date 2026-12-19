#include "cookers.hpp"
#include "world/world.hpp"

#include <iostream>

int main(int argc, char** argv)
{
    using namespace Gorilla;
    if (argc != 3)
    {
        std::cerr << "Usage: gorilla-pack <source-assets> <cooked-assets>\n";
        return 1;
    }

    try
    {
        Asset::AssetManager assets(argv[2], argv[1], Engine::cook_recipes());
        std::string error;
        auto load = [&](const std::filesystem::path& asset, std::span<const std::filesystem::path> dependencies = {})
        {
            const auto bytes = assets.load(asset, error, dependencies);
            if (!bytes || !error.empty())
                throw std::runtime_error(error);
            return bytes;
        };

        Engine::WorldDescription description;
        const auto cooked = load("world/viewer.world");
        if (!Engine::read_world(*cooked, description, error))
            throw std::runtime_error(error);
        const Engine::World world(description);
        load(world.mesh());
        load(world.environment());

        for (const char* shader : {"effect/viewer_vert.hlsl", "effect/viewer_frag.hlsl"})
            load(shader, Engine::shader_dependencies());
    }
    catch (const std::exception& failure)
    {
        std::cerr << failure.what() << '\n';
        return 1;
    }
    return 0;
}
