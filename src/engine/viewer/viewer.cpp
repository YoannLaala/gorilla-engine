#include "world/world.hpp"
#include "file_system/file_system.hpp"
#include "mesh_data.hpp"
#include "texture_data.hpp"
#include "renderer.hpp"
#include "window.hpp"

#if defined(GORILLA_LIVE_COOKING)
#include "cookers.hpp"
#endif

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstring>
#include <fstream>
#include <future>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
    using namespace Gorilla;

    struct Options
    {
        std::filesystem::path cooked_root;
        std::filesystem::path source_root;
        std::filesystem::path capture;
        std::string camera;
        uint32_t frames = 0;
        bool offscreen = false;
    };

    Options options(int argc, char** argv)
    {
        String directory;
        FileSystem::get_directory_path(FileSystem::Directory::EXECUTABLE, &directory);

        Options result;
        result.cooked_root = std::filesystem::path(directory.get_buffer()) / "resources" / "cooked";
        for (int32_t i = 1; i < argc; ++i)
        {
            const std::string_view arg = argv[i];
            auto next = [&]() -> std::string_view
            {
                if (++i == argc)
                    throw std::runtime_error("Missing value for " + std::string(arg));
                return argv[i];
            };

            if (arg == "--offscreen")
                result.offscreen = true;
            else if (arg == "--frames")
            {
                const auto count = next();
                const auto parsed = std::from_chars(count.data(), count.data() + count.size(), result.frames);
                if (parsed.ec != std::errc{} || parsed.ptr != count.data() + count.size() || result.frames == 0)
                    throw std::runtime_error("Invalid frame count");
            }
            else if (arg == "--capture")
                result.capture = next();
            else if (arg == "--cooked")
                result.cooked_root = next();
            else if (arg == "--camera")
                result.camera = next();
#if defined(GORILLA_LIVE_COOKING)
            else if (arg == "--live")
                result.source_root = next();
#endif
            else
                throw std::runtime_error("Unknown option " + std::string(arg));
        }
        if ((result.offscreen || !result.capture.empty()) && result.frames == 0)
            result.frames = 1;

        if (!result.source_root.empty() && result.cooked_root == std::filesystem::path(directory.get_buffer()) / "resources" / "cooked")
            result.cooked_root = std::filesystem::path(directory.get_buffer()) / "resources" / "live";

        return result;
    }

    struct Snapshot
    {
        Asset::AssetHandle world_asset;
        std::shared_ptr<Engine::World> world;
        Asset::AssetHandle geometry;
        Asset::AssetHandle environment;
        Asset::AssetHandle vertex;
        Asset::AssetHandle fragment;
    };

    Snapshot load_scene(Asset::AssetManager& assets, const Options& options, const Snapshot& previous)
    {
        std::string error;
        auto require = [&](const std::filesystem::path& asset,
                           std::span<const std::filesystem::path> dependencies = {})
        {
            auto bytes = assets.load(asset, error, dependencies);
            if (!bytes || !error.empty())
                throw std::runtime_error(error);
            return bytes;
        };

        Snapshot scene;
        scene.world_asset = require("world/viewer.world");
        if (scene.world_asset == previous.world_asset)
        {
            scene.world = previous.world;
        }
        else
        {
            Engine::WorldDescription description;
            if (!Engine::read_world(*scene.world_asset, description, error))
                throw std::runtime_error(error);
            scene.world = std::make_shared<Engine::World>(description, options.camera);
        }
        scene.geometry = require(scene.world->mesh());
        scene.environment = require(scene.world->environment());

        std::span<const std::filesystem::path> dependencies;
#if defined(GORILLA_LIVE_COOKING)
        dependencies = Engine::shader_dependencies();
#endif
        scene.vertex = require("effect/viewer_vert.hlsl", dependencies);
        scene.fragment = require("effect/viewer_frag.hlsl", dependencies);
        return scene;
    }

    std::vector<uint32_t> shader(const Asset::Bytes& bytes)
    {
        if (bytes.size() < 20 || bytes.size() % sizeof(uint32_t) != 0)
            throw std::runtime_error("Invalid SPIR-V shader size");
        std::vector<uint32_t> words(bytes.size() / sizeof(uint32_t));
        std::memcpy(words.data(), bytes.data(), bytes.size());
        if (words[0] != 0x07230203)
            throw std::runtime_error("Invalid SPIR-V shader header");
        return words;
    }

    void upload_geometry(Graphics::Renderer& renderer, const Asset::Bytes& bytes,
                         std::span<const Graphics::DrawInstance> draws)
    {
        Asset::MeshData mesh;
        std::string error;
        if (!Asset::read_mesh(bytes, mesh, error))
            throw std::runtime_error(error);

        std::vector<Graphics::Vertex> vertices;
        vertices.reserve(mesh.vertices.size());
        for (const auto& vertex : mesh.vertices)
            vertices.push_back({vertex.position, vertex.normal, vertex.texcoord});
        renderer.set_geometry(vertices, mesh.indices, draws);
    }

    void upload_environment(Graphics::Renderer& renderer, const Asset::Bytes& bytes)
    {
        Asset::TextureView view{};
        std::string error;
        if (!Asset::read_texture(bytes, view, error))
            throw std::runtime_error(error);
        if (view.layers != 6)
            throw std::runtime_error("The environment asset must contain a cubemap");
        renderer.set_environment(view.width, view.rgba);
    }

    void write_image(const std::filesystem::path& path, const Graphics::Image& image)
    {
        std::ofstream out(path, std::ios::binary);
        out << "P6\n" << image.width << ' ' << image.height << "\n255\n";
        for (size_t i = 0; i < image.rgba.size(); i += 4)
            out.write(reinterpret_cast<const char*>(image.rgba.data() + i), 3);
        if (!out)
            throw std::runtime_error("Failed to write " + path.string());
    }

    int run(const Options& options)
    {
        std::unique_ptr<Asset::AssetManager> assets;
#if defined(GORILLA_LIVE_COOKING)
        if (!options.source_root.empty())
            assets = std::make_unique<Asset::AssetManager>(options.cooked_root, options.source_root, Engine::cook_recipes());
#endif
        if (!assets)
            assets = std::make_unique<Asset::AssetManager>(options.cooked_root);

        auto scene = load_scene(*assets, options, {});
        scene.world->update({}, 0.0f);

        std::unique_ptr<Graphics::Window> window;
        if (!options.offscreen)
            window = std::make_unique<Graphics::Window>("Gorilla Viewer", 1280, 720);
        Graphics::Renderer renderer(window.get());
        renderer.set_shaders(shader(*scene.vertex), shader(*scene.fragment));
        upload_geometry(renderer, *scene.geometry, scene.world->draws());
        upload_environment(renderer, *scene.environment);

        using Clock = std::chrono::steady_clock;
        auto last_frame = Clock::now();
        auto next_check = last_frame;
        std::future<Snapshot> update;
        std::string last_error;
        uint32_t frames = 0;
        while (options.frames == 0 || frames < options.frames)
        {
            Graphics::WindowInput input;
            if (window && !window->poll(input))
                break;
            const auto now = Clock::now();
            const float timestep = options.offscreen ? 1.0f / 60.0f : std::min(std::chrono::duration<float>(now - last_frame).count(), 0.1f);
            last_frame = now;
            if (update.valid() && update.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            {
                try
                {
                    auto next = update.get();
                    if (next.world != scene.world)
                        next.world->update({}, 0.0f);
                    if (next.vertex != scene.vertex || next.fragment != scene.fragment)
                        renderer.set_shaders(shader(*next.vertex), shader(*next.fragment));
                    if (next.world != scene.world || next.geometry != scene.geometry)
                        upload_geometry(renderer, *next.geometry, next.world->draws());
                    if (next.environment != scene.environment)
                        upload_environment(renderer, *next.environment);
                    scene = std::move(next);
                    last_error.clear();
                }
                catch (const std::exception& failure)
                {
                    if (failure.what() != last_error)
                        std::cerr << failure.what() << '\n';
                    last_error = failure.what();
                }
            }
            if (!options.source_root.empty() && !update.valid() && now >= next_check)
            {
                update = std::async(std::launch::async, [&, previous = scene] { return load_scene(*assets, options, previous); });
                next_check = now + std::chrono::milliseconds(250);
            }

            scene.world->update(input, timestep);
            const uint32_t width = window ? window->width() : 1280;
            const uint32_t height = window ? window->height() : 720;
            if (width == 0 || height == 0)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
                continue;
            }

            Graphics::Image image;
            const bool capture = !options.capture.empty() && frames + 1 == options.frames;
            if (renderer.draw(scene.world->view(float(width) / float(height)), width, height, capture ? &image : nullptr))
            {
                ++frames;
                if (capture)
                    write_image(options.capture, image);
            }
        }
        return 0;
    }
}

int main(int argc, char** argv)
{
    try
    {
        return run(options(argc, argv));
    }
    catch (const std::exception& failure)
    {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
