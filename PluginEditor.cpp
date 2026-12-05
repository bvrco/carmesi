#include "PluginEditor.h"

using namespace cm;
using APVTS = juce::AudioProcessorValueTreeState;
static juce::String u8s(const char* s) { return juce::String::fromUTF8(s); }
static juce::String upper(const juce::String& s) {
    return s.toUpperCase().replace(u8s("á"), u8s("Á")).replace(u8s("é"), u8s("É")).replace(u8s("í"), u8s("Í")).replace(u8s("ó"), u8s("Ó")).replace(u8s("ú"), u8s("Ú"));
}
static juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }

CarmesiLook::CarmesiLook() {
    setColour(juce::ResizableWindow::backgroundColourId, ui::bg);
    setColour(juce::ComboBox::backgroundColourId, ui::bg);
    setColour(juce::ComboBox::outlineColourId, ui::line);
    setColour(juce::ComboBox::textColourId, ui::text);
    setColour(juce::ComboBox::arrowColourId, ui::red);
    setColour(juce::PopupMenu::backgroundColourId, ui::card);
    setColour(juce::PopupMenu::textColourId, ui::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, ui::red);
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::TextButton::buttonColourId, ui::bg);
    setColour(juce::TextButton::buttonOnColourId, ui::red);
    setColour(juce::TextButton::textColourOffId, ui::muted);
    setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    setColour(juce::Slider::textBoxTextColourId, ui::text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxHighlightColourId, ui::redDark);
    setColour(juce::AlertWindow::backgroundColourId, ui::card);
    setColour(juce::AlertWindow::textColourId, ui::text);
    setColour(juce::AlertWindow::outlineColourId, ui::red);
    setColour(juce::TextEditor::backgroundColourId, ui::bg);
    setColour(juce::TextEditor::textColourId, ui::text);
}

void CarmesiLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) {
    auto area = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(3);
    const float r = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f, angle = start + pos * (end - start);
    const auto c = area.getCentre();
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float zero = bipolar ? start + (float) s.valueToProportionOfLength(0.0) * (end - start) : start;
    juce::Path track, arc;
    track.addCentredArc(c.x, c.y, r - 2, r - 2, 0, start, end, true);
    arc.addCentredArc(c.x, c.y, r - 2, r - 2, 0, juce::jmin(zero, angle), juce::jmax(zero, angle), true);
    const juce::PathStrokeType stroke(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour(ui::line); g.strokePath(track, stroke);
    g.setColour(s.isEnabled() ? ui::red : ui::muted); g.strokePath(arc, stroke);
    const float inner = r - 8;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2f2f37), c.x, c.y - inner, juce::Colour(0xff0e0e11), c.x, c.y + inner, false));
    g.fillEllipse(c.x - inner, c.y - inner, inner * 2, inner * 2);
    g.setColour(juce::Colour(0xff3a3a44)); g.drawEllipse(c.x - inner, c.y - inner, inner * 2, inner * 2, 1);
    juce::Path pointer; pointer.addRoundedRectangle(-1.5f, -inner + 3, 3.0f, inner * 0.45f, 1.5f);
    g.setColour(ui::text); g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(c.x, c.y));
}

void CarmesiLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    auto fill = b.getToggleState() ? ui::red : ui::bg;
    if (over) fill = fill.brighter(0.08f);
    if (down) fill = fill.darker(0.2f);
    g.setColour(fill); g.fillRoundedRectangle(r, 5);
    g.setColour(b.getToggleState() ? ui::redHot : ui::line); g.drawRoundedRectangle(r, 5, 1);
}
juce::Font CarmesiLook::getTextButtonFont(juce::TextButton&, int h) { return font(juce::jmin(13.0f, (float) h * 0.55f), true); }
juce::Font CarmesiLook::getComboBoxFont(juce::ComboBox&) { return font(14.0f); }

