// Nucleo del launcher: ajustes, linea de comandos de ps2run, controles, perfiles y comprobaciones previas.
// Sin SDL ni ImGui: se prueba solo (launcher/tests).
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace launcher {

// Valores que ps2run entiende (host/main.cpp, "ps2run --help"). Los indices de Settings apuntan a estas tablas.
inline constexpr const char *kModes[] = {"normal", "fast"};
inline constexpr int kModeCount = 2;
inline constexpr const char *kFps[] = {"native", "50", "60", "120", "180", "240", "unlimited"};
inline constexpr int kFpsCount = 7;
// Idioma de la consola (--language). El indice 0 es "no pasar --language". El juego muestra ademas su propia pantalla de idioma.
inline constexpr const char *kLanguageCodes[] = {"", "ja", "en", "fr", "es", "de", "it", "nl", "pt"};
inline constexpr const char *kLanguageNames[] = {"Sin indicar", "Japones", "Ingles", "Frances", "Espanol", "Aleman", "Italiano", "Neerlandes", "Portugues"};
inline constexpr int kLanguageCount = 9;
// Resolucion interna (--res-scale): el indice 0 es 1x (nativa) y no pasa la opcion; 1, 2 y 3 son 2x, 3x y 4x.
inline constexpr const char *kResScales[] = {"1x (nativa)", "2x", "3x", "4x"};
inline constexpr int kResScaleCount = 4;

// Un perfil es un conjunto de opciones de lanzamiento (no incluye los controles, que son globales).
struct Profile {
    std::string name;
    int mode = 0, fps = 0, language = 0;
    bool fullscreen = false, widescreen = false;
    int res_scale = 0;      // indice de kResScales
    bool audio_hd = false;  // --audio-hd
};

// Los botones de la consola que el launcher deja reasignar: el nombre de keys.ini de ps2run (host/keymap.cpp), la etiqueta,
// las teclas por defecto de ps2run (solo para mostrar mientras no hay otra cosa) y el campo del mapeo de SDL del mando.
struct ControlAction {
    const char *name;
    const char *label;
    const char *default_keys;
    const char *sdl_field;  // "" si es solo del teclado
};
inline constexpr ControlAction kActions[] = {
    {"dpad_up", "Cruceta arriba", "Up", "dpup"},
    {"dpad_down", "Cruceta abajo", "Down", "dpdown"},
    {"dpad_left", "Cruceta izquierda", "Left", "dpleft"},
    {"dpad_right", "Cruceta derecha", "Right", "dpright"},
    {"left_up", "Palanca izq. arriba", "W", ""},
    {"left_down", "Palanca izq. abajo", "S", ""},
    {"left_left", "Palanca izq. izquierda", "A", ""},
    {"left_right", "Palanca izq. derecha", "D", ""},
    {"right_up", "Palanca der. arriba", "I", ""},
    {"right_down", "Palanca der. abajo", "K", ""},
    {"right_left", "Palanca der. izquierda", "J", ""},
    {"right_right", "Palanca der. derecha", "L", ""},
    {"cross", "Cruz (X)", "Space, Enter, Keypad Enter", "a"},
    {"circle", "Circulo", "E, Middle Mouse", "b"},
    {"square", "Cuadrado", "Left Mouse", "x"},
    {"triangle", "Triangulo", "Right Mouse", "y"},
    {"l1", "L1", "Left Shift, Mouse X2", "leftshoulder"},
    {"r1", "R1", "F", "rightshoulder"},
    {"l2", "L2", "Q", "lefttrigger"},
    {"r2", "R2", "R", "righttrigger"},
    {"l3", "L3", "X", "leftstick"},
    {"r3", "R3", "C", "rightstick"},
    {"start", "Start", "Esc", "start"},
    {"select", "Select", "Tab, Backspace", "back"},
};
inline constexpr int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

struct Settings {
    std::string repo_dir;     // el repo del port: tiene tools/iso/verify.py y extract.py
    std::string runtime_dir;  // ps2-native-recomp: tiene build-*/ y games/
    std::string ps2run;       // ejecutable completo
    std::string game_dir;     // --game-dir: lo que genera la preparacion (vu1/, entries.txt)
    std::string elf;          // SLES_532.01 extraido de la ISO
    std::string iso;          // la imagen del usuario
    std::string memcard;      // --memcard
    std::string python = "python";
    std::string bash;         // bash (Git Bash en Windows) para la preparacion; vacio = buscarlo
    int mode = 0;
    int fps = 0;
    int language = 0;
    bool fullscreen = false;
    bool widescreen = false;
    int res_scale = 0;      // indice de kResScales (0 = 1x nativa: no se pasa --res-scale)
    bool fps_counter = true;  // --fps-counter: la tasa de cuadros arriba a la izquierda del juego (no es parte de los perfiles)
    bool smooth_fps = false;      // --smooth-fps: con --fps 60 o mas el juego sigue a su reloj nativo, sin acelerarse (no es parte de los perfiles)
    bool light_particles = false;  // --light-particles: dibuja una de cada dos particulas en las tandas masivas; NO exacto (no es parte de los perfiles)
    bool sharp_upscale = false;   // --sharp-upscale: filtro de nitidez de la ventana (no es parte de los perfiles)
    bool dump_textures = false;   // --dump-textures <textures_dir>: vuelca las texturas dibujadas (no es parte de los perfiles)
    bool load_textures = false;   // --load-textures <textures_dir>: carga los .png modificados de esa carpeta
    bool custom_audio = false;    // --custom-audio <audio_dir>: reemplaza audios del disco por archivos del usuario (no es parte de los perfiles)
    bool latino = false;          // --latino <latino_dir>: «Latino» en la pantalla de idiomas (no es parte de los perfiles)
    bool audio_hd = false;  // --audio-hd: mezcla en float con limitador suave (no cambia el estado del chip de sonido)
    std::string profile;                          // el perfil elegido (solo para mostrarlo; las opciones de arriba son las que valen)
    std::vector<Profile> profiles;                // los del usuario
    std::map<std::string, std::string> keys;      // accion de keys.ini -> teclas ("key 44, key 40"); solo lo que el usuario cambio
    std::vector<std::string> padmaps;             // cadenas de mapeo de SDL completas, una por mando reasignado
};

// Una orden lista para lanzar: ejecutable, argumentos (sin el ejecutable), carpeta de trabajo y variables de entorno a agregar.
struct Command {
    std::string exe;
    std::vector<std::string> args;
    std::string cwd;
    std::vector<std::pair<std::string, std::string>> env;
};

// Ajustes de partida: SS_ROOT del entorno, o C:/ss-exp/ps2-native-recomp si existe, y el repo hallado subiendo desde `start_dir`.
Settings default_settings(const std::string &start_dir);

// Completa ps2run y la carpeta del juego a partir de runtime_dir cuando faltan o no existen (despues de preparar el juego).
void autodetect_paths(Settings &s);

// El usuario cambia la carpeta del runtime: ps2run y la carpeta del juego pasan a ser los de la nueva, existan o no los de la anterior.
// Con la misma carpeta no toca nada (se respeta un ps2run puesto a mano).
void set_runtime_dir(Settings &s, const std::string &dir);
// Despues de preparar el juego con exito: ps2run es el recien compilado (build/native-saintseiya) aunque haya otro, y la carpeta del juego
// la de esa carpeta del runtime.
void adopt_prepared_runtime(Settings &s);

// Los topes de 60 o mas (indice >= kFpsFirstFast en kFps) aceleran el juego PAL si no va --smooth-fps.
inline constexpr int kFpsFirstFast = 2;
inline bool fps_speeds_up_game(int fps) { return fps >= kFpsFirstFast && fps < kFpsCount; }
// El usuario elige un tope de FPS: con 60 o mas se marca solo "FPS suavizados" (puede destildarlo despues si busca camara rapida).
void set_fps(Settings &s, int fps);

// La orden para jugar. Siempre lleva --window o --fullscreen: sin ellos ps2run corre sin ventana. Con mandos reasignados
// agrega SDL_GAMECONTROLLERCONFIG al entorno.
Command play_command(const Settings &s);
// Las ordenes del asistente de la ISO: verificar contra Redump, extraer, y la preparacion completa (tools/run/prepare-game.sh).
Command verify_command(const Settings &s);
Command extract_command(const Settings &s);
Command prepare_command(const Settings &s);

// Texto de la orden para mostrar (con comillas segun la plataforma) y comillas de un argumento.
std::string quote_windows(const std::string &arg);
std::string quote_posix(const std::string &arg);
std::string display_line(const Command &c);
// "C:/a b/c" -> "/c/a b/c" (la forma de Git Bash); lo que no empieza con una letra de unidad queda igual.
std::string to_bash_path(const std::string &path);

// Archivo de ajustes: lineas clave=valor. Lo desconocido se ignora, los indices fuera de rango se descartan, y un valor con salto de linea no se escribe.
bool save_settings(const std::string &path, const Settings &s);
bool load_settings(const std::string &path, Settings &s);

// Perfiles: los tres que vienen de fabrica y los del usuario. Un nombre de usuario lleva letras, digitos, espacio, '_' o '-' (1 a 32).
std::vector<Profile> builtin_profiles();
bool valid_profile_name(const std::string &name);
Profile profile_from(const Settings &s, const std::string &name);
void apply_profile(Settings &s, const Profile &p);
// Guarda (o reemplaza) un perfil del usuario con las opciones actuales. false si el nombre no vale o es de uno de fabrica.
bool save_user_profile(Settings &s, const std::string &name);
bool delete_user_profile(Settings &s, const std::string &name);

// Teclado: keys.ini de la carpeta del juego. Cambia solo las lineas de las acciones dadas (el resto, comentarios incluidos, queda igual;
// una linea que falta se agrega al final). Devuelve el texto nuevo.
std::string merge_keys_ini(const std::string &text, const std::map<std::string, std::string> &values);
// El valor de una linea "nombre = valor" (sin espacios en los bordes), o "" si no esta.
std::string keys_ini_value(const std::string &text, const std::string &name);
// La carpeta de texturas (volcado y reemplazo): "textures" junto a la memory card.
std::string textures_dir(const Settings &s);
// La carpeta de audios de reemplazo (<id>.wav/.ogg/.adx): "audio" junto a la memory card.
std::string audio_dir(const Settings &s);
// «Latino»: su carpeta (junto a la memory card), si ya se generaron los archivos, y la orden que los genera desde la ISO.
std::string latino_dir(const Settings &s);
bool latino_ready(const Settings &s);
Command latino_command(const Settings &s);
// El keys.ini que lee ps2run: esta junto a la memory card (la "carpeta del juego" de ps2run es la de --memcard, no --game-dir).
std::string keys_ini_path(const Settings &s);
// Escribe las teclas elegidas en keys_ini_path (lo crea si falta). Sin cambios no toca el archivo. `message` dice que paso.
bool apply_keys_file(const Settings &s, std::string &message);

// Mando: cadena de mapeo de SDL ("guid,nombre,a:b0,b:b1,...,platform:Windows").
std::string mapping_get(const std::string &mapping, const std::string &field);
// Pone el campo (o lo quita si `element` esta vacio). El resto queda igual.
std::string mapping_set(const std::string &mapping, const std::string &field, const std::string &element);
std::string mapping_guid(const std::string &mapping);
// Guarda la cadena en s.padmaps, reemplazando la del mismo GUID.
void set_padmap(Settings &s, const std::string &mapping);
std::string pad_config_env(const Settings &s);

// Que falta para jugar, extraer y preparar; cada problema es un texto para el usuario.
struct Readiness {
    bool can_play = false;
    bool can_extract = false;
    bool can_prepare = false;
    bool elf_extracted = false;
    bool runtime_ready = false;  // el runtime (ps2-native-recomp) esta en runtime_dir
    bool game_ready = false;     // la carpeta del juego tiene lo que genera la preparacion
    std::vector<std::string> play_problems;
    std::vector<std::string> extract_problems;
    std::vector<std::string> prepare_problems;
};
Readiness check(const Settings &s);

// Programas que necesita la preparacion: nombre, si se encontro, y donde o que hacer.
struct Prereq {
    std::string name;
    bool ok = false;
    std::string detail;
};
std::vector<Prereq> check_prereqs(const Settings &s);
// El primer ejecutable `name` del PATH (con .exe en Windows), o "".
std::string find_in_path(const std::string &name);
// El bash a usar: s.bash si existe, o el de Git for Windows / el del PATH.
std::string find_bash(const Settings &s);

}  // namespace launcher
