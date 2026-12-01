#pragma once
#include <JuceHeader.h>
#include <atomic>

// OneVox: one-fader vocal compressor.
// Gate -> compressor (threshold + depth-linked ratio, smart release) -> built-in "body"
// (low-mid lift + tube-style saturation) -> integrated over-compensating auto gain
// -> output gain -> soft clip safety. Saturation and clip run 2x oversampled.

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    inline float process (float x, int ch)
    {
        double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    { b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0; }
    void peak (double fs, double f, double dB, double Q);
    void highShelf (double fs, double f, double dB, double S = 0.7);
    void highPass (double fs, double f, double Q = 0.7071);
};

class OneVoxProcessor : public juce::AudioProcessor
{
public:
    OneVoxProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "OneVox"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr float gateOff = -80.0f;   // gate fader at the bottom = off (-inf)

    // Meters for the editor
    std::atomic<float> grDb { 0.0f }, inDb { -100.0f }, outL { -100.0f }, outR { -100.0f };

private:
    double sr = 44100.0;
    float env = 0, envSlow = 0, gr = 0, gateEnv = 0, gateGain = 1, gateHold = 0;
    float inPk = 0, oPkL = 0, oPkR = 0;
    Biquad detHP, bodyLow, bodyHi;
    juce::SmoothedValue<float> sThresh, sOut;
    juce::dsp::Oversampling<float> os { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OneVoxProcessor)
};
