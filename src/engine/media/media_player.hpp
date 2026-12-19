#pragma once

#include "media.hpp"
#include "renderer.hpp"

#include <memory>

namespace Gorilla::Engine
{
    class MediaPlayer
    {
    public:
        explicit MediaPlayer(const std::filesystem::path& path, bool sound = true, bool device = true);
        ~MediaPlayer();
        MediaPlayer(const MediaPlayer&) = delete;
        MediaPlayer& operator=(const MediaPlayer&) = delete;

        void seek(Media::Timestamp time);
        bool update();
        Media::Timestamp position() const;
        const Graphics::Image& image() const;
        void mix(std::span<float> pcm);

    private:
        struct State;
        std::unique_ptr<State> m_state;
    };
}
