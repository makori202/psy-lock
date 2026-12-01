#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include "Dsp.h"

class PsyLockProcessor : public juce::AudioProcessor {
public:
    PsyLockProcessor();
    ~PsyLockProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { processBlock(b, m); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PsyLock"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- Auto-Align (UI -> message thread) ----
    void startAutoAlign();
    bool isAligning() const { return aligning.load(); }
    juce::String getAlignStatus() const { return alignStatus; }
    void applyAlignResult(const psy::AlignResult& r);   // message thread only

    juce::AudioProcessorValueTreeState apvts;
    psy::Engine engine;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    psy::Params readParams() const;

    std::atomic<float> *pMode, *pThresh, *pScFilter, *pGridDiv, *pGridOffset, *pSubDepth, *pTopDepth,
        *pAttack, *pHold, *pRelease, *pShape, *pLook, *pXover, *pMono, *pPolarity, *pPhase, *pPhaseHz,
        *pSubDelay, *pTrim, *pMix, *pOut, *pListen, *pBypass;
    juce::AudioParameterBool* bypassParam = nullptr;

    int currentPreset = 0;
    juce::String alignStatus { "Play kick (sidechain) + bass together, then press AUTO ALIGN." };
    std::atomic<bool> aligning { false };
    std::unique_ptr<juce::Thread> alignThread;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    double lastSampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsyLockProcessor)
};