//==============================================================================
// Un control ligado a un parámetro: perilla, menú, interruptor o botonera.
class Control : public juce::Component {
public:
    enum Type { Knob, Menu, Toggle, Segments };
    Control(CarmesiProcessor& p, int paramId, Type t) : proc(p), id(paramId), type(t) {
        const auto& d = paramDef(id);
        auto* param = proc.apvts.getParameter(d.id);
        title = u8s(d.name);
        if (type == Knob) {
            slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 18);
            slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            slider.setColour(juce::Slider::textBoxTextColourId, ui::text);
            addAndMakeVisible(slider);
            sliderAttach = std::make_unique<APVTS::SliderAttachment>(proc.apvts, d.id, slider);
            slider.setDoubleClickReturnValue(true, d.def);
        } else if (type == Menu) {
            combo.addItemList(juce::StringArray::fromTokens(u8s(d.choices), "|", ""), 1);
            addAndMakeVisible(combo);
            comboAttach = std::make_unique<APVTS::ComboBoxAttachment>(proc.apvts, d.id, combo);
        } else if (type == Toggle) {
            button.setButtonText(upper(title)); button.setClickingTogglesState(true);
            addAndMakeVisible(button);
            buttonAttach = std::make_unique<APVTS::ButtonAttachment>(proc.apvts, d.id, button);
        } else {
            const auto names = juce::StringArray::fromTokens(u8s(d.choices), "|", "");
            for (int i = 0; i < names.size(); ++i) {
                auto* b = segments.add(new juce::TextButton(names[i]));
                b->onClick = [this, i] { segAttach->setValueAsCompleteGesture((float) i); };
                addAndMakeVisible(b);
            }
            segAttach = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
                for (int i = 0; i < segments.size(); ++i) segments[i]->setToggleState(i == juce::roundToInt(v), juce::dontSendNotification);
            });
            segAttach->sendInitialUpdate();
        }
    }
    void paint(juce::Graphics& g) override {
        if (type == Toggle) return;
        g.setColour(ui::muted); g.setFont(font(11.5f, true));
        g.drawText(upper(title), 0, 0, getWidth(), 15, type == Knob ? juce::Justification::centred : juce::Justification::centredLeft);
    }
    void resized() override {
        auto r = getLocalBounds();
        if (type == Toggle) { button.setBounds(r.withTrimmedTop(15).withHeight(28)); return; }
        r.removeFromTop(16);
        if (type == Knob) slider.setBounds(r);
        else if (type == Menu) combo.setBounds(r.withHeight(28));
        else {
            const int n = segments.size(); r = r.withHeight(30);
            for (int i = 0; i < n; ++i) segments[i]->setBounds(r.getX() + i * r.getWidth() / n + 1, r.getY(), r.getWidth() / n - 2, r.getHeight());
        }
    }
    CarmesiProcessor& proc; const int id; const Type type;
private:
    juce::String title;
    juce::Slider slider; juce::ComboBox combo; juce::TextButton button; juce::OwnedArray<juce::TextButton> segments;
    std::unique_ptr<APVTS::SliderAttachment> sliderAttach;
    std::unique_ptr<APVTS::ComboBoxAttachment> comboAttach;
    std::unique_ptr<APVTS::ButtonAttachment> buttonAttach;
    std::unique_ptr<juce::ParameterAttachment> segAttach;
};

//==============================================================================
struct SectionSpec { const char* title; int row; float weight; std::vector<std::pair<int, Control::Type>> controls; };
struct ModuleSpec { int bit; const char* name; const char* subtitle; int enable; std::vector<SectionSpec> sections; };

// Orden de la cadena de señal.
static std::vector<ModuleSpec> moduleSpecs() {
    constexpr auto K = Control::Knob; constexpr auto M = Control::Menu; constexpr auto T = Control::Toggle; constexpr auto S = Control::Segments;
    return {
     { mTune, "TUNE", "Afinación y armonías", pTuneOn, {
        { "AFINACIÓN", 0, 1.0f, { { pTuneMode, S }, { pKey, M }, { pScale, M } } },
        { "CORRECCIÓN", 0, 1.5f, { { pRetune, K }, { pHumanize, K }, { pFlex, K }, { pVibrato, K } } },
        { "HARMONY", 1, 1.0f, { { pHarmOn, T }, { pHarm1, M }, { pHarm2, M }, { pHarmLevel, K }, { pHarmWidth, K } } } } },
     { mPre, "PREAMP", "Color y calor", pPreOn, {
        { "MODELO", 0, 1.0f, { { pPreModel, S } } },
        { "SATURACIÓN", 1, 1.0f, { { pPreDrive, K }, { pPreMix, K }, { pPreOut, K } } } } },
     { mEq, "EQ", "6 controles de voz", pEqOn, {
        { "BANDAS", 0, 1.0f, { { pEqSub, K }, { pEq40, K }, { pEq160, K }, { pEq650, K }, { pEq2k5, K }, { pEqTrim, K } } },
        { "FILTROS", 1, 1.0f, { { pLowCut, K }, { pHiCut, K } } } } },
     { mDyn, "DYNAMICS", "Compresión y control", pDynOn, {
        { "COMPRESOR", 0, 1.0f, { { pDynChar, S }, { pComp, K }, { pTape, K }, { pColor, K } } },
        { "DE-ESSER", 1, 2.0f, { { pDeEss, K }, { pDeEssFreq, K } } },
        { "GATE", 1, 1.0f, { { pGate, K } } } } },
     { mAir, "AIR", "Brillo y aire", pAirOn, {
        { "BANDA", 0, 1.0f, { { pAirFreq, S } } },
        { "CANTIDAD", 1, 1.0f, { { pAirGain, K } } } } },
     { mFx, "FX", "Efectos creativos", pFxOn, {
        { "TONO", 0, 1.1f, { { pFxFilter, M }, { pSat, K }, { pCrush, K } } },
        { "FORMANTE", 0, 1.0f, { { pFormRate, M }, { pFormant, K }, { pFormMove, K } } },
        { "MODULACIÓN", 1, 1.7f, { { pPanRate, M }, { pChorus, K }, { pFlanger, K }, { pDoubler, K }, { pPan, K } } },
        { "ECO FX", 1, 0.6f, { { pEchoRate, M }, { pEcho, K } } } } },
     { mSpace, "SPACE", "Reverb y delay", pRevOn, {
        { "REVERB", 0, 1.0f, { { pRevType, S }, { pRevOn, T }, { pRevMix, K }, { pRevDecay, K }, { pRevPre, K }, { pRevTone, K } } },
        { "DELAY", 1, 3.4f, { { pDlyOn, T }, { pDlyPing, T }, { pDlyType, M }, { pDlyRate, M }, { pDlyFb, K }, { pDlyMix, K } } },
        { "DUCKING", 1, 0.8f, { { pDuck, K } } } } },
    };
}

