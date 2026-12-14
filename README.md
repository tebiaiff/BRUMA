# BRUMA

BRUMA es un instrumento VST3/AU para Ableton Live. Funciona como un patch de eurorack ya cableado dentro de un único plugin y está pensado para texturas, pads que respiran y bajos sub de ambient y dub techno: delays de cinta que se hunden, crujido microscópico y graves redondos.

Es polifónico (6 voces) con modo mono y glide para los bajos, recibe MIDI y responde a la rueda de modulación.

**v3.1 (lo más nuevo):**
- **ESCALA**: tónica + modo (Jónico, Dórico, Frigio, Lidio, Mixolidio, Eólico, Locrio, pentatónicas, Menor armónica, Frigio dominante). Tres interruptores:
  - **AJUSTAR MIDI**: toques lo que toques, suena dentro del modo.
  - **CUANTIZAR**: las melodías que salen de la matriz (S&H → Afinación) solo dan notas del modo, como un cuantizador de rack.
  - **POLVO EN ESCALA**: los resonadores forman el acorde del modo (1-3-5-7) sobre la nota que tocas. En BRUMA FX el acorde se construye sobre la Raíz.
- **MACROS**: Carácter, Movimiento, Espacio y Textura. En el centro, el preset suena tal cual; cada una mueve varios parámetros a la vez.
- **Ayuda en cada mando**: deja el ratón quieto encima y aparece una explicación.
- **Presets por categorías** (Bajos, Ritmo y stabs, Pads, Texturas…) con flechas **< >**.
- **PATCH**: muestra u oculta la fila de modulación. Oculta sigue funcionando.
- **MIDI**: pitch bend (±2 semitonos), pedal de sustain y presión/aftertouch (fuente "Presión" en la matriz).

**v3:** voz analógica (cada voz con sus tolerancias de componente, deriva con calentamiento y error 1V/oct), filtro ladder de 4 polos con resonancia y autooscilación, sobremuestreo x2, FM through-zero, cross-mod del filtro, fuentes de modulación de rack (S&H, DISPARO, FUNCIÓN) y una matriz de 8 slots. Los criterios y sus mediciones están en `BRIEF_PRO.md`.

Desde la **v2** el proyecto genera **dos plugins**:

- **BRUMA**: el sinte (instrumento MIDI)
- **BRUMA FX**: el mismo rack como **efecto de audio**. Por él puedes pasar cualquier pista (batería, voces, field recordings, otro sinte): los resonadores se afinan a una nota raíz y la señal pasa por el filtro, la torsión, los granos, el eco y la bruma.

## El rack

| Módulo | Qué hace | Controles |
|---|---|---|
| **OSC** | **FM**: el seno principal modula en lineal (through-zero) las capas de Grosor. **X-Mod**: el oscilador mueve el corte del ladder a velocidad de audio. Además: oscilador seno con *wavefolder* y sub una octava abajo. Golpe = caída de pitch al atacar (bombo/808 suave). **Grosor** añade dos capas desafinadas y cálidas (distorsión de fase). **Torsión** es un formante ancho que se retuerce despacio entre ~450 Hz y 2,6 kHz, en paralelo al filtro: da presencia en los medios-agudos sin crujir | Glide, Golpe, Pliegue, Sub, Grosor, Torsión, MONO |
| **POLVO** | 4 resonadores modales por voz, excitados por impulsos aleatorios y ruido. El corazón de las texturas | Textura (mezcla), Polvo (densidad de impulsos), Resonancia (cuánto suenan), Metal (inarmonicidad: de cuerda a campana), Aire (ruido) |
| **LPG** | Low Pass Gate tipo vactrol con **filtro ladder de 4 polos**: el filtro y el volumen se abren juntos. Al subir **Reso** pierde graves como un ladder real y a partir de ~95 % autooscila. *Caída* llega hasta 30 s | Ataque, Caída, Sostén, Tono, Reso, MONO |
| **DERIVA** | Random walk independiente por voz que mueve afinación, pliegue, filtro y resonadores. Nada suena igual dos veces | Deriva, Ancho (estéreo) |
| **DERIVA → PULSO** | LFO sincronizado con el compás de Ableton (de 1/16 a 4 compases). Mueve el filtro y la torsión: el wobble dub de filtro | Pulso (profundidad), Tiempo |
| **GRANOS** | Nube granular que se alimenta del propio sonido: trocea los últimos 3 s y los esparce en el tiempo y en el estéreo. Con mucha dispersión aparecen octavas arriba y abajo (shimmer) | Granos, Tamaño (30–600 ms), Dispersión |
| **ECO** | Delay dub ping-pong sincronizado al tempo, con saturación, filtros en el lazo y wow/flutter de cinta. Con *Dub* al máximo se autooscila de forma controlada | Tiempo (1/16 … 1/2, con puntillo y tresillo), Eco (mezcla), Dub (feedback), Turbio (oscuridad) |
| **BRUMA** | Reverb FDN de 8 líneas modulada, de sala a casi infinita (hasta ~40 s). *Respiro* aplica ducking a la reverb y al eco con la señal seca, así que la cola florece entre notas | Bruma (mezcla), Espacio (tamaño/cola), Respiro |
| **SALIDA** | Saturación suave y volumen. **Edad** añade ruido de fondo, hum de 50 Hz, crosstalk entre voces y offset DC; por defecto queda casi a cero y se calla cuando no suena nada. **HQ x2** activa el sobremuestreo (apágalo si vas justo de CPU). El sub siempre sale en mono (<130 Hz) y hay un filtro subsónico a 24 Hz | Drive, Volumen, Edad, HQ x2 |
| **S&H** | Sample & hold sincronizado con el tempo, con slew | Slew, Reloj |
| **DISPARO** | Reloj con probabilidad y lógica AND/OR/NOT con el Pulso. Dispara la FUNCIÓN | Prob., Reloj, Lógica |
| **FUNCIÓN** | Rampa de subida/bajada tipo Maths. Se dispara con cada nota y con DISPARO | Subida, Bajada |
| **MATRIZ** | 8 conexiones fuente → destino → cantidad (bipolar). Fuentes: Deriva, Pulso, S&H, Función, Disparo, Envolvente, Velocidad, Rueda, Entrada, Aleatorio por nota. Destinos: Afinación (±12 st), Pliegue, Grosor, FM, X-Mod, Torsión, Tono, Reso, Textura, Polvo, Pan, Volumen, Granos, Eco | |

