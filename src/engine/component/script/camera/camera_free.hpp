#pragma once

#include "component/node.hpp"
#include "window.hpp"

namespace Gorilla::Engine
{
    struct ComponentType;
}

namespace Gorilla::Component
{
    extern const Engine::ComponentType camera_free_type;

    class CameraFree
    {
    public:
        explicit CameraFree(float speed);
        void update(Node& node, const Graphics::WindowInput& input, float timestep);
    private:
        float m_speed;
        float m_yaw = 0;
        float m_pitch = -0.4f;
    };
}
