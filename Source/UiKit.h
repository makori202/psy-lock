// PsyLock UI kit - native JUCE components (no WebView, works on Windows + macOS)
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Dsp.h"

namespace ui {

inline juce::Colour bg()      { return juce::Colour(0xff0a0c13); }
inline juce::Colour panel()   { return juce::Colour(0xff131724); }
inline juce::Colour panelHi() { return juce::Colour(0xff1b2133); }
inline juce::Colour acid()    { return juce::Colour(0xff7dff4f); }
inline juce::Colour magenta() { return juce::Colour(0xffff3df0); }
inline juce::Colour cyan()    { return juce::Colour(0xff35d8ff); }
inline juce::Colour amber()   { return juce::Colour(0xffffb53a); }
inline juce::Colour textDim() { return juce::Colour(0xff8c93a8); }
inline juce::Colour textHi()  { return juce::Colour(0xffe8ecf7); }

//==============================================================================
class PsyLook : public juce::LookAndFeel_V4 {
public:
    PsyLook() {
        setColour(juce::Slider::textBoxTextColourId, textHi());
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, textDim());
        setColour(juce::ComboBox::backgroundColourId, panelHi());
        setColour(juce::ComboBox::textColourId, textHi());
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff2a3350));
        setColour(juce::ComboBox::arrowColourId, acid());
        setColour(juce::PopupMenu::backgroundColourId, panel());
        setColour(juce::PopupMenu::textColourId, textHi());
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff2a3350));
        setColour(juce::TextButton::buttonColourId, panelHi());
        setColour(juce::TextButton::textColourOffId, textHi());
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float startA, float endA,
                          juce::Slider& s) override {
        auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(3.0f);
        const float radius = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = startA + pos * (endA - startA);
        const float lw = juce::jmax(3.0f, radius * 0.15f);
        const float arcR = radius - lw * 0.5f;

        juce::Path track;
        track.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, startA, endA, true);
        g.setColour(juce::Colour(0xff252c42));
        g.strokePath(track, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, startA, angle, true);
        g.setColour(s.isEnabled() ? acid() : textDim());
        g.strokePath(val, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = radius * 0.62f;
        g.setColour(juce::Colour(0xff1d2336));
        g.fillEllipse(c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        juce::Path p;
        p.addRoundedRectangle(-1.5f, -kr + 2.0f, 3.0f, kr * 0.5f, 1.5f);
        p.applyTransform(juce::AffineTransform::rotation(angle).translated(c.x, c.y));
        g.setColour(textHi());
        g.fillPath(p);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hl, bool) override {
        auto r = b.getLocalBounds().toFloat().reduced(2.0f);
        const bool on = b.getToggleState();
        g.setColour(on ? acid().withAlpha(0.9f) : panelHi());
        g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
        g.setColour(on ? juce::Colours::black : (hl ? textHi() : textDim()));
        g.setFont(13.0f);
        g.drawText(b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hl, bool down) override {
        auto r = b.getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(down ? acid().darker(0.3f) : (hl ? acid().withAlpha(0.95f) : acid().withAlpha(0.85f)));
        g.fillRoundedRectangle(r, 8.0f);
    }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override {
        g.setColour(juce::Colours::black);
        g.setFont(g.getCurrentFont().withHeight(14.0f).boldened());
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};

//==============================================================================
class KnobCell : public juce::Component {
public:
    KnobCell(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text) {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                   juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 74, 16);
        slider.setMouseDragSensitivity(180);
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(label.getFont().withHeight(12.0f));
        addAndMakeVisible(slider);
        addAndMakeVisible(label);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(s, id, slider);
    }
    void resized() override {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromTop(16));
        slider.setBounds(r);
    }
private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
};

class ComboCell : public juce::Component {
public:
    ComboCell(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text) {
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id)))
            combo.addItemList(cp->choices, 1);
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(label.getFont().withHeight(12.0f));
        addAndMakeVisible(combo);
        addAndMakeVisible(label);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(s, id, combo);
    }
    void resized() override {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromTop(16));
        combo.setBounds(r.withSizeKeepingCentre(juce::jmin(r.getWidth() - 6, 110), 28));
    }
private:
    juce::ComboBox combo;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attach;
};

