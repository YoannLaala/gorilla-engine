#pragma once

#include "asset_manager.hpp"

namespace Gorilla::Engine
{
    std::span<const Asset::CookRecipe> cook_recipes();
    std::span<const std::filesystem::path> shader_dependencies();
}
