#include "PluginEditor.h"
#include "PresetManager.h"

namespace
{
    // Muestra un cuadro con campo de texto de forma asíncrona (compatible con JUCE 8).
    void askForNameAsync (const juce::String& title,
                          const juce::String& initial,
                          juce::Component* associatedComponent,
                          std::function<void (bool ok, const juce::String& value)> onComplete)
    {
        auto* window = new juce::AlertWindow (title, "Escribe un nombre:", juce::MessageBoxIconType::NoIcon, associatedComponent);
        window->addTextEditor ("name", initial);
        window->addButton ("Aceptar", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        window->enterModalState (true, juce::ModalCallbackFunction::create ([window, onComplete = std::move (onComplete)] (int result)
        {
            const juce::String name = window->getTextEditorContents ("name").trim();
            delete window;

            if (onComplete)
                onComplete (result == 1 && name.isNotEmpty(), name);
        }), true);
    }
}

SubCarAudioEditor::SubCarAudioEditor (SubCarAudioProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      golpe (p.apvts, ParamIDs::golpe, "GOLPE (ATAQUE / PEGADA)",
             "Envolvente de pitch y pico de transiente", { 1, " ms" }),
      fuerza (p.apvts, ParamIDs::fuerza, "FUERZA (SATURACIÓN / VOLUMEN)",
              "Saturación armónica y cuerpo", { 1, " dB", true }),
      profundidad (p.apvts, ParamIDs::profundidad, "PROFUNDIDAD (SUB-GRAVES)",
                   "Presencia de subwoofer 30-80 Hz", { 0, " %" }),
      especial (p.apvts, ParamIDs::especial, "ESPECIAL (CARÁCTER AUTO)",
                "Armónicos y sub en mono / medios en estéreo", { 0, " %" }),
      glide (p.apvts, ParamIDs::glide, "GLIDE", "Portamento entre notas", { 0, " ms" }),
      decay (p.apvts, ParamIDs::decay, "DECAY / COLA", "Caída de la envolvente", { 2, " s" }),
      dynUp (p.apvts, ParamIDs::dynSubida, "SUBIDAS (ATAQUE / RISE)",
             "Modelado de dinámica independiente", { 1, " dB", true }),
      dynDown (p.apvts, ParamIDs::dynBajada, "BAJADAS (DECAY / CAÍDA)", "", { 1, " dB" }),
      carFreq (p.apvts, ParamIDs::carFreq, "FRECUENCIA CABINA", "Centro del realce", { 0, " Hz" }),
      carBoost (p.apvts, ParamIDs::carBoost, "REALCE CABINA", "Ganancia del realce", { 1, " dB", true })
{
    setLookAndFeel (&laf);
    setSize (1100, 600);

    // Título
    titleLabel.setText ("SUB_CAR_AUDIO // MOTOR DE BAJOS PARA REGGAETÓN [VST3]", juce::dontSendNotification);
    titleLabel.setJustificationType (juce::Justification::centred);
    titleLabel.setColour (juce::Label::textColourId, Theme::dim);
    titleLabel.setFont (juce::Font (12.0f));

    // Barra superior: presets, nota y exportación
    presetBox.onChange = [this] { applyPresetSelection (presetBox.getSelectedId()); };
    btnSave.onClick    = [this] { savePreset(); };
    btnRename.onClick  = [this] { renamePreset(); };
    btnDelete.onClick  = [this] { deletePreset(); };
    btnExport.onClick  = [this] { exportWav(); };

    for (int n = 24; n <= 36; ++n)
        noteBox.addItem (juce::MidiMessage::getMidiNoteName (n, true, true, 3), n + 1);
    noteBox.setSelectedId (37, juce::dontSendNotification);   // C1 por defecto (IDs = nota + 1)

    for (int s = 1; s <= 4; ++s)
        lenBox.addItem (juce::String (s) + " s", s);
    lenBox.setSelectedId (2, juce::dontSendNotification);

    hpfBox.addItem ("20 Hz", 1);
    hpfBox.addItem ("25 Hz", 2);
    hpfBox.addItem ("30 Hz", 3);
    hpfBox.addItem ("35 Hz", 4);

    for (auto* b : { &btnCar, &btnMono, &btnHpf, &btnSoft, &btnAuto })
        b->setClickingTogglesState (true);

    // Attachments: enlazan cada control con su parámetro
    auto& apvts = proc.apvts;
    attCar    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::carOn, btnCar);
    attMono   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::monoSub, btnMono);
    attHpf    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::hpfOn, btnHpf);
    attSoft   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::softClip, btnSoft);
    attAuto   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::autoMode, btnAuto);
    attHpfBox = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ParamIDs::hpfHz, hpfBox);

    // Master: sliders verticales con valor debajo
    limSlider.setSliderStyle (juce::Slider::LinearVertical);
    limSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
    outSlider.setSliderStyle (juce::Slider::LinearVertical);
    outSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
    attLim = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::limiter, limSlider);
    attOut = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::output, outSlider);

    limLabel.setText ("LIMITADOR / TECHO", juce::dontSendNotification);
    outLabel.setText ("SALIDA MASTER", juce::dontSendNotification);
    peakLabel.setText ("Peak", juce::dontSendNotification);
    picoLabel.setText ("Pico", juce::dontSendNotification);
    for (auto* l : { &limLabel, &outLabel, &peakLabel, &picoLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (juce::Font (10.0f));
        l->setColour (juce::Label::textColourId, Theme::dim);
    }

    // Añadir componentes
    addAndMakeVisible (titleLabel);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (btnSave);
    addAndMakeVisible (btnRename);
    addAndMakeVisible (btnDelete);
    addAndMakeVisible (noteBox);
    addAndMakeVisible (lenBox);
    addAndMakeVisible (btnExport);

    addAndMakeVisible (pSynth);
    addAndMakeVisible (pAnalysis);
    addAndMakeVisible (pDyn);
    addAndMakeVisible (pCar);
    addAndMakeVisible (pMeter);

    pSynth.addAndMakeVisible (golpe);
    pSynth.addAndMakeVisible (fuerza);
    pSynth.addAndMakeVisible (profundidad);
    pSynth.addAndMakeVisible (especial);
    pSynth.addAndMakeVisible (glide);
    pSynth.addAndMakeVisible (decay);

    pAnalysis.addAndMakeVisible (spectrum);

    pDyn.addAndMakeVisible (dynUp);
    pDyn.addAndMakeVisible (dynDown);

    pCar.addAndMakeVisible (btnCar);
    pCar.addAndMakeVisible (carFreq);
    pCar.addAndMakeVisible (carBoost);
    pCar.addAndMakeVisible (btnMono);
    pCar.addAndMakeVisible (btnHpf);
    pCar.addAndMakeVisible (hpfBox);
    pCar.addAndMakeVisible (btnSoft);
    pCar.addAndMakeVisible (btnAuto);

    pMeter.addAndMakeVisible (peakMeter);
    pMeter.addAndMakeVisible (picoMeter);
    pMeter.addAndMakeVisible (peakLabel);
    pMeter.addAndMakeVisible (picoLabel);
    pMeter.addAndMakeVisible (limLabel);
    pMeter.addAndMakeVisible (outLabel);
    pMeter.addAndMakeVisible (limSlider);
    pMeter.addAndMakeVisible (outSlider);

    refreshPresetList();
    startTimerHz (30);
}