class ToggleCell : public juce::Component {
public:
    ToggleCell(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text) {
        button.setButtonText(text);
        addAndMakeVisible(button);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(s, id, button);
    }
    void resized() override {
        button.setBounds(getLocalBounds().withSizeKeepingCentre(juce::jmin(getWidth() - 6, 96), 30));
    }
    juce::ToggleButton& get() { return button; }
private:
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
};

//==============================================================================
class Panel : public juce::Component {
public:
    explicit Panel(const juce::String& t) : title(t) {}
    void addCell(juce::Component& c, float weight = 1.0f) {
        addAndMakeVisible(c);
        cells.push_back(&c);
        weights.push_back(weight);
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel());
        g.fillRoundedRectangle(r, 10.0f);
        g.setColour(juce::Colour(0xff222a42));
        g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        g.setColour(acid());
        g.setFont(g.getCurrentFont().withHeight(11.5f).boldened());
        g.drawText(title, 12, 6, getWidth() - 24, 14, juce::Justification::left);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        r.removeFromTop(18);
        float total = 0.0f;
        for (auto w : weights) total += w;
        int x = r.getX();
        for (size_t i = 0; i < cells.size(); ++i) {
            const int cw = (i + 1 == cells.size()) ? r.getRight() - x
                                                   : (int) std::round(r.getWidth() * weights[i] / total);
            cells[i]->setBounds(x, r.getY(), cw, r.getHeight());
            x += cw;
        }
    }
private:
    juce::String title;
    std::vector<juce::Component*> cells;
    std::vector<float> weights;
};

//==============================================================================
class AlignCell : public juce::Component {
public:
    explicit AlignCell(std::function<void()> onClick) {
        button.setButtonText("AUTO ALIGN");
        button.onClick = std::move(onClick);
        status.setJustificationType(juce::Justification::topLeft);
        status.setFont(status.getFont().withHeight(11.5f));
        status.setMinimumHorizontalScale(1.0f);
        addAndMakeVisible(button);
        addAndMakeVisible(status);
    }
    void setStatus(const juce::String& s, bool busy) {
        if (status.getText() != s) status.setText(s, juce::dontSendNotification);
        button.setEnabled(!busy);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(4, 0);
        button.setBounds(r.removeFromTop(32));
        r.removeFromTop(4);
        status.setBounds(r);
    }
private:
    juce::TextButton button;
    juce::Label status;
};

//==============================================================================
class ScopeView : public juce::Component {
public:
    explicit ScopeView(psy::Engine& e) : engine(e) {}

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel());
        g.fillRoundedRectangle(r, 10.0f);
        g.setColour(juce::Colour(0xff222a42));
        g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);

        constexpr int N = psy::Engine::kScopeN;
        float kick[N], dry[N], out[N], gain[N];
        const int head = engine.scopeHead.load(std::memory_order_acquire);
        for (int i = 0; i < N; ++i) {
            const size_t idx = (size_t) ((head + i) % N);
            kick[i] = engine.scopeKick[idx].load(std::memory_order_relaxed);
            dry[i]  = engine.scopeDry[idx].load(std::memory_order_relaxed);
            out[i]  = engine.scopeOut[idx].load(std::memory_order_relaxed);
            gain[i] = engine.scopeGain[idx].load(std::memory_order_relaxed);
        }

        auto area = r.reduced(12.0f, 26.0f);
        g.setColour(juce::Colour(0xff1f2639));
        for (int q = 1; q < 4; ++q) {
            const float y = area.getY() + area.getHeight() * (float) q / 4.0f;
            g.drawHorizontalLine((int) y, area.getX(), area.getRight());
        }

        auto plot = [&](const float* v, juce::Colour c, bool fill, bool sqrtScale) {
            juce::Path p;
            p.startNewSubPath(area.getX(), area.getBottom());
            for (int i = 0; i < N; ++i) {
                const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
                float val = juce::jlimit(0.0f, 1.0f, v[i]);
                if (sqrtScale) val = std::sqrt(val);
                p.lineTo(x, area.getBottom() - val * area.getHeight());
            }
            p.lineTo(area.getRight(), area.getBottom());
            p.closeSubPath();
            if (fill) { g.setColour(c.withAlpha(0.30f)); g.fillPath(p); }
            g.setColour(c);
            g.strokePath(p, juce::PathStrokeType(1.3f));
        };
        plot(kick, magenta(), true, true);
        plot(dry, cyan().withAlpha(0.55f), false, true);
        plot(out, acid(), true, true);

        juce::Path gl;
        for (int i = 0; i < N; ++i) {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
            const float y = area.getBottom() - juce::jlimit(0.0f, 1.0f, gain[i]) * area.getHeight();
            if (i == 0) gl.startNewSubPath(x, y); else gl.lineTo(x, y);
        }
        g.setColour(amber());
        g.strokePath(gl, juce::PathStrokeType(2.0f));

        g.setFont(11.5f);
        float lx = r.getX() + 14.0f;
        auto legend = [&](const juce::String& t, juce::Colour c) {
            g.setColour(c);
            g.fillEllipse(lx, r.getY() + 10.0f, 8.0f, 8.0f);
            const int tw = 80;
            g.setColour(textDim());
            g.drawText(t, (int) lx + 12, (int) r.getY() + 7, tw, 14, juce::Justification::left);
            lx += 12.0f + (float) tw;
        };
        legend("KICK (SC)", magenta());
        legend("BASS IN", cyan());
        legend("BASS OUT", acid());
        legend("SUB GAIN", amber());
    }
