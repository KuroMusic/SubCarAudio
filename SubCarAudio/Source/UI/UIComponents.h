#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <vector>

namespace Theme
{
    inline const juce::Colour bg       (0xff0a0c0fu);
    inline const juce::Colour bgDeep   (0xff07090bu);
    inline const juce::Colour panel    (0xff111418u);
    inline const juce::Colour border   (0xff262c33u);
    inline const juce::Colour grid     (0xff1c2229u);
    inline const juce::Colour track    (0xff1d232bu);
    inline const juce::Colour thumb    (0xffe8f7ffu);
    inline const juce::Colour btn      (0xff12161bu);
    inline const juce::Colour btnOn    (0xff0d2a33u);
    inline const juce::Colour cyan     (0xff22e5ffu);
    inline const juce::Colour text     (0xffdfe7f0u);
    inline const juce::Colour dim      (0xff6b7785u);
}

// Tema oscuro con acentos cian neón.
class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Theme::bg);
        setColour (juce::Slider::trackColourId, Theme::cyan);
        setColour (juce::Slider::backgroundColourId, Theme::track);
        setColour (juce::Slider::thumbColourId, Theme::thumb);
        setColour (juce::Slider::textBoxTextColourId, Theme::text);
        setColour (juce::Slider::textBoxBackgroundColourId, Theme::bg);
        setColour (juce::Slider::textBoxOutlineColourId, Theme::border);
        setColour (juce::TextButton::buttonColourId, Theme::btn);
        setColour (juce::TextButton::buttonOnColourId, Theme::btnOn);
        setColour (juce::TextButton::textColourOffId, Theme::dim);
        setColour (juce::TextButton::textColourOnId, Theme::cyan);
        setColour (juce::ComboBox::backgroundColourId, Theme::btn);
        setColour (juce::ComboBox::textColourId, Theme::text);
        setColour (juce::ComboBox::outlineColourId, Theme::border);
        setColour (juce::ComboBox::arrowColourId, Theme::cyan);
        setColour (juce::PopupMenu::backgroundColourId, Theme::panel);
        setColour (juce::PopupMenu::textColourId, Theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::btnOn);
        setColour (juce::PopupMenu::highlightedTextColourId, Theme::cyan);
        setColour (juce::Label::textColourId, Theme::text);
        setColour (juce::AlertWindow::backgroundColourId, Theme::panel);
        setColour (juce::AlertWindow::textColourId, Theme::text);
        setColour (juce::AlertWindow::outlineColourId, Theme::border);
    }
};

// Contenedor con borde redondeado y título en mayúsculas.
class Panel : public juce::Component
{
public:
    explicit Panel (juce::String title) : titleText (std::move (title)) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Theme::border);
        g.drawRoundedRectangle (b, 8.0f, 1.0f);

        g.setColour (Theme::text);
        g.setFont (juce::Font (12.0f, juce::Font::bold));
        g.drawText (titleText, getLocalBounds().withHeight (28).reduced (14, 0),
                    juce::Justification::centredLeft, true);
    }

private:
    juce::String titleText;
};

// Slider horizontal con título, valor formateado y pista de uso.
// Está ligado al parámetro del APVTS y se actualiza en ambos sentidos.
class ParamSlider : public juce::Component, private juce::Slider::Listener
{
public:
    struct Fmt
    {
        int decimals = 1;
        juce::String suffix;
        bool plus = false;   // muestra "+" en valores positivos
    };

    ParamSlider (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
                 juce::String title, juce::String hint, Fmt fmt)
        : titleLabel(), valueLabel(), hintLabel(), format (std::move (fmt)), hintText (std::move (hint))
    {
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.addListener (this);

        titleLabel.setText (title, juce::dontSendNotification);
        titleLabel.setFont (juce::Font (11.0f));
        titleLabel.setColour (juce::Label::textColourId, Theme::text);

        valueLabel.setJustificationType (juce::Justification::centredRight);
        valueLabel.setFont (juce::Font (11.0f));
        valueLabel.setColour (juce::Label::textColourId, Theme::cyan);

        hintLabel.setText (hintText, juce::dontSendNotification);
        hintLabel.setFont (juce::Font (10.0f));
        hintLabel.setColour (juce::Label::textColourId, Theme::dim);

        addAndMakeVisible (titleLabel);
        addAndMakeVisible (valueLabel);
        addAndMakeVisible (slider);
        addAndMakeVisible (hintLabel);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
        sliderValueChanged (&slider);
    }