SubCarAudioEditor::~SubCarAudioEditor()
{
    setLookAndFeel (nullptr);
}

void SubCarAudioEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
}

void SubCarAudioEditor::resized()
{
    // Barra superior
    titleLabel.setBounds (0, 4, getWidth(), 20);
    presetBox.setBounds (20, 30, 280, 34);
    btnSave.setBounds (310, 30, 80, 34);
    btnRename.setBounds (398, 30, 96, 34);
    btnDelete.setBounds (502, 30, 80, 34);
    noteBox.setBounds (700, 30, 90, 34);
    lenBox.setBounds (800, 30, 90, 34);
    btnExport.setBounds (900, 30, 180, 34);

    // Paneles
    pSynth.setBounds (20, 76, 300, 514);
    pAnalysis.setBounds (330, 76, 480, 200);
    pDyn.setBounds (330, 286, 480, 110);
    pCar.setBounds (330, 406, 480, 184);
    pMeter.setBounds (820, 76, 260, 514);

    // Síntesis (relativo a pSynth)
    golpe.setBounds (14, 36, 272, 62);
    fuerza.setBounds (14, 104, 272, 62);
    profundidad.setBounds (14, 172, 272, 62);
    especial.setBounds (14, 240, 272, 62);
    glide.setBounds (14, 318, 128, 62);
    decay.setBounds (158, 318, 128, 62);

    // Análisis (relativo a pAnalysis)
    spectrum.setBounds (10, 30, 460, 160);

    // Dinámica (relativo a pDyn)
    dynUp.setBounds (14, 30, 220, 62);
    dynDown.setBounds (246, 30, 220, 62);

    // Cabina (relativo a pCar)
    btnCar.setBounds (14, 40, 100, 28);
    carFreq.setBounds (130, 30, 160, 62);
    carBoost.setBounds (300, 30, 166, 62);
    btnMono.setBounds (14, 130, 110, 28);
    btnHpf.setBounds (130, 130, 62, 28);
    hpfBox.setBounds (198, 130, 78, 28);
    btnSoft.setBounds (282, 130, 100, 28);
    btnAuto.setBounds (388, 130, 78, 28);

    // Medición (relativo a pMeter)
    peakMeter.setBounds (20, 70, 40, 340);
    picoMeter.setBounds (66, 70, 40, 340);
    peakLabel.setBounds (20, 418, 40, 16);
    picoLabel.setBounds (66, 418, 40, 16);
    limLabel.setBounds (118, 40, 70, 28);
    limSlider.setBounds (126, 70, 56, 380);
    outLabel.setBounds (190, 40, 66, 28);
    outSlider.setBounds (196, 70, 56, 380);
}

