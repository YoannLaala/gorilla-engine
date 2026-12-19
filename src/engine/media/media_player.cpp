#include "media_player.hpp"

#include "audio_mixer.hpp"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace Gorilla::Engine
{
    using namespace Media;

    struct MediaPlayer::State
    {
        using Clock = std::chrono::steady_clock;
        static constexpr uint32_t sample_rate = 48000;
        static constexpr size_t video_capacity = 8;
        static constexpr size_t audio_capacity = 24;

        MediaReader reader;
        std::unique_ptr<Audio::AudioMixer> mixer;
        std::mutex mutex;
        std::condition_variable_any changed;
        std::deque<VideoFrame> video;
        std::deque<AudioFrame> audio;
        std::optional<Timestamp> pending_seek;
        std::exception_ptr failure;
        bool end = false;
        std::jthread decoder;

        std::optional<AudioFrame> pending_pcm;
        size_t pcm_offset = 0;
        uint64_t audio_submitted = 0;
        std::optional<Timestamp> audio_start;
        Timestamp wall_offset{};
        Timestamp current{};
        Clock::time_point wall_start = Clock::now();
        Graphics::Image image;

        State(const std::filesystem::path& path, bool sound, bool device)
            : reader(path, sample_rate)
        {
            if (sound && reader.has_audio())
            {
                mixer = std::make_unique<Audio::AudioMixer>(device, sample_rate);
                mixer->start_stream(sample_rate / 2);
            }

            decoder = std::jthread([this](std::stop_token stop) { decode(stop); });
        }

        ~State()
        {
            decoder.request_stop();
            decoder.join();
        }

        void decode(std::stop_token stop)
        {
            try
            {
                if (!reader.has_video() && !mixer)
                    throw std::runtime_error("Media player requires video or enabled audio");

                std::unique_lock lock(mutex);
                while (changed.wait(lock, stop, [&]
                {
                    return pending_seek || (!end && video.size() < video_capacity && audio.size() < audio_capacity);
                }))
                {
                    auto seek = pending_seek;
                    pending_seek.reset();
                    lock.unlock();
                    if (seek)
                        reader.seek(*seek);
                    auto frame = reader.read();
                    lock.lock();

                    if (pending_seek)
                        continue;
                    if (!frame)
                    {
                        end = true;
                        continue;
                    }
                    if (auto* image = std::get_if<VideoFrame>(&*frame))
                        video.push_back(std::move(*image));
                    else if (mixer)
                        audio.push_back(std::move(std::get<AudioFrame>(*frame)));
                }
            }
            catch (...)
            {
                std::lock_guard lock(mutex);
                failure = std::current_exception();
            }
        }

        bool feed_audio()
        {
            if (!mixer)
                return false;

            bool waiting = false;
            for (;;)
            {
                if (!pending_pcm)
                {
                    std::lock_guard lock(mutex);
                    waiting = !end;
                    if (audio.empty())
                        break;
                    pending_pcm = std::move(audio.front());
                    audio.pop_front();
                    changed.notify_one();
                    pcm_offset = 0;
                }

                const auto remainder = std::span<const float>(pending_pcm->stereo).subspan(pcm_offset);
                const uint32_t accepted = mixer->submit(remainder);
                if (accepted && !audio_start)
                    audio_start = pending_pcm->time;
                pcm_offset += size_t(accepted) * 2;
                audio_submitted += accepted;
                if (pcm_offset != pending_pcm->stereo.size())
                    return true;
                pending_pcm.reset();
            }

            return waiting || mixer->stream_frames_played() < audio_submitted;
        }

        Timestamp time_since(uint64_t frames) const
        {
            return Timestamp((frames * 1000000) / sample_rate);
        }
    };

    MediaPlayer::MediaPlayer(const std::filesystem::path& path, bool sound, bool device)
        : m_state(std::make_unique<State>(path, sound, device))
    {
    }

    MediaPlayer::~MediaPlayer() = default;

    void MediaPlayer::seek(Timestamp time)
    {
        if (time.count() < 0)
            throw std::invalid_argument("Media seek time must be nonnegative");
        auto& state = *m_state;
        {
            std::lock_guard lock(state.mutex);
            state.video.clear();
            state.audio.clear();
            state.end = false;
            state.pending_seek = time;
        }
        state.changed.notify_one();
        state.image = {};
        state.pending_pcm.reset();
        state.audio_start.reset();
        state.audio_submitted = 0;
        state.wall_start = State::Clock::now();
        state.wall_offset = time;
        state.current = time;
        if (state.mixer)
            state.mixer->start_stream(State::sample_rate / 2);
    }

    bool MediaPlayer::update()
    {
        auto& state = *m_state;
        const auto now = State::Clock::now();
        const bool audio_continues = state.feed_audio();
        if (state.audio_start && audio_continues)
        {
            state.current = *state.audio_start + state.time_since(state.mixer->stream_frames_played());
            state.wall_offset = state.current;
            state.wall_start = now;
        }
        else
        {
            state.current = state.wall_offset + std::chrono::duration_cast<Timestamp>(now - state.wall_start);
        }

        std::lock_guard lock(state.mutex);
        if (state.failure)
            std::rethrow_exception(state.failure);

        while (!state.video.empty() && (state.video.front().time <= state.current || state.image.rgba.empty()))
        {
            auto& frame = state.video.front();
            state.image = {frame.width, frame.height, std::move(frame.rgba)};
            state.video.pop_front();
            state.changed.notify_one();
        }

        return !state.end || !state.video.empty() || audio_continues;
    }

    Media::Timestamp MediaPlayer::position() const
    {
        return m_state->current;
    }

    const Graphics::Image& MediaPlayer::image() const
    {
        return m_state->image;
    }

    void MediaPlayer::mix(std::span<float> pcm)
    {
        if (!m_state->mixer)
            throw std::runtime_error("Media stream has no audio");
        m_state->mixer->render(pcm);
    }
}
