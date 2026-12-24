#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

// Real, even log spectra and real, even cepstra allow the same forward
// transform in both directions. Apply the inverse scaling in the lifter.
class Cepstrum {
    using Complex = std::complex<float>;
    std::vector<Complex> data, roots;
    std::vector<float> history, window;
    std::vector<int> reverse;
    int n{}, cursor{}, hop{}, remaining{};
    float rate{};

    void transform() {
        for (int i = 0; i < n; ++i)
            if (i < reverse[i]) std::swap(data[i], data[reverse[i]]);
        for (int half = 1; half < n; half *= 2)
            for (int base = 0; base < n; base += 2*half)
                for (int j = 0; j < half; ++j) {
                    auto a = data[base+j];
                    auto b = data[base+j+half] * roots[j*n/(2*half)];
                    data[base+j] = a+b;
                    data[base+j+half] = a-b;
                }
    }
public:
    void prepare(double fs) {
        rate = float(fs);
        n = 512;
        while (n < fs*0.04 && n < 16384) n *= 2;
        data.resize(n);
        roots.resize(n);
        window.resize(n);
        reverse.resize(n);
        history.assign(n, 0);
        cursor = 0;
        remaining = hop = n/4;
        for (int i = 0; i < n; ++i) {
            roots[i] = std::polar(1.f, float(-6.28318530718*i/n));
            window[i] = 0.5f*(1-roots[i].real());
            reverse[i] = reverse[i/2]/2 + (i%2)*(n/2);
        }
    }

    bool push(float x, float milliseconds) {
        history[cursor] = x;
        cursor = (cursor+1) % n;
        if (--remaining) return false;
        remaining = hop;
        for (int i = 0; i < n; ++i)
            data[i] = window[i]*history[(cursor+i)%n];
        transform();
        float peak = 1.e-9f;
        for (int i = 0; i <= n/2; ++i)
            peak = std::max(peak, std::abs(data[i]));
        for (int i = 0; i <= n/2; ++i) {
            float value = std::log(std::max(peak*0.001f, std::abs(data[i])));
            data[i] = data[(n-i)%n] = value;
        }
        transform();
        float cutoff = milliseconds*rate*0.001f;
        for (int i = 0; i < n; ++i) {
            float q = std::min(i,n-i)/cutoff;
            float taper = std::clamp((1-q)*4, 0.f, 1.f);
            data[i] = data[i].real()*taper/n;
        }
        transform();
        return true;
    }

    float magnitude(float hz) const {
        float bin = std::clamp(hz*n/rate, 0.f, float(n/2));
        int k = int(bin);
        return std::exp(data[k].real() + (bin-k)*(data[k+1].real()-data[k].real()));
    }
};
