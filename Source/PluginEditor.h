#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UiKit.h"

class PsyLockEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PsyLockEditor(PsyLockProcessor&);
    ~PsyLockEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    PsyLockProcessor& proc;
    ui::PsyLook look;

    ui::ScopeView scope;
    ui::MeterPanel meters;

    juce::ComboBox presetBox;
    ui::ToggleCell bypassCell;

    // Trigger
    ui::Panel pTrigger { "TRIGGER" };
    ui::ComboCell cMode, cGrid;
    ui::KnobCell kThresh, kScFilter, kGridOffset;
    // Duck
    ui::Panel pDuck { "DUCK" };
    ui::KnobCell kSubDepth, kTopDepth, kAttack, kHold, kRelease, kShape, kLook;
    // Bass
    ui::Panel pBass { "BASS" };
    ui::KnobCell kXover, kMono, kTrim;
    // Align
    ui::Panel pAlign { "KICK / BASS ALIGN" };
    ui::ToggleCell tPolarity;
    ui::KnobCell kPhase, kPhaseHz, kSubDelay;
    ui::AlignCell alignCell;
    // Output
    ui::Panel pOut { "OUTPUT" };
    ui::KnobCell kMix, kOut;
    ui::ToggleCell tListen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsyLockEditor)
};
