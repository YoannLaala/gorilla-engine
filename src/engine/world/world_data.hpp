#pragma once

#include "asset_manager.hpp"
#include "component/component.hpp"

namespace Gorilla::Engine
{
    struct ComponentDescription
    {
        std::string type;
        std::vector<Property> properties;
    };

    struct ObjectDescription
    {
        std::string name;
        std::vector<ComponentDescription> components;
    };

    struct WorldDescription
    {
        std::string active_camera;
        std::vector<ObjectDescription> objects;
    };

    Asset::Bytes write_world(const WorldDescription& world);
    bool read_world(std::span<const uint8_t> bytes, WorldDescription& world, std::string& error);
}
