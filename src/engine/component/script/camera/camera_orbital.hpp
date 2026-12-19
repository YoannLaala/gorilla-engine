#pragma once

#include "component/node.hpp"
#include "window.hpp"

namespace Gorilla::Engine
{
    struct ComponentType;
}

namespace Gorilla::Component
{
    extern const Engine::ComponentType camera_orbital_type;

    class CameraOrbital
    {
    public:
        CameraOrbital(float speed, float minimum_distance, float maximum_distance);
        void update(Node& node, const Graphics::WindowInput& input, float timestep);
    private:
        float m_speed;
        float m_minimum_distance;
        float m_maximum_distance;
        float m_yaw = 0.38f;
        float m_pitch = 0.91f;
        float m_distance = 11.75f;
    };
}
