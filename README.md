# K7da Effect

Plugin VST3 para voces, gratis y de código abierto, hecho para FL Studio en Windows 10/11 de 64 bits. Por [@swaggkoda](https://github.com/korenoficial506-blip).

*Free, open-source VST3 vocal chain for Windows: autotune, gate, EQ, compressor, saturation, air, doubler, delay and reverb. The interface is in Spanish and English.*

![Ventana de K7da Effect](docs/k7da-effect.png)

## Qué trae

- **Tune:** autotune en tiempo real con Key, Scale, Retune Speed y Humanize.
- **Gate:** noise gate con botón Auto, que mide tu ruido y pone el Threshold.
- **EQ** de 6 bandas, **Compressor** (Clean, Opto, FET) y **Saturation** (Tape, Tube, Edge).
- **Air:** brillo, presencia y De-ess.
- **Doubler:** dobles y armonías que siguen la tonalidad.
- **Delay** con sincronización al tempo y **Reverb** (Room, Plate, Hall).
- Presets para voz, comparación A/B y ventana de 75% a 200%.

El plugin pesa 0.7 MB y le reporta 0 de latencia al DAW. El Tune funciona con una sola voz a la vez.

## Descargar e instalar

- **[Descargar el instalador](https://github.com/korenoficial506-blip/K7daEffect/raw/main/descargas/Instalar-K7da-Effect.exe)**: cierra FL Studio, doble clic y acepta el permiso de Windows. El mismo archivo actualiza y desinstala.
- **[Descargar el zip](https://github.com/korenoficial506-blip/K7daEffect/raw/main/descargas/K7da-Effect.zip)**: copia la carpeta `K7da Effect.vst3` a `C:\Program Files\Common Files\VST3`.

Después, en FL Studio: Options > Manage plugins > Find installed plugins.

El instalador no tiene firma digital, así que Windows puede mostrar "Windows protegió su PC". Se continúa con Más información > Ejecutar de todas formas.

## Compilar

Hace falta [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) en el PATH. Todo lo demás ya viene en `third_party`.

```sh
./build.sh
```

Sale `build/K7da Effect.vst3`, que va dentro de la carpeta `K7da Effect.vst3/Contents/x86_64-win/`.

El instalador se compila aparte, con el plugin ya compilado:

```sh
mkdir -p licencias && cp third_party/RedHatFont-OFL.txt licencias/
cp third_party/vst3/LICENSE.txt licencias/VST3-SDK.txt
cp third_party/stb_truetype-LICENSE.txt licencias/stb_truetype.txt
./instalador/build.sh "K7da Effect" Effect 1.3 "$PWD/build/K7da Effect.vst3" "$PWD/instalador/leeme/Effect.txt" "$PWD/licencias"
```

## Pruebas

Las de sonido corren en Linux y no necesitan archivos aparte:

```sh
F="-O2 -msse2 -fno-math-errno -fno-trapping-math -std=c++17 -w"
clang++ $F tests/dsp_test.cpp -o dsp_test && ./dsp_test
clang++ $F tests/tune_test.cpp -o tune_test && ./tune_test
```

Las de la ventana (`ui_test`, `ui_fuzz`, `menu_test`) usan además `stb_image_write.h`, de [nothings/stb](https://github.com/nothings/stb).

## Cómo está organizado

| Archivo | Qué hace |
| --- | --- |
| `src/plugin.cpp` | Conexión con VST3 y ventana de Windows |
| `src/dsp.h` | Motor de audio y efectos |
| `src/tune.h` | Autotune y doubler |
| `src/params.h` | Parámetros y presets |
| `src/ui.h`, `src/gfx.h` | Interfaz y dibujo |
| `instalador/` | Instalador para Windows |

## Licencia

[MIT](LICENSE): puedes usarlo, cambiarlo y compartirlo si conservas el aviso de autor.

Incluye trabajo de otros con su propia licencia, en `third_party`: interfaces VST3 de Steinberg (MIT), stb_truetype de Sean Barrett (MIT o dominio público) y la tipografía Red Hat (SIL OFL 1.1).

VST es una marca de Steinberg Media Technologies GmbH.