class SectionCard : public juce::Component {
public:
    SectionCard(CarmesiProcessor& p, const SectionSpec& s) : title(u8s(s.title)), row(s.row), weight(s.weight) {
        for (auto& c : s.controls) addAndMakeVisible(controls.add(new Control(p, c.first, c.second)));
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(ui::card); g.fillRoundedRectangle(r, 8);
        g.setColour(ui::line); g.drawRoundedRectangle(r, 8, 1);
        g.setColour(ui::red); g.fillRoundedRectangle(12, 12, 3, 13, 1.5f);
        g.setColour(ui::text); g.setFont(font(13.0f, true)); g.drawText(title, 22, 10, getWidth() - 30, 17, juce::Justification::centredLeft);
    }
    // Distribución fija: botoneras arriba, menús e interruptores a la izquierda o arriba, perillas centradas.
    void resized() override {
        auto r = getLocalBounds().reduced(12, 8); r.removeFromTop(26);
        juce::Array<Control*> seg, minor, knobs;
        for (auto* c : controls) (c->type == Control::Segments ? seg : c->type == Control::Knob ? knobs : minor).add(c);
        for (auto* c : seg) { c->setBounds(r.removeFromTop(50)); r.removeFromTop(2); }
        if (!minor.isEmpty()) {
            if (knobs.isEmpty() || r.getHeight() > 150) {
                auto line = r.removeFromTop(48); const int w = juce::jmin(220, line.getWidth() / minor.size());
                for (auto* c : minor) c->setBounds(line.removeFromLeft(w).reduced(4, 0));
            } else {
                const int n = minor.size(); const bool two = n > 2;
                auto side = r.removeFromLeft(two ? 260 : 130);
                const int rows = two ? 2 : n;
                const int top = side.getY() + juce::jmax(0, (side.getHeight() - rows * 54) / 2);
                for (int i = 0; i < n; ++i) {
                    int col = two ? i % 2 : 0, line = two ? i / 2 : i;
                    if (n == 3) { col = i == 0 ? 0 : 1; line = i == 2 ? 1 : 0; }
                    minor[i]->setBounds(side.getX() + col * 130, top + line * 54, 122, 48);
                }
            }
        }
        if (knobs.isEmpty()) return;
        const int cell = juce::jmin(112, r.getWidth() / knobs.size()), h = juce::jmin(118, r.getHeight());
        auto line = r.withSizeKeepingCentre(cell * knobs.size(), h);
        for (auto* c : knobs) c->setBounds(line.removeFromLeft(cell).reduced(2, 0));
    }
    bool needsTallRow() const {
        bool s = false, k = false;
        for (auto* c : controls) { s |= c->type == Control::Segments; k |= c->type == Control::Knob; }
        return s && k;
    }
    juce::String title; const int row; const float weight;
    juce::OwnedArray<Control> controls;
};

//==============================================================================
class Display : public juce::Component {
public:
    Display(CarmesiProcessor& p, int moduleBit) : proc(p), bit(moduleBit) {}
    void tick() {
        if (bit == mTune) { history[(size_t) head] = proc.pitchMidi.load(); targets[(size_t) head] = (float) proc.targetNote.load(); head = (head + 1) % (int) history.size(); }
        repaint();
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff17080b), 0, 0, juce::Colour(0xff060607), 0, r.getBottom(), false));
        g.fillRoundedRectangle(r, 8);
        g.setColour(ui::redDark); g.drawRoundedRectangle(r, 8, 1);
        auto a = r.reduced(16, 14);
        if (bit == mTune) pitch(g, a); else if (bit == mEq || bit == mAir) curve(g, a); else if (bit == mPre) transfer(g, a);
        else if (bit == mDyn) reduction(g, a); else if (bit == mFx) effects(g, a); else space(g, a);
    }
