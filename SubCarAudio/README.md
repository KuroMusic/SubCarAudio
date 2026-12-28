# SubCarAudio: motor de bajos VST3 para reggaetón y car audio

Instrumento VST3 (MIDI → audio) para diseñar bajos 808 y sub-bass pensados para sonar potentes y limpios en cabinas de auto con subwoofer.

- **Formato:** VST3, Windows y Linux.
- **DAWs objetivo:** FL Studio (Windows), Lemon Studio y cualquier host compatible con VST3.
- **Framework:** JUCE 8.0.4, descargado automáticamente por CMake.

## Estructura del proyecto

```
SubCarAudio/
├── CMakeLists.txt
├── README.md
├── .gitignore
├── .github/workflows/build.yml     # compilación automática en GitHub Actions
└── Source/
    ├── Parameters.h                # IDs y rangos de parámetros (APVTS)
    ├── BassEngine.h / .cpp         # síntesis 808 y cadena de car audio
    ├── PresetManager.h / .cpp      # presets de fábrica y de usuario (JSON)
    ├── PluginProcessor.h / .cpp    # MIDI, analizador FFT, exportación WAV, estado
    ├── PluginEditor.h / .cpp       # interfaz principal
    └── UI/UIComponents.h           # tema neón, paneles, sliders, espectro, medidores
```

## Motor de sonido

1. **Golpe (ataque / pegada):** envolvente de pitch que cae 7 semitonos. El tiempo se controla en ms.
2. **Fuerza:** saturación armónica con `tanh` normalizado, en dB.
3. **Profundidad:** realce de sub-graves centrado en 55 Hz.
4. **Especial:** armónicos 2 y 3 del 808 y ancho estéreo en medios-agudos. Por debajo de 110 Hz la señal se pasa a mono si *Mono sub* está activo.
5. **Realce de cabina:** filtro peaking ajustable (40–70 Hz, hasta +8 dB).
6. **Dinámica dividida:** dos seguidores de envolvente (rápido y lento). Las subidas reciben *Subidas* y las bajadas reciben *Bajadas*.
7. **Modo auto:** nivela la potencia media hacia unos -15 dBFS.
8. **Soft clipper, limitador de techo y salida master.**

Además: **HPF** seleccionable (20 / 25 / 30 / 35 Hz), **Glide** (portamento entre notas) y **Decay** (cola del envolvente).

## Compilar

### Requisitos

- CMake 3.22 o superior.
- Git (CMake lo usa para descargar JUCE).
- **Windows:** Visual Studio 2022 con la carga de trabajo "Desarrollo para escritorio con C++".
- **Linux:** GCC 11+ o Clang, y estas dependencias:

```bash
sudo apt-get install build-essential git cmake libasound2-dev libx11-dev libxinerama-dev \
  libxext-dev libfreetype-dev libfontconfig1-dev libxrandr-dev libxcursor-dev \
  libxcomposite-dev libcurl4-openssl-dev libwebkit2gtk-4.1-dev libgtk-3-dev
```

### Windows

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SubCarAudio_VST3
```

### Linux

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target SubCarAudio_VST3 -j
```

El resultado queda en `build/SubCarAudio_artefacts/Release/VST3/SubCarAudio.vst3`.

## Instalación

- **Windows:** copia `SubCarAudio.vst3` a `C:\Program Files\Common Files\VST3\`.
- **Linux:** copia la carpeta a `~/.vst3/`.

Luego reinicia el DAW y busca "SubCarAudio". En FL Studio, el plugin aparece en el menú de instrumentos (Generadores).

## Uso rápido

1. Carga un preset de fábrica desde el desplegable superior (por ejemplo, **808 Cabina Clásica**).
2. Toca notas en el piano roll. El motor es monofónico, como un 808 clásico.
3. Ajusta **Golpe** para la pegada, **Profundidad** para el peso de sub y **Especial** para el carácter.
4. Activa **MONO SUB** y **HPF** para proteger el subwoofer del auto.
5. Usa **REALCE CABINA** y su frecuencia para resaltar donde mejor pegan los bajos en tu auto.
6. Guarda tus ajustes con **Guardar**. Los presets de usuario se guardan como `.json` en `~/AppData/Roaming/SubCarAudio/Presets` (Windows) o en la carpeta equivalente de Linux.

## Exportar audio

Elige la **nota base** (C1–C2) y la **duración** (1–4 s), y pulsa **Exportar .WAV**. Se renderiza a 48 kHz, 24 bits, estéreo, con un fundido de 10 ms al final para evitar clics.

## Subir el proyecto a GitHub

Desde la carpeta `SubCarAudio`:

```bash
git init
git add .
git commit -m "SubCarAudio v1.0: motor de bajos VST3 para reggaetón y car audio"
git branch -M main
git remote add origin https://github.com/TU_USUARIO/SubCarAudio.git
git push -u origin main
```

Al hacer push, GitHub Actions compila el plugin en Windows y Linux. Los `.vst3` quedan como artefactos descargables en la pestaña **Actions**.

## Estado del proyecto

- El código está escrito contra la API de JUCE 8.0.4. **No se ha compilado ni probado en un DAW en el entorno donde se generó**, así que es posible que haya ajustes menores de compilación. Si ocurre, el log de CMake o de GitHub Actions indicará la línea exacta.
- Es un plugin de síntesis. No procesa audio de entrada. Si quieres una versión que procese bajos ya grabados, es una variante sencilla de este mismo motor.
- Antes de usarlo en un auto, prueba los presets con un subwoofer real. Los filtros y el modo auto están pensados para ser un punto de partida, no un ajuste final.

## Licencia

JUCE tiene su propia licencia (GPLv3 o licencia comercial). Revisa sus términos antes de distribuir el plugin.
