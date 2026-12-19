#include "media_player.hpp"
#include "window.hpp"

#include <chrono>
#include <iostream>
#include <thread>

int main(int argc, char** argv)
{
    if (argc < 2 || argc > 3 || (argc == 3 && std::string_view(argv[2]) != "--silent"))
    {
        std::cerr << "Usage: gorilla-player <media> [--silent]\n";
        return 1;
    }

    try
    {
        Gorilla::Engine::MediaPlayer player(argv[1], argc == 2);
        Gorilla::Graphics::Window window("Gorilla Media", 1280, 720);
        Gorilla::Graphics::Renderer renderer(&window);
        Gorilla::Graphics::WindowInput input;
        while (window.poll(input))
        {
            const bool active = player.update();
            const auto& frame = player.image();
            if (!frame.rgba.empty())
                renderer.draw_image(frame, window.width(), window.height());
            else
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            if (!active)
                break;
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
