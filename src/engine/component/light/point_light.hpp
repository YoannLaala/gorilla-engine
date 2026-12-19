#pragma once

#include "math.hpp"

namespace Gorilla::Component
{
    struct PointLight
    {
        Math::Vector3f position{0.5f, 2.5f, -1.8f};
        float intensity = 16.0f;
    };
}
