#include "world_data.hpp"

#include <bit>
#include <cmath>
#include <cstring>
#include <type_traits>

namespace Gorilla::Engine
{
    namespace
    {
        enum class PropertyFormat : uint8_t
        {
            Boolean,
            Integer,
            Number,
            String,
            Vector3
        };

        struct WorldWriter
        {
            Asset::Bytes bytes{'G', 'W', 'R', '3'};

            template<typename T>
            void number(T value)
            {
                static_assert(std::is_unsigned_v<T>);
                for (size_t i = 0; i < sizeof(T); ++i)
                    bytes.push_back(static_cast<uint8_t>(value >> (i * 8)));
            }

            void text(std::string_view value)
            {
                number(static_cast<uint32_t>(value.size()));
                bytes.insert(bytes.end(), value.begin(), value.end());
            }

            void property(const Property& property)
            {
                text(property.name);
                std::visit([this](const auto& value)
                {
                    using T = std::decay_t<decltype(value)>;
                    if constexpr (std::is_same_v<T, bool>)
                    {
                        number(uint8_t(PropertyFormat::Boolean));
                        number(uint8_t(value));
                    }
                    else if constexpr (std::is_same_v<T, int64_t>)
                    {
                        number(uint8_t(PropertyFormat::Integer));
                        number(std::bit_cast<uint64_t>(value));
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        number(uint8_t(PropertyFormat::Number));
                        number(std::bit_cast<uint64_t>(value));
                    }
                    else if constexpr (std::is_same_v<T, std::string>)
                    {
                        number(uint8_t(PropertyFormat::String));
                        text(value);
                    }
                    else
                    {
                        static_assert(std::is_same_v<T, Math::Vector3f>);
                        number(uint8_t(PropertyFormat::Vector3));
                        for (uint32_t axis = 0; axis < 3; ++axis)
                            number(std::bit_cast<uint32_t>(value[axis]));
                    }
                }, property.value);
            }
        };

        struct WorldReader
        {
            std::span<const uint8_t> bytes;

            std::span<const uint8_t> take(size_t size)
            {
                if (size > bytes.size())
                    throw std::runtime_error("Truncated cooked world");
                const auto field = bytes.first(size);
                bytes = bytes.subspan(size);
                return field;
            }

            template<typename T>
            T number()
            {
                static_assert(std::is_unsigned_v<T>);
                const auto field = take(sizeof(T));
                T value = 0;
                for (size_t i = 0; i < field.size(); ++i)
                    value |= static_cast<T>(field[i]) << (i * 8);
                return value;
            }

            uint32_t count(size_t minimum_size)
            {
                const auto size = number<uint32_t>();
                if (size > bytes.size() / minimum_size)
                    throw std::runtime_error("Invalid cooked world count");
                return size;
            }

            std::string text()
            {
                const auto field = take(number<uint32_t>());
                if (field.empty())
                    return {};
                if (std::memchr(field.data(), '\0', field.size()))
                    throw std::runtime_error("Invalid cooked world string");
                return {reinterpret_cast<const char*>(field.data()), field.size()};
            }

            PropertyValue property_value()
            {
                switch (PropertyFormat(number<uint8_t>()))
                {
                    case PropertyFormat::Boolean:
                    {
                        const auto value = number<uint8_t>();
                        if (value > 1)
                            throw std::runtime_error("Invalid cooked world boolean");
                        return bool(value);
                    }
                    case PropertyFormat::Integer:
                        return std::bit_cast<int64_t>(number<uint64_t>());
                    case PropertyFormat::Number:
                    {
                        const auto value = std::bit_cast<double>(number<uint64_t>());
                        if (!std::isfinite(value))
                            throw std::runtime_error("Invalid cooked world number");
                        return value;
                    }
                    case PropertyFormat::String:
                        return text();
                    case PropertyFormat::Vector3:
                    {
                        float axes[3];
                        for (auto& axis : axes)
                        {
                            axis = std::bit_cast<float>(number<uint32_t>());
                            if (!std::isfinite(axis))
                                throw std::runtime_error("Invalid cooked world vector");
                        }
                        return Math::Vector3f(axes[0], axes[1], axes[2]);
                    }
                }
                throw std::runtime_error("Unknown cooked world property format");
            }
        };
    }

    Asset::Bytes write_world(const WorldDescription& world)
    {
        WorldWriter writer;
        writer.text(world.active_camera);
        writer.number(static_cast<uint32_t>(world.objects.size()));
        for (const auto& object : world.objects)
        {
            writer.text(object.name);
            writer.number(static_cast<uint32_t>(object.components.size()));
            for (const auto& component : object.components)
            {
                writer.text(component.type);
                writer.number(static_cast<uint32_t>(component.properties.size()));
                for (const auto& property : component.properties)
                    writer.property(property);
            }
        }
        return std::move(writer.bytes);
    }

    bool read_world(std::span<const uint8_t> bytes, WorldDescription& world, std::string& error)
    {
        error.clear();
        try
        {
            WorldReader reader{bytes};
            if (std::memcmp(reader.take(4).data(), "GWR3", 4) != 0)
                throw std::runtime_error("Invalid cooked world header. Recook the source world.");

            WorldDescription result;
            result.active_camera = reader.text();
            const auto objects = reader.count(8);
            result.objects.reserve(objects);
            for (uint32_t i = 0; i < objects; ++i)
            {
                ObjectDescription object;
                object.name = reader.text();
                const auto components = reader.count(8);
                object.components.reserve(components);
                for (uint32_t j = 0; j < components; ++j)
                {
                    ComponentDescription component;
                    component.type = reader.text();
                    const auto properties = reader.count(6);
                    component.properties.reserve(properties);
                    for (uint32_t k = 0; k < properties; ++k)
                        component.properties.push_back({reader.text(), reader.property_value()});
                    object.components.push_back(std::move(component));
                }
                result.objects.push_back(std::move(object));
            }
            if (!reader.bytes.empty())
                throw std::runtime_error("Unexpected data after cooked world");
            world = std::move(result);
        }
        catch (const std::runtime_error& failure)
        {
            error = failure.what();
            return false;
        }
        return true;
    }
}
