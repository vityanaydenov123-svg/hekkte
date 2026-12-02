#include "PluginProcessor.h"
#include "PluginEditor.h"

KhxProcessor::KhxProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    engine.prepare(44100.f);
}

void KhxProcessor::prepareToPlay(double sr, int) {
    rate = sr; collector.reset(sr);
    juce::String saved;
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        engine.prepare((float)sr);
        khx::Patch p; engine.setPatch(p, 1.f);
        lastIndex = -2; saved = uiJson;
    }
    if (saved.isNotEmpty()) setUiState(saved);
}

void KhxProcessor::setUiState(const juce::String& json) {
    auto v = juce::JSON::parse(json);
    if (!v.isObject()) return;
    khx::Patch p; auto pv = v.getProperty("p", {});
    for (int i = 0; i < khx::NP; i++) if (pv.hasProperty(khx::KEYS[i])) p.p[i] = (float)(double)pv[khx::KEYS[i]];
    p.a = (int)v.getProperty("a", 0); p.b = (int)v.getProperty("b", 0); p.f = (int)v.getProperty("f", 0);
    p.l = (int)v.getProperty("l", 1); p.d = (int)v.getProperty("d", 0);
    const int idx = (int)v.getProperty("i", -1);
    p.type = 0;
    if (idx >= 0) p.type = (int)v.getProperty("t", 0);
    float tr = trim;
    if (idx != lastIndex) {                       // level-match only when a different preset is picked
        tr = idx >= 0 ? khx::Engine::measureTrim(p, (float)rate) : 1.f;
        lastIndex = idx;
    }
    const juce::SpinLock::ScopedLockType sl(lock);
    trim = tr; uiJson = json; engine.setPatch(p, tr);
}

juce::String KhxProcessor::getUiState() const { const juce::SpinLock::ScopedLockType sl(lock); return uiJson; }

void KhxProcessor::uiNote(int note, float vel, bool on) {
    auto m = on ? juce::MidiMessage::noteOn(1, note, juce::jlimit(0.f, 1.f, vel)) : juce::MidiMessage::noteOff(1, note);
    m.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
    collector.addMessageToQueue(m);
}

void KhxProcessor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    buf.clear();
    collector.removeNextBlockOfMessages(midi, n);
    float* L = buf.getWritePointer(0); float* R = buf.getNumChannels() > 1 ? buf.getWritePointer(1) : buf.getWritePointer(0);
    const juce::SpinLock::ScopedLockType sl(lock);
    int pos = 0;
    for (const auto meta : midi) {
        const int at = juce::jlimit(pos, n, meta.samplePosition);
        if (at > pos) { engine.render(L + pos, R + pos, at - pos); pos = at; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allOff();
    }
    if (pos < n) engine.render(L + pos, R + pos, n - pos);
}

void KhxProcessor::getStateInformation(juce::MemoryBlock& d) {
    const auto s = getUiState(); d.append(s.toRawUTF8(), s.getNumBytesAsUTF8());
}
void KhxProcessor::setStateInformation(const void* d, int n) {
    const auto s = juce::String::fromUTF8((const char*)d, n);
    { const juce::SpinLock::ScopedLockType sl(lock); uiJson = s; }
    setUiState(s);
}

juce::AudioProcessorEditor* KhxProcessor::createEditor() { return new KhxEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KhxProcessor(); }
