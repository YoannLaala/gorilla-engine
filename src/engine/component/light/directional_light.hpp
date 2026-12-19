#pragma once

#include "math.hpp"

namespace Gorilla::Component
{
    struct DirectionalLight
    {
        Math::Vector3f direction{0.4f, 1.0f, -0.6f};
        float intensity = 5.0f;
    };
}
