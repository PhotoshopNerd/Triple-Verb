#pragma once
#include <JuceHeader.h>
#include <cmath>

class TripleVerbLookAndFeel : public juce::LookAndFeel_V4 {
public:
    TripleVerbLookAndFeel() {
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF0E1012));
        setColour(juce::ComboBox::textColourId,       juce::Colour(0xFFE5B869));
        setColour(juce::ComboBox::outlineColourId,    juce::Colour(0xFF3E3B36));
        setColour(juce::ComboBox::arrowColourId,      juce::Colour(0xFFD4A44C));

        setColour(juce::PopupMenu::backgroundColourId,            juce::Colour(0xFF141518));
        setColour(juce::PopupMenu::textColourId,                  juce::Colour(0xFFEAE6DF));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xFF3A2B14));
        setColour(juce::PopupMenu::highlightedTextColourId,       juce::Colour(0xFFFFCA6B));

        setColour(juce::Label::textColourId, juce::Colour(0xFFDCD8D0));
        setColour(juce::Slider::textBoxTextColourId,       juce::Colour(0xFFE5B869));
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xFF0C0D0F));
        setColour(juce::Slider::textBoxOutlineColourId,    juce::Colour(0xFF2D2E32));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override {
        const bool isCompact = static_cast<bool>(slider.getProperties().getWithDefault("compactKnob", false));

        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height));
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * (isCompact ? 0.43f : 0.40f);
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Crisp radial dial ticks
        const int numTicks = isCompact ? 9 : 11;
        for (int i = 0; i < numTicks; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
            const float tickAngle = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const bool isMajor = (i == 0 || i == (numTicks / 2) || i == numTicks - 1);
            const float rInner = radius + (isCompact ? 2.0f : 4.0f);
            const float rOuter = radius + (isCompact ? (isMajor ? 5.2f : 3.5f) : (isMajor ? 9.5f : 6.5f));

            g.setColour(isMajor ? juce::Colour(0xFFF0ECE4) : juce::Colour(0xFF8C9098));
            g.drawLine(cx + std::sin(tickAngle) * rInner,
                       cy - std::cos(tickAngle) * rInner,
                       cx + std::sin(tickAngle) * rOuter,
                       cy - std::cos(tickAngle) * rOuter,
                       isMajor ? (isCompact ? 1.25f : 1.55f) : 0.9f);
        }

        // Directional overhead-lit drop shadow cast slightly downward
        const float shOff = isCompact ? 2.0f : 3.0f;
        g.setColour(juce::Colours::black.withAlpha(0.32f));
        g.fillEllipse(cx - radius - 0.8f, cy - radius + shOff, (radius + 0.8f) * 2.0f, (radius + 0.8f) * 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.62f));
        g.fillEllipse(cx - radius + 1.0f, cy - radius + shOff + 1.2f, radius * 2.0f, radius * 2.0f);

        // Fluted Moog-style dark skirt (slim outer flare for compact channel-strip knobs)
        juce::Path skirt;
        constexpr int flutes = 12;
        constexpr int steps = flutes * 8;
        const float fluteBase = isCompact ? 0.965f : 0.94f;
        const float fluteAmp  = isCompact ? 0.035f : 0.06f;
        for (int i = 0; i <= steps; ++i) {
            const float a = angle + (juce::MathConstants<float>::twoPi * static_cast<float>(i)) / static_cast<float>(steps);
            const float fluteR = radius * (fluteBase + fluteAmp * std::cos(static_cast<float>(flutes) * (a - angle)));
            const float px = cx + std::sin(a) * fluteR;
            const float py = cy - std::cos(a) * fluteR;
            if (i == 0) skirt.startNewSubPath(px, py);
            else        skirt.lineTo(px, py);
        }
        skirt.closeSubPath();

        juce::ColourGradient skirtGrad(juce::Colour(0xFF34373D), cx, cy - radius,
                                       juce::Colour(0xFF090A0C), cx, cy + radius, false);
        g.setGradientFill(skirtGrad);
        g.fillPath(skirt);

        // Subtle overhead catch-light on the fluted skirt edge
        juce::ColourGradient skirtRimGrad(juce::Colour(0xFF666B75), cx, cy - radius,
                                          juce::Colour(0xFF1A1C20), cx, cy + radius, false);
        g.setGradientFill(skirtRimGrad);
        g.strokePath(skirt, juce::PathStrokeType(isCompact ? 0.75f : 0.95f));

        // Recessed dark collar groove around the silver cap (thinner dark flare on compact knobs)
        const float capR = radius * (isCompact ? 0.84f : 0.70f);
        const float collarPad = isCompact ? 0.85f : 1.3f;
        g.setColour(juce::Colour(0xFF0B0C0E));
        g.fillEllipse(cx - capR - collarPad, cy - capR - collarPad, (capR + collarPad) * 2.0f, (capR + collarPad) * 2.0f);

        // Shiny spun-aluminum / silver metallic cap
        {
            juce::Graphics::ScopedSaveState saved(g);
            juce::Path capClip;
            capClip.addEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
            g.reduceClipRegion(capClip);

            juce::ColourGradient silverBase(juce::Colour(0xFFFAFAFC), cx, cy - capR,
                                            juce::Colour(0xFFD2D6DD), cx, cy + capR, false);
            silverBase.addColour(0.32, juce::Colour(0xFFD6DBE2));
            silverBase.addColour(0.55, juce::Colour(0xFF9398A2));
            silverBase.addColour(0.78, juce::Colour(0xFFB5BAC3));
            g.setGradientFill(silverBase);
            g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

            juce::Path topSpecular;
            topSpecular.startNewSubPath(cx, cy);
            topSpecular.lineTo(cx - capR * 0.72f, cy - capR * 1.15f);
            topSpecular.lineTo(cx + capR * 0.72f, cy - capR * 1.15f);
            topSpecular.closeSubPath();

            juce::ColourGradient topSpecGrad(juce::Colours::white.withAlpha(0.58f), cx, cy - capR,
                                             juce::Colours::white.withAlpha(0.0f),  cx, cy, false);
            g.setGradientFill(topSpecGrad);
            g.fillPath(topSpecular);

            juce::Path botSpecular;
            botSpecular.startNewSubPath(cx, cy);
            botSpecular.lineTo(cx - capR * 0.65f, cy + capR * 1.15f);
            botSpecular.lineTo(cx + capR * 0.65f, cy + capR * 1.15f);
            botSpecular.closeSubPath();

            juce::ColourGradient botSpecGrad(juce::Colours::white.withAlpha(0.30f), cx, cy + capR,
                                             juce::Colours::white.withAlpha(0.0f),  cx, cy, false);
            g.setGradientFill(botSpecGrad);
            g.fillPath(botSpecular);

            juce::Path leftShade;
            leftShade.startNewSubPath(cx, cy);
            leftShade.lineTo(cx - capR * 1.2f, cy - capR * 0.55f);
            leftShade.lineTo(cx - capR * 1.2f, cy + capR * 0.55f);
            leftShade.closeSubPath();
            g.setColour(juce::Colour(0xFF4B5058).withAlpha(0.24f));
            g.fillPath(leftShade);

            juce::Path rightShade;
            rightShade.startNewSubPath(cx, cy);
            rightShade.lineTo(cx + capR * 1.2f, cy - capR * 0.55f);
            rightShade.lineTo(cx + capR * 1.2f, cy + capR * 0.55f);
            rightShade.closeSubPath();
            g.setColour(juce::Colour(0xFF4B5058).withAlpha(0.24f));
            g.fillPath(rightShade);

            g.setColour(juce::Colours::black.withAlpha(0.07f));
            g.drawEllipse(cx - capR * 0.82f, cy - capR * 0.82f, capR * 1.64f, capR * 1.64f, 0.7f);
            g.drawEllipse(cx - capR * 0.58f, cy - capR * 0.58f, capR * 1.16f, capR * 1.16f, 0.7f);
            g.setColour(juce::Colours::white.withAlpha(0.14f));
            g.drawEllipse(cx - capR * 0.70f, cy - capR * 0.70f, capR * 1.40f, capR * 1.40f, 0.7f);
        }

        // Crisp overhead specular bevel rim around the silver cap
        juce::ColourGradient capRimGrad(juce::Colours::white.withAlpha(0.88f), cx, cy - capR,
                                        juce::Colour(0xFF52565E).withAlpha(0.85f), cx, cy + capR, false);
        g.setGradientFill(capRimGrad);
        g.drawEllipse(cx - capR + 0.5f, cy - capR + 0.5f, (capR - 0.5f) * 2.0f, (capR - 0.5f) * 2.0f, isCompact ? 1.0f : 1.15f);

        // High-contrast pointer
        const auto rotTransform = juce::AffineTransform::rotation(angle).translated(cx, cy);

        if (!isCompact) {
            juce::Path skirtPointer;
            skirtPointer.addRoundedRectangle(-1.5f, -radius * 0.96f, 3.0f, radius * 0.25f, 0.9f);
            skirtPointer.applyTransform(rotTransform);
            g.setColour(juce::Colour(0xFFFAF7F0));
            g.fillPath(skirtPointer);
        }

        const float ptrW = isCompact ? 2.2f : 2.7f;
        juce::Path capPointer;
        capPointer.addRoundedRectangle(-ptrW * 0.5f, -capR * 0.92f, ptrW, capR * 0.65f, 0.8f);
        capPointer.applyTransform(rotTransform);
        g.setColour(juce::Colour(0xFF141619));
        g.fillPath(capPointer);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                          const juce::Slider::SliderStyle style, juce::Slider& slider) override {
        if (style != juce::Slider::LinearHorizontal) {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
            return;
        }

        const float fx = static_cast<float>(x);
        const float fy = static_cast<float>(y);
        const float fw = static_cast<float>(width);
        const float fh = static_cast<float>(height);
        const float cy = fy + fh * 0.5f;

        // Recessed hardware track slot
        const float trackH = 6.0f;
        const auto trackRect = juce::Rectangle<float>(fx + 4.0f, cy - trackH * 0.5f, fw - 8.0f, trackH);
        g.setColour(juce::Colour(0xFF090A0C));
        g.fillRoundedRectangle(trackRect, 3.0f);
        g.setColour(juce::Colour(0xFF33373E));
        g.drawRoundedRectangle(trackRect, 3.0f, 0.9f);

        // Active vintage brass fill
        const float fillW = std::clamp(sliderPos - trackRect.getX(), 0.0f, trackRect.getWidth());
        if (fillW > 1.0f) {
            auto fillRect = trackRect.withWidth(fillW).reduced(0.8f);
            juce::ColourGradient fillGrad(juce::Colour(0xFFE5B869), fillRect.getX(), fillRect.getY(),
                                          juce::Colour(0xFFB57C28), fillRect.getX(), fillRect.getBottom(), false);
            g.setGradientFill(fillGrad);
            g.fillRoundedRectangle(fillRect, 2.2f);
        }

        // Brushed-silver hardware fader thumb
        const float thumbW = 14.0f;
        const float thumbH = std::min(fh - 4.0f, 22.0f);
        const float tx = std::clamp(sliderPos - thumbW * 0.5f, fx + 1.0f, fx + fw - thumbW - 1.0f);
        const auto thumb = juce::Rectangle<float>(tx, cy - thumbH * 0.5f, thumbW, thumbH);

        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(thumb.translated(0.0f, 2.0f), 2.5f);

        juce::ColourGradient thumbGrad(juce::Colour(0xFFF5F6F8), thumb.getX(), thumb.getY(),
                                       juce::Colour(0xFF8C929C), thumb.getX(), thumb.getBottom(), false);
        thumbGrad.addColour(0.45, juce::Colour(0xFFD5DAE2));
        g.setGradientFill(thumbGrad);
        g.fillRoundedRectangle(thumb, 2.5f);

        g.setColour(juce::Colour(0xFF2B2E34));
        g.drawRoundedRectangle(thumb, 2.5f, 1.0f);

        // Dark machined center index line
        g.setColour(juce::Colour(0xFF141619));
        g.drawVerticalLine(static_cast<int>(thumb.getCentreX()), thumb.getY() + 3.0f, thumb.getBottom() - 3.0f);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour&, bool isHighlighted, bool isDown) override {
        auto r = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool active = button.getToggleState();
        const bool isCompact = static_cast<bool>(button.getProperties().getWithDefault("compactButton", false));

        juce::Colour ledCol = button.getProperties().contains("ledColour")
            ? juce::Colour::fromString(button.getProperties()["ledColour"].toString())
            : juce::Colour(0xFFD4A44C);

        g.setColour(juce::Colour(0xFF0A0B0D));
        g.fillRoundedRectangle(r, 3.0f);

        auto face = r.reduced(isCompact ? 1.0f : 1.5f);
        juce::Colour topCol = isDown ? juce::Colour(0xFF1A1C20)
                            : active ? juce::Colour(0xFF2D3137)
                                     : (isHighlighted ? juce::Colour(0xFF272A30) : juce::Colour(0xFF212429));
        juce::Colour botCol = juce::Colour(0xFF131518);

        g.setGradientFill(juce::ColourGradient(topCol, face.getX(), face.getY(),
                                               botCol, face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle(face, 2.5f);

        g.setColour(active ? ledCol.withAlpha(0.70f) : juce::Colour(0xFF363A42));
        g.drawRoundedRectangle(face, 2.5f, 1.0f);

        g.setColour(juce::Colours::white.withAlpha(active ? 0.18f : 0.10f));
        g.drawHorizontalLine(static_cast<int>(face.getY()) + 1, face.getX() + 2.0f, face.getRight() - 2.0f);

        if (!isCompact) {
            auto ledBar = juce::Rectangle<float>(face.getX() + 6.0f, face.getY() + 3.0f,
                                                 face.getWidth() - 12.0f, 3.0f);
            if (active) {
                g.setColour(ledCol.withAlpha(0.32f));
                g.fillRoundedRectangle(ledBar.expanded(2.5f, 2.0f), 2.5f);
                g.setColour(ledCol);
                g.fillRoundedRectangle(ledBar, 1.5f);
            } else {
                g.setColour(juce::Colour(0xFF2C2F34));
                g.fillRoundedRectangle(ledBar, 1.5f);
            }
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) override {
        const bool isCompact = static_cast<bool>(button.getProperties().getWithDefault("compactButton", false));
        auto r = isCompact ? button.getLocalBounds() : button.getLocalBounds().withTrimmedTop(5);
        const bool active = button.getToggleState();
        const bool enabled = button.isEnabled();
        g.setFont(juce::FontOptions(isCompact ? 10.5f : 11.5f, juce::Font::bold));
        juce::Colour col = active ? juce::Colour(0xFFFAF6EE) : juce::Colour(0xFFA6AAB2);
        if (!enabled) col = col.withAlpha(0.35f);
        g.setColour(col);
        g.drawFittedText(button.getButtonText(), r, juce::Justification::centred, 1);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override {
        auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xFF15181C), 0.0f, 0.0f,
                                               juce::Colour(0xFF0B0C0E), 0.0f, static_cast<float>(height), false));
        g.fillRoundedRectangle(r, 3.0f);
        g.setColour(juce::Colour(0xFF42413D));
        g.drawRoundedRectangle(r, 3.0f, 1.0f);

        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawHorizontalLine(1, 2.0f, static_cast<float>(width) - 2.0f);

        juce::Path arrow;
        const float ax = static_cast<float>(width) - 12.0f;
        const float ay = static_cast<float>(height) * 0.5f - 2.0f;
        arrow.addTriangle(ax - 3.5f, ay, ax + 3.5f, ay, ax, ay + 4.5f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(arrow);
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override {
        const bool compact = static_cast<bool>(box.getProperties().getWithDefault("compactCombo", false));
        return juce::Font(juce::FontOptions(compact ? 11.5f : 13.0f, juce::Font::bold));
    }

    static void drawWalnutCheeks(juce::Graphics& g, int totalW, int totalH, int cheekW) {
        auto drawCheek = [&](int xStart, bool isLeft) {
            auto r = juce::Rectangle<float>(static_cast<float>(xStart), 0.0f,
                                            static_cast<float>(cheekW), static_cast<float>(totalH));

            juce::ColourGradient base(juce::Colour(0xFF5E361A), r.getX(), 0.0f,
                                      juce::Colour(0xFF2E1709), r.getRight(), 0.0f, false);
            if (!isLeft) {
                base = juce::ColourGradient(juce::Colour(0xFF2E1709), r.getX(), 0.0f,
                                            juce::Colour(0xFF5E361A), r.getRight(), 0.0f, false);
            }
            g.setGradientFill(base);
            g.fillRect(r);

            for (int i = 0; i < 14; ++i) {
                const float gx = r.getX() + (static_cast<float>(i) + 0.5f) * (r.getWidth() / 14.0f);
                g.setColour((i % 3 == 0 ? juce::Colour(0xFF1D0D04) : juce::Colour(0xFF7B4824)).withAlpha(0.22f));
                g.drawLine(gx, 0.0f, gx + ((i % 2 == 0) ? 1.5f : -1.5f), static_cast<float>(totalH), 1.4f);
            }

            juce::ColourGradient topLight(juce::Colours::white.withAlpha(0.10f), r.getX(), 0.0f,
                                          juce::Colours::black.withAlpha(0.28f), r.getX(), static_cast<float>(totalH), false);
            g.setGradientFill(topLight);
            g.fillRect(r);

            const float innerEdge = isLeft ? r.getRight() : r.getX();
            g.setColour(juce::Colour(0xFF9C6638).withAlpha(0.55f));
            g.drawLine(isLeft ? innerEdge - 1.0f : innerEdge + 1.0f, 0.0f,
                       isLeft ? innerEdge - 1.0f : innerEdge + 1.0f, static_cast<float>(totalH), 1.5f);

            g.setColour(juce::Colours::black.withAlpha(0.68f));
            g.fillRect(isLeft ? innerEdge : innerEdge - 6.0f, 0.0f, 6.0f, static_cast<float>(totalH));
        };

        drawCheek(0, true);
        drawCheek(totalW - cheekW, false);
    }
};
