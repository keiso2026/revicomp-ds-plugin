#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
// Layout (window 720x448, margin 12 -> inner 696 wide):
//  header 28 (y12..40) + gap10
//  main panels 292 (y50..342): COMPRESSION 452 + gap10 + OUTPUT 234 = 696
//  gap10
//  bottom panels 76 (y352..428): COLOUR 343 + gap10 + DETECTOR 343 = 696
//  version strip 12 (y430..442), bottom margin 6. Total 448.
//  Header: Preset label 48 + gap4 + preset button 196 (ends x260),
//  title 176 centred at x272..448, then A26+4+copy28+4+B26 + gap8 +
//  ON toggle 58 from the right (A starts x572) - no overlap.
//  All six knobs are the same size: component 112 wide, label 18 +
//  slider 94 (rotary ~74 diameter + value box 20 below).
//  COMPRESSION panel (x12..464): Input column x36..148 centred
//  vertically (label y140, slider y158..252); Ratio column x182..294
//  (label y104, knob y158..232 with no built-in text box, tick
//  labels on a 54 px radius around knob centre (238,195):
//  x184..292, top tick y~141 clear of the Ratio label ending y122,
//  bottom ticks y~233 clear of the value label y256..276);
//  Attack/Release column x328..440
//  (labels y78/y214, sliders y96..190 / y232..326, panel ends y342).
//  OUTPUT panel (x474..708): Mix/Output column x512..624 (same y as
//  Attack/Release); GR label y78, meter x652..670 y96..326, scale
//  labels x674..702 at the 0/-5/-10/-15/-20 heights.
//  COLOUR panel (x12..355): title y360, row y384..416: Dist buttons
//  3 x 70 + 2 x 6 = 222 from x26, Aggressive toggle 92 at x256..348.
//  DETECTOR panel (x365..708): title y360, toggles y390: Audio HP
//  104 at x389..493, Band Emphasis 150 at x505..655.
namespace
{
const char* const ratioNames[8] = { "1:1", "2:1", "3:1", "4:1", "6:1", "10:1", "20:1", "Crush" };
constexpr int userPresetIdBase = 1000;
constexpr int saveActionId = 9001;
constexpr int deleteActionId = 9002;
} // namespace

