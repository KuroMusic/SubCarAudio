#pragma once
#include "PluginProcessor.h"
#include "UI/UIComponents.h"

class SubCarAudioEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SubCarAudioEditor (SubCarAudioProcessor&);
    ~SubCarAudioEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kUserBaseId = 1000;   // IDs de presets de usuario en el ComboBox

    void timerCallback() override;

    void refreshPresetList();
    void selectUserFile (const juce::File& file);
    void applyPresetSelection (int id);
    void savePreset();
    void renamePreset();
    void deletePreset();
    void exportWav();

    SubCarAudioProcessor& proc;
    NeonLookAndFeel laf;

    juce::Label titleLabel;

    // Barra superior
    juce::ComboBox presetBox, noteBox, lenBox;
    juce::TextButton btnSave   { "Guardar" };
    juce::TextButton btnRename { "Renombrar" };
    juce::TextButton btnDelete { "Borrar" };
    juce::TextButton btnExport { "Exportar .WAV" };

    // Controles de car audio
    juce::TextButton btnCar  { "ACTIVO" };
    juce::TextButton btnMono { "MONO SUB <110Hz" };
    juce::TextButton btnHpf  { "HPF" };
    juce::TextButton btnSoft { "SOFT CLIPPER" };
    juce::TextButton btnAuto { "MODO AUTO" };
    juce::ComboBox hpfBox;

    // Paneles
    Panel pSynth    { "SÍNTESIS Y MOTOR DE TRANSIENTES" };
    Panel pAnalysis { "ANÁLISIS CIENTÍFICO Y DINÁMICA" };
    Panel pDyn      { "DINÁMICA DIVIDIDA (SUBIDAS Y BAJADAS)" };
    Panel pCar      { "COMPENSACIÓN DE CABINA DE AUTO" };
    Panel pMeter    { "MEDICIÓN MASTER Y SALIDA" };

    // Sliders de parámetros
    ParamSlider golpe;
    ParamSlider fuerza;
    ParamSlider profundidad;
    ParamSlider especial;
    ParamSlider glide;
    ParamSlider decay;
    ParamSlider dynUp;
    ParamSlider dynDown;
    ParamSlider carFreq;
    ParamSlider carBoost;

    // Master
    juce::Slider limSlider, outSlider;
    juce::Label limLabel, outLabel, peakLabel, picoLabel;

    SpectrumView spectrum;
    MeterView peakMeter, picoMeter;

    // Estado de presets y de exportación
    juce::Array<juce::File> userPresets;
    std::vector<float> spectrumBuf;
    std::unique_ptr<juce::FileChooser> chooser;

    // Attachments (se crean en el constructor, después de los controles)
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attCar, attMono, attHpf, attSoft, attAuto;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attHpfBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attLim, attOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubCarAudioEditor)
};
