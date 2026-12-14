#pragma once
// Textos de ayuda (tooltips) de BRUMA. Aparecen al dejar el ratón quieto sobre un control.
#include <map>
#include <string>

inline const std::map<std::string, const char*>& brumaHelp()
{
    static const std::map<std::string, const char*> h = {
        // MACROS
        { "mCharacter", "CARÁCTER: más pliegue, capas, drive y torsión hacia la derecha; más limpio y redondo hacia la izquierda. En el centro, el preset tal cual." },
        { "mMotion",    "MOVIMIENTO: cuánto vive el sonido. Sube la deriva, el pulso, la dispersión de granos y todas las conexiones de la matriz. En el centro, el preset tal cual." },
        { "mSpace",     "ESPACIO: más reverb, cola, eco y realimentación hacia la derecha; más seco hacia la izquierda. En el centro, el preset tal cual." },
        { "mTexture",   "TEXTURA: más resonadores, polvo, granos y aire hacia la derecha; más oscilador puro hacia la izquierda. En el centro, el preset tal cual." },
        // ESCALA
        { "scaleRoot",  "TÓNICA de la escala (la nota de casa)." },
        { "scaleMode",  "MODO de la escala. Jónico = mayor, Eólico = menor natural, Dórico = menor luminoso, Frigio = menor oscuro, Lidio = mayor flotante, Mixolidio = mayor con 7.ª menor, Locrio = el más inestable." },
        { "snapMidi",   "AJUSTAR MIDI: toques la tecla que toques, suena la nota más cercana del modo. Ideal para improvisar sin miedo." },
        { "quantMod",   "CUANTIZAR MOD: lo que mueva la afinación desde la matriz (S&H, Función...) salta solo entre notas de la escala, como un cuantizador de rack. Sin escala, cuantiza a semitonos." },
        { "dustScale",  "POLVO EN ESCALA: los 4 resonadores de POLVO suenan como el acorde del modo (1-3-5-7) sobre la nota que tocas, en vez de con armónicos." },
        // OSC
        { "glide",      "GLIDE: tiempo que tarda la afinación en deslizarse de una nota a otra (en modo MONO)." },
        { "punch",      "GOLPE: caída rápida de afinación al atacar. Da pegada al bajo, como un 808 suave." },
        { "fold",       "PLIEGUE: wavefolder. Pliega el seno sobre sí mismo y añade armónicos. Poco = calor; mucho = metálico." },
        { "sub",        "SUB: seno una octava por debajo. Peso puro en el sub." },
        { "thick",      "GROSOR: dos capas desafinadas y cálidas. Más ancho y más gordo." },
        { "twist",      "TORSIÓN: formante que se retuerce despacio en los medios (450 Hz - 2,6 kHz). Da presencia sin crujir." },
        { "fm",         "FM: el seno principal modula la frecuencia de las capas (through-zero). Timbres metálicos y campanas." },
        { "xmod",       "X-MOD: el oscilador mueve el corte del filtro a velocidad de audio. Gruñido y aspereza analógica." },
        // POLVO
        { "texture",    "TEXTURA: mezcla entre el oscilador y los resonadores de POLVO." },
        { "dust",       "POLVO: cuántos impulsos al azar golpean los resonadores. Poco = clics sueltos; mucho = lluvia densa." },
        { "ring",       "RESONANCIA: cuánto tiempo suenan los resonadores tras cada impulso." },
        { "inharm",     "METAL: desafina los resonadores hacia lo inarmónico, de cuerda a campana." },
        { "air",        "AIRE: ruido suave que excita los resonadores de forma continua." },
        // LPG
        { "attack",     "ATAQUE: tiempo de subida del LPG (filtro y volumen a la vez)." },
        { "decay",      "CAÍDA: tiempo de bajada del LPG, de 15 ms a 30 s. La cola se alarga como en un vactrol real." },
        { "sustain",    "SOSTÉN: nivel que se mantiene mientras pulsas la tecla." },
        { "tone",       "TONO: brillo del filtro ladder (corte base). Sigue a la envolvente: se abre al atacar." },
        { "reso",       "RESO: resonancia del ladder. Al subirla pierde graves, como uno real; arriba del todo autooscila." },
        { "mono",       "MONO: una sola voz con glide y legato. Para bajos." },
        // DERIVA
        { "drift",      "DERIVA: random walk lento e independiente por voz que mueve afinación, filtro, pliegue y resonadores." },
        { "width",      "ANCHO: apertura estéreo. El sub (< 130 Hz) siempre queda en mono." },
        { "pulse",      "PULSO: LFO sincronizado con el compás que mueve el filtro y la torsión (wobble dub)." },
        { "pulseDiv",   "TIEMPO del Pulso, de 1/16 a 4 compases." },
        // GRANOS
        { "grains",     "GRANOS: cantidad de nube granular hecha con el propio sonido." },
        { "grainSize",  "TAMAÑO de cada grano, de 30 a 600 ms." },
        { "spray",      "DISPERSIÓN: cuánto se esparcen los granos en el tiempo, el estéreo y la afinación (con octavas arriba y abajo)." },
        // ECO
        { "echo",       "ECO: cantidad de delay dub (ping-pong de cinta). Los ecos nunca llevan sub." },
        { "dub",        "DUB: realimentación del eco. Por encima del 90 % se autooscila de forma controlada." },
        { "murk",       "TURBIO: oscurece el eco y la reverb." },
        { "echoDiv",    "TIEMPO del eco, sincronizado con el tempo." },
        // BRUMA
        { "haze",       "BRUMA: cantidad de reverb." },
        { "space",      "ESPACIO: tamaño y cola de la reverb, de sala a casi infinita (~40 s)." },
        { "breath",     "RESPIRO: baja la reverb y el eco mientras suena la señal seca y los deja florecer en los huecos." },
        // SALIDA
        { "drive",      "DRIVE: saturación suave de salida." },
        { "output",     "VOLUMEN de salida." },
        { "age",        "EDAD: imperfecciones de rack: ruido de fondo, hum, crosstalk entre voces y DC. Casi a cero por defecto; se calla cuando no suena nada." },
        { "hq",         "HQ x2: sobremuestreo del oscilador (menos aliasing). Apágalo si necesitas CPU." },
        // MOD
        { "shSlew",     "SLEW del S&H: cuánto se suavizan los saltos (0 = escalones secos)." },
        { "shDiv",      "RELOJ del S&H: cada cuánto toma un valor nuevo al azar." },
        { "trigProb",   "PROB.: probabilidad de que cada paso del reloj dispare la FUNCIÓN. Crea ritmos generativos." },
        { "trigDiv",    "RELOJ del Disparo." },
        { "trigLogic",  "LÓGICA del Disparo con el Pulso: Solo; AND (solo en la mitad alta del Pulso); OR (también cuando el Pulso está arriba); NOT (solo en la mitad baja)." },
        { "fRise",      "SUBIDA de la Función (rampa tipo Maths). Se dispara con cada nota y con el Disparo." },
        { "fFall",      "BAJADA de la Función." },
        { "matrix",     "MATRIZ: cada fila conecta una fuente con un destino. La barra es la cantidad (bipolar; doble clic = 0)." },
        // FX
        { "root",       "RAÍZ: nota en la que se afinan los resonadores del rack de entrada. Con una ESCALA elegida, forman su acorde." },
        { "dry",        "SECO: copia limpia de la entrada en paralelo, para recuperar ataque y graves." },
        { "patch",      "Muestra u oculta la fila de modulación (S&H, Disparo, Función y Matriz). Oculta sigue funcionando igual." },
    };
    return h;
}

inline const char* brumaHelpFor (const std::string& id)
{
    const auto& h = brumaHelp();
    const auto it = h.find (id);
    return it != h.end() ? it->second : "";
}
