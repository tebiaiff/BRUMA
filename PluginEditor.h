#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include "PluginProcessor.h"

class BrumaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BrumaLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (11.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (11.0f, juce::Font::bold); }
};

class BrumaEditor : public juce::AudioProcessorEditor
{
public:
    explicit BrumaEditor (BrumaProcessor&);
    ~BrumaEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob { juce::Slider slider; juce::Label label; std::unique_ptr<SliderAtt> att; };
    struct Combo { juce::ComboBox box; juce::Label label; std::unique_ptr<ComboAtt> att; };
    struct Toggle { juce::ToggleButton button; std::unique_ptr<ButtonAtt> att; };
    struct MatrixRow { juce::ComboBox src, dst; juce::Slider amt; std::unique_ptr<ComboAtt> srcAtt, dstAtt; std::unique_ptr<SliderAtt> amtAtt; };

    struct Module
    {
        const char* name; const char* subtitle;   // UTF-8
        int row, cols;                            // fila: -1 = interpretación, 0/1 = rack, 2 = patch
        std::vector<juce::String> items;          // "id" mando, "c:id" selector, "t:id|TEXTO" interruptor
        bool matrix = false, big = false;
        juce::Rectangle<int> bounds {};
        Module (const char* n, const char* sub, int r, int c, std::vector<juce::String> it, bool mx = false, bool bg = false)
            : name (n), subtitle (sub), row (r), cols (c), items (std::move (it)), matrix (mx), big (bg) {}
    };

    void buildPresetMenu();
    void updatePatchVisibility();
    int contentWidth() const;
    int totalHeight() const;
    void attachHelp (juce::Component& c, const juce::String& id);

    BrumaProcessor& proc;
    BrumaLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 500 };
    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<Combo>> combos;
    std::map<juce::String, std::unique_ptr<Toggle>> toggles;
    std::vector<std::unique_ptr<MatrixRow>> matrixRows;
    std::vector<Module> modules;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, patchButton { "PATCH" };
    bool showPatch = false;

    struct JackPair { juce::Point<float> in, out; int row; };
    std::vector<JackPair> jacks;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrumaEditor)
};
