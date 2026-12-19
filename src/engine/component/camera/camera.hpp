#pragma once

#include "component/node.hpp"
#include "renderer.hpp"

namespace Gorilla::Engine
{
    class Object;
}

namespace Gorilla::Component
{
    void validate_camera_script(const Engine::Object& object);

    struct Camera
    {
        float field_of_view = 75.0f;
        float near_plane = 0.1f;
        float far_plane = 100.0f;

        Graphics::View view(const Node& node, float aspect) const;
    };
}
