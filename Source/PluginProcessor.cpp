#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;

AudioProcessorValueTreeState::ParameterLayout PitchLockProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto F = [&] (const char* id, const char* name, float lo, float hi, float def, float skew = 1.f)
        { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f, skew), def)); };
    auto C = [&] (const char* id, const char* name, StringArray items, int def)
        { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto B = [&] (const char* id, const char* name, bool def)
        { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    F ("retune", "Retune Speed", 0.f, 400.f, 20.f, 0.5f);
    F ("flex", "Flex-Tune", 0.f, 100.f, 0.f);
    F ("humanize", "Humanize", 0.f, 100.f, 0.f);
    F ("natvib", "Natural Vibrato", 0.f, 100.f, 0.f);
    F ("tracking", "Tracking", 0.f, 100.f, 50.f);
    C ("key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    C ("scale", "Scale", { "Major", "Minor", "Chromatic", "Pentatonic Major", "Pentatonic Minor" }, 0);
    C ("input", "Input Type", { "Alto / Tenor", "Soprano", "Bass", "Instrument" }, 0);
    F ("throat", "Throat Length", -100.f, 100.f, 0.f);
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "transpose", 1 }, "Transpose", -12, 12, 0));
    F ("detune", "Detune", -100.f, 100.f, 0.f);
    C ("vibshape", "Vibrato Shape", { "Sine Wave", "Triangle", "Square", "Sawtooth" }, 0);
    F ("vibrate", "Vibrato Rate", 0.1f, 10.f, 5.5f);
    F ("vibpitch", "Pitch Amount", 0.f, 100.f, 0.f);
    F ("vibamp", "Amplitude Amount", 0.f, 100.f, 0.f);
    F ("vibform", "Formant Amount", 0.f, 100.f, 0.f);
    C ("editmode", "Keyboard Edit", { "Remove", "Bypass" }, 0);
    C ("kbmode", "Keyboard Mode", { "Latch", "Momentary" }, 0);
    B ("targetnotes", "Target Notes", false);
    B ("learn", "Learn Scale", false);
    B ("midictl", "MIDI Control", false);
    return l;
}

PitchLockProcessor::PitchLockProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    applyScale (0, 0);
}

bool PitchLockProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo()) && o == l.getMainInputChannelSet();
}

void PitchLockProcessor::applyScale (int key, int scale)
{
    static const std::vector<std::vector<int>> iv {
        { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
        { 0, 2, 4, 7, 9 }, { 0, 3, 5, 7, 10 } };
    const auto& s = iv[(size_t) jlimit (0, 4, scale)];
    for (int pc = 0; pc < 12; ++pc)
    {
        const int rel = (pc - key + 12) % 12;
        noteState[(size_t) pc] = std::find (s.begin(), s.end(), rel) != s.end() ? 0 : 2;
    }
    lastKey = key; lastScale = scale;
}

void PitchLockProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    detector.prepare (sr);
    for (auto& s : shifter) s.prepare (sr);
    setLatencySamples ((int) shifter[0].latency());
    hopSec = (float) (kHop / sr);
    centerAlpha = 1.f - std::exp (-hopSec / 0.12f);
    shiftCoef = 1.f - std::exp (-1.f / (0.004f * (float) sr));
    dryCoef = 1.f - std::exp (-1.f / (0.001f * (float) sr));
    toneA = 1.f - std::exp (-6.2831853f * 1500.f / (float) sr);
    Wcur = shifter[0].range() * 0.9f;
    hopCount = 0; wasVoiced = false; smoothCorr = tgtShift = curShift = 0.f; dry = 1.f; lp = { 0.f, 0.f };
}

PitchLockProcessor::Params PitchLockProcessor::readParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    Params p;
    p.retune = v ("retune"); p.flex = v ("flex"); p.human = v ("humanize"); p.natVib = v ("natvib");
    p.track = v ("tracking"); p.transpose = v ("transpose"); p.detune = v ("detune"); p.throat = v ("throat");
    p.vibRate = v ("vibrate"); p.vibPitch = v ("vibpitch"); p.vibAmp = v ("vibamp"); p.vibForm = v ("vibform");
    p.key = (int) v ("key"); p.scale = (int) v ("scale"); p.input = (int) v ("input"); p.shape = (int) v ("vibshape");
    p.targetNotes = v ("targetnotes") > 0.5f; p.learn = v ("learn") > 0.5f; p.midiCtl = v ("midictl") > 0.5f;
    return p;
}