void SubCarAudioEditor::timerCallback()
{
    peakMeter.setLevelDb (proc.getMeterPeakDb());
    picoMeter.setLevelDb (proc.getMeterRmsDb());

    if (proc.pullSpectrum (spectrumBuf))
        spectrum.setData (spectrumBuf, proc.getSpectrumBinHz());
}

// ---------- Presets ----------

void SubCarAudioEditor::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification);

    const auto factory = getFactoryPresets();
    for (size_t i = 0; i < factory.size(); ++i)
        presetBox.addItem (factory[i].name, (int) i + 1);

    userPresets = PresetManager::listUserPresets();
    for (int i = 0; i < userPresets.size(); ++i)
        presetBox.addItem ("[Usuario] " + userPresets[i].getFileNameWithoutExtension(), kUserBaseId + i);

    presetBox.setSelectedId (1, juce::dontSendNotification);
}

void SubCarAudioEditor::selectUserFile (const juce::File& file)
{
    refreshPresetList();
    const int idx = userPresets.indexOf (file);
    if (idx >= 0)
        presetBox.setSelectedId (kUserBaseId + idx, juce::dontSendNotification);
}

void SubCarAudioEditor::applyPresetSelection (int id)
{
    const auto factory = getFactoryPresets();

    if (id >= 1 && id <= (int) factory.size())
    {
        PresetManager::applyPreset (proc.apvts, factory[(size_t) (id - 1)].values);
    }
    else if (id >= kUserBaseId)
    {
        const int idx = id - kUserBaseId;
        if (juce::isPositiveAndBelow (idx, userPresets.size()))
            PresetManager::loadPresetFile (proc.apvts, userPresets[idx]);
    }
}

void SubCarAudioEditor::savePreset()
{
    askForNameAsync ("Guardar preset", "Mi bajo 808", this,
        [this] (bool ok, const juce::String& name)
        {
            if (! ok)
                return;

            juce::File file;
            if (PresetManager::saveUserPreset (proc.apvts, name, file))
                selectUserFile (file);
        });
}

void SubCarAudioEditor::renamePreset()
{
    const int idx = presetBox.getSelectedId() - kUserBaseId;
    if (! juce::isPositiveAndBelow (idx, userPresets.size()))
        return; // solo se renombran presets de usuario

    const auto source = userPresets[idx];

    askForNameAsync ("Renombrar preset", source.getFileNameWithoutExtension(), this,
        [this, source] (bool ok, const juce::String& newName)
        {
            if (! ok)
                return;

            juce::File out;
            if (PresetManager::renameUserPreset (source, newName, out))
                selectUserFile (out);
        });
}

void SubCarAudioEditor::deletePreset()
{
    const int idx = presetBox.getSelectedId() - kUserBaseId;
    if (! juce::isPositiveAndBelow (idx, userPresets.size()))
        return; // los presets de fábrica no se borran

    const auto file = userPresets[idx];
    const juce::String message = "¿Borrar \"" + file.getFileNameWithoutExtension() + "\"? Esta acción no se puede deshacer.";

    juce::NativeMessageBox::showOkCancelBox (
        juce::MessageBoxIconType::WarningIcon,
        "Borrar preset",
        message,
        this,
        juce::ModalCallbackFunction::create ([this, file] (int result)
        {
            if (result != 0 && PresetManager::deleteUserPreset (file))
                refreshPresetList();
        }));
}

// ---------- Exportación ----------

void SubCarAudioEditor::exportWav()
{
    const int note = noteBox.getSelectedId() - 1;
    const double seconds = (double) lenBox.getSelectedId();

    chooser = std::make_unique<juce::FileChooser> (
        "Exportar bajo como WAV",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("bajo_reggaeton.wav"),
        "*.wav");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, note, seconds] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file == juce::File {})
                                  return;

                              proc.exportWav (file.withFileExtension (".wav"), note, seconds);
                          });
}
