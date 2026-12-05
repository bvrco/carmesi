#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace ui {
const juce::Colour bg     { 0xff09090b }, panel { 0xff121215 }, card { 0xff19191e }, line { 0xff2a2a32 },
                   red    { 0xffe5172f }, redDark { 0xff6d0b17 }, redHot { 0xffff4a5c },
                   text   { 0xfff4f4f5 }, muted { 0xff93939e };
}

class CarmesiLook : public juce::LookAndFeel_V4 {
public:
    CarmesiLook();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
};

class Control; class SectionCard; class ModulePage; class Display; class Meter; class NavTile;

class CarmesiView : public juce::Component, private juce::Timer {
public:
    explicit CarmesiView(CarmesiProcessor&);
    ~CarmesiView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void selectModule(int index);
    static constexpr int width = 1160, height = 740;
private:
    void timerCallback() override;
    void showPresetMenu();
    void showSaveDialog();
    CarmesiProcessor& proc;
    juce::OwnedArray<NavTile> nav;
    juce::OwnedArray<ModulePage> pages;
    std::unique_ptr<Meter> inMeter, outMeter;
    std::unique_ptr<Control> inKnob, outKnob;
    juce::TextButton prev { "<" }, next { ">" }, presetButton, save { "GUARDAR" }, lowLat { "BAJA LATENCIA" }, power { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lowAttach, powerAttach;
    std::unique_ptr<juce::AlertWindow> dialog;
    int selected = 0;
};

class CarmesiEditor : public juce::AudioProcessorEditor {
public:
    explicit CarmesiEditor(CarmesiProcessor&);
    ~CarmesiEditor() override;
    void resized() override;
    CarmesiView& getView() { return *view; }
private:
    CarmesiLook look;
    std::unique_ptr<CarmesiView> view;
};
