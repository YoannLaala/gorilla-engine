#pragma once

#include "world_data.hpp"
#include "renderer.hpp"

#include <optional>

namespace Gorilla::Engine
{
    class World
    {
    public:
        explicit World(const WorldDescription& description, std::string_view camera = {},
                       std::span<const ComponentType> types = intrinsic_components());
        void update(const Graphics::WindowInput& input, float timestep);
        Graphics::View view(float aspect) const;
        const std::filesystem::path& mesh() const;
        const std::filesystem::path& environment() const;
        std::span<const Graphics::DrawInstance> draws() const;

    private:
        struct Update
        {
            size_t object;
            UpdateComponent component;
            bool camera;
        };

        std::vector<Object> m_objects;
        std::vector<Update> m_updates;
        size_t m_camera = 0;
        std::optional<size_t> m_directional_light;
        std::optional<size_t> m_point_light;
        std::optional<size_t> m_environment_map;
        std::filesystem::path m_mesh;
        std::filesystem::path m_environment;
        std::vector<Graphics::DrawInstance> m_draws;
    };
}
