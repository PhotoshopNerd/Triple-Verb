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

        constexpr int numTicks = 11;
        for (int i = 0; i < numTicks; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
            const float tickAngle = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const bool isMajor = (i == 0 || i == 5 || i == numTicks - 1);
            const float rInner = radius + 4.0f;
            const float rOuter = radius + (isMajor ? 9.5f : 6.5f);

            g.setColour(isMajor ? juce::Colour(0xFFE5DFD5) : juce::Colour(0xFF7B7D82));
            g.drawLine(cx + std::sin(tickAngle) * rInner,
                       cy - std::cos(tickAngle) * rInner,
                       cx + std::sin(tickAngle) * rOuter,
                       cy - std::cos(tickAngle) * rOuter,
                       isMajor ? 1.6f : 1.0f);
        }

        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(cx - radius + 2.0f, cy - radius + 4.0f, radius * 2.0f, radius * 2.0f);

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

        juce::ColourGradient skirtGrad(juce::Colour(0xFF2B2D31), cx - radius * 0.5f, cy - radius * 0.6f,
                                       juce::Colour(0xFF0A0B0D), cx + radius * 0.6f, cy + radius * 0.7f, false);
        g.setGradientFill(skirtGrad);
        g.fillPath(skirt);
        g.setColour(juce::Colour(0xFF3E4046));
        g.strokePath(skirt, juce::PathStrokeType(0.9f));

        const float capR = radius * 0.68f;
        juce::ColourGradient capGrad(juce::Colour(0xFFDEDCD7), cx - capR * 0.6f, cy - capR * 0.6f,
                                     juce::Colour(0xFF7D7E82), cx + capR * 0.7f, cy + capR * 0.7f, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        g.setColour(juce::Colour(0xFF1A1C1F));
        g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.4f);

        const float innerCapR = capR * 0.76f;
        juce::ColourGradient innerGrad(juce::Colour(0xFFC8C7C3), cx - innerCapR, cy - innerCapR,
                                       juce::Colour(0xFF93969B), cx + innerCapR, cy + innerCapR, false);
        g.setGradientFill(innerGrad);
        g.fillEllipse(cx - innerCapR, cy - innerCapR, innerCapR * 2.0f, innerCapR * 2.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle(-1.4f, -radius * 0.94f, 2.8f, radius * 0.58f, 1.0f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour(juce::Colour(0xFFFBF8F2));
        g.fillPath(pointer);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour&, bool isHighlighted, bool isDown) override {
        auto r = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool active = button.getToggleState();

        juce::Colour ledCol = button.getProperties().contains("ledColour")
            ? juce::Colour::fromString(button.getProperties()["ledColour"].toString())
            : juce::Colour(0xFFD4A44C);

        g.setColour(juce::Colour(0xFF0B0C0E));
        g.fillRoundedRectangle(r, 3.0f);

        auto face = r.reduced(1.5f);
        juce::Colour topCol = isDown ? juce::Colour(0xFF181A1D)
                            : active ? juce::Colour(0xFF282B30)
                                     : (isHighlighted ? juce::Colour(0xFF24272B) : juce::Colour(0xFF1E2024));
        juce::Colour botCol = juce::Colour(0xFF141619);

        g.setGradientFill(juce::ColourGradient(topCol, face.getX(), face.getY(),
                                               botCol, face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle(face, 2.5f);

        g.setColour(active ? ledCol.withAlpha(0.65f) : juce::Colour(0xFF34383E));
        g.drawRoundedRectangle(face, 2.5f, 1.0f);

        auto ledBar = juce::Rectangle<float>(face.getX() + 6.0f, face.getY() + 3.0f,
                                             face.getWidth() - 12.0f, 3.0f);
        if (active) {
            g.setColour(ledCol.withAlpha(0.28f));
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
        g.setColour(active ? juce::Colour(0xFFFAF6EE) : juce::Colour(0xFFA0A4AB));
        g.drawFittedText(button.getButtonText(), r, juce::Justification::centred, 1);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override {
        auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        g.setColour(juce::Colour(0xFF0D0F11));
        g.fillRoundedRectangle(r, 3.0f);
        g.setColour(juce::Colour(0xFF3D3C38));
        g.drawRoundedRectangle(r, 3.0f, 1.0f);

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

            juce::ColourGradient base(juce::Colour(0xFF5A3318), r.getX(), 0.0f,
                                      juce::Colour(0xFF2E1709), r.getRight(), 0.0f, false);
            if (!isLeft) {
                base = juce::ColourGradient(juce::Colour(0xFF2E1709), r.getX(), 0.0f,
                                            juce::Colour(0xFF5A3318), r.getRight(), 0.0f, false);
            }
            g.setGradientFill(base);
            g.fillRect(r);

            for (int i = 0; i < 14; ++i) {
                const float gx = r.getX() + (static_cast<float>(i) + 0.5f) * (r.getWidth() / 14.0f);
                g.setColour((i % 3 == 0 ? juce::Colour(0xFF1D0D04) : juce::Colour(0xFF7B4824)).withAlpha(0.22f));
                g.drawLine(gx, 0.0f, gx + ((i % 2 == 0) ? 1.5f : -1.5f), static_cast<float>(totalH), 1.4f);
            }

            const float innerEdge = isLeft ? r.getRight() : r.getX();
            g.setColour(juce::Colour(0xFF9C6638).withAlpha(0.55f));
            g.drawLine(isLeft ? innerEdge - 1.0f : innerEdge + 1.0f, 0.0f,
                       isLeft ? innerEdge - 1.0f : innerEdge + 1.0f, static_cast<float>(totalH), 1.5f);

            g.setColour(juce::Colours::black.withAlpha(0.65f));
            g.fillRect(isLeft ? innerEdge : innerEdge - 6.0f, 0.0f, 6.0f, static_cast<float>(totalH));
        };

        drawCheek(0, true);
        drawCheek(totalW - cheekW, false);
    }
};
