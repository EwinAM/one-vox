#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

// ---------- Biquad (RBJ cookbook) ----------
void Biquad::peak (double fs, double f, double dB, double Q)
{
    double A = std::pow (10.0, dB / 40.0), w = MathConstants<double>::twoPi * f / fs, al = std::sin (w) / (2 * Q), cs = std::cos (w);
    set (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
}
void Biquad::highShelf (double fs, double f, double dB, double S)
{
    double A = std::pow (10.0, dB / 40.0), w = MathConstants<double>::twoPi * f / fs;
    double cs = std::cos (w), sn = std::sin (w);
    double al = sn / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
    double sa = 2.0 * std::sqrt (A) * al;
    set (A * ((A + 1) + (A - 1) * cs + sa), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sa),
         (A + 1) - (A - 1) * cs + sa, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sa);
}
void Biquad::highPass (double fs, double f, double Q)
{
    double w = MathConstants<double>::twoPi * f / fs, al = std::sin (w) / (2 * Q), cs = std::cos (w);
    set ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
}

// ---------- Parameters ----------
AudioProcessorValueTreeState::ParameterLayout OneVoxProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    auto db = [] (float x, int) { return String (x, 1) + " dB"; };
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Gate",
        NormalisableRange<float> (gateOff, 0.0f, 0.1f), gateOff,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
            [] (float x, int) { return x <= gateOff + 0.05f ? String ("-inf") : String (x, 1) + " dB"; })));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "comp", 1 }, "Comp",
        NormalisableRange<float> (-36.0f, 0.0f, 0.1f), -10.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (db)));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Gain",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (db)));
    v.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return { v.begin(), v.end() };
}

OneVoxProcessor::OneVoxProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

bool OneVoxProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return l.getMainInputChannelSet() == out;
}

void OneVoxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    detHP.highPass (sr, 90.0);
    bodyLow.peak (sr, 240.0, 2.2, 0.8);       // built-in body: low-mid weight
    bodyHi.highShelf (sr, 10000.0, -0.8);     // a touch of warmth on top
    for (auto* b : { &detHP, &bodyLow, &bodyHi }) b->reset();
    env = envSlow = gr = gateEnv = 0; gateGain = 1; gateHold = 0;
    sThresh.reset (sr, 0.05); sThresh.setCurrentAndTargetValue (p ("comp"));
    sOut.reset (sr * 2.0, 0.05); // runs inside the 2x oversampled stage   sOut.setCurrentAndTargetValue (p ("gain"));
    os.initProcessing ((size_t) samplesPerBlock);
    os.reset();
    setLatencySamples (roundToInt (os.getLatencyInSamples()));
}

static inline float toDb (float x) { return 20.0f * std::log10 (jmax (x, 1.0e-6f)); }
static inline float fromDb (float d) { return std::pow (10.0f, d * 0.05f); }

