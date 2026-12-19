#include "camera.hpp"

#include "component/component.hpp"

#include <cmath>

namespace Gorilla::Component
{
    void validate_camera_script(const Engine::Object& object)
    {
        if (!object.get<Camera>() || !object.get<Node>())
            throw std::runtime_error("Camera script requires Camera and Node components");
    }

    Graphics::View Camera::view(const Node& node, float aspect) const
    {
        using Math::Vector3f;
        auto forward = node.target - node.position;
        forward.normalize();
        auto right = forward.cross(Vector3f(0, 1, 0));
        right.normalize();
        const auto up = right.cross(forward);

        const std::array<float, 16> view{
            right[0], up[0], -forward[0], 0,
            right[1], up[1], -forward[1], 0,
            right[2], up[2], -forward[2], 0,
            -right.dot(node.position), -up.dot(node.position), forward.dot(node.position), 1
        };

        const float focal = 1.0f / std::tan(Math::to_radian(field_of_view) * 0.5f);
        const float depth = far_plane / (near_plane - far_plane);
        const std::array<float, 16> projection{
            focal / aspect, 0, 0, 0,
            0, -focal, 0, 0,
            0, 0, depth, -1,
            0, 0, depth * near_plane, 0
        };

        Graphics::View result{};
        for (size_t column = 0; column < 4; ++column)
        {
            for (size_t row = 0; row < 4; ++row)
            {
                for (size_t i = 0; i < 4; ++i)
                    result.clip_from_world[column * 4 + row] += projection[i * 4 + row] * view[column * 4 + i];
            }
        }
        result.eye = {node.position[0], node.position[1], node.position[2], 1};
        return result;
    }
}
