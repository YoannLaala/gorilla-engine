#include "camera_free.hpp"

#include "component/camera/camera.hpp"
#include "component/component.hpp"

#include <algorithm>
#include <cmath>

namespace Gorilla::Component
{
    const Engine::ComponentType camera_free_type{
        "CameraFree",
        [](Engine::Object& object, Engine::Properties& properties)
        {
            const auto speed = properties.number("speed", 5.0f);
            if (speed <= 0)
                throw std::runtime_error("CameraFree speed must be positive");
            object.add(CameraFree(speed));
        },
        validate_camera_script,
        [](Engine::Object& object, const Graphics::WindowInput& input, float timestep)
        {
            object.get<CameraFree>()->update(*object.get<Node>(), input, timestep);
        }
    };

    CameraFree::CameraFree(float speed)
        : m_speed(speed)
    {
    }

    void CameraFree::update(Node& node, const Graphics::WindowInput& input, float timestep)
    {
        m_yaw = std::remainder(m_yaw + input.drag_x * 0.002f, Math::K_2PI);
        m_pitch = std::clamp(m_pitch + input.drag_y * 0.002f, -1.5f, 1.5f);
        const Math::Vector3f vertical(0, 1, 0);
        const Math::Vector3f forward(
            std::cos(m_pitch) * std::sin(m_yaw), std::sin(m_pitch), std::cos(m_pitch) * std::cos(m_yaw));
        auto right = forward.cross(vertical);
        right.normalize();

        node.position += (forward * float(input.forward) + right * float(input.right)
            + vertical * float(input.up)) * (m_speed * timestep);
        node.target = node.position + forward;
    }
}
