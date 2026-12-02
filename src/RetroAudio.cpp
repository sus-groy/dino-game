#include "RetroAudio.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QMediaDevices>
#include <QMutexLocker>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace dino {

namespace {
constexpr int SAMPLE_RATE = 22050;

// Driving D-minor prehistoric chiptune bass + lead arpeggio (Hz)
constexpr float BASS_NOTES[16] = {
    146.83f, 146.83f, 220.00f, 146.83f,
    174.61f, 174.61f, 196.00f, 174.61f,
    130.81f, 130.81f, 196.00f, 130.81f,
    116.54f, 130.81f, 146.83f, 164.81f
};

constexpr float LEAD_NOTES[16] = {
    587.33f, 0.0f,    698.46f, 880.00f,
    783.99f, 698.46f, 587.33f, 0.0f,
    523.25f, 0.0f,    659.25f, 783.99f,
    698.46f, 659.25f, 587.33f, 523.25f
};
} // namespace

RetroAudioDevice::RetroAudioDevice(QObject* parent)
    : QIODevice(parent) {
}

void RetroAudioDevice::setMusicPlaying(bool playing) {
    QMutexLocker lock(&m_mutex);
    if (!m_musicPlaying && playing) {
        m_musicTime = 0.0f;
        m_lastStep = -1;
    }
    m_musicPlaying = playing;
}

void RetroAudioDevice::setDangerLevel(float danger) {
    QMutexLocker lock(&m_mutex);
    m_danger = std::clamp(danger, 0.0f, 1.0f);
}

void RetroAudioDevice::setMuted(bool muted) {
    QMutexLocker lock(&m_mutex);
    m_muted = muted;
}

void RetroAudioDevice::triggerCue(AudioCue cue) {
    QMutexLocker lock(&m_mutex);
    if (m_muted) {
        return;
    }

    switch (cue) {
    case AudioCue::Jump:
        m_voices.push_back({WaveType::Square, 260.0f, 620.0f, 0.11f, 0.0f, 0.16f, 0.0f});
        break;
    case AudioCue::Land:
        m_voices.push_back({WaveType::Triangle, 120.0f, 65.0f, 0.05f, 0.0f, 0.12f, 0.0f});
        break;
    case AudioCue::Eat:
        m_voices.push_back({WaveType::Square, 520.0f, 1040.0f, 0.09f, 0.0f, 0.16f, 0.0f});
        m_voices.push_back({WaveType::Square, 780.0f, 1320.0f, 0.12f, 0.0f, 0.12f, 0.0f});
        break;
    case AudioCue::BoulderHit:
        m_voices.push_back({WaveType::Noise, 200.0f, 80.0f, 0.18f, 0.0f, 0.22f, 0.0f});
        m_voices.push_back({WaveType::Square, 140.0f, 60.0f, 0.16f, 0.0f, 0.16f, 0.0f});
        break;
    case AudioCue::DinoBounce:
        m_voices.push_back({WaveType::Square, 310.0f, 880.0f, 0.14f, 0.0f, 0.18f, 0.0f});
        break;
    case AudioCue::MeteorImpact:
        m_voices.push_back({WaveType::Noise, 160.0f, 45.0f, 0.26f, 0.0f, 0.24f, 0.0f});
        m_voices.push_back({WaveType::Triangle, 110.0f, 40.0f, 0.24f, 0.0f, 0.20f, 0.0f});
        break;
    case AudioCue::Dash:
        m_voices.push_back({WaveType::Noise, 500.0f, 900.0f, 0.10f, 0.0f, 0.14f, 0.0f});
        break;
    case AudioCue::UpgradeBuy:
        m_voices.push_back({WaveType::Square, 440.0f, 880.0f, 0.12f, 0.0f, 0.16f, 0.0f});
        m_voices.push_back({WaveType::Square, 660.0f, 1320.0f, 0.16f, 0.0f, 0.14f, 0.0f});
        break;
    case AudioCue::GameOver:
        m_voices.push_back({WaveType::Noise, 180.0f, 35.0f, 0.45f, 0.0f, 0.26f, 0.0f});
        m_voices.push_back({WaveType::Square, 320.0f, 75.0f, 0.48f, 0.0f, 0.20f, 0.0f});
        break;
    }
}

float RetroAudioDevice::sampleVoice(Voice& v, float dt) {
    float t = std::clamp(v.elapsed / v.duration, 0.0f, 1.0f);
    float freq = v.freqStart + (v.freqEnd - v.freqStart) * t;
    float env = 1.0f - t;

    v.phase += freq * dt;
    if (v.phase >= 1.0f) {
        v.phase -= std::floor(v.phase);
    }

    float raw = 0.0f;
    switch (v.wave) {
    case WaveType::Square:
        raw = (v.phase < 0.5f) ? 1.0f : -1.0f;
        break;
    case WaveType::Triangle:
        raw = 1.0f - 4.0f * std::fabs(v.phase - 0.5f);
        break;
    case WaveType::Noise:
        m_noiseState = m_noiseState * 1664525u + 1013904223u;
        raw = (static_cast<float>((m_noiseState >> 16) & 0xFFFF) / 32768.0f) - 1.0f;
        break;
    }
    return raw * env * v.volume;
}

