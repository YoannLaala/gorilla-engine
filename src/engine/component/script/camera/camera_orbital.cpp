#include "camera_orbital.hpp"

#include "component/camera/camera.hpp"
#include "component/component.hpp"

#include <algorithm>
#include <cmath>

namespace Gorilla::Component
{
    const Engine::ComponentType camera_orbital_type{
        "CameraOrbital",
        [](Engine::Object& object, Engine::Properties& properties)
        {
            const auto speed = properties.number("speed", 0.19f);
            const auto minimum = properties.number("minimum_distance", 0.1f);
            const auto maximum = properties.number("maximum_distance", 26.0f);
            if (speed <= 0 || minimum <= 0 || maximum < minimum)
                throw std::runtime_error("Invalid CameraOrbital speed or distance limits");
            object.add(CameraOrbital(speed, minimum, maximum));
        },
        validate_camera_script,
        [](Engine::Object& object, const Graphics::WindowInput& input, float timestep)
        {
            object.get<CameraOrbital>()->update(*object.get<Node>(), input, timestep);
        }
    };

    CameraOrbital::CameraOrbital(float speed, float minimum_distance, float maximum_distance)
        : m_speed(speed)
        , m_minimum_distance(minimum_distance)
        , m_maximum_distance(maximum_distance)
    {
    }

    void CameraOrbital::update(Node& node, const Graphics::WindowInput& input, float timestep)
    {
        m_yaw = std::remainder(m_yaw - input.drag_x * m_speed * timestep, Math::K_2PI);
        m_pitch = std::clamp(m_pitch + input.drag_y * m_speed * timestep, -1.5f, 1.5f);
        m_distance = std::clamp(m_distance + input.zoom * m_speed * timestep, m_minimum_distance, m_maximum_distance);
        const float horizontal = m_distance * std::cos(m_pitch);
        node.position = node.target + Math::Vector3f(
            horizontal * std::sin(m_yaw), m_distance * std::sin(m_pitch), -horizontal * std::cos(m_yaw));
    }
}
