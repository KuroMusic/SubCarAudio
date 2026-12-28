#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "BassEngine.h"
#include "Parameters.h"
#include <vector>

class SubCarAudioProcessor : public juce::AudioProcessor
{
public:
    SubCarAudioProcessor();
    ~SubCarAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SubCarAudio"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Parámetros del plugin (fuente de verdad para la UI y el estado del DAW).
    juce::AudioProcessorValueTreeState apvts;

    // Exporta un bajo a WAV de 24 bits, estéreo, a 48 kHz.
    void exportWav (const juce::File& file, int midiNote, double seconds);

    // Analizador: copia el espectro en dB (0..fftSize/2) si hay uno nuevo.
    bool pullSpectrum (std::vector<float>& dest);
    double getSpectrumBinHz() const noexcept { return sampleRate / fftSize; }

    float getMeterPeakDb() const noexcept { return engine.getPeakDb(); }
    float getMeterRmsDb()  const noexcept { return engine.getRmsDb(); }

private:
    BassSettings readSettings() const;
    void pushSpectrum (const float* left, const float* right, int numSamples);
    void computeSpectrum();

    static constexpr int fftOrder = 14;                 // 16384 muestras: ~2.7 Hz por bin a 44.1 kHz
    static constexpr int fftSize  = 1 << fftOrder;

    BassEngine engine;
    double sampleRate = 44100.0;

    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fftBuffer = std::vector<float> (2 * fftSize, 0.0f);
    std::vector<float> spectrumDb = std::vector<float> (fftSize / 2, -120.0f);
    int fftIndex = 0;
    bool spectrumReady = false;
    juce::SpinLock spectrumLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubCarAudioProcessor)
};