### Solo en BRUMA FX

| Módulo | Qué hace | Controles |
|---|---|---|
| **ENTRADA** | Afina los resonadores (raíz, quinta, octava y 12ª) a una nota, de C1 a C4. *Seco* añade en paralelo una copia limpia de la entrada, para recuperar el ataque y los graves | Raíz, Seco |
| **COLOR** | El filtro y la torsión aplicados a la entrada. Siguen la envolvente del audio, así que el rack respira con lo que entra | Tono, Torsión |

**Rueda de modulación (CC1):** abre el filtro, añade pliegue y te sirve para hacer barridos en directo.
**Doble clic** en cualquier mando: vuelve a su valor por defecto.

### Presets

- **Sub Ritual (bajo)**: sub mono con golpe, muy seco
- **Nube Grave (bajo gordo)**: bajo cálido y ancho que se retuerce en los medios, rodeado de una nube que respira con él
- **Houston Haze (bajo lento)**: bajo con glide largo, saturado y oscuro
- **Acorde Dub (stab)**: acordes cortos con eco a 1/8 con puntillo y la reverb respirando
- **Niebla (pad)**: pad lento con polvo y una cola enorme
- **Polvo Estelar (textura)**: solo resonadores, centelleo metálico
- **Cinta Rota (eco)**: eco a punto de autooscilar, con deriva fuerte
- **Campana Hundida**: campanas inarmónicas en una reverb oscura
- **Marea (pad con pulso)**: pad que respira a corcheas con puntillo
- **Bajo Ola (pulso 1/8.)**: el bajo Nube Grave con wobble dub de filtro
- **Catedral de Granos**: pad enorme convertido en nube granular

**v3:**
- **Ola Larga (ref. live)**: calibrado con el vídeo del live de K Wata. Notas de sub de unos 6 s que entran y se apagan despacio
- **Sin Bombo (groove generativo)**: una sola nota; el ritmo lo crean DISPARO → FUNCIÓN → VCA. Mantén notas largas
- **Sub Vactrol (pluck profundo)**: pluck con ladder resonante y X-Mod
- **Polvo de Club (ticks)**: clics dispersos en medios con cola de ~1 s. Mantén una nota aguda
- **Lluvia S&H (textura)**: el S&H mueve afinación, tono y pan a semicorcheas
- **Metal Lento (FM)**: FM through-zero y X-Mod con la deriva moviendo la FM
- **Bruma de Houston (pad)**: pad ancho y oscuro con pulso de 2 compases
- **Euforia Contenida (pad rítmico)**: pad que late con DISPARO al estilo de un techno sin bombo
- **FX: Sub a Nube**, **FX: Disparo Dub** (lanza el eco al azar a corcheas)

**BRUMA FX:** *Cámara Resonante (Re)*, *Nube Granular*, *Dub Throw*, *Bajo Retorcido*, *Campanas en la Niebla*.

---

## Cómo conseguir el plugin

Tienes dos opciones.

### Opción A: compilarlo en GitHub (sin instalar nada)

1. Crea una cuenta gratuita en github.com y un repositorio nuevo, por ejemplo `bruma`.
2. Sube **todo** el contenido de esta carpeta, incluida la carpeta oculta `.github`. Desde la web: *Add file → Upload files*. Si la carpeta `.github` no se sube, créala a mano: *Add file → Create new file*, con el nombre `.github/workflows/build.yml`, y pega dentro el contenido.
3. Abre la pestaña **Actions**. La compilación arranca sola y tarda unos 10–15 minutos.
4. Cuando termine, verás dos descargas abajo: **BRUMA-mac** y **BRUMA-windows**. Cada una trae los dos plugins: BRUMA y BRUMA FX.

### Opción B: compilarlo en tu ordenador

Necesitas CMake (3.22 o superior) y, según tu sistema:

