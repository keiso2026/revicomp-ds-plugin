#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// Preset menu trigger - a plain juce::Button, NOT a ComboBox.
// Re-selecting the currently shown preset must re-apply it, but a
// stock ComboBox never fires onChange for an unchanged id. The
// trigger therefore carries no popup state: every click fires
// onClick, the editor shows its own PopupMenu (which reports every
// chosen id, including the current preset, and 0 on dismiss), and
// the processor half (requestPresetReapply()) makes the re-apply
// land. Keep the two halves together; do not "simplify" this back
// into a ComboBox (the ComboBox showPopup() override variant left
// its menuActive latch set and the menu opened exactly once).
class PresetMenuButton final : public juce::Button
{
public:
    PresetMenuButton() : juce::Button ({}) {}
    void setDisplayedText (const juce::String& text) { displayedText = text; repaint(); }
    juce::String getDisplayedText() const { return displayedText; }
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff1e2e33));
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (juce::Colour (0xff6a7a80));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);
        const float arrowW = 26.0f;
        g.setColour (highlighted || down ? juce::Colour (0xff4da3ff) : juce::Colour (0xff8e8e96));
        juce::Path arrow;
        const float cx = bounds.getRight() - arrowW * 0.5f, cy = bounds.getCentreY();
        arrow.addTriangle (cx - 5.0f, cy - 3.0f, cx + 5.0f, cy - 3.0f, cx, cy + 4.0f);
        g.fillPath (arrow);
        g.setColour (juce::Colours::whitesmoke);
        g.setFont (juce::FontOptions (13.5f));
        g.drawText (displayedText, getLocalBounds().withWidth ((int) (bounds.getWidth() - arrowW - 4)).reduced (8, 0),
                    juce::Justification::centredLeft, true);
    }
private:
    juce::String displayedText;
};

// Vertical GR meter: fills from the top (0 dB) downwards, matching
// the scale labels beside it (0 / -5 / -10 / -15 / -20).
class VerticalGRMeter final : public juce::Component
{
public:
    void setLevel (float proportion) // 0 = no GR, 1 = -20 dB or more
    {
        const float p = juce::jlimit (0.0f, 1.0f, proportion);
        if (std::abs (p - level) > 0.002f) { level = p; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff35353b));
        g.fillRoundedRectangle (bounds, 5.0f);
        if (level > 0.001f)
        {
            auto fill = bounds.withHeight (juce::jmax (8.0f, bounds.getHeight() * level));
            g.setColour (juce::Colour (0xffffb74d));
            g.fillRoundedRectangle (fill, 5.0f);
        }
    }
private:
    float level = 0.0f;
};

class ReviCompDSAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ReviCompDSAudioProcessorEditor (ReviCompDSAudioProcessor& processor);
    ~ReviCompDSAudioProcessorEditor() override;
    void paint (juce::Graphics& g) override;
    void resized() override;
    // Preset menu path (see PresetMenuButton above). Public, with a
    // presenter test hook, so the headless tests can drive the exact
    // menu path: open repeatedly, select, dismiss.
    void applyPresetMenuChoice (int itemId);
    void openPresetMenu();
    void handlePresetMenuResult (int result);
    int getPresetMenuOpenCount() const noexcept { return presetMenuOpenCount; }
    using PresetMenuPresenter = std::function<void (juce::PopupMenu, std::function<void (int)>)>;
    void setPresetMenuPresenter (PresetMenuPresenter presenter) { presetMenuPresenter = std::move (presenter); }
    // Test accessors for the Ratio stepped knob.
    juce::Slider& getRatioSlider() noexcept { return ratioSlider.slider; }
    juce::String getDisplayedPresetText() const { return presetBox.getDisplayedText(); }
private:
    void timerCallback() override;
    void setupRotarySlider (juce::Slider& slider, juce::Label& label, const juce::String& name,
                            juce::Colour accent = juce::Colour (0xffffb74d));
    int currentPresetMenuId();
    void rebuildPresetMenu(); void refreshPresetSelectionDisplay();
    void saveUserPresetFlow(); void deleteUserPresetFlow(); void updateABButtons();
    void updateRatioDisplay(); void updateDistButtons();
    void setChoiceParam (const char* parameterID, int index);
    ReviCompDSAudioProcessor& audioProcessor;
    juce::Label titleLabel, presetLabel, versionLabel;
    juce::Label compressionPanelLabel, outputPanelLabel, colourPanelLabel, detectorPanelLabel, grLabel;
    juce::Label ratioTickLabels[8];
    juce::Label ratioValueLabel;
    juce::Label grScaleLabels[5];
    PresetMenuButton presetBox;
    int displayedPresetId = 0;
    int presetMenuOpenCount = 0;
    PresetMenuPresenter presetMenuPresenter;
    juce::ToggleButton powerToggle { "ON" };
    juce::TextButton abButtonA { "A" }, abCopyButton, abButtonB { "B" };
    juce::TextButton distButtons[3];
    juce::ToggleButton aggressiveToggle { "Aggressive" }, hpToggle { "Audio HP" }, emphToggle { "Band Emphasis" };
    VerticalGRMeter grMeter;
    juce::StringArray userPresetNames;
    juce::StringArray factoryPresetNames;
    juce::String currentUserPresetName;
    struct SliderWithLabel { juce::Slider slider; juce::Label label; };
    SliderWithLabel inputSlider, ratioSlider, attackSlider, releaseSlider, mixSlider, outputSlider;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> inputAttachment, attackAttachment, releaseAttachment, outputAttachment, mixAttachment;
    std::unique_ptr<ButtonAttachment> aggressiveAttachment, hpAttachment, emphAttachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReviCompDSAudioProcessorEditor)
};
