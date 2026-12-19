#pragma once

#include "math.hpp"
#include "window.hpp"

#include <any>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace Gorilla::Engine
{
    using PropertyValue = std::variant<bool, int64_t, double, std::string, Math::Vector3f>;

    struct Property
    {
        std::string name;
        PropertyValue value;
    };

    class Properties
    {
    public:
        explicit Properties(std::span<const Property> properties);
        bool boolean(std::string_view name, bool fallback);
        int64_t integer(std::string_view name, int64_t fallback);
        float number(std::string_view name, float fallback);
        std::string_view text(std::string_view name);
        Math::Vector3f vector(std::string_view name, const Math::Vector3f& fallback);
        void check_unused() const;

    private:
        const PropertyValue* find(std::string_view name);

        std::span<const Property> m_properties;
        std::vector<bool> m_used;
    };

    class Object
    {
    public:
        template<typename T>
        void add(T component)
        {
            if (get<T>())
                throw std::runtime_error("Duplicate component");
            m_components.emplace_back(std::move(component));
        }

        template<typename T>
        const T* get() const
        {
            for (const auto& entry : m_components)
            {
                if (const auto* component = std::any_cast<T>(&entry))
                    return component;
            }
            return nullptr;
        }

        template<typename T>
        T* get()
        {
            return const_cast<T*>(std::as_const(*this).get<T>());
        }

    private:
        std::vector<std::any> m_components;
    };

    using UpdateComponent = void (*)(Object&, const Graphics::WindowInput&, float);

    struct ComponentType
    {
        std::string_view name;
        void (*create)(Object&, Properties&);
        void (*validate)(const Object&) = nullptr;
        UpdateComponent update = nullptr;
    };

    std::span<const ComponentType> intrinsic_components();
}
