#include "PluginEditor.h"
using namespace juce;

PitchLockEditor::PitchLockEditor (PitchLockProcessor& p)
    : AudioProcessorEditor (&p), proc (p), keyboard (p),
      retune (p.apvts, "retune", "Retune Speed", " ms"), flex (p.apvts, "flex", "Flex-Tune", " %"),
      human (p.apvts, "humanize", "Humanize", " %"), natVib (p.apvts, "natvib", "Natural Vibrato", " %"),
      tracking (p.apvts, "tracking", "Tracking"), throat (p.apvts, "throat", "Throat Length", " %"),
      transpose (p.apvts, "transpose", "Transpose", " st"), detune (p.apvts, "detune", "Detune", " ct"),
      vRate (p.apvts, "vibrate", "Vibrato Rate", " Hz", 1), vPitch (p.apvts, "vibpitch", "Pitch Amount", " %"),
      vAmp (p.apvts, "vibamp", "Amplitude Amount", " %"), vForm (p.apvts, "vibform", "Formant Amount", " %")
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (pd); addAndMakeVisible (hold); addAndMakeVisible (keyboard);
    for (auto* k : { &retune, &flex, &human, &natVib, &tracking, &throat, &transpose, &detune, &vRate, &vPitch, &vAmp, &vForm })
        addAndMakeVisible (k);
    setupCombo (key, "key", aKey); setupCombo (scale, "scale", aScale); setupCombo (input, "input", aInput);
    setupCombo (shape, "vibshape", aShape); setupCombo (editMode, "editmode", aEdit); setupCombo (kbMode, "kbmode", aMode);
    setupButton (targetNotes, "targetnotes", aTarget); setupButton (learn, "learn", aLearn); setupButton (midiCtl, "midictl", aMidi);
    hold.onStateChange = [this] { held = hold.isDown(); };
    setSize (980, 730);
    startTimerHz (30);
}

void PitchLockEditor::setupCombo (ComboBox& cb, const char* id, std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>& att)
{
    if (auto* c = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id))) cb.addItemList (c->choices, 1);
    addAndMakeVisible (cb);
    att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, cb);
}

void PitchLockEditor::setupButton (TextButton& b, const char* id, std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>& att)
{
    b.setClickingTogglesState (true);
    b.setColour (TextButton::buttonOnColourId, plr::accent); b.setColour (TextButton::textColourOnId, Colours::black);
    addAndMakeVisible (b);
    att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b);
}

void PitchLockEditor::timerCallback()
{
    if (held) return;
    const bool v = proc.uiVoiced.load();
    pd.voiced = v;
    if (v)
    {
        pd.pc = ((int) std::round (proc.uiOutMidi.load()) % 12 + 12) % 12;
        pd.cents = proc.uiShiftCents.load();
        keyboard.detectedPc = ((int) std::round (proc.uiDetMidi.load()) % 12 + 12) % 12;
    }
    else keyboard.detectedPc = -1;
    pd.repaint(); keyboard.repaint();
}

void PitchLockEditor::paint (Graphics& g)
{
    g.fillAll (plr::bg);
    g.setGradientFill (ColourGradient (Colour (0xff242833), 0, 0, Colour (0xff1a1d25), 0, 44, false)); g.fillRect (0, 0, getWidth(), 44);
    g.setColour (plr::accent); g.setFont (FontOptions (18.f, Font::bold)); g.drawText ("PITCHLOCK RT", 16, 0, 300, 44, Justification::centredLeft);
    g.setColour (plr::mut); g.setFont (FontOptions (12.f)); g.drawText ("Real-time Pitch Correction  |  VST3", 190, 0, 300, 44, Justification::centredLeft);

    auto panel = [&] (Rectangle<int> r, const String& t)
    {
        g.setColour (plr::panel); g.fillRoundedRectangle (r.toFloat(), 10.f);
        g.setColour (plr::edge);  g.drawRoundedRectangle (r.toFloat().reduced (.5f), 10.f, 1.f);
        g.setColour (plr::mut);   g.setFont (FontOptions (11.f, Font::bold)); g.drawText (t.toUpperCase(), r.getX() + 12, r.getY() + 8, 300, 14, Justification::left);
    };
    panel ({ 10, 54, 230, 250 }, "Pitch Display");  panel ({ 250, 54, 720, 250 }, "Correction");
    panel ({ 10, 314, 960, 210 }, "Keyboard - Note Editing");
    panel ({ 10, 534, 300, 186 }, "Tone");           panel ({ 320, 534, 650, 186 }, "Create Vibrato");

    g.setColour (plr::mut); g.setFont (FontOptions (11.f));
    g.drawText ("Key", 270, 206, 90, 14, Justification::left);   g.drawText ("Scale", 370, 206, 130, 14, Justification::left);
    g.drawText ("Input Type", 510, 206, 140, 14, Justification::left);
    g.drawText ("Keyboard Edit", 22, 436, 120, 14, Justification::left); g.drawText ("Keyboard Mode", 152, 436, 120, 14, Justification::left);
    g.drawText ("Vibrato Shape", 335, 566, 120, 14, Justification::left);
}

void PitchLockEditor::resized()
{
    pd.setBounds (22, 76, 206, 190); hold.setBounds (75, 270, 100, 26);
    Knob* main[5] = { &retune, &flex, &human, &natVib, &tracking };
    for (int i = 0; i < 5; ++i) main[i]->setBounds (270 + i * 130, 80, 110, 116);
    key.setBounds (270, 224, 90, 26); scale.setBounds (370, 224, 130, 26); input.setBounds (510, 224, 140, 26);

    keyboard.setBounds (22, 336, 936, 92);
    editMode.setBounds (22, 454, 120, 26); kbMode.setBounds (152, 454, 120, 26);
    targetNotes.setBounds (290, 454, 120, 26); learn.setBounds (420, 454, 120, 26); midiCtl.setBounds (550, 454, 120, 26);

    Knob* tone[3] = { &throat, &transpose, &detune };
    for (int i = 0; i < 3; ++i) tone[i]->setBounds (20 + i * 95, 570, 92, 116);
    shape.setBounds (335, 584, 120, 26);
    Knob* vib[4] = { &vRate, &vPitch, &vAmp, &vForm };
    for (int i = 0; i < 4; ++i) vib[i]->setBounds (475 + i * 120, 570, 110, 116);
}
