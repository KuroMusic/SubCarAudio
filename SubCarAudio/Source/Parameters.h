#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

// IMPORTANTE: estos IDs se guardan en los presets y en las sesiones del DAW.
// No los cambies una vez publicado el plugin, o los presets antiguos dejarán de cargar.
namespace ParamIDs
{
    inline constexpr const char* golpe       = "golpe_ms";
    inline constexpr const char* fuerza      = "fuerza_db";
    inline constexpr const char* profundidad = "profundidad_pct";
    inline constexpr const char* especial    = "especial_pct";
    inline constexpr const char* glide       = "glide_ms";
    inline constexpr const char* decay       = "decay_s";
    inline constexpr const char* dynSubida   = "dyn_subida_db";
    inline constexpr const char* dynBajada   = "dyn_bajada_db";
    inline constexpr const char* carOn       = "car_on";
    inline constexpr const char* carFreq     = "car_freq_hz";
    inline constexpr const char* carBoost    = "car_boost_db";
    inline constexpr const char* monoSub     = "mono_sub";
    inline constexpr const char* hpfOn       = "hpf_on";
    inline constexpr const char* hpfHz       = "hpf_hz";
    inline constexpr const char* softClip    = "soft_clip";
    inline constexpr const char* autoMode    = "auto_mode";
    inline constexpr const char* limiter     = "limiter_db";
    inline constexpr const char* output      = "output_db";

    inline constexpr std::array<const char*, 18> all {
        golpe, fuerza, profundidad, especial, glide, decay, dynSubida, dynBajada,
        carOn, carFreq, carBoost, monoSub, hpfOn, hpfHz, softClip, autoMode, limiter, output
    };
}

// Frecuencias seleccionables del filtro subsónico (índice del parámetro hpfHz).
inline constexpr std::array<float, 4> hpfChoicesHz { 20.0f, 25.0f, 30.0f, 35.0f };

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const char* name, float min, float max,
                               float step, float def, const char* unit)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                           NormalisableRange<float> (min, max, step),
                                                           def,
                                                           AudioParameterFloatAttributes().withLabel (unit)));
    };

    auto addBool = [&layout] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    // Motor de bajos
    addFloat (ParamIDs::golpe,       "Golpe (ataque)",       0.0f, 100.0f, 0.1f, 24.0f, "ms");
    addFloat (ParamIDs::fuerza,      "Fuerza",               0.0f,  24.0f, 0.1f,  6.4f, "dB");
    addFloat (ParamIDs::profundidad, "Profundidad",          0.0f, 100.0f, 0.1f, 82.0f, "%");
    addFloat (ParamIDs::especial,    "Especial",             0.0f, 100.0f, 0.1f, 68.0f, "%");
    addFloat (ParamIDs::glide,       "Glide",                0.0f, 400.0f, 1.0f, 140.0f, "ms");
    addFloat (ParamIDs::decay,       "Decay / cola",         0.1f,   3.0f, 0.01f, 1.82f, "s");

    // Dinámica dividida
    addFloat (ParamIDs::dynSubida,   "Subidas (ataque)",    -6.0f,   6.0f, 0.1f,  3.2f, "dB");
    addFloat (ParamIDs::dynBajada,   "Bajadas (caída)",     -6.0f,   6.0f, 0.1f, -1.8f, "dB");

    // Compensación de cabina
    addBool  (ParamIDs::carOn,       "Cabina activa",        true);
    addFloat (ParamIDs::carFreq,     "Frecuencia de cabina", 40.0f, 70.0f, 0.5f, 52.0f, "Hz");
    addFloat (ParamIDs::carBoost,    "Realce de cabina",     0.0f,   8.0f, 0.1f,  4.2f, "dB");

    // Funciones de car audio
    addBool  (ParamIDs::monoSub,     "Mono sub",             true);
    addBool  (ParamIDs::hpfOn,       "HPF activo",           true);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::hpfHz, 1 },
                                                        "Corte HPF",
                                                        StringArray { "20 Hz", "25 Hz", "30 Hz", "35 Hz" },
                                                        1));
    addBool  (ParamIDs::softClip,    "Soft clipper",         true);
    addBool  (ParamIDs::autoMode,    "Modo auto",            false);

    // Master
    addFloat (ParamIDs::limiter,     "Limitador / techo",   -6.0f,  0.0f, 0.1f, -0.2f, "dB");
    addFloat (ParamIDs::output,      "Salida master",      -24.0f,  6.0f, 0.1f,  0.0f, "dB");

    return layout;
}
