#pragma once
#include "Cepstrum.h"
#include <algorithm>
#include <array>
#include <cmath>

class Tracker {
    // Average down to about 12 kHz before computing the YIN difference curve.
    std::array<float, 1024> history{};
    std::array<float, 512> difference{};
    int stride{}, count{}, cursor{}, hop{}, remaining{}, limit{};
    int pending = -1, repeats = 0;
    float rate{}, sum{};

    int estimate(float gate) {
        auto sample = [&](int i) { return history[(cursor + 1023 - i) & 1023]; };
        const int length = limit + limit / 2;
        float power = 0;
        for (int i = 0; i < length; ++i)
            power += sample(i) * sample(i);
        rms = std::sqrt(power / length);
        if (rms < gate) return -1;

        float total = 0;
        for (int lag = 1; lag <= limit; ++lag) {
            float d = 0;
            for (int i = 0; i < length; ++i) {
                float delta = sample(i) - sample(i + lag);
                d += delta * delta;
            }
            total += d;
            difference[lag] = total > 0 ? d * lag / total : 1;
        }
        for (int i = std::max(2, int(rate / 1400)); i < limit; ++i) {
            float a = difference[i-1], b = difference[i], c = difference[i+1];
            if (b < 0.16f && b < a && b <= c) {
                float period = i + 0.5f * (a-c) / (a+c-2*b);
                int pitch = int(std::round(69 + 12 * std::log2(rate / (440 * period))));
                return pitch >= 38 && pitch <= 88 ? pitch : -1;
            }
        }
        return -1;
    }
public:
    int note = -1;
    float rms = 0;
    void prepare(double fs) {
        *this = Tracker{};
        stride = std::max(1, int(std::round(fs / 12000)));
        rate = float(fs / stride);
        hop = remaining = std::max(1, int(rate * 0.005));
        limit = std::clamp(int(rate / 68), 4, 400);
    }
    bool push(float input, float gate) {
        sum += input;
        if (++count < stride) return false;
        history[cursor] = sum / stride;
        cursor = (cursor + 1) & 1023;
        count = 0;
        sum = 0;
        if (--remaining > 0) return false;
        remaining = hop;
        int candidate = estimate(gate);
        if (candidate != pending) {
            pending = candidate;
            repeats = 0;
        }
        if (candidate == note || ++repeats < (candidate < 0 ? 5 : 2)) return false;
        note = candidate;
        return true;
    }
};

class EnvelopeBank {
    struct Band {
        float hz{}, shape{}, smooth{}, gain{}, a1{}, a2{}, level{};
        struct State { float z1{}, z2{}; };
        State states[3]{};
        float process(int index, float x) {
            auto& s = states[index];
            float y = gain*x + s.z1;
            s.z1 = s.z2 - a1*y;
            s.z2 = -gain*x - a2*y;
            return y;
        }
    };
    std::array<Band, 24> bands{};
    float attack{}, release{}, blend{};
    Cepstrum cep;
    bool enabled{};
    float cutoff = 2.5f;
public:
    void prepare(double fs) {
        bands = {};
        cep.prepare(fs);
        blend = 0;
        attack = float(1 - std::exp(-1 / (0.008 * fs)));
        release = float(1 - std::exp(-1 / (0.080 * fs)));
        for (size_t i = 0; i < bands.size(); ++i) {
            double hz = 75 * std::pow(std::min(12000., fs*0.42)/75, i/23.);
            double w = 6.283185307179586 * hz / fs;
            double alpha = std::sin(w) / 8;
            auto& b = bands[i];
            b.hz = float(hz);
            b.gain = float(alpha / (1 + alpha));
            b.a1 = float(-2 * std::cos(w) / (1 + alpha));
            b.a2 = float((1 - alpha) / (1 + alpha));
        }
    }
    void configure(bool useCepstrum, float ms) {
        enabled = useCepstrum;
        cutoff = std::clamp(ms, 0.5f, 8.f);
    }
    void analyse(float guitar) {
        blend += ((enabled ? 1.f : 0.f) - blend)*attack;
        if (cep.push(guitar, cutoff)) {
            float maximum = 1.e-12f;
            for (auto& b : bands) {
                b.shape = cep.magnitude(b.hz);
                maximum = std::max(maximum, b.shape);
            }
            for (auto& b : bands) b.shape /= maximum;
        }
        float loudest = 0;
        for (auto& b : bands) {
            float delta = std::abs(b.process(0, guitar)) - b.level;
            b.level += delta * (delta > 0 ? attack : release);
            loudest = std::max(loudest, b.level);
        }
        // Keep the original peak envelope as the dynamics reference.
        for (auto& b : bands)
            b.smooth += attack*(loudest*b.shape - b.smooth);
    }
    float filter(int channel, float carrier) {
        float wet = 0;
        for (auto& b : bands)
            wet += b.process(channel + 1, carrier) * (b.level + blend*(b.smooth-b.level));
        return wet * 2;
    }
};
