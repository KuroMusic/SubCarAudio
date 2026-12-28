#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>


SubCarAudioProcessor::SubCarAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Salida", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

SubCarAudioProcessor::~SubCarAudioProcessor() = default;

void SubCarAudioProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    engine.prepare (sampleRate);
    std::fill (fftBuffer.begin(), fftBuffer.end(), 0.0f);
    fftIndex = 0;
}

bool SubCarAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Instrumento estéreo: sin entrada de audio, salida estéreo.
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

BassSettings SubCarAudioProcessor::readSettings() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    BassSettings s;
    s.golpeMs     = get (ParamIDs::golpe);
    s.fuerzaDb    = get (ParamIDs::fuerza);
    s.profundidad = get (ParamIDs::profundidad);
    s.especial    = get (ParamIDs::especial);
    s.glideMs     = get (ParamIDs::glide);
    s.decaySec    = get (ParamIDs::decay);
    s.dynSubidaDb = get (ParamIDs::dynSubida);
    s.dynBajadaDb = get (ParamIDs::dynBajada);
    s.carFreqHz   = get (ParamIDs::carFreq);
    s.carBoostDb  = get (ParamIDs::carBoost);
    s.hpfHz       = hpfChoicesHz[(size_t) juce::jlimit (0, 3, (int) get (ParamIDs::hpfHz))];
    s.limiterDb   = get (ParamIDs::limiter);
    s.outputDb    = get (ParamIDs::output);
    s.carOn       = get (ParamIDs::carOn)    > 0.5f;
    s.monoSub     = get (ParamIDs::monoSub)  > 0.5f;
    s.hpfOn       = get (ParamIDs::hpfOn)    > 0.5f;
    s.softClip    = get (ParamIDs::softClip) > 0.5f;
    s.autoMode    = get (ParamIDs::autoMode) > 0.5f;
    return s;
}

void SubCarAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (buffer.getNumChannels() < 2)
        return;

    engine.setSettings (readSettings());

    const int n = buffer.getNumSamples();
    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    // Renderiza por tramos: cada evento MIDI se aplica en su muestra exacta.
    int pos = 0;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int at = juce::jlimit (0, n, meta.samplePosition);

        if (at > pos)
        {
            engine.render (left + pos, right + pos, at - pos);
            pos = at;
        }

        if (msg.isNoteOn())
            engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
    }

    if (pos < n)
        engine.render (left + pos, right + pos, n - pos);

    pushSpectrum (left, right, n);
}

void SubCarAudioProcessor::pushSpectrum (const float* left, const float* right, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        fftBuffer[(size_t) fftIndex++] = 0.5f * (left[i] + right[i]);

        if (fftIndex == fftSize)
        {
            computeSpectrum();
            fftIndex = 0;
        }
    }
}

void SubCarAudioProcessor::computeSpectrum()
{
    window.multiplyWithWindowingTable (fftBuffer.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftBuffer.data());

    const juce::SpinLock::ScopedLockType lock (spectrumLock);
    for (int i = 0; i < fftSize / 2; ++i)
    {
        const float mag = fftBuffer[(size_t) i] / (fftSize * 0.5f);
        spectrumDb[(size_t) i] = 20.0f * std::log10 (std::max (mag, 1.0e-6f));
    }
    spectrumReady = true;
}

bool SubCarAudioProcessor::pullSpectrum (std::vector<float>& dest)
{
    const juce::SpinLock::ScopedLockType lock (spectrumLock);
    if (! spectrumReady)
        return false;

    dest = spectrumDb;
    spectrumReady = false;
    return true;
}

void SubCarAudioProcessor::exportWav (const juce::File& file, int midiNote, double seconds)
{
    constexpr double exportRate = 48000.0;
    const auto settings = readSettings();

    // Render offline con un motor independiente para no interferir con la reproducción.
    BassEngine offline;
    offline.prepare (exportRate);
    offline.setSettings (settings);
    offline.noteOn (midiNote, 1.0f);

    const int total = juce::roundToInt (juce::jmax (0.1, seconds) * exportRate);
    juce::AudioBuffer<float> out (2, total);
    offline.render (out.getWritePointer (0), out.getWritePointer (1), total);

    // Fundido de 10 ms al final para evitar un clic al cortar la cola.
    const int fade = juce::jmin (total, juce::roundToInt (0.01 * exportRate));
    for (int i = 0; i < fade; ++i)
    {
        const float g = static_cast<float> (i) / (float) fade;
        const int idx = total - 1 - i;
        out.setSample (0, idx, out.getSample (0, idx) * g);
        out.setSample (1, idx, out.getSample (1, idx) * g);
    }

    file.deleteFile();
    juce::WavAudioFormat wav;
    if (auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
    {
        if (auto writer = wav.createWriterFor (stream.get(), exportRate, 2, 24, {}, 0))
        {
            stream.release(); // el writer toma la propiedad del stream
            writer->writeFromAudioSampleBuffer (out, 0, total);
        }
    }
}

juce::AudioProcessorEditor* SubCarAudioProcessor::createEditor()
{
    return new SubCarAudioEditor (*this);
}

void SubCarAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void SubCarAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

// Punto de entrada que usa JUCE para crear el plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SubCarAudioProcessor();
}
