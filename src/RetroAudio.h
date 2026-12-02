#pragma once

#include "GameEngine.h"

#include <QAudioSink>
#include <QIODevice>
#include <QMutex>
#include <cstdint>
#include <memory>
#include <vector>

namespace dino {

class RetroAudioDevice : public QIODevice {
    Q_OBJECT
public:
    explicit RetroAudioDevice(QObject* parent = nullptr);

    void triggerCue(AudioCue cue);
    void setMusicPlaying(bool playing);
    void setDangerLevel(float danger);
    void setMuted(bool muted);
    bool isMuted() const { return m_muted; }

    qint64 readData(char* data, qint64 maxlen) override;
    qint64 writeData(const char* data, qint64 len) override;
    qint64 bytesAvailable() const override;

private:
    enum class WaveType {
        Square,
        Triangle,
        Noise
    };

    struct Voice {
        WaveType wave = WaveType::Square;
        float freqStart = 440.0f;
        float freqEnd = 440.0f;
        float duration = 0.1f;
        float elapsed = 0.0f;
        float volume = 0.25f;
        float phase = 0.0f;
    };

    float sampleVoice(Voice& v, float dt);
    float sampleMusic(float dt);

    QMutex m_mutex;
    std::vector<Voice> m_voices;
    bool m_musicPlaying = false;
    bool m_muted = false;
    float m_danger = 0.0f;
    float m_musicTime = 0.0f;
    float m_leadPhase = 0.0f;
    float m_bassPhase = 0.0f;
    uint32_t m_noiseState = 0x12345678u;
    int m_lastStep = -1;
};

class RetroAudio : public QObject {
    Q_OBJECT
public:
    explicit RetroAudio(QObject* parent = nullptr);
    ~RetroAudio() override;

    void playCue(AudioCue cue);
    void setPlaying(bool playing, float danger);
    void setMuted(bool muted);
    bool isMuted() const;

private:
    std::unique_ptr<RetroAudioDevice> m_device;
    std::unique_ptr<QAudioSink> m_sink;
    bool m_available = false;
};

} // namespace dino