private:
    float v(int id) const { return proc.value(id); }
    void caption(juce::Graphics& g, juce::Rectangle<float> a, const juce::String& s) { g.setColour(ui::muted); g.setFont(font(12.0f, true)); g.drawText(s, a, juce::Justification::topLeft); }
    static juce::String noteName(int m) { static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return m < 0 ? juce::String("--") : juce::String(n[m % 12]) + juce::String(m / 12 - 1); }
    void pitch(juce::Graphics& g, juce::Rectangle<float> a) {
        const float midi = proc.pitchMidi.load(); const int target = proc.targetNote.load();
        auto left = a.removeFromLeft(210);
        caption(g, left, "NOTA OBJETIVO");
        g.setColour(ui::text); g.setFont(font(64.0f, true)); g.drawText(noteName(target), left.withTrimmedTop(12).withHeight(80), juce::Justification::centredLeft);
        auto bar = left.withTrimmedTop(104).withHeight(8).withWidth(180);
        g.setColour(ui::line); g.fillRoundedRectangle(bar, 4);
        g.setColour(ui::muted); g.fillRect(bar.getCentreX() - 0.5f, bar.getY() - 4, 1.0f, 16.0f);
        const float cents = (midi >= 0 && target >= 0) ? juce::jlimit(-50.0f, 50.0f, (midi - (float) target) * 100) : 0;
        g.setColour(ui::red); g.fillEllipse(bar.getCentreX() + cents / 50 * bar.getWidth() * 0.5f - 6, bar.getY() - 2, 12, 12);
        g.setColour(ui::muted); g.setFont(font(12.0f)); g.drawText(midi >= 0 ? juce::String(juce::roundToInt(cents)) + " cents (entrada)" : "esperando voz", bar.translated(0, 14).withHeight(16), juce::Justification::centredLeft);
        caption(g, a, "TONO EN TIEMPO REAL  (gris: entrada, rojo: objetivo)");
        auto plot = a.withTrimmedTop(20);
        float centre = 60; for (int i = 1; i <= (int) history.size(); ++i) { const float t = targets[(size_t) ((head - i + (int) history.size()) % (int) history.size())]; if (t > 0) { centre = t; break; } }
        auto y = [&](float m) { return plot.getCentreY() - (m - centre) / 12.0f * plot.getHeight(); };
        g.setColour(ui::line.withAlpha(0.6f)); for (int s = -6; s <= 6; ++s) g.drawHorizontalLine((int) y(centre + (float) s), plot.getX(), plot.getRight());
        for (int pass = 0; pass < 2; ++pass) {
            const auto& data = pass ? targets : history; juce::Path p; bool pen = false;
            for (int i = 0; i < (int) data.size(); ++i) {
                const float m = data[(size_t) ((head + i) % (int) data.size())]; const float x = plot.getX() + plot.getWidth() * (float) i / (float) (data.size() - 1);
                if (m <= 0 || std::fabs(m - centre) > 6) { pen = false; continue; }
                if (pen) p.lineTo(x, y(m)); else p.startNewSubPath(x, y(m)); pen = true;
            }
            g.setColour(pass ? ui::red : ui::muted); g.strokePath(p, juce::PathStrokeType(pass ? 2.5f : 1.5f));
        }
    }
    void curve(juce::Graphics& g, juce::Rectangle<float> a) {
        const float sr = (float) proc.currentSampleRate;
        float values[kNumParams]; for (int i = 0; i < kNumParams; ++i) values[i] = v(i);
        Biquad eq[kEqBands], air; designEq(eq, values, sr);
        designAir(air, (int) v(pAirFreq), v(pAirOn) > 0.5f ? v(pAirGain) : 0.0f, sr);
        caption(g, a, bit == mEq ? "RESPUESTA DEL EQ + AIR" : "RESPUESTA DE AIR");
        auto plot = a.withTrimmedTop(18).withTrimmedBottom(14);
        auto xOf = [&](float f) { return plot.getX() + plot.getWidth() * std::log(f / 20.0f) / std::log(1000.0f); };
        auto yOf = [&](float db) { return plot.getCentreY() - juce::jlimit(-18.0f, 18.0f, db) / 36.0f * plot.getHeight(); };
        g.setFont(font(10.5f));
        for (float f : { 40.0f, 160.0f, 650.0f, 2500.0f, 10000.0f }) { g.setColour(ui::line); g.drawVerticalLine((int) xOf(f), plot.getY(), plot.getBottom()); g.setColour(ui::muted); g.drawText(f < 1000 ? juce::String((int) f) : juce::String(f / 1000, f == 2500.0f ? 1 : 0) + "k", (int) xOf(f) - 20, (int) plot.getBottom() + 1, 40, 13, juce::Justification::centred); }
        for (float db : { -12.0f, 0.0f, 12.0f }) { g.setColour(db == 0 ? ui::muted.withAlpha(0.5f) : ui::line); g.drawHorizontalLine((int) yOf(db), plot.getX(), plot.getRight()); }
        juce::Path p;
        for (int i = 0; i <= 300; ++i) {
            const float f = 20.0f * std::pow(1000.0f, (float) i / 300.0f), fq = juce::jmin(f, sr * 0.49f);
            float mag = air.magnitude(fq, sr);
            if (bit == mEq && v(pEqOn) > 0.5f) { for (auto& b : eq) mag *= b.magnitude(fq, sr); mag *= dbToGain(v(pEqTrim)); }
            if (i) p.lineTo(xOf(f), yOf(gainToDb(mag))); else p.startNewSubPath(xOf(f), yOf(gainToDb(mag)));
        }
        juce::Path fill(p); fill.lineTo(plot.getRight(), yOf(0)); fill.lineTo(plot.getX(), yOf(0)); fill.closeSubPath();
        g.setColour(ui::red.withAlpha(0.18f)); g.fillPath(fill);
        g.setColour(ui::redHot); g.strokePath(p, juce::PathStrokeType(2.2f));
    }
    void transfer(juce::Graphics& g, juce::Rectangle<float> a) {
        static const float bias[] = { 0.22f, 0.12f, 0.03f, 0.35f, 0.08f, 0.06f }, gain[] = { 14, 18, 10, 20, 24, 16 };
        static const char* info[] = { "Cálido y redondo, agudos suaves", "Cuerpo y presencia de mesa clásica", "Limpio, abierto y transparente", "Armónicos pares, carácter denso", "Agresivo, medios al frente", "Moderno, brillante y definido" };
        const int m = juce::jlimit(0, 5, (int) v(pPreModel)); const float dv = v(pPreDrive) * 0.01f, k = dbToGain(dv * gain[m]), b = bias[m] * (0.3f + dv);
        caption(g, a, u8s("CURVA DE SATURACIÓN"));
        g.setColour(ui::text); g.setFont(font(26.0f, true)); g.drawText(juce::StringArray::fromTokens(u8s(paramDef(pPreModel).choices), "|", "")[m], a.withTrimmedTop(34).withHeight(34), juce::Justification::topLeft);
        g.setColour(ui::muted); g.setFont(font(14.0f)); g.drawText(u8s(info[m]), a.withTrimmedTop(74).withHeight(22), juce::Justification::topLeft);
        auto plot = a.removeFromRight(a.getWidth() * 0.45f);
        g.setColour(ui::line); g.drawRect(plot); g.drawLine(plot.getX(), plot.getBottom(), plot.getRight(), plot.getY());
        juce::Path p;
        for (int i = 0; i <= 120; ++i) {
            const float x = -1 + (float) i / 60.0f, y = (std::tanh(x * k + b) - std::tanh(b)) / (std::tanh(k + std::fabs(b)) + std::fabs(std::tanh(b)));
            const float px = plot.getX() + plot.getWidth() * (float) i / 120.0f, py = plot.getCentreY() - juce::jlimit(-1.0f, 1.0f, y) * plot.getHeight() * 0.48f;
            if (i) p.lineTo(px, py); else p.startNewSubPath(px, py);
        }
        g.setColour(ui::redHot); g.strokePath(p, juce::PathStrokeType(2.5f));
    }
    void reduction(juce::Graphics& g, juce::Rectangle<float> a) {
        caption(g, a, u8s("REDUCCIÓN DE GANANCIA"));
        compSm = juce::jmax(proc.gainReduction.load(), compSm * 0.85f); essSm = juce::jmax(proc.essReduction.load(), essSm * 0.85f);
        const std::pair<const char*, float> rows[] = { { "Compresor", compSm }, { "De-esser", essSm } };
        for (int i = 0; i < 2; ++i) {
            auto row = juce::Rectangle<float>(a.getX(), a.getY() + 40 + (float) i * 52, a.getWidth(), 22);
            g.setColour(ui::text); g.setFont(font(14.0f, true)); g.drawText(rows[i].first, row.removeFromLeft(110), juce::Justification::centredLeft);
            g.setColour(ui::muted); g.drawText("-" + juce::String(rows[i].second, 1) + " dB", row.removeFromRight(76), juce::Justification::centredRight);
            g.setColour(ui::line); g.fillRoundedRectangle(row, 4);
            g.setColour(ui::red); g.fillRoundedRectangle(row.withWidth(row.getWidth() * juce::jlimit(0.0f, 1.0f, rows[i].second / 24.0f)), 4);
        }
    }
    void effects(juce::Graphics& g, juce::Rectangle<float> a) {
        caption(g, a, "EFECTOS ACTIVOS");
        const std::pair<const char*, float> list[] = { { "Filtro", v(pFxFilter) > 0 ? 1.0f : 0.0f }, { "Sat", v(pSat) / 100 }, { "Crush", v(pCrush) / 100 },
            { "Formante", std::fabs(v(pFormant)) / 12 }, { "Move", v(pFormMove) / 12 }, { "Chorus", v(pChorus) / 100 }, { "Flanger", v(pFlanger) / 100 },
            { "Doubler", v(pDoubler) / 100 }, { "Autopan", v(pPan) / 100 }, { "Eco", v(pEcho) / 100 } };
        auto plot = a.withTrimmedTop(24); const float w = plot.getWidth() / 10;
        for (int i = 0; i < 10; ++i) {
            auto col = juce::Rectangle<float>(plot.getX() + (float) i * w, plot.getY(), w, plot.getHeight()).reduced(10, 0);
            auto label = col.removeFromBottom(18);
            g.setColour(ui::line.withAlpha(0.5f)); g.fillRoundedRectangle(col, 4);
            g.setColour(v(pFxOn) > 0.5f ? ui::red : ui::muted); g.fillRoundedRectangle(col.withTrimmedTop(col.getHeight() * (1 - juce::jlimit(0.0f, 1.0f, list[i].second))), 4);
            g.setColour(ui::muted); g.setFont(font(11.0f)); g.drawText(list[i].first, label.expanded(8, 0), juce::Justification::centred);
        }
    }
    void space(juce::Graphics& g, juce::Rectangle<float> a) {
        const float bpm = proc.tempo.load();
        caption(g, a, "COLA Y REPETICIONES  (" + juce::String(juce::roundToInt(bpm)) + " BPM)");
        auto plot = a.withTrimmedTop(22);
        constexpr float span = 5.0f;
        if (v(pRevOn) > 0.5f) {
            juce::Path p; const float pre = v(pRevPre) * 0.001f, level = 0.25f + 0.75f * v(pRevMix) / 100;
            p.startNewSubPath(plot.getX() + plot.getWidth() * pre / span, plot.getBottom());
            for (float t = pre; t <= span; t += 0.05f) p.lineTo(plot.getX() + plot.getWidth() * t / span, plot.getBottom() - plot.getHeight() * level * std::pow(10.0f, -(t - pre) / v(pRevDecay)));
            p.lineTo(plot.getRight(), plot.getBottom()); p.closeSubPath();
            g.setColour(ui::redDark.withAlpha(0.75f)); g.fillPath(p);
        }
        if (v(pDlyOn) > 0.5f) {
            const float step = divisionSeconds((int) v(pDlyRate), bpm); float level = 0.25f + 0.75f * v(pDlyMix) / 100; int n = 0;
            for (float t = step; t < span && level > 0.02f; t += step, level *= v(pDlyFb) / 100, ++n) {
                g.setColour(v(pDlyPing) > 0.5f && (n & 1) ? ui::text : ui::redHot);
                g.fillRoundedRectangle(plot.getX() + plot.getWidth() * t / span - 2, plot.getBottom() - plot.getHeight() * level, 4, plot.getHeight() * level, 2);
            }
        }
        g.setColour(ui::muted); g.drawHorizontalLine((int) plot.getBottom(), plot.getX(), plot.getRight());
    }
    CarmesiProcessor& proc; const int bit;
    std::array<float, 150> history {}, targets {}; int head = 0; float compSm = 0, essSm = 0;
};

