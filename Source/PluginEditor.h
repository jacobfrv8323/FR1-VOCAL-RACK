#pragma once

#include "PluginProcessor.h"

class FR1RackRow; // definida en PluginEditor.cpp

//==============================================================================
/** Estilo visual de knobs, faders, toggles y LEDs del rack. */
class FR1RackLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FR1RackLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;
};

//==============================================================================
class FR1VocalRackEditor : public juce::AudioProcessorEditor
{
public:
    explicit FR1VocalRackEditor (FR1VocalRackProcessor&);
    ~FR1VocalRackEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;   // overlay de depuración encima de los controles
    void resized() override;

    /** true si assets/rack_bg.png está embebido y se decodificó correctamente. */
    bool hasRackImage() const noexcept { return rackBgValid; }

private:
    void buildRack();

    FR1VocalRackProcessor& processor;
    FR1RackLookAndFeel laf;                              // antes que las filas
    juce::Image rackBg;                                  // decodificada una sola vez en el constructor
    bool rackBgValid = false;
    std::vector<std::unique_ptr<FR1RackRow>> rows;       // se destruyen primero

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FR1VocalRackEditor)
};