    ~ParamSlider() override { slider.removeListener (this); }

    void resized() override
    {
        auto b = getLocalBounds();
        auto top = b.removeFromTop (16);
        valueLabel.setBounds (top.removeFromRight (90));
        titleLabel.setBounds (top);
        b.removeFromTop (2);
        hintLabel.setBounds (b.removeFromBottom (14));
        slider.setBounds (b.reduced (0, 2));
    }

private:
    void sliderValueChanged (juce::Slider* s) override
    {
        const auto v = static_cast<float> (s->getValue());
        const juce::String sign = (format.plus && v > 0.0f) ? "+" : "";
        valueLabel.setText (sign + juce::String (v, format.decimals) + format.suffix,
                            juce::dontSendNotification);
    }

    juce::Label titleLabel, valueLabel, hintLabel;
    Fmt format;
    juce::String hintText;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Analizador de espectro en escala logarítmica de 20 a 200 Hz.
class SpectrumView : public juce::Component
{
public:
    void setData (const std::vector<float>& newData, double binHz)
    {
        data = newData;
        binHzValue = binHz;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto plot = getLocalBounds().toFloat().reduced (8.0f).withTrimmedBottom (16.0f);
        g.setColour (Theme::bgDeep);
        g.fillRoundedRectangle (plot, 4.0f);

        constexpr float minDb = -90.0f, maxDb = 0.0f;
        auto xOf = [&] (double f) {
            return plot.getX() + plot.getWidth()
                   * static_cast<float> (std::log (f / minHz) / std::log (maxHz / minHz));
        };
        auto yOf = [&] (float db) {
            const float t = juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
            return plot.getBottom() - t * plot.getHeight();
        };

        // Rejilla
        g.setColour (Theme::grid);
        for (float db = -20.0f; db > minDb; db -= 20.0f)
            g.drawHorizontalLine ((int) yOf (db), plot.getX(), plot.getRight());

        g.setFont (juce::Font (10.0f));
        for (double f : { 20.0, 30.0, 40.0, 50.0, 60.0, 80.0, 100.0, 150.0, 200.0 })
        {
            const float x = xOf (f);
            g.setColour (Theme::grid);
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (Theme::dim);
            g.drawText (juce::String ((int) f) + "Hz",
                        juce::Rectangle<float> (x - 25.0f, plot.getBottom() + 2.0f, 50.0f, 12.0f),
                        juce::Justification::centred, false);
        }

        if (data.empty() || binHzValue <= 0.0)
            return;

        // Curva y pico
        juce::Path path;
        bool started = false;
        double peakHz = 0.0;
        float peakDb = -200.0f;

        for (size_t i = 1; i < data.size(); ++i)
        {
            const double f = (double) i * binHzValue;
            if (f < minHz || f > maxHz)
                continue;

            const float db = data[i];
            if (db > peakDb)
            {
                peakDb = db;
                peakHz = f;
            }

            const float x = xOf (f);
            const float y = yOf (db);
            if (! started)
            {
                path.startNewSubPath (x, y);
                started = true;
            }
            else
            {
                path.lineTo (x, y);
            }
        }

        g.setColour (Theme::cyan);
        g.strokePath (path, juce::PathStrokeType (1.6f));

        g.setFont (juce::Font (12.0f));
        g.drawText (juce::String (peakHz, 1) + " Hz  |  " + juce::String (peakDb, 1) + " dB",
                    plot.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topRight, false);
    }

private:
    static constexpr double minHz = 20.0;
    static constexpr double maxHz = 200.0;

    std::vector<float> data;
    double binHzValue = 0.0;
};

// Medidor vertical con segmentos. Recibe el nivel en dB (-60 .. 0).
class MeterView : public juce::Component
{
public:
    void setLevelDb (float db)
    {
        levelDb = db;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0d1013u));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (Theme::border);
        g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);

        const auto inner = b.reduced (5.0f);
        const float t = juce::jlimit (0.0f, 1.0f, (levelDb + 60.0f) / 60.0f);

        for (float y = inner.getBottom(); y > inner.getY(); y -= 4.0f)
        {
            const float segT = (inner.getBottom() - y) / inner.getHeight();
            if (segT <= t)
                g.setColour (segT > 0.9f ? juce::Colour (0xffff5c5cu) : Theme::cyan);
            else
                g.setColour (juce::Colour (0xff1a2026u));

            g.fillRect (inner.getX(), y - 3.0f, inner.getWidth(), 3.0f);
        }
    }

private:
    float levelDb = -60.0f;
};