- **Mac**: Xcode, gratis en la App Store
- **Windows**: Visual Studio 2022 Community, con "Desarrollo para el escritorio con C++"

```bash
cd Bruma
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE se descarga automáticamente. El resultado queda en `build/BRUMA_artefacts/Release/`.

## Instalación

**Mac**

La descarga **BRUMA-mac** trae dentro `BRUMA-mac.zip`: descomprímelo con doble clic para sacar los plugins.

- `BRUMA.vst3` y `BRUMA FX.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
- `BRUMA.component` y `BRUMA FX.component` (AU) → `~/Library/Audio/Plug-Ins/Components/`
- El plugin no está firmado por Apple, así que la primera vez ejecuta esto en Terminal:
  ```bash
  xattr -cr ~/Library/Audio/Plug-Ins/VST3/BRUMA*.vst3 ~/Library/Audio/Plug-Ins/Components/BRUMA*.component
  ```

**Windows**

- `BRUMA.vst3` y `BRUMA FX.vst3` → `C:\Program Files\Common Files\VST3\`

**Ableton Live:** ve a *Preferencias → Plug-ins*, activa "Usar carpeta del sistema VST3" y pulsa **Volver a escanear**. BRUMA aparecerá en *Plug-ins → Bruma Audio*.

También tienes una versión **Standalone** (`BRUMA.app` / `BRUMA.exe`) para tocarlo sin DAW.

---

## Recetas en Ableton

- **Bajo nube**: preset *Nube Grave*. Notas largas y solapadas para que haga glide. *Torsión* controla cuánto se mueve en medios; *Grosor* cuánto se abre en estéreo. Para más presencia sin dureza, sube *Torsión* antes que *Tono* o *Pliegue*.
- **Bajo dub**: preset *Sub Ritual* a 118–124 BPM. Escribe notas cortas en la raíz y la quinta, y mete un Compressor con sidechain desde el bombo. Sube *Golpe* para que el bajo pegue más.
- **Stab de acorde**: preset *Acorde Dub* con un acorde menor 9 (Re-Fa-La-Do-Mi) en el contratiempo. Automatiza **Dub** hacia el 90 % al final de las frases para lanzar el eco.
- **Cama de fondo**: preset *Niebla* con notas de 8 compases. Sube *Deriva* y *Respiro* y deja que la reverb llene los huecos.
- **Microtexturas**: preset *Polvo Estelar* con *Polvo* bajo (impulsos sueltos) y *Resonancia* alta. Pon una nota aguda larga y automatiza *Metal* despacio.
- **Bajo + textura en uno**: modo MONO, *Sub* alto y *Textura* al 20 %. El bajo lleva su propio grano.
- **Batería → textura**: pon *BRUMA FX* en un canal de retorno con el preset *Cámara Resonante* y la Raíz en la tónica del track. Envía un poco de hat y de rim: salen notas afinadas de la percusión.
- **Throws de eco**: *BRUMA FX* con *Dub Throw* en un retorno. Automatiza el envío solo en el último golpe de la frase.
- **Voz → nube**: *Nube Granular* sobre una voz o un field recording, con *Dispersión* alta, y luego un *Utility* para cortar graves.
- Usa varias instancias en un **Instrument Rack** (bajo / acordes / textura) y mapea sus mandos a los Macros.

## Tests

- `cmake --build build --target BrumaTests` y luego `./build/BrumaTests`: escalas (12 modos × 12 tónicas × 128 notas), Ajustar MIDI, cuantización del S&H, macros neutras en todos los presets, pedal, pitch bend y Polvo en escala. GitHub los ejecuta en cada compilación.
- `-DBRUMA_HOST_TEST=ON` compila `BrumaHostTest0/1`, que cargan el plugin real (procesador + interfaz). Tocan todos los presets, comprueban que se cargan bien, guardan y recuperan el estado y sacan capturas PNG de la interfaz.
- `tools/measure.cpp`: mediciones de calidad (aliasing, sub mono, estrés, clics, sesiones).

## Estructura del código

```
Source/BrumaEngine.h     motor DSP completo (sin dependencias, header-only)
BRIEF_PRO.md             criterios de calidad y hoja de ruta (v2 hecha, v3 pendiente)
Source/PluginProcessor.* parámetros, MIDI, presets y estado (JUCE)
Source/PluginEditor.*    interfaz tipo rack con cables
Source/Help.h            textos de ayuda de cada control
tools/render_demo.cpp    renderiza demos del sinte sin DAW
tools/fx_demo.cpp        pasa un loop por los presets de BRUMA FX
tools/measure.cpp        mediciones de calidad (aliasing, sub mono, estrés, clics, sesiones)
tools/demos_v3.cpp       genera las demos de la v3
tools/demos_v31.cpp      demos de escalas y macros
tools/tests.cpp          tests del motor
tools/host_test.cpp      test del plugin real (opcional)
.github/workflows/       compilación automática para Mac y Windows
```

Para añadir un preset, edita `factoryPresets()` en `BrumaEngine.h`. Para cambiar el sonido de un módulo, todo el DSP está en ese mismo archivo, dividido por secciones.
