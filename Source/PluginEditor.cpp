#include "PluginEditor.h"

PsyLockEditor::PsyLockEditor(PsyLockProcessor& p)
    : AudioProcessorEditor(&p), proc(p), scope(p.engine),
      bypassCell(p.apvts, "bypass", "BYPASS"),
      cMode(p.apvts, "mode", "Mode"), cGrid(p.apvts, "gridDiv", "Grid"),
      kThresh(p.apvts, "thresh", "Threshold"), kScFilter(p.apvts, "scFilter", "SC Filter"),
      kGridOffset(p.apvts, "gridOffset", "Grid Offset"),
      kSubDepth(p.apvts, "subDepth", "Sub Depth"), kTopDepth(p.apvts, "topDepth", "Top Depth"),
      kAttack(p.apvts, "attack", "Attack"), kHold(p.apvts, "hold", "Hold"),
      kRelease(p.apvts, "release", "Release"), kShape(p.apvts, "shape", "Shape"),
      kLook(p.apvts, "lookahead", "Lookahead"),
      kXover(p.apvts, "xover", "Crossover"), kMono(p.apvts, "monoBelow", "Mono Below"),
      kTrim(p.apvts, "trim", "Bass Trim"),
      tPolarity(p.apvts, "polarity", "POLARITY"),
      kPhase(p.apvts, "phase", "Phase"), kPhaseHz(p.apvts, "phaseHz", "Phase @"),
      kSubDelay(p.apvts, "subDelay", "Sub Delay"),
      alignCell([this] { proc.startAutoAlign(); }),
      kMix(p.apvts, "mix", "Mix"), kOut(p.apvts, "out", "Output"),
      tListen(p.apvts, "listen", "LISTEN SC")
{
    setLookAndFeel(&look);

    addAndMakeVisible(scope);
    addAndMakeVisible(meters);
    addAndMakeVisible(bypassCell);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem(proc.getProgramName(i), i + 1);
    presetBox.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram(presetBox.getSelectedId() - 1); };
    addAndMakeVisible(presetBox);

    pTrigger.addCell(cMode, 1.25f); pTrigger.addCell(kThresh); pTrigger.addCell(kScFilter);
    pTrigger.addCell(cGrid, 1.0f); pTrigger.addCell(kGridOffset);
    pDuck.addCell(kSubDepth); pDuck.addCell(kTopDepth); pDuck.addCell(kAttack); pDuck.addCell(kHold);
    pDuck.addCell(kRelease); pDuck.addCell(kShape); pDuck.addCell(kLook);
    pBass.addCell(kXover); pBass.addCell(kMono); pBass.addCell(kTrim);
    pAlign.addCell(tPolarity, 0.9f); pAlign.addCell(kPhase); pAlign.addCell(kPhaseHz);
    pAlign.addCell(kSubDelay); pAlign.addCell(alignCell, 2.6f);
    pOut.addCell(kMix); pOut.addCell(kOut); pOut.addCell(tListen, 1.1f);

    addAndMakeVisible(pTrigger); addAndMakeVisible(pDuck); addAndMakeVisible(pBass);
    addAndMakeVisible(pAlign); addAndMakeVisible(pOut);

    setResizable(true, true);
    setResizeLimits(800, 540, 1600, 1000);
    setSize(1020, 640);
    startTimerHz(30);
}

PsyLockEditor::~PsyLockEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void PsyLockEditor::paint(juce::Graphics& g) {
    g.fillAll(ui::bg());
    g.setColour(ui::acid());
    g.setFont(g.getCurrentFont().withHeight(26.0f).boldened());
    g.drawText("PSYLOCK", 18, 10, 200, 32, juce::Justification::left);
    g.setColour(ui::textDim());
    g.setFont(12.0f);
    g.drawText("KICK & BASS LOCK  |  SHAMAN APE", 150, 16, 300, 22, juce::Justification::left);
}

void PsyLockEditor::resized() {
    auto r = getLocalBounds().reduced(12);
    auto header = r.removeFromTop(46);
    bypassCell.setBounds(header.removeFromRight(110));
    presetBox.setBounds(header.removeFromRight(220).withSizeKeepingCentre(210, 28));
    r.removeFromTop(4);

    auto top = r.removeFromTop((int) (r.getHeight() * 0.36f));
    meters.setBounds(top.removeFromRight(juce::jmin(240, top.getWidth() / 3)));
    top.removeFromRight(8);
    scope.setBounds(top);
    r.removeFromTop(8);

    auto rowA = r.removeFromTop((r.getHeight() - 8) / 2);
    r.removeFromTop(8);
    auto rowB = r;

    const int wA = rowA.getWidth();
    pTrigger.setBounds(rowA.removeFromLeft((int) (wA * 5.25f / 12.25f)));
    rowA.removeFromLeft(8);
    pDuck.setBounds(rowA);

    const int wB = rowB.getWidth();
    pBass.setBounds(rowB.removeFromLeft((int) (wB * 3.0f / 12.0f)));
    rowB.removeFromLeft(8);
    pOut.setBounds(rowB.removeFromRight((int) (wB * 3.4f / 12.0f)));
    rowB.removeFromRight(8);
    pAlign.setBounds(rowB);
}

void PsyLockEditor::timerCallback() {
    auto& e = proc.engine;
    meters.setValues(e.grSubDb.load(), e.grTopDb.load(), e.corr.load(), e.corrValid.load());
    scope.repaint();
    alignCell.setStatus(proc.getAlignStatus(), proc.isAligning());
    const int sel = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != sel) presetBox.setSelectedId(sel, juce::dontSendNotification);
}
