# Plan: compilar y probar SauceVox FX en Windows

Guía para compilar el plugin en Windows 10/11 (x64) y comprobar que funciona en un DAW. El código usa solo APIs de JUCE multiplataforma, así que no debería hacer falta tocar el DSP ni la interfaz. Lo que sí cambia está en el paso 3.

---

## 1. Requisitos

| Herramienta | Versión | Notas |
|---|---|---|
| Windows | 10 u 11, 64 bits | |
| [Visual Studio 2022 Community](https://visualstudio.microsoft.com/es/vs/community/) | 17.x | Marca la carga de trabajo **"Desarrollo para el escritorio con C++"** (incluye MSVC y el SDK de Windows) |
| [CMake](https://cmake.org/download/) | ≥ 3.22 | Marca "Add CMake to the PATH" al instalar |
| [Git for Windows](https://git-scm.com/download/win) | cualquiera reciente | |
| Un DAW con soporte VST3 | — | Reaper (prueba gratis), Ableton Live, FL Studio, Cubase, Studio One… |

Comprueba en una terminal nueva (PowerShell):

```powershell
git --version
cmake --version
```

## 2. Clonar el repo

```powershell
cd $HOME\Documents
git clone --recurse-submodules https://github.com/LlomenYT/saucevox-fx.git
cd saucevox-fx
```

Si se te olvida `--recurse-submodules`, la carpeta `JUCE\` estará vacía. Arréglalo con:

```powershell
git submodule update --init --depth 1
```

## 3. Diferencias en Windows (léelo antes de compilar)

- **No hay AU**: Audio Units solo existe en macOS. JUCE ignora el formato `AU` en Windows; solo se generan **VST3** y **Standalone**.
- **Copia automática del VST3**: `COPY_PLUGIN_AFTER_BUILD TRUE` copia el plugin a `C:\Program Files\Common Files\VST3\`, y esa carpeta requiere permisos de administrador. Tienes dos opciones:
  - **A (recomendada)**: abre PowerShell **como administrador** para el paso de compilación.
  - **B**: compila sin admin; si falla el paso de copia (el error sale al final), copia tú el `.vst3` a mano (paso 5).
- Las opciones `CMAKE_OSX_*` del `CMakeLists.txt` solo afectan a macOS; en Windows no hacen nada.
- Rutas equivalentes en Windows:
  - WAV exportados: `C:\Users\<tú>\Music\SauceVox FX\`
  - Presets de usuario: `C:\Users\<tú>\Documents\skinboy.pro\SauceVox FX\Presets\<Backverb|Stutter>\`
  - (Si tienes OneDrive sincronizando Documentos/Música, estarán dentro de `OneDrive\`.)
- Al hacer clic en **DRAG TO DAW** se abre el **Explorador de Windows** (en Mac abre Finder).

## 4. Compilar

Desde la carpeta del repo:

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SauceVoxFX_VST3 SauceVoxFX_Standalone SauceVoxTests
```

La primera vez tarda bastante (compila JUCE entero). Al terminar deberías tener:

```
build\SauceVoxFX_artefacts\Release\VST3\SauceVox FX.vst3\
build\SauceVoxFX_artefacts\Release\Standalone\SauceVox FX.exe
build\SauceVoxTests_artefacts\Release\SauceVoxTests.exe
```

> También puedes abrir `build\SauceVoxFX.sln` en Visual Studio, poner la configuración en **Release** y compilar desde ahí.

**Si falla la compilación**: guarda el log completo (`cmake --build ... > build_log.txt 2>&1`) y adjúntalo en el issue (paso 8).

## 5. Instalar el VST3

Si compilaste como administrador, ya está copiado. Si no, copia la carpeta **entera** `SauceVox FX.vst3` a:

```
C:\Program Files\Common Files\VST3\
```

Luego, en el DAW, haz un **reescaneo de plugins**.

## 6. Tests automáticos

```powershell
mkdir test_out
.\build\SauceVoxTests_artefacts\Release\SauceVoxTests.exe test_out
```

- Todas las líneas deben salir como `[ OK ]` (ninguna `[FAIL]`) y al final debe aparecer `ALL TESTS PASSED`.
- En `test_out\` se generan capturas PNG de la interfaz: ábrelas y comprueba que se ven bien (textos legibles, nada cortado ni solapado; en Windows la fuente por defecto es distinta a la de Mac).

## 7. Checklist de pruebas en el DAW

Prepara una pista con una voz grabada (cualquier acapella vale). Marca cada punto:

### Carga y básico
- [ ] El DAW detecta **SauceVox FX** tras el reescaneo.
- [ ] Se abre la ventana del plugin sin cuelgues y se ve igual que en las capturas del paso 6.
- [ ] Con el plugin insertado y sin hacer nada, la voz suena **igual** que sin él (sin retraso ni coloración).
- [ ] El DAW indica latencia **0** para el plugin.
- [ ] La versión **Standalone** (`SauceVox FX.exe`) arranca y deja elegir dispositivo de audio.

### Captura y selección
- [ ] **CAPTURE** + play en el DAW: la forma de onda aparece mientras suena.
- [ ] Al parar el transporte (o pulsar STOP) termina la captura.
- [ ] Clic en una palabra: se selecciona sola (detección automática).
- [ ] Arrastrar para elegir un rango y recortar desde los bordes funciona.

### Backverb
- [ ] **PREVIEW** suena con el swell antes de la palabra.
- [ ] Cambiar la longitud (1/2, 1 Bar…) y los controles cambia el sonido.
- [ ] Con CHOKE activado y TAIL a 0, el WAV exportado termina justo donde empieza la palabra.
- [ ] El WAV **no** contiene la voz original, solo el efecto.

### Stutter
- [ ] Cambiar a **STUTTER**: PREVIEW suena con las repeticiones.
- [ ] El WAV corta justo en el inicio de la palabra.

### Exportar
- [ ] **DRAG TO DAW**: arrastrar el WAV a una pista del DAW funciona.
- [ ] Clic en DRAG TO DAW: guarda el archivo en `Music\SauceVox FX\` y abre el Explorador.
- [ ] Colocando el WAV en el compás/tiempo que indica el pie del plugin, la palabra cae en su sitio.

### Presets
- [ ] Las flechas ‹ › recorren los presets (19 de Backverb, 7 de Stutter).
- [ ] Clic en el nombre abre la lista completa.
- [ ] **SAVE** guarda un preset y aparece en `Documents\skinboy.pro\SauceVox FX\Presets\`.
- [ ] Cerrar y volver a abrir el proyecto del DAW conserva el modo y los ajustes.

### Estabilidad
- [ ] Cambiar el sample rate (44.1k / 48k) y el tamaño de buffer no rompe nada.
- [ ] Abrir varias instancias a la vez no da problemas.
- [ ] Ningún cuelgue del DAW en toda la sesión.

Anota también el **DAW y versión** que has usado, y la versión de Windows.

## 8. Reportar resultados

Abre un issue en https://github.com/LlomenYT/saucevox-fx/issues con:

1. Windows (10/11), DAW y versión.
2. El checklist del paso 7 copiado con lo que funciona `[x]` y lo que no `[ ]`.
3. Para cada fallo: pasos para reproducirlo, qué esperabas y qué pasó. Si puedes, una captura o un vídeo corto.
4. Si falló la compilación o los tests: el log completo.

Si arreglas algo tú mismo, mejor todavía: hazlo en tu fork y abre un Pull Request.
