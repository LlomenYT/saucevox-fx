# SauceVox FX  ·  by skinboy.pro

Plugin VST3/AU para macOS (Apple Silicon + Intel) y VST3 para Windows (**sin probar todavía**, ver [`plan_win.md`](plan_win.md)) que genera **backverb** (reverb inversa) y **stutters** a partir de la voz grabada en el DAW. Latencia reportada: **0 muestras**; la señal en directo pasa intacta.

## Descargar

**macOS (Apple Silicon + Intel, macOS 11+)**: descarga `SauceVoxFX-<versión>-macOS.pkg` desde [Releases](https://github.com/LlomenYT/saucevox-fx/releases/latest). Instala el VST3 en `/Library/Audio/Plug-Ins/VST3` y el AU en `/Library/Audio/Plug-Ins/Components`.

> El instalador **no está firmado ni notarizado**. Si macOS lo bloquea, haz clic derecho sobre el `.pkg` → **Abrir**, o ve a **Ajustes del Sistema → Privacidad y seguridad → Abrir igualmente**.

**Windows**: todavía no hay instalador; compílalo siguiendo [`plan_win.md`](plan_win.md).

## Flujo de trabajo

1. Inserta SauceVox FX en la pista de voz.
2. Pulsa **CAPTURE** y dale a play en el DAW. Al parar el transporte (o pulsar STOP) termina la captura.
3. Haz clic sobre una palabra para seleccionarla (detección automática), o arrastra para elegir un rango; arrastra los bordes para recortar.
4. Elige el modo arriba: **BACKVERB** o **STUTTER**, y ajusta los controles.
5. **PREVIEW** para escuchar, **DRAG TO DAW** para arrastrar el WAV a tu proyecto (clic = guarda en `~/Music/SauceVox FX` y lo muestra en Finder).
6. El pie del plugin indica en qué compás/tiempo soltar el WAV para que la palabra caiga en su sitio.

### Qué contiene el WAV exportado

- **Nunca lleva la voz original**: la palabra ya suena en tu pista, así que el WAV solo tiene el efecto.
- **Backverb con CHOKE activado y TAIL a 0** (por defecto): el WAV dura exactamente la longitud del swell (1/2, 1 Bar...) y **termina justo donde empieza la palabra**, así que cuadra en la rejilla del DAW.
- **Si hay TAIL o CHOKE desactivado**: el WAV sigue después del inicio de la palabra, pero solo con la reverb (sin seco). La palabra sigue cayendo a `longitud del swell` desde el inicio del archivo.
- **Stutter**: el WAV contiene solo las repeticiones y corta exactamente en el inicio de la palabra.
- **DRY** solo afecta al PREVIEW (para escuchar el efecto con la palabra), no al WAV.

## Presets

- 19 presets de fábrica de Backverb: Classic Swell, Trap Long Tail, Swell L > R, Wide R > L Wash, Drill Dark Swell, Ghost Choir, Tight Pre-Word, Snap 1/16 Flick, Quarter Suck, Pop Air Riser, Cathedral 2 Bars, Shoegaze Wall, Lo-Fi Tape Swell, Mono Center Swell, Slow Pan Wander, Bleed Into Word, Ambient Pad Tail, Hall Pre-Delay Kick, Dark Drill Bar.
- 7 presets de fábrica de Stutter: Classic 1/32, Trap Triplet Roll, Pan Sweep L > R, Chopped Trim, Phone Drill, Pitch Riser, Backverb Stutter.
- **SAVE** guarda el preset en `~/Documents/skinboy.pro/SauceVox FX/Presets/<Backverb|Stutter>/*.svxpreset`.
- Las flechas ‹ › recorren los presets del modo actual; al hacer clic en el nombre se abre la lista completa.

## Compilar

### macOS

```sh
brew install cmake
git clone --recurse-submodules https://github.com/<tu-usuario>/<tu-fork>.git
cd <tu-fork>
# si ya lo clonaste sin submódulos: git submodule update --init --depth 1
cmake -B build -G Xcode -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --config Release --target SauceVoxFX_VST3 SauceVoxFX_AU
./build/SauceVoxTests_artefacts/Release/SauceVoxTests   # tests (cmake --build ... --target SauceVoxTests)
```

El VST3 se copia automáticamente a `~/Library/Audio/Plug-Ins/VST3/SauceVox FX.vst3`.

### Windows

Compila con Visual Studio 2022 siguiendo [`plan_win.md`](plan_win.md). Aún no se ha probado en Windows: si lo pruebas, reporta el resultado en un issue.

## Haz tu propia versión (fork)

Este repo está pensado para que lo forkees y lo adaptes a tu gusto.

1. Pulsa **Fork** arriba a la derecha en GitHub y clona tu fork con `--recurse-submodules` (JUCE 8.0.4 va como submódulo en `JUCE/`).
2. Cambia la identidad del plugin en `CMakeLists.txt` **antes de distribuirlo**, para que no choque con el original en el DAW:
   - `PRODUCT_NAME`, `COMPANY_NAME`, `COMPANY_WEBSITE`
   - `BUNDLE_ID` (p. ej. `com.tunombre.miplugin`)
   - `PLUGIN_MANUFACTURER_CODE` (4 caracteres, la primera en mayúscula) y `PLUGIN_CODE` (4 caracteres, únicos)
   - Si cambias el nombre del target `SauceVoxFX`, actualiza también los `--target` de los comandos de compilación.
3. Dónde tocar:

| Quieres cambiar… | Archivo |
|---|---|
| Algoritmo de reverb, stutter, detección de palabras | `Source/DSP.cpp` / `Source/DSP.h` |
| Presets de fábrica y formato `.svxpreset` | `Source/Presets.cpp` / `Source/Presets.h` |
| Parámetros, captura y exportación del WAV | `Source/PluginProcessor.cpp` / `.h` |
| Interfaz (colores, layout, textos, logo) | `Source/PluginEditor.cpp` / `.h` |
| Tests offline | `Tests/TestMain.cpp` |

4. Ejecuta los tests (`SauceVoxTests`) tras tus cambios para comprobar que la latencia sigue en 0 y que ambos modos renderizan.
5. Si quieres proponer mejoras al original, abre un Pull Request desde tu fork.

## Licencia

Este proyecto se distribuye bajo la licencia **GNU AGPLv3** (ver [`LICENSE`](LICENSE)), la misma que la versión libre de JUCE. Puedes forkearlo, modificarlo y redistribuirlo, siempre que tu versión publique también su código bajo AGPLv3.

Si quieres distribuir una versión de código cerrado, necesitas una [licencia comercial de JUCE](https://juce.com/legal/juce-8-licence/).
