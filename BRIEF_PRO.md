# BRUMA: brief pro y estado

## Objetivo
Herramienta de autor para ambient y dub techno de club, que suene y se comporte como un eurorack real. Referencias estéticas: K Wata (dub techno lento, texturas microscópicas, graves cálidos y envolventes) y Barker (techno que funciona sin bombo, movimiento generado por síntesis).

## v3.1: optimización, escalas y usabilidad
- **CPU** (servidor de pruebas, 6 voces): uso normal 3,4–4,7 %; peor caso (todo activado + HQ) 6,2 % (antes 7,7 %), 4,6 % sin HQ. Floor y exp2 sin libm, tangente rápida en el dominio del ángulo, coeficientes del eco a tasa de control, osciladores y resonadores inactivos sin coste.
- **Corte del ladder con rampa por muestra**: sin escalones al modularlo rápido.
- **Bugs encontrados en la revisión y corregidos:**
  1. **Resonadores de POLVO:** con Resonancia alta sonaban unos 60 dB por debajo de lo previsto. Ahora se normalizan por energía, según la densidad de impulsos y el ancho de banda.
  2. **Eventos MIDI antes del primer ciclo de control:** leían parámetros desfasados (por ejemplo, el modo MONO).
  3. **Destino "Volumen" en BRUMA FX:** no hacía nada.
  4. **Polvo en escala con una nota fuera del modo:** el acorde salía desplazado.
- **Verificación de compilación:** el plugin completo (VST3 de sinte y FX) ya se ha compilado y enlazado con JUCE 8 en Linux, sin avisos en nuestro código con los flags estrictos de JUCE. El VST3 genera su descriptor (Instrument|Synth y Fx), y un host de pruebas carga el plugin real, toca los 20 + 8 presets, guarda y recupera el estado y renderiza la interfaz a PNG.
- **Escalas verificadas con audio:** la misma melodía generativa en Re dórico, frigio, lidio y locrio solo produce las notas de cada modo.

## Criterios de calidad y mediciones de la v3
Medido con `tools/measure.cpp` en un servidor de pruebas (CPU modesta, 48 kHz):

| Criterio | Objetivo | Resultado v3 | Estado |
|---|---|---|---|
| Sub en mono | lateral < -40 dB por debajo de 80 Hz | -41,8 dB | ✅ |
| Ecos, reverb y granos sin sub | paso alto ≥ 100 Hz | HP de 2 polos: eco 110 Hz, reverb 100 Hz, granos 90 Hz | ⚠️ granos algo por debajo (90 Hz) |
| Nada por encima de 6 kHz salvo aire | bajo y loop | bajo: -74 dB; loop completo: -56 dB | ✅ |
| Aliasing (pliegue al máximo, filtro abierto) | inaudible | Do6: -35 → -42 dB; Do7: -28 → -37 dB (x1 → x2) | ⚠️ mejora clara, pero el residuo en notas muy agudas con el filtro abierto no llega a "inaudible garantizado" |
| Estabilidad | sin NaN ni explosiones a 44,1/48/96 kHz | 30 s con todo al máximo: pico 1,2, sin NaN | ✅ |
| Clics | < 5 % del pico (2.ª derivada) | 2,8 % | ✅ |
| CPU | < 5 % de un núcleo, 6 voces | v3.1: uso típico 3,4–4,7 %; peor caso 6,2 % con HQ, 4,6 % sin HQ | ⚠️ cumple en uso normal; el peor caso con HQ sigue por encima |
| Sesiones distintas, diferencia sutil | distinto pero parecido | forma de onda distinta; timbre: 1,25 dB de diferencia media por bandas | ✅ |

**Calibración con la referencia** (vídeo del live de K Wata, grabado con móvil): el bajo del live son notas casi puras de unos 6 s que bajan unos 10 dB en 5 s. Tiene el 2.º armónico a -14 dB, el 3.º a -9 dB, mono total y casi nada por encima de 500 Hz. *Ola Larga* da -9,8 dB a 5,5 s, 2.º armónico a -18 dB y 3.º a -8,6 dB. Ojo: un micro de móvil recorta mucho por debajo de ~50 Hz, así que el sub real del live era más fuerte de lo que se ve en el análisis.

**Bug encontrado al medir:** la modulación de VCA desde la matriz cambiaba a saltos cada 16 muestras y generaba clics de banda ancha en el groove sin bombo. Lo corregí con un suavizado de 2,5 ms por muestra.

## Qué no se ha podido verificar
- La compilación en Mac y Windows (AU incluido): la hará GitHub Actions. En Linux ya compila, enlaza y funciona.
- Abrirlo dentro de Ableton: el host de pruebas no es un DAW.
- La escucha: todo se ha juzgado con mediciones y análisis espectral. Falta oírlo en un buen sistema.

## v4 (pendiente)
- Sobremuestreo x4 opcional en el pliegue y el op-amp, y el ladder también sobremuestreado (para el residuo de aliasing en notas agudas).
- Optimización SIMD de las voces (para bajar el peor caso de CPU por debajo del 5 %).
- Cargar samples propios en GRANOS.
- Navegador de presets de usuario y botón "mutar".
- MPE (presión y deslizamiento por nota como fuentes de la matriz).
- Ventana redimensionable.
