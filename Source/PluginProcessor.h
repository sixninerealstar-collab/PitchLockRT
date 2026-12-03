#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "PitchDetector.h"
#include "PitchShifter.h"

class PitchLockProcessor : public juce::AudioProcessor
{
public:
    PitchLockProcessor();
    ~PitchLockProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PitchLock RT"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyScale (int key, int scale);

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<int>, 12> noteState;      // 0 = On, 1 = Bypass, 2 = Remove
    // read by the editor
    std::atomic<float> uiDetMidi { 0.f }, uiOutMidi { 0.f }, uiShiftCents { 0.f };
    std::atomic<bool>  uiVoiced { false };

private:
    struct Params
    {
        float retune, flex, human, natVib, track, transpose, detune, throat;
        float vibRate, vibPitch, vibAmp, vibForm;
        int key, scale, input, shape;
        bool targetNotes, learn, midiCtl;
    };
    Params readParams() const;
    void handleMidi (juce::MidiBuffer&, const Params&);
    void analyse (const Params&);
    float pickTarget (float centerMidi, const Params&) const;
    void setNorm (const char* id, float v);

    static constexpr int kHop = 256;
    double sr = 44100.0;
    PitchDetector detector;
    std::array<PitchShifter, 2> shifter;
    int hopCount = 0, lastKey = 0, lastScale = 0;
    bool wasVoiced = false, learnPrev = false;
    float center = 60.f, prevMidi = 60.f, smoothCorr = 0.f, tgtShift = 0.f, curShift = 0.f;
    float Wcur = 900.f, hopSec = 0.005f, centerAlpha = 0.04f;
    float shiftCoef = 0.05f, dryCoef = 0.05f, dry = 1.f, toneA = 0.2f, lfoPhase = 0.f;
    std::array<float, 2> lp { 0.f, 0.f };
    std::array<bool, 128> held {};
    int learnMask = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchLockProcessor)
};
