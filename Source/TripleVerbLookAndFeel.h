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
                          float rotaryEndAngle, juce::Slider&) override {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height));
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.40f;
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Crisp radial dial ticks
        constexpr int numTicks = 11;
        for (int i = 0; i < numTicks; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
            const float tickAngle = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const bool isMajor = (i == 0 || i == 5 || i == numTicks - 1);
            const float rInner = radius + 4.0f;
            const float rOuter = radius + (isMajor ? 9.5f : 6.5f);

            g.setColour(isMajor ? juce::Colour(0xFFF0ECE4) : juce::Colour(0xFF8C9098));
            g.drawLine(cx + std::sin(tickAngle) * rInner,
                       cy - std::cos(tickAngle) * rInner,
                       cx + std::sin(tickAngle) * rOuter,
                       cy - std::cos(tickAngle) * rOuter,
                       isMajor ? 1.55f : 1.0f);
        }

        // Directional overhead-lit drop shadow cast slightly downward
        g.setColour(juce::Colours::black.withAlpha(0.32f));
        g.fillEllipse(cx - radius - 1.0f, cy - radius + 3.0f, (radius + 1.0f) * 2.0f, (radius + 1.0f) * 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.62f));
        g.fillEllipse(cx - radius + 1.5f, cy - radius + 4.5f, radius * 2.0f, radius * 2.0f);

        // Fluted Moog-style dark skirt
        juce::Path skirt;
        constexpr int flutes = 12;
        constexpr int steps = flutes * 8;
        for (int i = 0; i <= steps; ++i) {
            const float a = angle + (juce::MathConstants<float>::twoPi * static_cast<float>(i)) / static_cast<float>(steps);
            const float fluteR = radius * (0.94f + 0.06f * std::cos(static_cast<float>(flutes) * (a - angle)));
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
        g.strokePath(skirt, juce::PathStrokeType(0.95f));

        // Recessed dark collar groove around the silver cap
        const float capR = radius * 0.70f;
        g.setColour(juce::Colour(0xFF0B0C0E));
        g.fillEllipse(cx - capR - 1.3f, cy - capR - 1.3f, (capR + 1.3f) * 2.0f, (capR + 1.3f) * 2.0f);

        // Shiny spun-aluminum / silver metallic cap
        {
            juce::Graphics::ScopedSaveState saved(g);
            juce::Path capClip;
            capClip.addEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
            g.reduceClipRegion(capClip);

            // Base vertical metallic silver gradient (bright top reflection + subtle lower bounce)
            juce::ColourGradient silverBase(juce::Colour(0xFFFAFAFC), cx, cy - capR,
                                            juce::Colour(0xFFD2D6DD), cx, cy + capR, false);
            silverBase.addColour(0.32, juce::Colour(0xFFD6DBE2));
            silverBase.addColour(0.55, juce::Colour(0xFF9398A2));
            silverBase.addColour(0.78, juce::Colour(0xFFB5BAC3));
            g.setGradientFill(silverBase);
            g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

            // Anisotropic radial brushed-metal sheen (hourglass specular highlight from top light)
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

            // Side brushed-steel shading for high metallic contrast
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

            // Subtle concentric lathe-turned micro-rings
            g.setColour(juce::Colours::black.withAlpha(0.07f));
            g.drawEllipse(cx - capR * 0.82f, cy - capR * 0.82f, capR * 1.64f, capR * 1.64f, 0.75f);
            g.drawEllipse(cx - capR * 0.58f, cy - capR * 0.58f, capR * 1.16f, capR * 1.16f, 0.75f);
            g.setColour(juce::Colours::white.withAlpha(0.14f));
            g.drawEllipse(cx - capR * 0.70f, cy - capR * 0.70f, capR * 1.40f, capR * 1.40f, 0.75f);
        }

        // Crisp overhead specular bevel rim around the silver cap
        juce::ColourGradient capRimGrad(juce::Colours::white.withAlpha(0.88f), cx, cy - capR,
                                        juce::Colour(0xFF52565E).withAlpha(0.85f), cx, cy + capR, false);
        g.setGradientFill(capRimGrad);
        g.drawEllipse(cx - capR + 0.5f, cy - capR + 0.5f, (capR - 0.5f) * 2.0f, (capR - 0.5f) * 2.0f, 1.15f);

        // High-contrast pointer: white index on dark skirt + dark machined indicator on silver cap
        const auto rotTransform = juce::AffineTransform::rotation(angle).translated(cx, cy);

        juce::Path skirtPointer;
        skirtPointer.addRoundedRectangle(-1.5f, -radius * 0.96f, 3.0f, radius * 0.25f, 0.9f);
        skirtPointer.applyTransform(rotTransform);
        g.setColour(juce::Colour(0xFFFAF7F0));
        g.fillPath(skirtPointer);

        juce::Path capPointer;
        capPointer.addRoundedRectangle(-1.35f, -capR * 0.92f, 2.7f, capR * 0.62f, 0.9f);
        capPointer.applyTransform(rotTransform);
        g.setColour(juce::Colour(0xFF141619));
        g.fillPath(capPointer);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour&, bool isHighlighted, bool isDown) override {
        auto r = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool active = button.getToggleState();

        juce::Colour ledCol = button.getProperties().contains("ledColour")
            ? juce::Colour::fromString(button.getProperties()["ledColour"].toString())
            : juce::Colour(0xFFD4A44C);

        g.setColour(juce::Colour(0xFF0A0B0D));
        g.fillRoundedRectangle(r, 3.0f);

        auto face = r.reduced(1.5f);
        juce::Colour topCol = isDown ? juce::Colour(0xFF1A1C20)
                            : active ? juce::Colour(0xFF2D3137)
                                     : (isHighlighted ? juce::Colour(0xFF272A30) : juce::Colour(0xFF212429));
        juce::Colour botCol = juce::Colour(0xFF131518);

        g.setGradientFill(juce::ColourGradient(topCol, face.getX(), face.getY(),
                                               botCol, face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle(face, 2.5f);

        g.setColour(active ? ledCol.withAlpha(0.70f) : juce::Colour(0xFF363A42));
        g.drawRoundedRectangle(face, 2.5f, 1.0f);

        // Overhead specular top-edge highlight catch
        g.setColour(juce::Colours::white.withAlpha(active ? 0.18f : 0.10f));
        g.drawHorizontalLine(static_cast<int>(face.getY()) + 1, face.getX() + 2.0f, face.getRight() - 2.0f);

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

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) override {
        auto r = button.getLocalBounds().withTrimmedTop(5);
        const bool active = button.getToggleState();
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.setColour(active ? juce::Colour(0xFFFAF6EE) : juce::Colour(0xFFA6AAB2));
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

        // Overhead specular top catch
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawHorizontalLine(1, 2.0f, static_cast<float>(width) - 2.0f);

        juce::Path arrow;
        const float ax = static_cast<float>(width) - 14.0f;
        const float ay = static_cast<float>(height) * 0.5f - 2.0f;
        arrow.addTriangle(ax - 4.0f, ay, ax + 4.0f, ay, ax, ay + 5.0f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(arrow);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override {
        return juce::Font(juce::FontOptions(13.0f, juce::Font::bold));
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

            // Overhead studio light gradient across the wood cheeks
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
