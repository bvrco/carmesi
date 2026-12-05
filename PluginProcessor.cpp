#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace cm;
static juce::String u8s(const char* s) { return juce::String::fromUTF8(s); }

juce::AudioProcessorValueTreeState::ParameterLayout CarmesiProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < kNumParams; ++i) {
        const auto& d = paramDef(i);
        const juce::ParameterID pid { d.id, 1 };
        const auto name = u8s(d.name);
        if (d.kind == Kind::Bool)
            layout.add(std::make_unique<juce::AudioParameterBool>(pid, name, d.def > 0.5f));
        else if (d.kind == Kind::Choice)
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, name, juce::StringArray::fromTokens(u8s(d.choices), "|", ""), (int) d.def));
        else {
            const bool freq = juce::String(d.unit) == "Hz";
            juce::NormalisableRange<float> range(d.min, d.max, freq ? 1.0f : (d.max - d.min > 50 ? 1.0f : 0.1f));
            if (freq) range.setSkewForCentre(std::sqrt(d.min * d.max));
            if (i == pRetune) range.setSkewForCentre(60.0f);
            if (i == pRevDecay) range.setSkewForCentre(2.0f);
            const juce::String unit = u8s(d.unit);
            auto attr = juce::AudioParameterFloatAttributes().withLabel(unit)
                .withStringFromValueFunction([unit, freq](float v, int) {
                    if (freq) return v >= 1000 ? juce::String(v / 1000.0f, 1) + " kHz" : juce::String((int) v) + " Hz";
                    const bool whole = unit == "%" || unit == "ms";
                    return juce::String(v, whole ? 0 : 1) + (unit.isEmpty() ? "" : " " + unit);
                })
                .withValueFromStringFunction([](const juce::String& s) { return s.getFloatValue() * (s.containsIgnoreCase("k") ? 1000.0f : 1.0f); });
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, name, range, d.def, attr));
        }
    }
    return layout;
}

CarmesiProcessor::CarmesiProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "CARMESI", createLayout()) {
    for (int i = 0; i < kNumParams; ++i) raw[(size_t) i] = apvts.getRawParameterValue(paramDef(i).id);
}

bool CarmesiProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out == juce::AudioChannelSet::stereo()) return in == juce::AudioChannelSet::mono() || in == out;
    return out == juce::AudioChannelSet::mono() && in == out;
}

void CarmesiProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = sampleRate;
    chain.prepare((float) sampleRate, moduleMask);
    scratch.setSize(2, juce::jmax(samplesPerBlock, 8192));
    reportedLatency = chain.latency(value(pLowLat) > 0.5f);
    pendingLatency = reportedLatency;
    setLatencySamples(reportedLatency);
}

void CarmesiProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), ins = getTotalNumInputChannels(), outs = getTotalNumOutputChannels();
    if (ins == 0 || outs == 0) return;
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = value(i);

    double bpm = 120, ppq = -1;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying()) if (auto p = pos->getPpqPosition()) ppq = juce::jmax(0.0, *p);
        }
    tempo = (float) bpm;

    const int latency = chain.latency(v[pLowLat] > 0.5f);
    if (latency != reportedLatency) { reportedLatency = latency; pendingLatency = latency; triggerAsyncUpdate(); }

    float in = 0, out = 0;
    for (int start = 0; start < total; start += scratch.getNumSamples()) {
        const int n = juce::jmin(total - start, scratch.getNumSamples());
        float* L = scratch.getWritePointer(0); float* R = scratch.getWritePointer(1);
        juce::FloatVectorOperations::copy(L, buffer.getReadPointer(0, start), n);
        juce::FloatVectorOperations::copy(R, buffer.getReadPointer(ins > 1 ? 1 : 0, start), n);
        in = juce::jmax(in, scratch.getMagnitude(0, n) * juce::Decibels::decibelsToGain(v[pInGain]));
        chain.process(L, R, n, v, bpm, ppq < 0 ? -1.0 : ppq + start / currentSampleRate * bpm / 60.0);
        out = juce::jmax(out, scratch.getMagnitude(0, n));
        if (outs > 1) { buffer.copyFrom(0, start, L, n); buffer.copyFrom(1, start, R, n); }
        else { auto* d = buffer.getWritePointer(0, start); for (int i = 0; i < n; ++i) d[i] = 0.5f * (L[i] + R[i]); }
    }
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, total);
    inPeak = juce::jmax(inPeak.load(), in); outPeak = juce::jmax(outPeak.load(), out);
    pitchMidi = chain.voice.detectedMidi; targetNote = chain.voice.targetMidi;
    gainReduction = chain.dyn.reduction; essReduction = chain.dyn.deessReduction;
}

