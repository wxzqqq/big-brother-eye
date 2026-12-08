#include "audio_engine.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <cmath>
#include <vector>
#include <algorithm>

AudioEngine::~AudioEngine() {
    SetEnabled(false);
}

void AudioEngine::SetEnabled(bool enabled) {
    if (enabled == enabled_.load()) return;

    if (enabled) {
        enabled_.store(true);
        running_.store(true);
        worker_ = std::thread(&AudioEngine::Run, this);
    } else {
        enabled_.store(false);
        running_.store(false);
        if (worker_.joinable()) worker_.join();
    }
}

void AudioEngine::SetTension(float alert01) {
    tension_.store(std::clamp(alert01, 0.0f, 1.0f));
}

void AudioEngine::TriggerBlinkSound() {
    if (enabled_.load()) blinkPulse_.store(1.0f);
}

void AudioEngine::Run() {
    const int sampleRate = 44100;
    const int bufferSamples = 2048;
    const int numBuffers = 3;

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = sampleRate;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HWAVEOUT hWaveOut = nullptr;
    if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        enabled_.store(false);
        running_.store(false);
        return;
    }

    std::vector<std::vector<short>> buffers(numBuffers, std::vector<short>(bufferSamples * 2, 0));
    std::vector<WAVEHDR> headers(numBuffers);

    for (int i = 0; i < numBuffers; ++i) {
        headers[i] = {};
        headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i].data());
        headers[i].dwBufferLength = static_cast<DWORD>(buffers[i].size() * sizeof(short));
        waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        headers[i].dwFlags |= WHDR_DONE;
    }

    double phase1 = 0.0, phase2 = 0.0, phase3 = 0.0, lfo = 0.0;
    float smoothTension = 0.0f;
    float blinkEnv = 0.0f;
    float lpNoise = 0.0f;
    unsigned int noiseState = 0x12345678u;
    float fadeIn = 0.0f;

    while (running_.load()) {
        bool queuedAny = false;
        for (int b = 0; b < numBuffers; ++b) {
            if (!(headers[b].dwFlags & WHDR_DONE)) continue;

            float targetT = tension_.load();
            if (blinkPulse_.exchange(0.0f) > 0.5f) blinkEnv = 1.0f;

            short* dst = buffers[b].data();
            for (int i = 0; i < bufferSamples; ++i) {
                fadeIn = std::min(1.0f, fadeIn + 1.0f / (sampleRate * 0.8f));
                smoothTension += (targetT - smoothTension) * 0.0004f;

                double freqBase = 52.0 + smoothTension * 6.5;
                phase1 += (6.28318530718 * freqBase) / sampleRate;
                phase2 += (6.28318530718 * (freqBase * 1.498)) / sampleRate;
                phase3 += (6.28318530718 * (freqBase * 2.005)) / sampleRate;
                lfo    += (6.28318530718 * 0.14) / sampleRate;

                if (phase1 > 6.28318530718) phase1 -= 6.28318530718;
                if (phase2 > 6.28318530718) phase2 -= 6.28318530718;
                if (phase3 > 6.28318530718) phase3 -= 6.28318530718;
                if (lfo    > 6.28318530718) lfo    -= 6.28318530718;

                noiseState = noiseState * 1664525u + 1013904223u;
                float white = (static_cast<int>(noiseState >> 16) / 32768.0f) - 1.0f;
                lpNoise += (white - lpNoise) * (0.025f + blinkEnv * 0.09f);

                float breath = 0.78f + 0.22f * static_cast<float>(std::sin(lfo));
                float drone = static_cast<float>(
                    std::sin(phase1) * 0.55 +
                    std::sin(phase2) * (0.18 + smoothTension * 0.16) +
                    std::sin(phase3) * (0.07 + smoothTension * 0.14)
                ) * breath;

                float blinkWhoosh = lpNoise * blinkEnv * 0.24f;
                blinkEnv *= 0.99962f;

                float sampleL = std::clamp((drone * 0.11f + lpNoise * 0.015f + blinkWhoosh) * fadeIn, -0.95f, 0.95f);
                float sampleR = std::clamp((drone * 0.11f - lpNoise * 0.012f + blinkWhoosh) * fadeIn, -0.95f, 0.95f);

                dst[i * 2 + 0] = static_cast<short>(sampleL * 32767.0f);
                dst[i * 2 + 1] = static_cast<short>(sampleR * 32767.0f);
            }

            waveOutWrite(hWaveOut, &headers[b], sizeof(WAVEHDR));
            queuedAny = true;
        }
        if (!queuedAny) Sleep(12);
    }

    waveOutReset(hWaveOut);
    for (int i = 0; i < numBuffers; ++i) {
        waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
    }
    waveOutClose(hWaveOut);
}
