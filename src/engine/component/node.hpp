#pragma once

#include "math.hpp"

namespace Gorilla::Component
{
    struct Node
    {
        Math::Vector3f position;
        Math::Vector3f target;
        float scale = 1.0f;
    };
}
