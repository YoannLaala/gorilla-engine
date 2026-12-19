#include "media/media_player.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <thread>

int main(int argc, char** argv)
{
    using namespace Gorilla;
    using namespace std::chrono_literals;
    if (argc != 2)
        return 1;

    try
    {
        const std::filesystem::path path = argv[1];
        const std::vector<float> pcm(960 * 2, 0.3f);
        auto frame = [](uint8_t color)
        {
            std::vector<uint8_t> pixels(16 * 16 * 4, 0);
            for (size_t i = 0; i < pixels.size(); i += 4)
            {
                pixels[i] = color;
                pixels[i + 3] = 255;
            }
            return pixels;
        };

        Media::MediaWriter writer(path, {16, 16, 48000});
        writer.write_video(0ms, frame(100));
        writer.write_audio(0ms, pcm);
        writer.write_video(20ms, frame(220));
        writer.write_audio(20ms, pcm);
        writer.finish();

        Engine::MediaPlayer player(path, true, false);
        std::array<float, 960> mixed{};
        for (auto deadline = std::chrono::steady_clock::now() + 2s; std::chrono::steady_clock::now() < deadline;)
        {
            player.update();
            player.mix(mixed);
            if (!player.image().rgba.empty() && std::abs(mixed[64] - 0.3f) < 0.01f)
                break;
            std::this_thread::sleep_for(2ms);
        }
        if (player.image().rgba.empty() || player.image().rgba.front() != 100 || std::abs(mixed[64] - 0.3f) > 0.01f)
            return 1;

        player.mix(mixed);
        player.update();
        if (player.position() < 20ms || player.image().rgba.front() != 220)
            return 1;

        player.seek(0ms);
        if (!player.image().rgba.empty())
            return 1;
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        while (player.image().rgba.empty() && std::chrono::steady_clock::now() < deadline)
        {
            player.update();
            std::this_thread::sleep_for(1ms);
        }
        return !player.image().rgba.empty() && player.image().rgba.front() == 100 ? 0 : 1;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
