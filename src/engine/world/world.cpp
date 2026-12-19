#include "world.hpp"

#include "component/camera/camera.hpp"
#include "component/environment/environment_map.hpp"
#include "component/light/directional_light.hpp"
#include "component/light/point_light.hpp"
#include "component/material/material.hpp"
#include "component/mesh/mesh.hpp"

#include <algorithm>
#include <unordered_set>

namespace Gorilla::Engine
{
    World::World(const WorldDescription& description, std::string_view camera, std::span<const ComponentType> types)
    {
        const std::string_view camera_name = camera.empty() ? std::string_view(description.active_camera) : camera;
        std::unordered_set<std::string_view> names;
        m_objects.reserve(description.objects.size());
        m_camera = description.objects.size();

        std::vector<const ComponentType*> attached_types;
        for (const auto& object : description.objects)
        {
            if (object.name.empty() || !names.insert(object.name).second)
                throw std::runtime_error("Expected a unique object name: " + object.name);

            const size_t index = m_objects.size();
            auto& instance = m_objects.emplace_back();
            try
            {
                attached_types.clear();
                for (const auto& component : object.components)
                {
                    const auto type = std::find_if(types.begin(), types.end(), [&](const ComponentType& candidate)
                    {
                        return candidate.name == component.type;
                    });
                    if (type == types.end())
                        throw std::runtime_error("Unknown component type " + component.type);

                    Properties properties(component.properties);
                    type->create(instance, properties);
                    properties.check_unused();
                    attached_types.push_back(&*type);
                }

                const bool is_camera = instance.get<Component::Camera>();
                for (const auto* type : attached_types)
                {
                    if (type->validate)
                        type->validate(instance);
                    if (type->update)
                        m_updates.push_back({index, type->update, is_camera});
                }

                const auto* node = instance.get<Component::Node>();
                if (object.name == camera_name)
                {
                    if (!is_camera || !node)
                        throw std::runtime_error("The selected camera requires Camera and Node components");
                    m_camera = index;
                }

                if (const auto* mesh = instance.get<Component::Mesh>())
                {
                    if (!node)
                        throw std::runtime_error("Mesh requires a Node component");
                    if (!m_mesh.empty() && m_mesh != mesh->asset)
                        throw std::runtime_error("The viewer currently accepts one shared mesh");
                    m_mesh = mesh->asset;
                    const auto* material = instance.get<Component::Material>();
                    const auto& position = node->position;
                    m_draws.push_back({{position[0], position[1], position[2], node->scale},
                        {material ? material->metallic : 0.0f, material ? material->roughness : 1.0f}});
                }

                if (instance.get<Component::DirectionalLight>())
                {
                    if (m_directional_light)
                        throw std::runtime_error("The viewer currently accepts one directional light");
                    m_directional_light = index;
                }
                if (instance.get<Component::PointLight>())
                {
                    if (m_point_light)
                        throw std::runtime_error("The viewer currently accepts one point light");
                    m_point_light = index;
                }
                if (const auto* environment = instance.get<Component::EnvironmentMap>())
                {
                    if (m_environment_map)
                        throw std::runtime_error("The viewer currently accepts one environment map");
                    m_environment_map = index;
                    m_environment = environment->asset;
                }
            }
            catch (const std::runtime_error& failure)
            {
                throw std::runtime_error(object.name + ": " + failure.what());
            }
        }

        if (m_camera == m_objects.size())
            throw std::runtime_error("Unknown camera object " + std::string(camera_name));
        if (m_mesh.empty() || m_environment.empty())
            throw std::runtime_error("The viewer world requires a mesh and an environment map");
    }

    void World::update(const Graphics::WindowInput& input, float timestep)
    {
        for (const auto& update : m_updates)
        {
            if (!update.camera || update.object == m_camera)
                update.component(m_objects[update.object], input, timestep);
        }
    }

    Graphics::View World::view(float aspect) const
    {
        const auto& object = m_objects[m_camera];
        auto view = object.get<Component::Camera>()->view(*object.get<Component::Node>(), aspect);
        if (m_point_light)
        {
            const auto& light = *m_objects[*m_point_light].get<Component::PointLight>();
            view.point_light = {light.position[0], light.position[1], light.position[2], light.intensity};
        }
        if (m_directional_light)
        {
            const auto& light = *m_objects[*m_directional_light].get<Component::DirectionalLight>();
            view.directional_light = {light.direction[0], light.direction[1], light.direction[2], light.intensity};
        }
        else
        {
            view.directional_light = {0, 1, 0, 0};
        }
        const auto& environment = *m_objects[*m_environment_map].get<Component::EnvironmentMap>();
        view.environment = {environment.irradiance[0], environment.irradiance[1],
            environment.irradiance[2], environment.intensity};
        return view;
    }

    const std::filesystem::path& World::mesh() const
    {
        return m_mesh;
    }

    const std::filesystem::path& World::environment() const
    {
        return m_environment;
    }

    std::span<const Graphics::DrawInstance> World::draws() const
    {
        return m_draws;
    }
}