void CarmesiProcessor::setValue(int id, float plain) {
    if (auto* p = apvts.getParameter(paramDef(id).id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        p->endChangeGesture();
    }
}

// Estos ajustes dependen de la sesión, así que un preset no los cambia.
bool CarmesiProcessor::presetKeeps(int id) {
    return id == pPower || id == pInGain || id == pOutGain || id == pKey || id == pScale || id == pLowLat;
}

void CarmesiProcessor::applyValueString(const juce::String& text) {
    for (const auto& item : juce::StringArray::fromTokens(text, ";", "")) {
        const auto id = item.upToFirstOccurrenceOf("=", false, false).trim();
        for (int i = 0; i < kNumParams; ++i)
            if (id == paramDef(i).id) { setValue(i, item.fromFirstOccurrenceOf("=", false, false).getFloatValue()); break; }
    }
}

juce::File CarmesiProcessor::userPresetDirectory() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Carmesi").getChildFile("Presets");
}

std::vector<CarmesiProcessor::PresetRef> CarmesiProcessor::listPresets() const {
    std::vector<PresetRef> list;
    for (int i = 0; i < kNumFactoryPresets; ++i) list.push_back({ u8s(factoryPresets[i].folder), u8s(factoryPresets[i].name), i, {} });
    const auto root = userPresetDirectory();
    auto files = root.findChildFiles(juce::File::findFiles, true, "*.carmesi");
    files.sort();
    for (const auto& f : files)
        list.push_back({ f.getParentDirectory() == root ? juce::String("Mis presets") : f.getParentDirectory().getFileName(), f.getFileNameWithoutExtension(), -1, f });
    return list;
}

void CarmesiProcessor::loadPreset(const PresetRef& ref) {
    std::unique_ptr<juce::XmlElement> xml;
    if (ref.factory < 0) {
        xml = juce::parseXML(ref.file);
        if (xml == nullptr || !xml->hasTagName("CarmesiPreset")) return;
    }
    for (int i = 0; i < kNumParams; ++i) if (!presetKeeps(i)) setValue(i, paramDef(i).def);
    if (ref.factory >= 0) applyValueString(u8s(factoryPresets[ref.factory].values));
    else for (int i = 0; i < kNumParams; ++i)
        if (!presetKeeps(i) && xml->hasAttribute(paramDef(i).id)) setValue(i, (float) xml->getDoubleAttribute(paramDef(i).id));
    apvts.state.setProperty("preset", ref.folder + " / " + ref.name, nullptr);
}

void CarmesiProcessor::stepPreset(int delta) {
    const auto list = listPresets();
    const int n = (int) list.size();
    int current = -1;
    for (int i = 0; i < n; ++i) if (list[(size_t) i].folder + " / " + list[(size_t) i].name == presetLabel()) current = i;
    loadPreset(list[(size_t) (current < 0 ? (delta > 0 ? 0 : n - 1) : (current + delta + n) % n)]);
}

bool CarmesiProcessor::saveUserPreset(const juce::String& folder, const juce::String& name) {
    const auto safeName = juce::File::createLegalFileName(name.trim()), safeFolder = juce::File::createLegalFileName(folder.trim());
    if (safeName.isEmpty() || safeName.startsWith(".") || safeFolder.startsWith(".")) return false;
    auto dir = userPresetDirectory();
    if (safeFolder.isNotEmpty()) dir = dir.getChildFile(safeFolder);
    if (!dir.createDirectory()) return false;
    juce::XmlElement xml("CarmesiPreset");
    for (int i = 0; i < kNumParams; ++i) if (!presetKeeps(i)) xml.setAttribute(paramDef(i).id, (double) value(i));
    if (!xml.writeTo(dir.getChildFile(safeName + ".carmesi"))) return false;
    apvts.state.setProperty("preset", (safeFolder.isEmpty() ? juce::String("Mis presets") : safeFolder) + " / " + safeName, nullptr);
    return true;
}

void CarmesiProcessor::applyRecipe(int index) {
    for (int i : { pFxFilter, pFormant, pFormMove, pFormRate, pSat, pCrush, pChorus, pFlanger, pDoubler, pPan, pPanRate, pEcho, pEchoRate }) setValue(i, paramDef(i).def);
    setValue(pFxOn, 1);
    applyValueString(u8s(fxRecipes[index].values));
}

void CarmesiProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, dest);
}
void CarmesiProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* CarmesiProcessor::createEditor() { return new CarmesiEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CarmesiProcessor(); }