void PitchLockProcessor::setNorm (const char* id, float v)
{
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (v);
}

void PitchLockProcessor::handleMidi (MidiBuffer& midi, const Params& p)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            held[(size_t) m.getNoteNumber()] = true;
            if (p.learn) learnMask |= 1 << (m.getNoteNumber() % 12);
        }
        else if (m.isNoteOff())                   held[(size_t) m.getNoteNumber()] = false;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) held.fill (false);
        else if (m.isController() && p.midiCtl)
        {
            const float n = (float) m.getControllerValue() / 127.f;
            switch (m.getControllerNumber())
            {
                case 20: setNorm ("retune", n); break;   case 21: setNorm ("flex", n); break;
                case 22: setNorm ("humanize", n); break; case 23: setNorm ("natvib", n); break;
                case 24: setNorm ("tracking", n); break; case 25: setNorm ("transpose", n); break;
                case 26: setNorm ("detune", n); break;   default: break;
            }
        }
    }
    if (learnPrev && ! p.learn && learnMask != 0)       // Learn Scale finished: build the scale from played notes
    {
        for (int pc = 0; pc < 12; ++pc) noteState[(size_t) pc] = (learnMask >> pc) & 1 ? 0 : 2;
        learnMask = 0;
    }
    learnPrev = p.learn;
}

float PitchLockProcessor::pickTarget (float c, const Params& p) const
{
    if (p.targetNotes)
    {
        float best = 1e9f; int bn = -1;
        for (int n = 0; n < 128; ++n)
            if (held[(size_t) n] && std::abs ((float) n - c) < best) { best = std::abs ((float) n - c); bn = n; }
        if (bn >= 0) return (float) bn;
    }
    float best = 1e9f; int bn = -1;
    const int base = (int) std::floor (c);
    for (int m = base - 12; m <= base + 13; ++m)
    {
        const int pc = ((m % 12) + 12) % 12;
        if (noteState[(size_t) pc].load() == 2) continue;
        if (std::abs ((float) m - c) < best) { best = std::abs ((float) m - c); bn = m; }
    }
    if (bn < 0) return c;
    if (noteState[(size_t) (((bn % 12) + 12) % 12)].load() == 1) return c;    // Bypass note
    return (float) bn;
}

void PitchLockProcessor::analyse (const Params& p)
{
    static const float fmins[] = { 70.f, 160.f, 45.f, 60.f }, fmaxs[] = { 800.f, 1400.f, 400.f, 2000.f };
    float f0 = 0.f, conf = 0.f;
    const float thr = 0.08f + 0.22f * p.track * 0.01f;
    const bool voiced = detector.detect (fmins[p.input], fmaxs[p.input], thr, f0, conf);

    if (voiced)
    {
        const float ref = 440.f * std::exp2 (p.detune / 1200.f);
        const float midi = 69.f + 12.f * std::log2 (f0 / ref);
        if (! wasVoiced) { center = midi; prevMidi = midi; smoothCorr = 0.f; }
        if (std::abs (midi - center) > 0.6f) center = midi;                  // real note change: snap
        else center += (midi - center) * centerAlpha;
        const bool stable = std::abs (midi - prevMidi) < 0.25f;
        prevMidi = midi;

        const float tgt = pickTarget (center, p);
        const float dv = midi - center;                                        // vibrato / micro-movement
        float corr = tgt - center;

        const float flexW = p.flex * 0.5f;                                     // cents
        const float eC = std::abs (corr) * 100.f;
        if (flexW > 0.01f && eC < flexW) corr *= (eC / flexW) * (eC / flexW);   // Flex-Tune

        const float tau = p.retune + (stable ? p.human * 1.8f : 0.f);          // Humanize slows retune on held notes
        const float alpha = tau <= 1.f ? 1.f : 1.f - std::exp (-hopSec * 1000.f / tau);
        smoothCorr += (corr - smoothCorr) * alpha;

        tgtShift = jlimit (-12.f, 12.f, smoothCorr + dv * (p.natVib * 0.01f - 1.f));
        const float T = (float) sr / f0, R = shifter[0].range();
        Wcur = jmin (R, jmax (1.f, std::floor (R / T)) * T);

        uiDetMidi = midi; uiOutMidi = midi + tgtShift; uiShiftCents = tgtShift * 100.f; uiVoiced = true;
    }
    else
    {
        smoothCorr *= std::exp (-hopSec / 0.03f);
        tgtShift = smoothCorr;
        uiVoiced = false; uiShiftCents = 0.f;
    }
    wasVoiced = voiced;
    tgtShift += p.transpose;
}

void PitchLockProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nCh = jmin (2, buffer.getNumChannels());
    for (int c = nCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    const Params p = readParams();
    if (p.key != lastKey || p.scale != lastScale) applyScale (p.key, p.scale);
    handleMidi (midi, p);

    float* ch[2] = { buffer.getWritePointer (0), nCh > 1 ? buffer.getWritePointer (1) : nullptr };
    const float g0 = p.throat * 0.005f, fAmt = p.vibForm * 0.005f, aAmt = p.vibAmp * 0.0025f;

    for (int i = 0; i < n; ++i)
    {
        float mono = 0.f;
        for (int c = 0; c < nCh; ++c) mono += ch[c][i];
        detector.push (mono / (float) nCh);
        if (++hopCount >= kHop) { hopCount = 0; analyse (p); }

        curShift += (tgtShift - curShift) * shiftCoef;
        lfoPhase += p.vibRate / (float) sr; if (lfoPhase >= 1.f) lfoPhase -= 1.f;
        float lfo;
        switch (p.shape)
        {
            case 1:  lfo = 4.f * std::abs (lfoPhase - 0.5f) - 1.f; break;
            case 2:  lfo = std::tanh (4.f * std::sin (6.2831853f * lfoPhase)); break;
            case 3:  lfo = 2.f * lfoPhase - 1.f; break;
            default: lfo = std::sin (6.2831853f * lfoPhase); break;
        }
        const float shiftSemi = curShift + p.vibPitch * 0.01f * lfo;
        const float ratio = std::exp2 (shiftSemi / 12.f);
        const float a = std::abs (shiftSemi);
        const float dryT = a < 0.015f ? 1.f : (a > 0.06f ? 0.f : (0.06f - a) / 0.045f);
        dry += (dryT - dry) * dryCoef;

        const float g = jlimit (-0.9f, 0.9f, g0 + fAmt * lfo);                 // tone tilt (throat / formant approx.)
        const float gain = 1.f - aAmt * (1.f - lfo);
        for (int c = 0; c < nCh; ++c)
        {
            float y = shifter[(size_t) c].process (ch[c][i], ratio, Wcur, dry);
            lp[(size_t) c] += toneA * (y - lp[(size_t) c]);
            y = lp[(size_t) c] * (1.f + g) + (y - lp[(size_t) c]) * (1.f - g);
            ch[c][i] = y * gain;
        }
    }
}

AudioProcessorEditor* PitchLockProcessor::createEditor() { return new PitchLockEditor (*this); }

void PitchLockProcessor::getStateInformation (MemoryBlock& d)
{
    auto s = apvts.copyState();
    String ns; for (auto& a : noteState) ns << a.load();
    s.setProperty ("noteStates", ns, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, d);
}

void PitchLockProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml (*xml);
            const String ns = vt.getProperty ("noteStates").toString();
            apvts.replaceState (vt);
            lastKey = (int) apvts.getRawParameterValue ("key")->load();
            lastScale = (int) apvts.getRawParameterValue ("scale")->load();
            if (ns.length() == 12) for (int i = 0; i < 12; ++i) noteState[(size_t) i] = jlimit (0, 2, (int) (ns[i] - '0'));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PitchLockProcessor(); }
