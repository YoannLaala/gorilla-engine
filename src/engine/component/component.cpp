#include "component.hpp"

#include "camera/camera.hpp"
#include "environment/environment_map.hpp"
#include "light/directional_light.hpp"
#include "light/point_light.hpp"
#include "material/material.hpp"
#include "mesh/mesh.hpp"
#include "node.hpp"
#include "script/camera/camera_free.hpp"
#include "script/camera/camera_orbital.hpp"

#include <cmath>
#include <limits>

namespace Gorilla::Engine
{
    namespace
    {
        struct DynamicPointLight
        {
            float speed;
            float minimum_x;
            float maximum_x;
        };

        template<typename T>
        const T& read_property(const PropertyValue& value, std::string_view name)
        {
            if (const auto* typed = std::get_if<T>(&value))
                return *typed;
            throw std::runtime_error("Invalid value for property " + std::string(name));
        }

        void create_node(Object& object, Properties& properties)
        {
            const auto scale = properties.number("scale", 1.0f);
            if (scale <= 0)
                throw std::runtime_error("Node scale must be positive");
            object.add(Component::Node{properties.vector("position", {}), properties.vector("target", {}), scale});
        }

        void create_camera(Object& object, Properties& properties)
        {
            Component::Camera camera;
            camera.field_of_view = properties.number("field_of_view", camera.field_of_view);
            camera.near_plane = properties.number("near_plane", camera.near_plane);
            camera.far_plane = properties.number("far_plane", camera.far_plane);
            if (camera.field_of_view <= 0 || camera.field_of_view >= 180 || camera.near_plane <= 0
                || camera.far_plane <= camera.near_plane)
                throw std::runtime_error("Invalid camera projection");
            object.add(camera);
        }

        void create_mesh(Object& object, Properties& properties)
        {
            const auto asset = properties.text("asset");
            if (asset.empty())
                throw std::runtime_error("Mesh requires an asset");
            object.add(Component::Mesh{std::filesystem::path(asset)});
        }

        void create_material(Object& object, Properties& properties)
        {
            const auto metallic = properties.number("metallic", 0.0f);
            const auto roughness = properties.number("roughness", 1.0f);
            if (metallic < 0 || metallic > 1 || roughness < 0 || roughness > 1)
                throw std::runtime_error("Invalid material surface properties");
            object.add(Component::Material{metallic, roughness});
        }

        void create_directional_light(Object& object, Properties& properties)
        {
            Component::DirectionalLight light;
            light.direction = properties.vector("direction", light.direction);
            light.intensity = properties.number("intensity", light.intensity);
            if (light.direction.dot(light.direction) == 0 || light.intensity < 0)
                throw std::runtime_error("Invalid directional light");
            object.add(light);
        }

        void create_point_light(Object& object, Properties& properties)
        {
            Component::PointLight light;
            light.position = properties.vector("position", light.position);
            light.intensity = properties.number("intensity", light.intensity);
            if (light.intensity < 0)
                throw std::runtime_error("Invalid point light intensity");
            object.add(light);
        }

        void create_dynamic_point_light(Object& object, Properties& properties)
        {
            const DynamicPointLight motion{properties.number("speed", 1.0f),
                properties.number("minimum_x", -4.0f), properties.number("maximum_x", 4.0f)};
            if (motion.speed <= 0 || motion.maximum_x <= motion.minimum_x)
                throw std::runtime_error("Invalid DynamicPointLight motion");
            object.add(motion);
        }

        void validate_dynamic_point_light(const Object& object)
        {
            if (!object.get<Component::PointLight>())
                throw std::runtime_error("DynamicPointLight requires a PointLight component");
        }

        void update_dynamic_point_light(Object& object, const Graphics::WindowInput&, float timestep)
        {
            auto& position = object.get<Component::PointLight>()->position;
            const auto& motion = *object.get<DynamicPointLight>();
            const auto x = position[0] + motion.speed * timestep;
            position.set_x(x > motion.maximum_x ? motion.minimum_x : x);
        }

        void create_environment_map(Object& object, Properties& properties)
        {
            Component::EnvironmentMap environment;
            environment.asset = properties.text("asset");
            environment.irradiance = properties.vector("irradiance", environment.irradiance);
            environment.intensity = properties.number("intensity", environment.intensity);
            if (environment.asset.empty() || environment.intensity < 0)
                throw std::runtime_error("EnvironmentMap requires an asset and a nonnegative intensity");
            object.add(std::move(environment));
        }
    }

    Properties::Properties(std::span<const Property> properties)
        : m_properties(properties), m_used(properties.size())
    {
    }

    const PropertyValue* Properties::find(std::string_view name)
    {
        for (size_t i = 0; i < m_properties.size(); ++i)
        {
            if (m_properties[i].name == name)
            {
                m_used[i] = true;
                return &m_properties[i].value;
            }
        }
        return nullptr;
    }

    bool Properties::boolean(std::string_view name, bool fallback)
    {
        const auto* value = find(name);
        return value ? read_property<bool>(*value, name) : fallback;
    }

    int64_t Properties::integer(std::string_view name, int64_t fallback)
    {
        const auto* value = find(name);
        return value ? read_property<int64_t>(*value, name) : fallback;
    }

    float Properties::number(std::string_view name, float fallback)
    {
        const auto* value = find(name);
        if (!value)
            return fallback;
        if (const auto* integer = std::get_if<int64_t>(value))
            return static_cast<float>(*integer);

        const auto number = read_property<double>(*value, name);
        if (!std::isfinite(number) || std::abs(number) > std::numeric_limits<float>::max())
            throw std::runtime_error("Invalid number for property " + std::string(name));
        return static_cast<float>(number);
    }

    std::string_view Properties::text(std::string_view name)
    {
        const auto* value = find(name);
        return value ? std::string_view(read_property<std::string>(*value, name)) : std::string_view{};
    }

    Math::Vector3f Properties::vector(std::string_view name, const Math::Vector3f& fallback)
    {
        const auto* value = find(name);
        return value ? read_property<Math::Vector3f>(*value, name) : fallback;
    }

    void Properties::check_unused() const
    {
        for (size_t i = 0; i < m_properties.size(); ++i)
        {
            if (!m_used[i])
                throw std::runtime_error("Unknown or duplicate property " + m_properties[i].name);
        }
    }

    std::span<const ComponentType> intrinsic_components()
    {
        static const ComponentType types[]{
            {"Node", create_node},
            {"Camera", create_camera},
            Component::camera_free_type,
            Component::camera_orbital_type,
            {"Mesh", create_mesh},
            {"Material", create_material},
            {"DirectionalLight", create_directional_light},
            {"PointLight", create_point_light},
            {"DynamicPointLight", create_dynamic_point_light, validate_dynamic_point_light, update_dynamic_point_light},
            {"EnvironmentMap", create_environment_map}
        };
        return types;
    }
}
