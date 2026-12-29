# EITI Formant

Plugin de audio con **una sola perilla**: formant de **−12 a +12 semitonos**
(centro en 0), estilo el knob de formant del Little AlterBoy de Soundtoys,
pero sin tocar el pitch. La nota que cantas se queda igual; lo que se mueve
es el timbre (voz más chiquita/brillante hacia arriba, más grave/oscura
hacia abajo).

- Formatos: **VST3** (prioritario para Ableton) y **AU** (.component), macOS.
- Universal binary: Apple Silicon (arm64) + Intel (x86_64).
- La interfaz se colorea con la perilla: hacia +12 más viva, hacia −12 se va a gris.
- Solo gira la perilla rosada con su indicador; el bordecito negro con verde alrededor se queda fijo.
- Parámetro automatizable en el DAW, doble clic en la perilla = vuelve a 0.
- Latencia: 1023 muestras (~21 ms a 48 kHz), reportada al DAW para que
  Ableton la compense solo.

## Compilar en tu Mac

Necesitas Xcode (gratis en la App Store) y CMake (`brew install cmake`,
o descárgalo de cmake.org). En Terminal, dentro de esta carpeta:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
```

La primera vez descarga JUCE solo (tarda unos minutos). Al final quedan:

- VST3: `build/EitiFormant_artefacts/Release/VST3/EITI Formant.vst3`
- AU:   `build/EitiFormant_artefacts/Release/AU/EITI Formant.component`

## Instalar

```bash
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
cp -R "build/EitiFormant_artefacts/Release/VST3/EITI Formant.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "build/EitiFormant_artefacts/Release/AU/EITI Formant.component" ~/Library/Audio/Plug-Ins/Components/
```

Como el plugin no está firmado con cuenta de Apple Developer, macOS puede
bloquearlo por cuarentena. Quítala así (solo la primera vez):

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"EITI Formant.vst3"
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"EITI Formant.component"
codesign --force --deep --sign - ~/Library/Audio/Plug-Ins/VST3/"EITI Formant.vst3"
codesign --force --deep --sign - ~/Library/Audio/Plug-Ins/Components/"EITI Formant.component"
```

(La firma con `-` es ad-hoc, local, gratis. Si compilaste tú mismo en tu
Mac, a veces ni hace falta; si Ableton no lo ve, corre esos comandos.)

## Que aparezca en Ableton Live

1. Abre Ableton → **Settings/Preferencias → Plug-Ins**.
2. Activa **Use VST3 Plug-In System Folders** (y AU si quieres el .component).
3. Dale **Rescan** (si no aparece, mantén presionado **Option** y dale Rescan
   para forzar escaneo completo).
4. Búscalo en el navegador: **Plug-Ins → VST3 → EITI → EITI Formant**.

## Cómo funciona / limitaciones honestas

- STFT de 1024 puntos con overlap-add; la envolvente espectral se estima con
  liftering cepstral, se desplaza en frecuencia por 2^(semitonos/12) y se
  recombina con la estructura fina original (los armónicos y la fase no se
  mueven, por eso el pitch no cambia).
- No es idéntico al AlterBoy: en valores extremos (±12) puede sonar un poco
  más "robótico"/granulado que el de Soundtoys, sobre todo con voces muy
  graves o mucho ruido de fondo. En rangos medios (±3 a ±7) suena limpio.
- La latencia de ~21 ms lo hace para mezcla/producción, no para monitorearte
  en vivo grabando (usa el bypass o graba seco y aplícalo después).
- Funciona mejor en voces monofónicas; en mezcla completa el efecto es más
  sutil y puede colorear raro.

## Pruebas del DSP (sin JUCE)

```bash
cd tests
g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test
python3 check_formants.py
```

Verifica latencia exacta con un impulso y que los formantes de una vocal
sintética se mueven sin mover el fundamental (120 Hz).
