#include "world/world.hpp"
#include "component/node.hpp"

#include <fstream>
#include <iostream>
#include <iterator>

namespace
{
    using namespace Gorilla;

    Engine::WorldDescription test_scene()
    {
        return {"orbital", {
            {"orbital", {{"Node", {}}, {"Camera", {}}, {"CameraOrbital", {{"speed", 0.19}}}}},
            {"free", {{"Node", {{"position", Math::Vector3f(0, 4, -9)}}}, {"Camera", {}}, {"CameraFree", {}}}},
            {"environment", {{"EnvironmentMap", {{"asset", std::string("texture/environment/viewer.cmb")}}}}},
            {"sphere", {{"Node", {{"scale", 0.45}}}, {"Mesh", {{"asset", std::string("mesh/sphere.glb")}}},
                {"Material", {{"metallic", 0.5}}}}}
        }};
    }

    bool test_world()
    {
        auto description = test_scene();
        const auto bytes = Engine::write_world(description);
        Engine::WorldDescription loaded;
        std::string error;
        if (!Engine::read_world(bytes, loaded, error) || loaded.objects.size() != description.objects.size())
            return false;
        if (Engine::read_world(std::span(bytes).first(bytes.size() - 1), loaded, error) || error.empty())
            return false;

        Engine::World world(loaded);
        const auto draws = world.draws();
        if (world.mesh() != "mesh/sphere.glb" || world.environment() != "texture/environment/viewer.cmb"
            || draws.size() != 1 || draws[0].surface != std::array<float, 2>{0.5f, 1.0f})
            return false;

        description.objects.front().components.back().properties.push_back({"speeed", 5.0});
        try
        {
            const Engine::World invalid(description);
        }
        catch (const std::runtime_error& failure)
        {
            return std::string_view(failure.what()).find("Unknown or duplicate property speeed") != std::string_view::npos;
        }
        return false;
    }

    bool test_camera()
    {
        const auto description = test_scene();
        const auto bytes = Engine::write_world(description);
        Engine::WorldDescription loaded;
        std::string error;
        if (!Engine::read_world(bytes, loaded, error))
            return false;

        Engine::World live(description);
        Engine::World cooked(loaded);
        Engine::World free(loaded, "free");
        live.update({}, 0.0f);
        cooked.update({}, 0.0f);
        free.update({}, 0.0f);
        const auto before = live.view(1.0f);
        const auto free_before = free.view(1.0f);
        live.update({40, -10, 3}, 0.016f);
        cooked.update({40, -10, 3}, 0.016f);
        free.update({0, 0, 0, 1}, 0.016f);
        return live.view(1.0f).eye != before.eye && live.view(1.0f).eye == cooked.view(1.0f).eye
            && live.view(1.0f).clip_from_world != live.view(1.5f).clip_from_world
            && free_before.eye == std::array<float, 4>{0, 4, -9, 1} && free.view(1.0f).eye != free_before.eye;
    }

    bool test_native_component()
    {
        struct TestMovement
        {
            float speed;
        };

        const Engine::ComponentType test_type{
            "TestMovement",
            [](Engine::Object& object, Engine::Properties& properties)
            {
                object.add(TestMovement{properties.number("speed", 1.0f)});
            },
            nullptr,
            [](Engine::Object& object, const Graphics::WindowInput&, float timestep)
            {
                auto* node = object.get<Component::Node>();
                node->position.set_x(node->position[0] + timestep * object.get<TestMovement>()->speed);
            }
        };
        auto description = test_scene();
        auto& camera = description.objects.front();
        camera.components.front().properties.push_back({"position", Math::Vector3f(0, 1, -3)});
        camera.components.back() = {"TestMovement", {{"speed", 2.0}}};
        const auto built_in = Engine::intrinsic_components();
        std::vector<Engine::ComponentType> types(built_in.begin(), built_in.end());
        types.push_back(test_type);

        try
        {
            const Engine::World unregistered(description);
            return false;
        }
        catch (const std::runtime_error& failure)
        {
            if (std::string_view(failure.what()).find("Unknown component type TestMovement") == std::string_view::npos)
                return false;
        }

        Engine::World world(description, {}, types);
        world.update({}, 1.0f);
        return world.view(1.0f).eye == std::array<float, 4>{2, 1, -3, 1};
    }

    bool test_pixels(const char* reference_file, const char* live_file)
    {
        std::ifstream reference(reference_file, std::ios::binary);
        std::ifstream live(live_file, std::ios::binary);
        const std::vector<char> a{std::istreambuf_iterator<char>(reference), std::istreambuf_iterator<char>()};
        const std::vector<char> b{std::istreambuf_iterator<char>(live), std::istreambuf_iterator<char>()};
        constexpr std::string_view header = "P6\n1280 720\n255\n";
        if (a.size() != header.size() + 1280 * 720 * 3 || a != b)
            return false;

        const auto* background = reinterpret_cast<const unsigned char*>(a.data()) + header.size();
        size_t lit_pixels = 0;
        for (size_t i = header.size(); i < a.size(); i += 3)
        {
            const auto* pixel = reinterpret_cast<const unsigned char*>(a.data()) + i;
            if (pixel[0] != background[0] || pixel[1] != background[1] || pixel[2] != background[2])
                ++lit_pixels;
        }
        return lit_pixels > 20000;
    }
}

int main(int argc, char** argv)
{
    const std::string_view name = argc >= 2 ? argv[1] : "";
    if ((name == "world" && test_world()) || (name == "camera" && test_camera())
        || (name == "native_component" && test_native_component())
        || (name == "pixels" && argc == 4 && test_pixels(argv[2], argv[3])))
        return 0;

    std::cerr << "Failed engine test " << name << '\n';
    return 1;
}