//==============================================================================
class ModulePage : public juce::Component {
public:
    ModulePage(CarmesiProcessor& p, const ModuleSpec& s) : display(p, s.bit), proc(p), bit(s.bit) {
        addAndMakeVisible(display);
        for (auto& sec : s.sections) addAndMakeVisible(cards.add(new SectionCard(p, sec)));
        if (bit == mFx) {
            addAndMakeVisible(recipes); recipes.setButtonText("RECETAS");
            recipes.setToggleState(true, juce::dontSendNotification);
            recipes.onClick = [this] {
                juce::Component::SafePointer<ModulePage> self(this);
                juce::PopupMenu m; for (int i = 0; i < (int) std::size(fxRecipes); ++i) m.addItem(i + 1, u8s(fxRecipes[i].name));
                m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(recipes).withParentComponent(getParentComponent()),
                    [self](int r) { if (self.getComponent() != nullptr && r > 0) self.getComponent()->proc.applyRecipe(r - 1); });
            };
        }
    }
    void resized() override {
        auto r = getLocalBounds();
        display.setBounds(r.removeFromTop(164)); r.removeFromTop(10);
        if (bit == mFx) recipes.setBounds(display.getRight() - 130, 10, 116, 28);
        bool tall = false;
        for (auto* c : cards) tall |= c->row == 0 && c->needsTallRow();
        const int rowH[] = { tall ? 224 : (r.getHeight() - 10) / 2, r.getHeight() - 10 - (tall ? 224 : (r.getHeight() - 10) / 2) };
        for (int row = 0; row < 2; ++row) {
            auto line = r.removeFromTop(rowH[row]); r.removeFromTop(10);
            float total = 0; int count = 0; for (auto* c : cards) if (c->row == row) { total += c->weight; ++count; }
            const float space = (float) (line.getWidth() - 10 * (count - 1)); int done = 0;
            for (auto* c : cards) if (c->row == row) {
                c->setBounds(++done == count ? line : line.removeFromLeft(juce::roundToInt(space * c->weight / total)));
                if (done < count) line.removeFromLeft(10);
            }
        }
    }
    Display display;
