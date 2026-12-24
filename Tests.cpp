#include "Engine.h"
#include <iostream>
#include <cstdlib>

void check(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

double response(double fs, double input, double carrier) {
    EnvelopeBank bank;
    bank.prepare(fs);
    double energy = 0;
    for (int i = 0; i < fs/4; ++i) {
        double phase = 6.28318530718*i/fs;
        bank.analyse(float(0.3*std::sin(input*phase)));
        float y = bank.filter(0, float(std::sin(carrier*phase)));
        if (i > fs/8) energy += y*y;
    }
    return energy;
}

int main() {
    for (int fs : {44100, 48000, 96000}) {
        Tracker tracker;
        tracker.prepare(fs);
        for (int note : {40, 45, 50, 55, 59, 64, 76, 88, -1}) {
            double hz = 440*std::pow(2., (note-69)/12.);
            int first = -1;
            for (int i = 0; i < fs/5; ++i) {
                double p = 6.28318530718*hz*i/fs;
                float x = note < 0 ? 0.f : float(0.2*std::sin(p)+0.1*std::sin(2*p));
                if (tracker.push(x, 0.004f) && tracker.note == note) {
                    check(first < 0, "Retrigger");
                    first = i;
                }
            }
            std::cout << fs << " note " << note << " at " << 1000.*first/fs << " ms\n";
            check(tracker.note == note && first >= 0 && first < fs/12, "Tracking error");
        }
        for (double hz : {250., 2000.})
            check(response(fs,hz,hz) > 10*response(fs,hz,2250-hz), "Poor spectral contrast");
    }
}