float RetroAudioDevice::sampleMusic(float dt) {
    if (!m_musicPlaying) {
        return 0.0f;
    }

    // Tempo speeds up slightly when the Wall of Doom closes in!
    float stepDur = 0.145f - m_danger * 0.032f;
    m_musicTime += dt;
    int totalSteps = static_cast<int>(m_musicTime / stepDur);
    int step = totalSteps % 16;

    // Subtle kick/hat pulse on step transitions
    if (step != m_lastStep) {
        m_lastStep = step;
        if (step % 4 == 0) {
            m_voices.push_back({WaveType::Triangle, 125.0f, 45.0f, 0.07f, 0.0f, 0.11f, 0.0f});
        } else if (step % 2 == 1) {
            m_voices.push_back({WaveType::Noise, 600.0f, 600.0f, 0.025f, 0.0f, 0.04f, 0.0f});
        }
    }

    float stepFrac = std::fmod(m_musicTime, stepDur) / stepDur;
    float bassFreq = BASS_NOTES[step];
    m_bassPhase += bassFreq * dt;
    if (m_bassPhase >= 1.0f) m_bassPhase -= std::floor(m_bassPhase);
    float bass = (1.0f - 4.0f * std::fabs(m_bassPhase - 0.5f)) * 0.11f * (1.0f - stepFrac * 0.35f);

    float leadFreq = LEAD_NOTES[step];
    float lead = 0.0f;
    if (leadFreq > 1.0f) {
        m_leadPhase += leadFreq * dt;
        if (m_leadPhase >= 1.0f) m_leadPhase -= std::floor(m_leadPhase);
        float duty = 0.25f + m_danger * 0.2f;
        lead = ((m_leadPhase < duty) ? 1.0f : -1.0f) * 0.065f * (1.0f - stepFrac * 0.65f);
    }

    return bass + lead;
}

qint64 RetroAudioDevice::readData(char* data, qint64 maxlen) {
    QMutexLocker lock(&m_mutex);
    const qint64 frameCount = maxlen / static_cast<qint64>(sizeof(int16_t));
    auto* out = reinterpret_cast<int16_t*>(data);
    constexpr float dt = 1.0f / static_cast<float>(SAMPLE_RATE);

    for (qint64 i = 0; i < frameCount; ++i) {
        float mix = 0.0f;
        if (!m_muted) {
            mix += sampleMusic(dt);
            for (auto& v : m_voices) {
                if (v.elapsed < v.duration) {
                    mix += sampleVoice(v, dt);
                    v.elapsed += dt;
                }
            }
        } else {
            for (auto& v : m_voices) {
                v.elapsed += dt;
            }
        }
        mix = std::clamp(mix, -0.92f, 0.92f);
        out[i] = static_cast<int16_t>(mix * 32767.0f);
    }

    m_voices.erase(
        std::remove_if(m_voices.begin(), m_voices.end(), [](const Voice& v) { return v.elapsed >= v.duration; }),
        m_voices.end()
    );

    return frameCount * static_cast<qint64>(sizeof(int16_t));
}

qint64 RetroAudioDevice::writeData(const char*, qint64) {
    return 0;
}

qint64 RetroAudioDevice::bytesAvailable() const {
    return 4096 + QIODevice::bytesAvailable();
}

RetroAudio::RetroAudio(QObject* parent)
    : QObject(parent) {
    QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (dev.isNull()) {
        return;
    }

    QAudioFormat fmt;
    fmt.setSampleRate(SAMPLE_RATE);
    fmt.setChannelCount(1);
    fmt.setSampleFormat(QAudioFormat::Int16);

    if (!dev.isFormatSupported(fmt)) {
        return;
    }

    m_device = std::make_unique<RetroAudioDevice>(this);
    m_device->open(QIODevice::ReadOnly);
    m_sink = std::make_unique<QAudioSink>(dev, fmt, this);
    m_sink->setBufferSize(4096);
    m_sink->start(m_device.get());
    m_available = true;
}

RetroAudio::~RetroAudio() {
    if (m_sink) {
        m_sink->stop();
    }
}

void RetroAudio::playCue(AudioCue cue) {
    if (m_available && m_device) {
        m_device->triggerCue(cue);
    }
}

void RetroAudio::setPlaying(bool playing, float danger) {
    if (m_available && m_device) {
        m_device->setMusicPlaying(playing);
        m_device->setDangerLevel(danger);
    }
}

void RetroAudio::setMuted(bool muted) {
    if (m_available && m_device) {
        m_device->setMuted(muted);
    }
}

bool RetroAudio::isMuted() const {
    return m_device ? m_device->isMuted() : true;
}

} // namespace dino