private:
    CarmesiProcessor& proc; const int bit;
    juce::OwnedArray<SectionCard> cards;
    juce::TextButton recipes;
};

//==============================================================================
class Meter : public juce::Component {
public:
    explicit Meter(std::atomic<float>& s) : source(s) {}
    void tick() { level = juce::jmax(source.exchange(0.0f), level * 0.86f); if (level >= 1.0f) clip = 45; else if (clip > 0) --clip; repaint(); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        auto readout = r.removeFromBottom(18);
        auto bar = r.withSizeKeepingCentre(14, r.getHeight());
        g.setColour(ui::bg); g.fillRoundedRectangle(bar, 4);
        const float db = gainToDb(level), n = juce::jlimit(0.0f, 1.0f, (db + 60) / 60);
        g.setGradientFill(juce::ColourGradient(ui::redHot, 0, bar.getY(), ui::redDark, 0, bar.getBottom(), false));
        g.fillRoundedRectangle(bar.withTrimmedTop(bar.getHeight() * (1 - n)), 4);
        g.setColour(ui::bg); for (float y = bar.getY() + 6; y < bar.getBottom(); y += 6) g.fillRect(bar.getX(), y, bar.getWidth(), 1.0f);
        if (clip > 0) { g.setColour(juce::Colours::white); g.fillRect(bar.withHeight(5)); }
        g.setColour(ui::muted); g.setFont(font(11.5f)); g.drawText(db <= -59 ? juce::String("-inf") : juce::String(db, 1), readout, juce::Justification::centred);
    }
private:
    std::atomic<float>& source; float level = 0; int clip = 0;
};