private:
    psy::Engine& engine;
};

//==============================================================================
class MeterPanel : public juce::Component {
public:
    void setValues(float subDb, float topDb, float corr, bool corrValid) {
        // fast attack, smooth fall
        dispSub = subDb < dispSub ? subDb : juce::jmin(0.0f, dispSub + 1.2f);
        dispTop = topDb < dispTop ? topDb : juce::jmin(0.0f, dispTop + 1.2f);
        c = corr; cv = corrValid;
        repaint();
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel());
        g.fillRoundedRectangle(r, 10.0f);
        g.setColour(juce::Colour(0xff222a42));
        g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);

        g.setColour(acid());
        g.setFont(g.getCurrentFont().withHeight(11.5f).boldened());
        g.drawText("GAIN REDUCTION", 12, 6, getWidth() - 24, 14, juce::Justification::left);

        auto inner = r.reduced(14.0f, 26.0f);
        auto corrArea = inner.removeFromBottom(46.0f);
        inner.removeFromBottom(8.0f);
        auto colSub = inner.removeFromLeft(inner.getWidth() * 0.5f).reduced(10.0f, 0.0f);
        auto colTop = inner.reduced(10.0f, 0.0f);

        auto bar = [&](juce::Rectangle<float> a, float db, const juce::String& name) {
            auto labelArea = a.removeFromBottom(16.0f);
            g.setColour(juce::Colour(0xff0d1019));
            g.fillRoundedRectangle(a, 4.0f);
            const float amt = juce::jlimit(0.0f, 1.0f, -db / 30.0f);
            auto fill = a.withTrimmedTop(a.getHeight() * (1.0f - amt));
            g.setColour(amt > 0.01f ? amber() : textDim().withAlpha(0.3f));
            g.fillRoundedRectangle(fill, 4.0f);
            g.setColour(textDim());
            g.setFont(11.5f);
            g.drawText(name + " " + juce::String(db, 1), labelArea.toNearestInt(), juce::Justification::centred);
        };
        bar(colSub, dispSub, "SUB");
        bar(colTop, dispTop, "TOP");

        // phase correlation (kick vs bass sub)
        g.setColour(textDim());
        g.setFont(11.5f);
        g.drawText("KICK / BASS SUB PHASE", corrArea.removeFromTop(14.0f).toNearestInt(), juce::Justification::centredLeft);
        auto cb = corrArea.reduced(0.0f, 4.0f);
        g.setColour(juce::Colour(0xff0d1019));
        g.fillRoundedRectangle(cb, 4.0f);
        const float mid = cb.getCentreX();
        const float v = juce::jlimit(-1.0f, 1.0f, c);
        const float half = cb.getWidth() * 0.5f;
        auto col = !cv ? textDim().withAlpha(0.35f) : (v >= 0.0f ? acid() : magenta());
        g.setColour(col);
        if (v >= 0.0f) g.fillRect(mid, cb.getY() + 2.0f, half * v, cb.getHeight() - 4.0f);
        else           g.fillRect(mid + half * v, cb.getY() + 2.0f, -half * v, cb.getHeight() - 4.0f);
        g.setColour(textHi());
        g.fillRect(mid - 0.5f, cb.getY(), 1.0f, cb.getHeight());
    }
private:
    float dispSub = 0.0f, dispTop = 0.0f, c = 0.0f;
    bool cv = false;
};

} // namespace ui