void OneVoxProcessor::processBlock (AudioBuffer<float>& buf, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = jmin (2, getTotalNumOutputChannels());
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buf.clear (c, 0, n);

    if (p ("bypass") > 0.5f)
    {
        grDb = 0.0f; inDb = -100.0f; outL = -100.0f; outR = -100.0f;
        return;
    }

    float* L = buf.getWritePointer (0);
    float* R = nch > 1 ? buf.getWritePointer (1) : nullptr;
    sThresh.setTargetValue (p ("comp"));
    sOut.setTargetValue (p ("gain"));
    const float gateDb = p ("gate");
    const bool gateOn = gateDb > gateOff + 0.05f;

    const auto co = [this] (float ms) { return std::exp (-1.0f / (0.001f * ms * (float) sr)); };
    const float aEnv = co (1.0f), rEnv = co (60.0f), aSlow = co (40.0f), rSlow = co (500.0f);
    const float aGr = co (4.0f), rGrFast = co (70.0f), rGrSlow = co (350.0f);
    const float gOpen = co (1.5f), gClose = co (160.0f), gEnvA = co (0.5f), gEnvR = co (40.0f);
    const float holdLen = 0.06f * (float) sr;
    float grMax = 0, inMax = 0;

    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = R ? R[i] : l;
        const float lvl = jmax (std::abs (l), std::abs (r));
        inMax = jmax (inMax, lvl);

        // ---- Gate ----
        gateEnv = lvl > gateEnv ? gEnvA * gateEnv + (1 - gEnvA) * lvl : gEnvR * gateEnv + (1 - gEnvR) * lvl;
        float gTarget = 1.0f;
        if (gateOn)
        {
            if (toDb (gateEnv) > gateDb) gateHold = holdLen;
            else if (gateHold > 0) gateHold -= 1.0f;
            gTarget = (gateHold > 0) ? 1.0f : 0.03f;   // about -30 dB when closed
        }
        gateGain = gTarget > gateGain ? gOpen * gateGain + (1 - gOpen) * gTarget : gClose * gateGain + (1 - gClose) * gTarget;

        // ---- Compressor detector (side-chain high-pass, peak/RMS blend) ----
        const float dl = detHP.process (l, 0), dr = R ? detHP.process (r, 1) : dl;
        const float d = jmax (std::abs (dl), std::abs (dr)) * gateGain;
        env = d > env ? aEnv * env + (1 - aEnv) * d : rEnv * env + (1 - rEnv) * d;
        envSlow = d > envSlow ? aSlow * envSlow + (1 - aSlow) * d : rSlow * envSlow + (1 - rSlow) * d;
        const float lvlDb = toDb (0.65f * env + 0.35f * envSlow * 1.41f);

        const float T = sThresh.getNextValue();
        const float depth = -T / 36.0f;
        const float ratio = 1.8f + 3.4f * depth;
        const float knee = 8.0f, over = lvlDb - T;
        float target = 0;
        if (over > knee * 0.5f)       target = over * (1.0f - 1.0f / ratio);
        else if (over > -knee * 0.5f) { const float k = over + knee * 0.5f; target = (1.0f - 1.0f / ratio) * k * k / (2.0f * knee); }

        // Smart release: fast for short peaks, slower when compression is sustained
        const float sustained = jlimit (0.0f, 1.0f, (toDb (envSlow) - T) / 12.0f);
        const float rGr = rGrFast + (rGrSlow - rGrFast) * sustained;
        gr = target > gr ? aGr * gr + (1 - aGr) * target : rGr * gr + (1 - rGr) * target;
        grMax = jmax (grMax, gr);

        // ---- Integrated auto gain: deeper comp = louder (over-compensates on purpose) ----
        const float makeup = -T * (1.0f - 1.0f / ratio) * 0.68f + (-T) * 0.22f + T * T * 0.004f;
        const float g = gateGain * fromDb (makeup - gr);

        L[i] = bodyHi.process (bodyLow.process (l * g, 0), 0);
        if (R) R[i] = bodyHi.process (bodyLow.process (r * g, 1), 1);
    }

    // ---- 2x oversampled: tube body, output gain, soft clip ----
    dsp::AudioBlock<float> block (buf.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
    auto up = os.processSamplesUp (block);
    const int un = (int) up.getNumSamples();
    const float drive = 1.7f, norm = 1.0f / std::tanh (drive), wet = 0.38f;
    const float knee = 0.80f, ceil = 0.966f; // ~ -0.3 dBFS ceiling
    for (int i = 0; i < un; ++i)
    {
        const float outG = fromDb (sOut.getNextValue());
        for (int c = 0; c < nch; ++c)
        {
            float* x = up.getChannelPointer ((size_t) c);
            const float s = x[i];
            // tube-style: soft saturation with a hint of even harmonics
            const float sat = std::tanh (drive * (s + 0.06f * s * s)) * norm / drive * 1.25f;
            float y = (s * (1.0f - wet) + sat * wet) * outG;
            const float a = std::abs (y);
            if (a > knee) y = std::copysign (knee + (ceil - knee) * std::tanh ((a - knee) / (ceil - knee)), y);
            x[i] = y;
        }
    }
    os.processSamplesDown (block);

    // meters
    const float fall = std::exp (-(float) n / (0.30f * (float) sr));
    inPk = jmax (inMax, inPk * fall);
    oPkL = jmax (buf.getMagnitude (0, 0, n), oPkL * fall);
    oPkR = jmax (nch > 1 ? buf.getMagnitude (1, 0, n) : oPkL, oPkR * fall);
    grDb = grMax; inDb = toDb (inPk); outL = toDb (oPkL); outR = toDb (oPkR);
}

AudioProcessorEditor* OneVoxProcessor::createEditor() { return new OneVoxEditor (*this); }

void OneVoxProcessor::getStateInformation (MemoryBlock& d)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d);
}

void OneVoxProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OneVoxProcessor(); }
