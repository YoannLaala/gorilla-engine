#pragma once

#include "math.hpp"

#include <filesystem>

namespace Gorilla::Component
{
    struct EnvironmentMap
    {
        std::filesystem::path asset;
        Math::Vector3f irradiance{0.64f, 0.73f, 1.0f};
        float intensity = 0.43f;
    };
}
