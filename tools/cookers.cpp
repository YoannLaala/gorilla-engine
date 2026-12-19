#include "cookers.hpp"

#include "container/dictionary.hpp"
#include "cookers/recipes.hpp"
#include "shader_cooker.hpp"
#include "stream/dictionary/dictionary_json_stream.hpp"
#include "world/world.hpp"

#include <cmath>
#include <limits>

namespace Gorilla::Engine
{
    namespace
    {
        std::string read_text(const DictionaryNode& object, const char* name)
        {
            const auto member = object.find(name);
            if (!member.is_valid() || !member.is_string())
                throw std::runtime_error(std::string("Expected a string in ") + name);
            return member.get_string();
        }

        float read_axis(const DictionaryNode& object, const char* name)
        {
            const auto member = object.find(name);
            if (!member.is_valid() || (!member.is_float64() && !member.is_int64()))
                throw std::runtime_error(std::string("Expected a numeric vector axis ") + name);
            const double value = member.is_float64() ? member.get_float64() : double(member.get_int64());
            if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                throw std::runtime_error(std::string("Invalid vector axis ") + name);
            return static_cast<float>(value);
        }

        PropertyValue read_property(const DictionaryNode& node)
        {
            if (node.is_bool())
                return node.get_bool();
            if (node.is_int64())
                return node.get_int64();
            if (node.is_float64())
            {
                const auto value = node.get_float64();
                if (!std::isfinite(value))
                    throw std::runtime_error("Property number must be finite");
                return value;
            }
            if (node.is_string())
                return std::string(node.get_string());
            if (node.is_object())
            {
                for (auto axis = node.get_first_child(); axis.is_valid(); ++axis)
                {
                    const std::string_view name = axis.get_name();
                    if (name != "x" && name != "y" && name != "z")
                        throw std::runtime_error("Unexpected vector axis " + std::string(name));
                }
                return Math::Vector3f(read_axis(node, "x"), read_axis(node, "y"), read_axis(node, "z"));
            }
            throw std::runtime_error("Expected a boolean, number, string or vector in " + std::string(node.get_name()));
        }

        WorldDescription read_source_world(const Dictionary& json)
        {
            WorldDescription description;
            description.active_camera = read_text(json, "active_camera");
            const auto objects = json.find("objects");
            if (!objects.is_valid() || !objects.is_array())
                throw std::runtime_error("World requires an objects array");

            for (auto object = objects.get_first_child(); object.is_valid(); ++object)
            {
                if (!object.is_object())
                    throw std::runtime_error("Each world object requires a name and components");
                ObjectDescription record;
                record.name = read_text(object, "name");
                const auto components = object.find("components");
                if (!components.is_valid() || !components.is_array())
                    throw std::runtime_error(record.name + " requires a components array");

                for (auto component = components.get_first_child(); component.is_valid(); ++component)
                {
                    if (!component.is_object())
                        throw std::runtime_error(record.name + " contains an invalid component record");
                    ComponentDescription entry;
                    entry.type = read_text(component, "type");
                    const auto properties = component.find("properties");
                    if (properties.is_valid())
                    {
                        if (!properties.is_object())
                            throw std::runtime_error(entry.type + " requires a properties object");
                        for (auto property = properties.get_first_child(); property.is_valid(); ++property)
                            entry.properties.push_back({property.get_name(), read_property(property)});
                    }
                    record.components.push_back(std::move(entry));
                }
                description.objects.push_back(std::move(record));
            }
            return description;
        }

        bool cook_world(const std::filesystem::path& source, Asset::Bytes& bytes, std::string& error)
        {
            Dictionary json;
            if (!json.read<DictionaryJsonStream>(source.string().c_str()))
            {
                error = "Invalid JSON in " + source.string();
                return false;
            }

            try
            {
                const auto description = read_source_world(json);
                const World world(description);
                bytes = write_world(description);
            }
            catch (const std::runtime_error& failure)
            {
                error = source.string() + ": " + failure.what();
                return false;
            }
            return true;
        }
    }

    std::span<const Asset::CookRecipe> cook_recipes()
    {
        static const auto recipes = []
        {
            const auto asset_recipes = Asset::asset_cook_recipes();
            std::vector<Asset::CookRecipe> result(asset_recipes.begin(), asset_recipes.end());
            result.insert(result.end(), {
                {".world", cook_world},
                {".hlsl", Graphics::cook_shader}
            });
            return result;
        }();
        return recipes;
    }

    std::span<const std::filesystem::path> shader_dependencies()
    {
        static const std::filesystem::path include = "effect/view.hlsli";
        return {&include, 1};
    }
}