class NavTile : public juce::Component {
public:
    NavTile(CarmesiProcessor& p, const ModuleSpec& s, int number) : name(u8s(s.name)), sub(u8s(s.subtitle)), index(number) {
        led.setClickingTogglesState(true); addAndMakeVisible(led);
        attach = std::make_unique<APVTS::ButtonAttachment>(p.apvts, paramDef(s.enable).id, led);
        led.onStateChange = [this] { led.setButtonText(led.getToggleState() ? "ON" : "OFF"); repaint(); };
        led.onStateChange();
    }
    std::function<void()> onSelect;
    bool active = false;
    void mouseUp(const juce::MouseEvent& e) override { if (contains(e.getPosition()) && onSelect) onSelect(); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(active ? juce::Colour(0xff2a0b11) : ui::panel); g.fillRoundedRectangle(r, 7);
        g.setColour(active ? ui::red : ui::line); g.drawRoundedRectangle(r, 7, active ? 1.5f : 1.0f);
        g.setColour(ui::red); g.setFont(font(11.0f, true)); g.drawText(juce::String(index), 10, 8, 20, 18, juce::Justification::centredLeft);
        g.setColour(led.getToggleState() ? ui::text : ui::muted); g.setFont(font(14.0f, true)); g.drawText(name, 26, 8, getWidth() - 70, 18, juce::Justification::centredLeft);
        g.setColour(ui::muted); g.setFont(font(11.0f)); g.drawFittedText(sub, 10, 32, getWidth() - 16, 16, juce::Justification::centredLeft, 1, 0.85f);
    }
    void resized() override { led.setBounds(getWidth() - 42, 8, 34, 18); }
private:
    juce::String name, sub; int index; juce::TextButton led;
    std::unique_ptr<APVTS::ButtonAttachment> attach;
};

//==============================================================================
CarmesiView::CarmesiView(CarmesiProcessor& p) : proc(p) {
    int number = 0;
    for (const auto& s : moduleSpecs()) {
        if ((CarmesiProcessor::moduleMask & s.bit) == 0) continue;
        const int index = number++;
        auto* tile = nav.add(new NavTile(proc, s, index + 1));
        tile->onSelect = [this, index] { selectModule(index); };
        addAndMakeVisible(tile);
        addChildComponent(pages.add(new ModulePage(proc, s)));
    }
    inMeter = std::make_unique<Meter>(proc.inPeak); outMeter = std::make_unique<Meter>(proc.outPeak);
    inKnob = std::make_unique<Control>(proc, pInGain, Control::Knob); outKnob = std::make_unique<Control>(proc, pOutGain, Control::Knob);
    for (juce::Component* c : std::initializer_list<juce::Component*> { inMeter.get(), outMeter.get(), inKnob.get(), outKnob.get(), &prev, &next, &presetButton, &save, &lowLat, &power }) addAndMakeVisible(c);
    prev.onClick = [this] { proc.stepPreset(-1); };
    next.onClick = [this] { proc.stepPreset(1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    save.onClick = [this] { showSaveDialog(); };
    lowLat.setClickingTogglesState(true); power.setClickingTogglesState(true);
    power.onStateChange = [this] { power.setButtonText(power.getToggleState() ? "ON" : "OFF"); };
    lowAttach = std::make_unique<APVTS::ButtonAttachment>(proc.apvts, paramDef(pLowLat).id, lowLat);
    powerAttach = std::make_unique<APVTS::ButtonAttachment>(proc.apvts, paramDef(pPower).id, power);
    power.onStateChange();
    lowLat.setVisible((CarmesiProcessor::moduleMask & (mTune | mFx)) != 0);
    setSize(width, height);
    selectModule(0);
    startTimerHz(30);
}
CarmesiView::~CarmesiView() = default;

void CarmesiView::selectModule(int index) {
    selected = juce::jlimit(0, pages.size() - 1, index);
    for (int i = 0; i < pages.size(); ++i) { pages[i]->setVisible(i == selected); nav[i]->active = i == selected; nav[i]->repaint(); }
}

void CarmesiView::paint(juce::Graphics& g) {
    g.fillAll(ui::bg);
    g.setColour(ui::panel); g.fillRect(0, 0, getWidth(), 66);
    g.setColour(ui::red); g.fillRect(0, 64, getWidth(), 2);
    juce::Path mark; mark.addPolygon({ 34, 32 }, 4, 15, 0);
    g.fillPath(mark);
    g.setColour(ui::text); g.setFont(font(25.0f, true)); g.drawText(u8s("CARMES\xc3\x8d"), 58, 12, 190, 28, juce::Justification::centredLeft);
    juce::String variant = juce::String::fromUTF8(JucePlugin_Name).fromFirstOccurrenceOf(" ", false, false).toUpperCase();
    g.setColour(ui::muted); g.setFont(font(11.0f, true)); g.drawText(variant.isEmpty() ? "CADENA VOCAL COMPLETA" : variant + "  /  SUITE VOCAL", 59, 40, 200, 14, juce::Justification::centredLeft);
    // Marca del autor, entre GUARDAR y BAJA LATENCIA.
    g.setColour(ui::redHot); g.setFont(font(16.0f, true));
    g.drawText("bvrco.flp", 818, 17, getWidth() - 818 - 252, 32, juce::Justification::centred);
    for (auto x : { 12, getWidth() - 100 }) {
        auto r = juce::Rectangle<float>((float) x, 148, 88, (float) getHeight() - 180);
        g.setColour(ui::panel); g.fillRoundedRectangle(r, 8);
        g.setColour(ui::line); g.drawRoundedRectangle(r, 8, 1);
    }
    g.setColour(ui::muted); g.setFont(font(11.5f));
    const double ms = 1000.0 * proc.getLatencySamples() / proc.currentSampleRate;
    g.drawText("Latencia " + juce::String(ms, 1) + " ms   |   " + juce::String(proc.tempo.load(), 1) + " BPM", 14, getHeight() - 24, 400, 18, juce::Justification::centredLeft);
    g.drawText(u8s("Doble clic en una perilla para restablecerla"), getWidth() - 414, getHeight() - 24, 400, 18, juce::Justification::centredRight);
}

void CarmesiView::resized() {
    prev.setBounds(300, 17, 34, 32); presetButton.setBounds(340, 17, 330, 32); next.setBounds(676, 17, 34, 32); save.setBounds(720, 17, 92, 32);
    lowLat.setBounds(getWidth() - 246, 17, 140, 32); power.setBounds(getWidth() - 94, 14, 80, 38);
    const int count = nav.size(), navW = getWidth() - 24;
    if (count > 0) {
        const int w = juce::jmin(220, (navW - 8 * (count - 1)) / count);
        for (int i = 0; i < count; ++i) nav[i]->setBounds(12 + i * (w + 8), 78, w, 58);
    }
    auto place = [this](int x, Control& knob, Meter& meter) {
        knob.setBounds(x + 4, 158, 80, 100);
        meter.setBounds(x + 8, 270, 72, getHeight() - 312);
    };
    place(12, *inKnob, *inMeter); place(getWidth() - 100, *outKnob, *outMeter);
    for (auto* page : pages) page->setBounds(110, 148, getWidth() - 220, getHeight() - 180);
}

void CarmesiView::timerCallback() {
    inMeter->tick(); outMeter->tick();
    if (selected < pages.size()) pages[selected]->display.tick();
    presetButton.setButtonText(proc.presetLabel());
    repaint(0, getHeight() - 26, 420, 26);
}

void CarmesiView::showPresetMenu() {
    const auto list = proc.listPresets();
    juce::PopupMenu menu; juce::StringArray folders;
    for (const auto& p : list) folders.addIfNotAlreadyThere(p.folder);
    for (const auto& folder : folders) {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) list.size(); ++i)
            if (list[(size_t) i].folder == folder) sub.addItem(i + 1, list[(size_t) i].name, true, folder + " / " + list[(size_t) i].name == proc.presetLabel());
        menu.addSubMenu(folder, sub);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(presetButton).withParentComponent(this),
        [safe = juce::Component::SafePointer<CarmesiView>(this), list](int r) { if (safe != nullptr && r > 0) safe->proc.loadPreset(list[(size_t) r - 1]); });
}