ReviCompDSAudioProcessorEditor::ReviCompDSAudioProcessorEditor (ReviCompDSAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    auto& apvts = audioProcessor.getValueTreeState();
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (ReviCompDSAudioProcessor::presetParameterID)))
        factoryPresetNames = choice->choices;
    titleLabel.setText ("ReviComp DS", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::whitesmoke);
    titleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (titleLabel);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    addAndMakeVisible (presetBox);
    rebuildPresetMenu();
    // Plain button trigger: onClick -> openPresetMenu(), no latched
    // popup state, so the menu opens on every click.
    presetBox.onClick = [this] { openPresetMenu(); };
    for (auto* b : { &abButtonA, &abButtonB })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a3a40));
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4da3ff));
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        b->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        addAndMakeVisible (*b);
    }
    abButtonA.onClick = [this] { audioProcessor.setActiveABSlot (0); updateABButtons(); };
    abButtonB.onClick = [this] { audioProcessor.setActiveABSlot (1); updateABButtons(); };
    // ">" ASCII at 28 px wide - an arrow glyph rendered as "..." in
    // Studio One in an earlier plugin; do not change it back.
    abCopyButton.setButtonText (">");
    abCopyButton.setTitle ("Copy A to B"); abCopyButton.setTooltip ("Copy A to B");
    abCopyButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a3a40));
    abCopyButton.setColour (juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    abCopyButton.onClick = [this] { audioProcessor.copyABSlotAToB(); updateABButtons(); };
    addAndMakeVisible (abCopyButton);
    updateABButtons();
    powerToggle.setColour (juce::ToggleButton::textColourId, juce::Colours::whitesmoke);
    powerToggle.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff4da3ff));
    powerToggle.setToggleState (apvts.getRawParameterValue (ReviCompDSAudioProcessor::bypassParameterID)->load() < 0.5f, juce::dontSendNotification);
    powerToggle.onClick = [this]
    {
        const bool on = powerToggle.getToggleState();
        if (auto* param = audioProcessor.getValueTreeState().getParameter (ReviCompDSAudioProcessor::bypassParameterID))
        { param->beginChangeGesture(); param->setValueNotifyingHost (param->convertTo0to1 (on ? 0.0f : 1.0f)); param->endChangeGesture(); }
    };
    addAndMakeVisible (powerToggle);

    setupRotarySlider (inputSlider.slider, inputSlider.label, "Input");
    setupRotarySlider (attackSlider.slider, attackSlider.label, "Attack");
    setupRotarySlider (releaseSlider.slider, releaseSlider.label, "Release");
    setupRotarySlider (mixSlider.slider, mixSlider.label, "Mix");
    setupRotarySlider (outputSlider.slider, outputSlider.label, "Output");
    // Ratio: stepped knob over the unchanged choice parameter
    // (same ID, same choice order). The knob drives the parameter;
    // the timer mirrors external changes back onto the knob.
    setupRotarySlider (ratioSlider.slider, ratioSlider.label, "Ratio", juce::Colour (0xff4da3ff));
    ratioSlider.slider.setRange (0.0, 7.0, 1.0);
    ratioSlider.slider.textFromValueFunction = [] (double v)
    {
        return juce::String (ratioNames[juce::jlimit (0, 7, (int) std::lround (v))]);
    };
    ratioSlider.slider.valueFromTextFunction = [] (const juce::String& text)
    {
        for (int i = 0; i < 8; ++i)
            if (text.trim().equalsIgnoreCase (ratioNames[i])) return (double) i;
        return 3.0;
    };
    // No built-in text box: the value sits in its own label below the
    // tick labels, so the 1:1 / Crush ticks never overlap it.
    ratioSlider.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    ratioValueLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    ratioValueLabel.setColour (juce::Label::outlineColourId, juce::Colour (0xff5a5a5a));
    ratioValueLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (ratioValueLabel);
    ratioSlider.slider.onValueChange = [this]
    {
        setChoiceParam (ReviCompDSAudioProcessor::ratioParameterID,
                        juce::jlimit (0, 7, (int) std::lround (ratioSlider.slider.getValue())));
        updateRatioDisplay();
    };
    inputAttachment = std::make_unique<SliderAttachment> (apvts, ReviCompDSAudioProcessor::inputParameterID, inputSlider.slider);
    attackAttachment = std::make_unique<SliderAttachment> (apvts, ReviCompDSAudioProcessor::attackParameterID, attackSlider.slider);
    releaseAttachment = std::make_unique<SliderAttachment> (apvts, ReviCompDSAudioProcessor::releaseParameterID, releaseSlider.slider);
    mixAttachment = std::make_unique<SliderAttachment> (apvts, ReviCompDSAudioProcessor::mixParameterID, mixSlider.slider);
    outputAttachment = std::make_unique<SliderAttachment> (apvts, ReviCompDSAudioProcessor::outputParameterID, outputSlider.slider);

    auto setupPanelLabel = [this] (juce::Label& l, const char* text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (11.0f));
        l.setColour (juce::Label::textColourId, juce::Colour (0xff8e8e96));
        l.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (l);
    };
    setupPanelLabel (compressionPanelLabel, "COMPRESSION");
    setupPanelLabel (outputPanelLabel, "OUTPUT");
    setupPanelLabel (colourPanelLabel, "COLOUR");
    setupPanelLabel (detectorPanelLabel, "DETECTOR");
    grLabel.setText ("GR", juce::dontSendNotification);
    grLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    grLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (grLabel);
    for (int i = 0; i < 8; ++i)
    {
        ratioTickLabels[i].setText (ratioNames[i], juce::dontSendNotification);
        ratioTickLabels[i].setFont (juce::FontOptions (11.0f));
        ratioTickLabels[i].setColour (juce::Label::textColourId, juce::Colour (0xff8e8e96));
        ratioTickLabels[i].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (ratioTickLabels[i]);
    }
    static const char* grScale[5] = { "0", "-5", "-10", "-15", "-20" };
    for (int i = 0; i < 5; ++i)
    {
        grScaleLabels[i].setText (grScale[i], juce::dontSendNotification);
        grScaleLabels[i].setFont (juce::FontOptions (10.5f));
        grScaleLabels[i].setColour (juce::Label::textColourId, juce::Colour (0xff8e8e96));
        grScaleLabels[i].setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (grScaleLabels[i]);
    }
    static const char* distNames[3] = { "Off", "Dist 2", "Dist 3" };
    for (int i = 0; i < 3; ++i)
    {
        distButtons[i].setButtonText (distNames[i]);
        distButtons[i].setClickingTogglesState (true);
        distButtons[i].setRadioGroupId (2002);
        distButtons[i].setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a3a40));
        distButtons[i].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffb74d));
        distButtons[i].setColour (juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        distButtons[i].setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        distButtons[i].onClick = [this, i] { setChoiceParam (ReviCompDSAudioProcessor::distParameterID, i); };
        addAndMakeVisible (distButtons[i]);
    }
    for (auto* t : { &aggressiveToggle, &hpToggle, &emphToggle })
    {
        t->setColour (juce::ToggleButton::textColourId, juce::Colours::whitesmoke);
        t->setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff4da3ff));
        addAndMakeVisible (*t);
    }
    aggressiveAttachment = std::make_unique<ButtonAttachment> (apvts, ReviCompDSAudioProcessor::aggressiveParameterID, aggressiveToggle);
    hpAttachment = std::make_unique<ButtonAttachment> (apvts, ReviCompDSAudioProcessor::audioHPParameterID, hpToggle);
    emphAttachment = std::make_unique<ButtonAttachment> (apvts, ReviCompDSAudioProcessor::bandEmphasisParameterID, emphToggle);
    addAndMakeVisible (grMeter);
    updateRatioDisplay(); updateDistButtons();
    versionLabel.setText ("v" + juce::String (ProjectInfo::versionString), juce::dontSendNotification);
    versionLabel.setFont (juce::FontOptions (11.0f));
    versionLabel.setJustificationType (juce::Justification::bottomRight);
    versionLabel.setColour (juce::Label::textColourId, juce::Colours::grey);
    addAndMakeVisible (versionLabel);
    setSize (720, 448);
    startTimerHz (15);
}
ReviCompDSAudioProcessorEditor::~ReviCompDSAudioProcessorEditor() { stopTimer(); }
void ReviCompDSAudioProcessorEditor::setChoiceParam (const char* parameterID, int index)
{
    if (auto* param = audioProcessor.getValueTreeState().getParameter (parameterID))
    { param->beginChangeGesture(); param->setValueNotifyingHost (param->convertTo0to1 ((float) index)); param->endChangeGesture(); }
}
void ReviCompDSAudioProcessorEditor::setupRotarySlider (juce::Slider& slider, juce::Label& label,
                                                        const juce::String& name, juce::Colour accent)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    // 270-degree sweep, clockwise from the top; the Ratio tick labels
    // are placed on this same sweep in resized().
    slider.setRotaryParameters (-2.3561945f, 2.3561945f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 92, 20);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff3a3a3a));
    slider.setColour (juce::Slider::thumbColourId, juce::Colours::whitesmoke);
    slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::lightgrey);
    addAndMakeVisible (slider);
    label.setText (name, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}
