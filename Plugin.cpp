#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class GuitarFormant final : public juce::AudioProcessor {
    Tracker tracker;
    EnvelopeBank bank;
    juce::AudioProcessorValueTreeState parameters {
        *this, nullptr, "Controls", {
            std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"gate",1}, "Gate (dBFS)", -80.f, -15.f, -48.f),
            std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"mix",1}, "Wet (%)", 0.f, 100.f, 75.f),
            std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"trim",1}, "Wet gain (dB)", -24.f, 24.f, 6.f),
            std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"cepstrum",1}, "Cepstral smoothing", true),
            std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"cutoff",1}, "Quefrency (ms)", 0.5f, 8.f, 2.5f)
        }
    };
    juce::SmoothedValue<float> mix, trim;
    int sounding = -1;

    void stop(juce::MidiBuffer& midi, int offset) {
        if (sounding >= 0)
            midi.addEvent(juce::MidiMessage::noteOff(1, sounding), offset);
        sounding = -1;
    }
public:
    GuitarFormant() : AudioProcessor(BusesProperties()
        .withInput("Guitar", juce::AudioChannelSet::stereo(), true)
        .withInput("Carrier", juce::AudioChannelSet::stereo(), false)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}

    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        auto valid = [](auto set) { return set == juce::AudioChannelSet::mono()
                                       || set == juce::AudioChannelSet::stereo(); };
        auto aux = layout.getChannelSet(true, 1);
        return valid(layout.getMainInputChannelSet()) &&
               layout.getMainInputChannelSet() == layout.getMainOutputChannelSet() &&
               (aux.isDisabled() || valid(aux));
    }
    void prepareToPlay(double fs, int) override {
        tracker.prepare(fs);
        bank.prepare(fs);
        mix.reset(fs, 0.01);
        trim.reset(fs, 0.01);
        mix.setCurrentAndTargetValue(parameters.getRawParameterValue("mix")->load() / 100);
        trim.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(parameters.getRawParameterValue("trim")->load()));
    }
    void releaseResources() override {}
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer& midi) override {
        midi.clear();
        stop(midi, 0);
        tracker.prepare(getSampleRate());
    }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals guard;
        midi.clear();
        if (tracker.note != sounding) stop(midi, 0);
        auto main = getBusBuffer(buffer, true, 0);
        auto aux = getBusBuffer(buffer, true, 1);
        const int channels = main.getNumChannels();
        const int side = aux.getNumChannels();
        bank.configure(parameters.getRawParameterValue("cepstrum")->load() > 0.5f,
                       parameters.getRawParameterValue("cutoff")->load());
        float gate = juce::Decibels::decibelsToGain(parameters.getRawParameterValue("gate")->load());
        mix.setTargetValue(parameters.getRawParameterValue("mix")->load() / 100);
        trim.setTargetValue(juce::Decibels::decibelsToGain(parameters.getRawParameterValue("trim")->load()));
        for (int i = 0; i < buffer.getNumSamples(); ++i) {
            float x = main.getSample(0, i);
            if (channels == 2) x = 0.5f * (x + main.getSample(1, i));
            if (tracker.push(x, gate)) {
                stop(midi, i);
                sounding = tracker.note;
                if (sounding >= 0)
                    midi.addEvent(juce::MidiMessage::noteOn(1, sounding,
                        std::clamp(std::sqrt(tracker.rms * 3), 0.05f, 1.f)), i);
            }
            bank.analyse(x);
            float wet = mix.getNextValue(), gain = trim.getNextValue();
            for (int ch = 0; ch < channels; ++ch) {
                float dry = main.getSample(ch, i);
                float source = side ? aux.getSample(ch % side, i) : dry;
                main.setSample(ch, i, dry*(1-wet) + wet*gain*bank.filter(ch, source));
            }
        }
    }
    void getStateInformation(juce::MemoryBlock& block) override {
        copyXmlToBinary(*parameters.copyState().createXml(), block);
    }
    void setStateInformation(const void* data, int length) override {
        if (auto xml = getXmlFromBinary(data, length))
            if (xml->hasTagName("Controls"))
                parameters.replaceState(juce::ValueTree::fromXml(*xml));
    }
    const juce::String getName() const override { return "Guitar Formant"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor(*this); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GuitarFormant; }