void CarmesiView::showSaveDialog() {
    dialog = std::make_unique<juce::AlertWindow>("Guardar preset", "Escribe el nombre y la carpeta.", juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", "Mi voz", "Nombre");
    dialog->addTextEditor("folder", "Mis presets", "Carpeta");
    dialog->addButton("Guardar", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    addAndMakeVisible(*dialog);
    dialog->centreAroundComponent(this, dialog->getWidth(), dialog->getHeight());
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<CarmesiView>(this)](int r) {
        if (safe == nullptr || safe->dialog == nullptr) return;
        if (r == 1) {
            auto folder = safe->dialog->getTextEditorContents("folder");
            safe->proc.saveUserPreset(folder == "Mis presets" ? juce::String() : folder, safe->dialog->getTextEditorContents("name"));
        }
        safe->dialog->setVisible(false);
    }), false);
}

//==============================================================================
CarmesiEditor::CarmesiEditor(CarmesiProcessor& p) : AudioProcessorEditor(p) {
    setLookAndFeel(&look);
    view = std::make_unique<CarmesiView>(p);
    addAndMakeVisible(*view);
    setResizable(true, true);
    setResizeLimits(CarmesiView::width * 7 / 10, CarmesiView::height * 7 / 10, CarmesiView::width * 8 / 5, CarmesiView::height * 8 / 5);
    getConstrainer()->setFixedAspectRatio((double) CarmesiView::width / CarmesiView::height);
    const double scale = juce::jlimit(0.7, 1.6, (double) p.apvts.state.getProperty("uiScale", 1.0));
    setSize(juce::roundToInt(CarmesiView::width * scale), juce::roundToInt(CarmesiView::height * scale));
}
CarmesiEditor::~CarmesiEditor() { view.reset(); setLookAndFeel(nullptr); }
void CarmesiEditor::resized() {
    if (view == nullptr) return;
    const float scale = (float) getWidth() / (float) CarmesiView::width;
    view->setTransform(juce::AffineTransform::scale(scale));
    static_cast<CarmesiProcessor&>(processor).apvts.state.setProperty("uiScale", scale, nullptr);
}
