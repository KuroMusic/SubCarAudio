#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include <utility>
#include <vector>

// Preset de fábrica: solo guarda los valores que difieren de los predeterminados.
struct FactoryPreset
{
    juce::String name;
    std::vector<std::pair<const char*, float>> values;
};

std::vector<FactoryPreset> getFactoryPresets();

namespace PresetManager
{
    // Carpeta de presets de usuario (.json), dentro del perfil del usuario.
    juce::File presetsDirectory();

    juce::Array<juce::File> listUserPresets();

    // Restablece todos los parámetros a su valor por defecto y aplica los del preset.
    void applyPreset (juce::AudioProcessorValueTreeState& apvts,
                      const std::vector<std::pair<const char*, float>>& values);

    bool saveUserPreset (juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& name, juce::File& outFile);

    bool loadPresetFile (juce::AudioProcessorValueTreeState& apvts, const juce::File& file);

    bool renameUserPreset (const juce::File& source, const juce::String& newName, juce::File& outFile);

    bool deleteUserPreset (const juce::File& file);
}
