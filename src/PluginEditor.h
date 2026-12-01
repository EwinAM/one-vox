#pragma once
#include "PluginProcessor.h"

// OneVox UI: FreqRoom-style white hardware panel with midnight-blue accents.
// Designed at 300x420 and scaled by the resizable editor.
namespace OV
{
    constexpr int baseW = 300, baseH = 420;
    const juce::Colour ink      { 0xff0b1430 }, navy { 0xff16244a }, blue { 0xff3a5aa8 }, blueLt { 0xff9fb6ec };
    const juce::Colour led      { 0xff9fd0ff }, dim  { 0xff4a5675 }, red  { 0xff9a2e2e };
    juce::Font font (bool extraBold, float size);
}

class OVLook : public juce::LookAndFeel_V4
{
public:
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;
};

// Vertical fader with a meter inside its track
class Fader : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Kind { Gate, Gain };
    Fader (OneVoxProcessor&, const char* paramId, Kind, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    float meterA = 0, meterB = 0;   // 0..1 heights
    float norm() const { return param.getValue(); }
private:
    juce::Rectangle<float> track() const;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    Kind kind;
    float dragStart = 0;
};

// The COMP window: threshold line you drag, gain-reduction block from the top
class CompWindow : public juce::Component, public juce::SettableTooltipClient
{
public:
    CompWindow (OneVoxProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    float grShown = 0;
private:
    juce::Rectangle<float> glass() const;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    float dragStart = 0;
};

class OneVoxPanel : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    explicit OneVoxPanel (OneVoxProcessor&);
    ~OneVoxPanel() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    void setTipParent (juce::Component* c) { tipWindow.reset(); tipParent = c; setTips (tips); }
private:
    void timerCallback() override;
    void setTips (bool);
    void setParam (const char* id, float plainValue);
    void showPresets();
    void toggleAB();
    void drawCard (juce::Graphics&, juce::Rectangle<float>);
    void drawLed (juce::Graphics&, juce::Rectangle<float>, const juce::String&);
    void drawButton (juce::Graphics&, juce::Rectangle<float>, const juce::String&, bool on);

    OneVoxProcessor& proc;
    OVLook look;
    bool tips = true;
    std::unique_ptr<juce::TooltipWindow> tipWindow;
    juce::Component* tipParent = nullptr;
    Fader gate, gain;
    CompWindow comp;
    juce::Rectangle<float> header, cGate, cComp, cGain, abBtn, presetBtn, tipsSw, powerBtn;
    std::array<float, 3> slot[2] {};
    bool slotUsed[2] { false, false };
    int activeSlot = 0;
    juce::String presetName { "Preset" };
    float inShown = 0, oLShown = 0, oRShown = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OneVoxPanel)
};

// Resizable host window: scales the fixed-size panel, keeping its proportions
class OneVoxEditor : public juce::AudioProcessorEditor
{
public:
    explicit OneVoxEditor (OneVoxProcessor&);
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xffdcdcd8)); }
    void resized() override;
private:
    OneVoxProcessor& proc;
    OneVoxPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OneVoxEditor)
};