void ReviCompDSAudioProcessorEditor::timerCallback()
{
    const bool on = audioProcessor.getValueTreeState().getRawParameterValue (ReviCompDSAudioProcessor::bypassParameterID)->load() < 0.5f;
    if (powerToggle.getToggleState() != on) powerToggle.setToggleState (on, juce::dontSendNotification);
    updateABButtons(); updateRatioDisplay(); updateDistButtons();
    if (currentUserPresetName.isEmpty()) refreshPresetSelectionDisplay();
    const float gr = audioProcessor.getCurrentGRdB();
    grMeter.setLevel (juce::jlimit (0.0f, 1.0f, -gr / 20.0f));
}
void ReviCompDSAudioProcessorEditor::updateRatioDisplay()
{
    const int idx = juce::jlimit (0, 7, (int) audioProcessor.getValueTreeState()
                                              .getRawParameterValue (ReviCompDSAudioProcessor::ratioParameterID)->load());
    if ((int) std::lround (ratioSlider.slider.getValue()) != idx)
        ratioSlider.slider.setValue ((double) idx, juce::dontSendNotification);
    ratioValueLabel.setText (ratioNames[idx], juce::dontSendNotification);
    for (int i = 0; i < 8; ++i)
        ratioTickLabels[i].setColour (juce::Label::textColourId,
                                      i == idx ? juce::Colour (0xff4da3ff) : juce::Colour (0xff8e8e96));
}
void ReviCompDSAudioProcessorEditor::updateDistButtons()
{
    const int idx = (int) audioProcessor.getValueTreeState().getRawParameterValue (ReviCompDSAudioProcessor::distParameterID)->load();
    for (int i = 0; i < 3; ++i)
        if (distButtons[i].getToggleState() != (i == idx)) distButtons[i].setToggleState (i == idx, juce::dontSendNotification);
}
void ReviCompDSAudioProcessorEditor::openPresetMenu()
{
    juce::PopupMenu menu;
    const int currentId = currentPresetMenuId();
    for (int i = 0; i < factoryPresetNames.size(); ++i)
        menu.addItem (i + 1, factoryPresetNames[i], true, currentId == i + 1);
    if (! userPresetNames.isEmpty())
    {
        menu.addSeparator();
        menu.addSectionHeader ("User Presets");
        for (int i = 0; i < userPresetNames.size(); ++i)
            menu.addItem (userPresetIdBase + i, "User: " + userPresetNames[i], true, currentId == userPresetIdBase + i);
    }
    menu.addSeparator();
    menu.addItem (saveActionId, "Save Current as User Preset...");
    menu.addItem (deleteActionId, "Delete User Preset...");
    ++presetMenuOpenCount;
    juce::Component::SafePointer<ReviCompDSAudioProcessorEditor> safeThis (this);
    auto callback = [safeThis] (int result)
    {
        if (auto* self = safeThis.getComponent())
            self->handlePresetMenuResult (result);
    };
    if (presetMenuPresenter != nullptr)
        presetMenuPresenter (menu, callback);   // test hook only
    else
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBox), callback);
}
void ReviCompDSAudioProcessorEditor::handlePresetMenuResult (int result)
{
    if (result == 0) return;   // dismissed: change nothing
    displayedPresetId = result;
    applyPresetMenuChoice (result);
    refreshPresetSelectionDisplay();
}
int ReviCompDSAudioProcessorEditor::currentPresetMenuId()
{
    if (currentUserPresetName.isNotEmpty()) { const int idx = userPresetNames.indexOf (currentUserPresetName); if (idx >= 0) return userPresetIdBase + idx; currentUserPresetName.clear(); }
    const int fi = (int) audioProcessor.getValueTreeState().getRawParameterValue (ReviCompDSAudioProcessor::presetParameterID)->load();
    return juce::jlimit (0, factoryPresetNames.size() - 1, fi) + 1;
}
void ReviCompDSAudioProcessorEditor::rebuildPresetMenu()
{
    userPresetNames = audioProcessor.getUserPresetNames();
    refreshPresetSelectionDisplay();
}
void ReviCompDSAudioProcessorEditor::refreshPresetSelectionDisplay()
{
    displayedPresetId = currentPresetMenuId();
    juce::String text;
    if (displayedPresetId >= userPresetIdBase && displayedPresetId < userPresetIdBase + userPresetNames.size())
        text = "User: " + userPresetNames[displayedPresetId - userPresetIdBase];
    else if (displayedPresetId >= 1 && displayedPresetId <= factoryPresetNames.size())
        text = factoryPresetNames[displayedPresetId - 1];
    presetBox.setDisplayedText (text);
}
void ReviCompDSAudioProcessorEditor::applyPresetMenuChoice (int id)
{
    if (id >= 1 && id <= factoryPresetNames.size())
    {
        currentUserPresetName.clear();
        if (auto* param = audioProcessor.getValueTreeState().getParameter (ReviCompDSAudioProcessor::presetParameterID))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) (id - 1)));
            param->endChangeGesture();
            // If this preset was already current, setting the
            // parameter changed nothing, so the processor's change
            // poll would never re-apply it; the explicit request
            // makes the re-selection land exactly once either way.
            audioProcessor.requestPresetReapply (id - 1);
        }
        return;
    }
    if (id >= userPresetIdBase && id < userPresetIdBase + userPresetNames.size()) { const auto name = userPresetNames[id - userPresetIdBase]; if (audioProcessor.loadUserPreset (name)) currentUserPresetName = name; refreshPresetSelectionDisplay(); return; }
    if (id == saveActionId) { saveUserPresetFlow(); return; }
    if (id == deleteActionId) { deleteUserPresetFlow(); return; }
}
void ReviCompDSAudioProcessorEditor::saveUserPresetFlow()
{
    auto* window = new juce::AlertWindow ("Save User Preset", "Enter a name for the current settings:", juce::AlertWindow::NoIcon);
    window->addTextEditor ("name", currentUserPresetName);
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
    {
        if (result != 1) { refreshPresetSelectionDisplay(); return; }
        const auto name = rcds::sanitiseUserPresetName (window->getTextEditorContents ("name"));
        if (name.isEmpty()) { refreshPresetSelectionDisplay(); return; }
        auto doSave = [this, name] { if (audioProcessor.saveUserPreset (name)) currentUserPresetName = name; rebuildPresetMenu(); };
        if (audioProcessor.userPresetExists (name) && name != currentUserPresetName)
            juce::AlertWindow::showOkCancelBox (juce::AlertWindow::QuestionIcon, "Overwrite User Preset?", "A user preset named \"" + name + "\" already exists. Overwrite it?", "Overwrite", "Cancel", nullptr, juce::ModalCallbackFunction::create ([this, doSave] (int c) { if (c == 1) doSave(); else refreshPresetSelectionDisplay(); }));
        else doSave();
    }), true);
}
void ReviCompDSAudioProcessorEditor::deleteUserPresetFlow()
{
    if (audioProcessor.getUserPresetNames().isEmpty()) { juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::InfoIcon, "Delete User Preset", "There are no user presets to delete."); refreshPresetSelectionDisplay(); return; }
    userPresetNames = audioProcessor.getUserPresetNames();
    auto* window = new juce::AlertWindow ("Delete User Preset", "Choose the user preset to delete:", juce::AlertWindow::NoIcon);
    window->addComboBox ("presetList", userPresetNames);
    if (currentUserPresetName.isNotEmpty()) if (auto* box = window->getComboBoxComponent ("presetList")) box->setSelectedItemIndex (userPresetNames.indexOf (currentUserPresetName), juce::dontSendNotification);
    window->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
    {
        if (result != 1) { refreshPresetSelectionDisplay(); return; }
        juce::String name;
        if (auto* box = window->getComboBoxComponent ("presetList")) { const int idx = box->getSelectedItemIndex(); if (idx >= 0 && idx < userPresetNames.size()) name = userPresetNames[idx]; }
        if (name.isEmpty()) { refreshPresetSelectionDisplay(); return; }
        juce::AlertWindow::showOkCancelBox (juce::AlertWindow::WarningIcon, "Delete User Preset?", "Delete the user preset \"" + name + "\"? This cannot be undone.", "Delete", "Cancel", nullptr, juce::ModalCallbackFunction::create ([this, name] (int c) { if (c == 1) { audioProcessor.deleteUserPreset (name); if (currentUserPresetName == name) currentUserPresetName.clear(); } rebuildPresetMenu(); }));
    }), true);
}
void ReviCompDSAudioProcessorEditor::updateABButtons()
{
    const bool aActive = audioProcessor.getActiveABSlot() == 0;
    if (abButtonA.getToggleState() != aActive) abButtonA.setToggleState (aActive, juce::dontSendNotification);
    if (abButtonB.getToggleState() == aActive) abButtonB.setToggleState (! aActive, juce::dontSendNotification);
}
void ReviCompDSAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff202024));
    auto drawPanel = [&g] (juce::Rectangle<int> r)
    {
        g.setColour (juce::Colour (0xff26262b));
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (juce::Colour (0xff3a3a40));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
    };
    drawPanel ({ 12, 50, 452, 292 });    // COMPRESSION
    drawPanel ({ 474, 50, 234, 292 });   // OUTPUT
    drawPanel ({ 12, 352, 343, 76 });    // COLOUR
    drawPanel ({ 365, 352, 343, 76 });   // DETECTOR
}
void ReviCompDSAudioProcessorEditor::resized()
{
    // Header (y12..40)
    presetLabel.setBounds (12, 12, 48, 28);
    presetBox.setBounds (64, 12, 196, 28);
    titleLabel.setBounds (272, 12, 176, 28);
    abButtonA.setBounds (572, 12, 26, 28);
    abCopyButton.setBounds (602, 12, 28, 28);
    abButtonB.setBounds (634, 12, 26, 28);
    powerToggle.setBounds (668, 18, 52, 18);

    auto placeKnob = [] (SliderWithLabel& item, int x, int labelY)
    {
        item.label.setBounds (x, labelY, 112, 18);
        item.slider.setBounds (x, labelY + 18, 112, 94);
    };
    // COMPRESSION panel
    compressionPanelLabel.setBounds (26, 60, 140, 16);
    placeKnob (inputSlider, 36, 140);
    // Ratio label sits higher, above the tick labels; the knob itself
    // is level with Input (slider y158..252, centre (238,195)).
    ratioSlider.label.setBounds (182, 104, 112, 18);
    ratioSlider.slider.setBounds (182, 158, 112, 74);
    ratioValueLabel.setBounds (206, 256, 64, 20);
    // Ratio tick labels on the knob's 270-degree sweep (clockwise
    // from the top), radius 54 around knob centre (238,195).
    for (int i = 0; i < 8; ++i)
    {
        const double angle = (-135.0 + 270.0 * (double) i / 7.0) * juce::MathConstants<double>::pi / 180.0;
        const int tx = 238 + (int) std::lround (54.0 * std::sin (angle));
        const int ty = 195 - (int) std::lround (54.0 * std::cos (angle));
        ratioTickLabels[i].setBounds (tx - 24, ty - 8, 48, 16);
    }
    placeKnob (attackSlider, 328, 78);
    placeKnob (releaseSlider, 328, 214);
    // OUTPUT panel
    outputPanelLabel.setBounds (488, 60, 100, 16);
    placeKnob (mixSlider, 512, 78);
    placeKnob (outputSlider, 512, 214);
    grLabel.setBounds (646, 78, 30, 18);
    grMeter.setBounds (652, 96, 18, 230);
    for (int i = 0; i < 5; ++i)
        grScaleLabels[i].setBounds (674, 88 + i * 57, 28, 16);
    // Bottom panels
    colourPanelLabel.setBounds (26, 360, 100, 16);
    for (int i = 0; i < 3; ++i)
        distButtons[i].setBounds (26 + i * 76, 384, 70, 32);
    aggressiveToggle.setBounds (256, 391, 92, 18);
    detectorPanelLabel.setBounds (379, 360, 100, 16);
    hpToggle.setBounds (389, 391, 104, 18);
    emphToggle.setBounds (505, 391, 150, 18);

    versionLabel.setBounds (getWidth() - 12 - 70, getHeight() - 18, 70, 14);
}
