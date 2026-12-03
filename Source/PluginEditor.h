#pragma once
#include "PluginProcessor.h"

namespace plr
{
    const juce::Colour bg { 0xff14161b }, panel { 0xff1c1f27 }, edge { 0xff2b2f3a }, text { 0xffe8eaf0 },
                       mut { 0xff8b91a3 }, accent { 0xffffb02e }, blue { 0xff3aa0ff };
    inline const juce::StringArray& names() { static const juce::StringArray n { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" }; return n; }
}

struct PLookAndFeel : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2.f; auto c = b.getCentre();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a5060), c.x - r * .3f, c.y - r * .4f,
                                                 juce::Colour (0xff20232c), c.x + r, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff3a3f4d)); g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 2.f);
        juce::Path p; p.addRoundedRectangle (-1.5f, -r + 3.f, 3.f, r * 0.45f, 1.5f);
        g.setColour (plr::accent);
        g.fillPath (p, juce::AffineTransform::rotation (a0 + pos * (a1 - a0)).translated (c));
    }
};

class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& a, const juce::String& id, const juce::String& name,
          const juce::String& suffix = {}, int decimals = 0)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTextValueSuffix (suffix); slider.setNumDecimalPlacesToDisplay (decimals);
        slider.setColour (juce::Slider::textBoxTextColourId, plr::accent);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        label.setText (name, juce::dontSendNotification); label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, plr::text); label.setFont (juce::FontOptions (12.f, juce::Font::bold));
        addAndMakeVisible (slider); addAndMakeVisible (label);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (a, id, slider);
    }
    void resized() override { auto b = getLocalBounds(); label.setBounds (b.removeFromBottom (16)); slider.setBounds (b); }
private:
    juce::Slider slider; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class PitchDisplay : public juce::Component
{
public:
    bool voiced = false; int pc = 0; float cents = 0.f;
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (8.f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2.f; auto c = b.getCentre();
        g.setColour (juce::Colour (0xff0e1014)); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        const float span = juce::MathConstants<float>::pi * 0.75f;
        juce::Path ring; ring.addCentredArc (c.x, c.y, r - 4, r - 4, 0.f, -span, span, true);
        g.setColour (plr::edge); g.strokePath (ring, juce::PathStrokeType (8.f));
        if (voiced)
        {
            juce::Path p; p.addCentredArc (c.x, c.y, r - 4, r - 4, 0.f, 0.f, juce::jlimit (-1.f, 1.f, cents / 50.f) * span, true);
            g.setColour (plr::accent); g.strokePath (p, juce::PathStrokeType (8.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (voiced ? plr::text : plr::mut); g.setFont (juce::FontOptions (54.f, juce::Font::bold));
        g.drawText (voiced ? plr::names()[pc] : "--", getLocalBounds().withTrimmedBottom (20), juce::Justification::centred);
        g.setColour (plr::accent); g.setFont (juce::FontOptions (13.f));
        g.drawText (voiced ? juce::String ((int) std::round (cents)) + " cents" : "", getLocalBounds().withTrimmedTop (getHeight() / 2 + 22),
                    juce::Justification::centredTop);
    }
};

class NoteKeyboard : public juce::Component
{
public:
    explicit NoteKeyboard (PitchLockProcessor& p) : proc (p) {}
    int detectedPc = -1;

    void paint (juce::Graphics& g) override
    {
        const float ww = getWidth() / 7.f, h = (float) getHeight();
        for (int i = 0; i < 7; ++i) drawKey (g, { i * ww + 1.f, 0.f, ww - 2.f, h }, whites[i], false);
        for (int i = 0; i < 5; ++i) drawKey (g, blackRect (i, ww, h), blacks[i], true);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int pc = pcAt (e.position); if (pc < 0) return;
        const int edit = (int) proc.apvts.getRawParameterValue ("editmode")->load();
        const int target = edit == 0 ? 2 : 1;
        heldPc = pc; prev = proc.noteState[(size_t) pc].load();
        proc.noteState[(size_t) pc] = prev == target ? 0 : target;
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (heldPc >= 0 && proc.apvts.getRawParameterValue ("kbmode")->load() > 0.5f)   // Momentary
            proc.noteState[(size_t) heldPc] = prev;
        heldPc = -1; repaint();
    }
private:
    static constexpr int whites[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int blacks[5] = { 1, 3, 6, 8, 10 };
    static constexpr int blackAfter[5] = { 1, 2, 4, 5, 6 };          // boundary index (in white keys)
    static juce::Rectangle<float> blackRect (int i, float ww, float h)
    { const float bw = ww * 0.6f; return { (float) blackAfter[i] * ww - bw / 2.f, 0.f, bw, h * 0.62f }; }

    int pcAt (juce::Point<float> p) const
    {
        const float ww = getWidth() / 7.f, h = (float) getHeight();
        for (int i = 0; i < 5; ++i) if (blackRect (i, ww, h).contains (p)) return blacks[i];
        const int w = (int) (p.x / ww); return w >= 0 && w < 7 ? whites[w] : -1;
    }
    void drawKey (juce::Graphics& g, juce::Rectangle<float> r, int pc, bool black)
    {
        const int st = proc.noteState[(size_t) pc].load();
        juce::Colour c = black ? juce::Colour (0xff15171c) : juce::Colour (0xffeceef2);
        if (st == 1) c = juce::Colour (0xffff8a1f); else if (st == 2) c = juce::Colour (0xff6b6f7a);
        g.setColour (c); g.fillRoundedRectangle (r, 4.f);
        if (pc == detectedPc) { g.setColour (plr::blue); g.fillRoundedRectangle (r.removeFromBottom (12.f), 3.f); }
        if (! black) { g.setColour (juce::Colour (0xff555a66)); g.setFont (12.f); g.drawText (plr::names()[pc], r.reduced (6.f, 14.f), juce::Justification::bottomLeft); }
    }
    PitchLockProcessor& proc; int heldPc = -1, prev = 0;
};

class PitchLockEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PitchLockEditor (PitchLockProcessor&);
    ~PitchLockEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void setupCombo (juce::ComboBox&, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&);
    void setupButton (juce::TextButton&, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>&);

    PitchLockProcessor& proc;
    PLookAndFeel lnf;
    PitchDisplay pd; juce::TextButton hold { "Hold" };
    NoteKeyboard keyboard;
    Knob retune, flex, human, natVib, tracking, throat, transpose, detune, vRate, vPitch, vAmp, vForm;
    juce::ComboBox key, scale, input, shape, editMode, kbMode;
    juce::TextButton targetNotes { "Target Notes" }, learn { "Learn Scale" }, midiCtl { "MIDI Control" };
    bool held = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> aKey, aScale, aInput, aShape, aEdit, aMode;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aTarget, aLearn, aMidi;
};
