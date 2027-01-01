#include "zioop/gui/audio/sound_scape.hpp"

#include <raymath.h>

import std;

namespace gui::audio {
    namespace {
        constexpr float LOUDEST = 0.84f;

        std::filesystem::path settingsPath() {
            return std::filesystem::path(GetApplicationDirectory()) / "sound.txt";
        }

        void limit(void *buffer, const unsigned int frames) {
            static float gain = 1.0f;
            const std::span samples(static_cast<float *>(buffer), static_cast<std::size_t>(frames) * 2);
            for (std::size_t i = 0; i < samples.size(); i += 2) {
                const float peak = std::max(std::abs(samples[i]), std::abs(samples[i + 1]));
                const float wanted = peak > LOUDEST ? LOUDEST / peak : 1.0f;
                gain = std::min(wanted, gain + (1.0f - gain) * 0.00015f);
                samples[i] *= gain;
                samples[i + 1] *= gain;
            }
        }
    }

    SoundScape::SoundScape() {
        InitAudioDevice();
        m_ready = IsAudioDeviceReady();
        if (!m_ready) {
            return;
        }
        SetAudioStreamBufferSizeDefault(8192);
        AttachAudioMixedProcessor(limit);

        m_cues.load();
        m_loops.load();

        std::ifstream(settingsPath()) >> m_volume >> m_muted;
        m_volume = std::isfinite(m_volume) ? Clamp(m_volume, 0.0f, 1.0f) : 1.0f;
        applyVolume();
    }

    SoundScape::~SoundScape() {
        if (!m_ready) {
            return;
        }
        m_cues.unload();
        m_loops.unload();
        DetachAudioMixedProcessor(limit);
        CloseAudioDevice();
    }

    void SoundScape::update(const float deltaTime, const Camera3D &camera, const float night,
                            const std::span<const SoundSource> sources, const scene::SceneState &scene) {
        if (!m_ready) {
            return;
        }
        m_loops.update(deltaTime, camera, night, sources);
        if (deltaTime < 0.5f) {
            m_cues.update(deltaTime, camera, scene);
        }
    }

    void SoundScape::setVolume(const float volume) {
        m_volume = Clamp(volume, 0.0f, 1.0f);
        m_muted = false;
        applyVolume();
    }

    void SoundScape::toggleMute() {
        m_muted = !m_muted;
        applyVolume();
        saveSettings();
    }

    void SoundScape::applyVolume() const {
        if (m_ready) {
            SetMasterVolume(m_muted ? 0.0f : m_volume * m_volume);
        }
    }

    void SoundScape::saveSettings() const {
        std::ofstream(settingsPath()) << m_volume << ' ' << m_muted << '\n';
    }
}
