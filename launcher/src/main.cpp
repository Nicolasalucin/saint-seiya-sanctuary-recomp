// Launcher del port (ImGui + SDL2): prepara el juego desde la ISO (verificar, extraer, traducir y compilar), reasigna controles y lanza ps2run.
//   ss-launcher [archivo.ini]                 abre la ventana
//   ss-launcher --print-command [archivo.ini]  imprime la orden y lo que falta, sin abrir ventana (para pruebas y scripts)
// El registro de la ventana tambien se escribe en <archivo.ini>.log (se pisa en cada arranque).
#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "controls.h"
#include "core.h"
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include "child_process.h"

using namespace launcher;

namespace {

const ImVec4 kWarn(0.95f, 0.7f, 0.3f, 1), kGood(0.4f, 0.9f, 0.4f, 1);

struct PadInfo {
    int index = -1;
    std::string guid, name, mapping;
};

struct App {
    Settings s;
    std::string ini;
    Process game, tool;
    std::string tool_name;
    std::deque<std::string> log;
    std::ofstream log_file;
    Readiness ready;
    std::vector<Prereq> prereqs;
    bool dirty = false;
    bool ask_quit = false, quit = false;
    int frame = 0;
    bool game_was_running = false, tool_was_running = false;
    // controles de teclado
    std::string keys_text;  // el keys.ini del juego, para mostrar lo vigente
    int cap_action = -1;
    bool cap_add = false;
    std::string key_msg;
    // mando
    std::vector<PadInfo> pads;
    int pad_sel = 0;
    int cap_field = -1;  // indice en kActions del boton que espera un mando
    SDL_Joystick *cap_js = nullptr;
    Uint32 cap_started = 0;
    std::string pad_msg;
    // perfiles
    char profile_name[40] = "";
    std::string profile_msg;

    void add(const std::string &line) {
        log.push_back(line);
        while (log.size() > 1500) log.pop_front();
        if (log_file) log_file << line << '\n' << std::flush;
    }
    void refresh() {
        ready = check(s);
        prereqs = check_prereqs(s);
    }
};

// Campo de texto sobre un std::string: marca `dirty` si cambia.
bool text_field(const char *label, std::string &v, bool &dirty) {
    char buf[4096];
    std::snprintf(buf, sizeof(buf), "%s", v.c_str());
    ImGui::SetNextItemWidth(-190);  // deja lugar a la etiqueta, que ImGui escribe a la derecha del campo
    if (ImGui::InputText(label, buf, sizeof(buf))) {
        v = buf;
        dirty = true;
        return true;
    }
    return false;
}

bool combo(const char *label, int &index, const char *const *items, int count, bool &dirty) {
    bool changed = false;
    ImGui::SetNextItemWidth(220);
    if (ImGui::BeginCombo(label, items[index])) {
        for (int i = 0; i < count; ++i)
            if (ImGui::Selectable(items[i], i == index)) {
                index = i;
                changed = dirty = true;
            }
        ImGui::EndCombo();
    }
    return changed;
}

void run_tool(App &a, const char *name, const Command &c) {
    a.log.clear();
    a.tool_name = name;
    a.add(std::string("> ") + display_line(c));
    const std::string err = a.tool.start(c);
    if (!err.empty()) a.add("ERROR: " + err);
}

std::string read_file(const std::string &path) {
    std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
    return f ? std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()) : std::string();
}

void refresh_pads(App &a) {
    std::vector<PadInfo> found;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        PadInfo p;
        p.index = i;
        char guid[64];
        SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof(guid));
        p.guid = guid;
        const char *n = SDL_JoystickNameForIndex(i);
        p.name = n ? n : "mando";
        for (const auto &m : a.s.padmaps)
            if (mapping_guid(m) == p.guid) p.mapping = m;
        if (p.mapping.empty()) {
            if (char *m = SDL_IsGameController(i) ? SDL_GameControllerMappingForIndex(i) : nullptr) {
                p.mapping = m;
                SDL_free(m);
            } else {
                p.mapping = p.guid + "," + p.name + ",platform:" + SDL_GetPlatform() + ",";  // sin mapeo de SDL: se arma uno desde cero
            }
        }
        found.push_back(p);
    }
    a.pads = found;
    if (a.pad_sel >= static_cast<int>(a.pads.size())) a.pad_sel = 0;
}

void stop_pad_capture(App &a) {
    if (a.cap_js) SDL_JoystickClose(a.cap_js);
    a.cap_js = nullptr;
    a.cap_field = -1;
}

std::string pad_element_text(const std::string &e) {
    if (e.empty()) return "sin asignar";
    if (e[0] == 'b') return "boton " + e.substr(1);
    if (e[0] == 'h') return "cruceta " + e.substr(1);
    if (e[0] == 'a') return "eje " + e.substr(1);
    if (e[0] == '+' || e[0] == '-') return std::string("eje ") + e.substr(2) + (e[0] == '+' ? " (+)" : " (-)");
    return e;
}

// Un elemento nuevo del mando elegido: se guarda el mapeo completo y se le avisa a SDL para que lo muestre ya.
void set_pad_element(App &a, const std::string &element) {
    if (a.pads.empty() || a.cap_field < 0) return;
    PadInfo &p = a.pads[static_cast<size_t>(a.pad_sel)];
    for (const auto &other : kActions)  // un boton fisico, un boton de la consola: se lo quita al que lo tuviera
        if (*other.sdl_field && std::string(other.sdl_field) != kActions[a.cap_field].sdl_field && mapping_get(p.mapping, other.sdl_field) == element) p.mapping = mapping_set(p.mapping, other.sdl_field, "");
    p.mapping = mapping_set(p.mapping, kActions[a.cap_field].sdl_field, element);
    set_padmap(a.s, p.mapping);
    SDL_GameControllerAddMapping(p.mapping.c_str());
    a.pad_msg = std::string(kActions[a.cap_field].label) + " = " + pad_element_text(element);
    a.dirty = true;
}

void tab_play(App &a, bool game_running, bool tool_running) {
    ImGui::TextUnformatted("1. Imagen del juego");
    ImGui::TextWrapped("Pon la ruta de tu ISO (o arrastra el archivo a esta ventana). Los archivos del juego salen de tu imagen; no se distribuyen.");
    text_field("ISO", a.s.iso, a.dirty);
    ImGui::BeginDisabled(!a.ready.can_extract || tool_running);
    if (ImGui::Button("Verificar la imagen")) run_tool(a, "verificar", verify_command(a.s));
    ImGui::SameLine();
    if (ImGui::Button("Extraer archivos")) run_tool(a, "extraer", extract_command(a.s));
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextColored(a.ready.elf_extracted ? kGood : kWarn, a.ready.elf_extracted ? "SLES_532.01 extraído" : "todavía no extraído");
    for (const auto &p : a.ready.extract_problems) ImGui::TextColored(kWarn, "- %s", p.c_str());
    if (tool_running && ImGui::Button("Cancelar tarea")) a.tool.stop();

    ImGui::Separator();
    ImGui::TextUnformatted("2. Perfil y opciones");
    {
        ImGui::SetNextItemWidth(260);
        const std::string shown = a.s.profile.empty() ? "(personalizado)" : a.s.profile;
        if (ImGui::BeginCombo("Perfil", shown.c_str())) {
            for (const auto &p : builtin_profiles())
                if (ImGui::Selectable(p.name.c_str(), p.name == a.s.profile)) {
                    apply_profile(a.s, p);
                    a.dirty = true;
                }
            if (!a.s.profiles.empty()) ImGui::Separator();
            for (const auto &p : a.s.profiles)
                if (ImGui::Selectable(p.name.c_str(), p.name == a.s.profile)) {
                    apply_profile(a.s, p);
                    a.dirty = true;
                }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160);
        ImGui::InputText("##pname", a.profile_name, sizeof(a.profile_name));
        ImGui::SameLine();
        if (ImGui::Button("Guardar como perfil")) {
            if (save_user_profile(a.s, a.profile_name)) {
                a.profile_msg = std::string("Perfil guardado: ") + a.profile_name;
                a.dirty = true;
            } else {
                a.profile_msg = "Nombre no valido (letras, numeros, espacio, _ o -; hasta 32; no uno de los de fabrica)";
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(profile_from(a.s, a.s.profile).name.empty() || [&] {
            for (const auto &p : builtin_profiles())
                if (p.name == a.s.profile) return true;
            return false;
        }());
        if (ImGui::Button("Borrar perfil")) {
            const std::string gone = a.s.profile;
            if (delete_user_profile(a.s, gone)) {
                a.profile_msg = "Perfil borrado: " + gone;
                a.dirty = true;
            }
        }
        ImGui::EndDisabled();
        if (!a.profile_msg.empty()) ImGui::TextDisabled("%s", a.profile_msg.c_str());
        ImGui::TextDisabled("Un perfil guarda modo, FPS, idioma, ventana, pantalla ancha, resolución interna y audio HD (no los controles). Clásico: exacto y en ventana. Rápido: NO exacto. Competitivo: exacto, pantalla completa.");
    }
    const Profile before_opts{"", a.s.mode, a.s.fps, a.s.language, a.s.fullscreen, a.s.widescreen, a.s.res_scale, a.s.audio_hd};
    int mode = a.s.mode;
    if (combo("Modo gráfico", mode, kModes, kModeCount, a.dirty)) a.s.mode = mode;
    ImGui::SameLine();
    ImGui::TextDisabled(a.s.mode == 0 ? "exacto contra la referencia del port" : "más rápido, NO exacto");
    ImGui::TextDisabled("Si al romperse un pilar con mucho polvo bajan los FPS, \"fast\" va más fluido a cambio de menor");
    ImGui::TextDisabled("precisión visual (medido solo en una GeForce 940MX; no siempre llega a 50).");
    int fps = a.s.fps;
    if (combo("Límite de FPS", fps, kFps, kFpsCount, a.dirty)) set_fps(a.s, fps);
    int lang = a.s.language;
    if (combo("Idioma de la consola", lang, kLanguageNames, kLanguageCount, a.dirty)) a.s.language = lang;
    ImGui::TextDisabled("El juego pide su propio idioma en el primer arranque; en las pruebas esta opción no lo cambió.");
    ImGui::TextDisabled("Voces: vienen en francés. Para ponerlas en japonés, dentro del juego: Options -> Sound -> Voice Selection -> Japanese");
    ImGui::TextDisabled("El disco original no trae doblaje oficial en español.");
    int fullscreen = a.s.fullscreen ? 1 : 0;
    if (ImGui::RadioButton("Ventana", &fullscreen, 0)) a.dirty = true;
    ImGui::SameLine();
    if (ImGui::RadioButton("Pantalla completa", &fullscreen, 1)) a.dirty = true;
    a.s.fullscreen = fullscreen == 1;
    if (ImGui::Checkbox("Pantalla ancha 16:9 (--widescreen)", &a.s.widescreen)) a.dirty = true;
    int res = a.s.res_scale;
    if (combo("Resolución interna", res, kResScales, kResScaleCount, a.dirty)) a.s.res_scale = res;
    ImGui::SameLine();
    if (a.s.res_scale == 0) ImGui::TextDisabled("como la PS2");
    else ImGui::TextColored(kWarn, "cuesta mucha GPU: en la GeForce 940MX de pruebas 2x y 3x perdieron el dispositivo gráfico en las peleas");
    if (ImGui::Checkbox("Contador de FPS arriba a la izquierda (--fps-counter)", &a.s.fps_counter)) a.dirty = true;
    if (ImGui::Checkbox("FPS Suavizados (--smooth-fps)", &a.s.smooth_fps)) a.dirty = true;
    ImGui::SameLine();
    if (fps_speeds_up_game(a.s.fps) && !a.s.smooth_fps) ImGui::TextColored(kWarn, "destildado: el juego y el sonido van ACELERADOS (cámara rápida)");
    else if (!fps_speeds_up_game(a.s.fps)) ImGui::TextDisabled("solo actúa con FPS 60 o más (se marca solo al elegirlos)");
    else ImGui::TextDisabled("el juego y el sonido siguen a 1x; no sube los cuadros en pantalla");
    if (ImGui::Checkbox("Partículas livianas (--light-particles)", &a.s.light_particles)) a.dirty = true;
    ImGui::SameLine();
    ImGui::TextDisabled("GPU modesta o integrada: menos polvo en las rupturas; mejora chica; NO exacto");
    if (ImGui::Checkbox("Nitidez de ventana (--sharp-upscale)", &a.s.sharp_upscale)) a.dirty = true;
    ImGui::SameLine();
    ImGui::TextDisabled("ya es la vista por defecto; esto la fuerza sobre keys.ini");
    if (ImGui::Checkbox("Volcar texturas (--dump-textures)", &a.s.dump_textures)) a.dirty = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Cargar texturas (--load-textures)", &a.s.load_textures)) a.dirty = true;
    ImGui::TextDisabled("carpeta de texturas: %s", textures_dir(a.s).c_str());
    if (ImGui::Checkbox("Audio HD (--audio-hd)", &a.s.audio_hd)) a.dirty = true;
    ImGui::SameLine();
    ImGui::TextDisabled("mezcla en coma flotante con limitador suave; NO idéntico al chip de la PS2");
    if (ImGui::Checkbox("Audio propio: voces y música (--custom-audio)", &a.s.custom_audio)) a.dirty = true;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Archivos <id>.wav, .ogg o .adx; el id de cada audio sale de tools/re/audio_map.py.\nSin archivo suena el del disco. La ISO no se modifica.\nVoces en japonés: dentro del juego, Options -> Sound -> Voice Selection -> Japanese.");
    ImGui::TextDisabled("carpeta de audio: %s", audio_dir(a.s).c_str());
    if (ImGui::Checkbox("Idioma «Latino» en la pantalla de idiomas (--latino)", &a.s.latino)) a.dirty = true;
    ImGui::SameLine();
    ImGui::BeginDisabled(tool_running || a.s.iso.empty() || a.s.memcard.empty());
    if (ImGui::Button("Crear archivos de Latino")) run_tool(a, "latino", latino_command(a.s));
    ImGui::EndDisabled();
    if (latino_ready(a.s)) ImGui::TextDisabled("archivos listos en %s", latino_dir(a.s).c_str());
    else if (a.s.latino) ImGui::TextColored(kWarn, "faltan los archivos: apretá «Crear archivos de Latino» (sin ellos se juega sin la opción)");
    else ImGui::TextDisabled("textos en español latino; se crean desde tu ISO");
    if (before_opts.mode != a.s.mode || before_opts.fps != a.s.fps || before_opts.language != a.s.language || before_opts.fullscreen != a.s.fullscreen || before_opts.widescreen != a.s.widescreen || before_opts.res_scale != a.s.res_scale ||
        before_opts.audio_hd != a.s.audio_hd)
        a.s.profile.clear();  // tocar una opcion a mano deja de ser el perfil elegido (el combo muestra "personalizado")

    ImGui::Separator();
    ImGui::TextUnformatted("3. Rutas");
    text_field("ps2run", a.s.ps2run, a.dirty);
    text_field("Carpeta del juego", a.s.game_dir, a.dirty);
    text_field("Ejecutable extraído", a.s.elf, a.dirty);
    text_field("Memory card", a.s.memcard, a.dirty);
}

void tab_controls(App &a) {
    ImGui::TextWrapped("Teclado: cada botón de la consola puede tener una o varias teclas. Los cambios se escriben en el keys.ini que hay junto a la memory card (el que lee el juego) al darle a Jugar (solo las acciones que cambies aquí; el resto queda como está).");
    if (a.frame % 30 == 0) a.keys_text = read_file(keys_ini_path(a.s));
    if (a.cap_action >= 0) ImGui::TextColored(kWarn, "Pulsa una tecla para «%s» (Esc cancela)...", kActions[a.cap_action].label);
    else if (!a.key_msg.empty()) ImGui::TextDisabled("%s", a.key_msg.c_str());
    if (ImGui::BeginTable("keys", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY, ImVec2(0, 220))) {
        ImGui::TableSetupColumn("Botón");
        ImGui::TableSetupColumn("Teclas", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Cambiar");
        ImGui::TableSetupColumn("Restaurar");
        ImGui::TableHeadersRow();
        for (int i = 0; i < kActionCount; ++i) {
            ImGui::TableNextRow();
            ImGui::PushID(i);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kActions[i].label);
            ImGui::TableNextColumn();
            const bool changed = a.s.keys.count(kActions[i].name) != 0;
            const std::string shown = display_keys(effective_keys(a.s, a.keys_text, kActions[i]));
            ImGui::TextColored(changed ? kGood : ImVec4(0.85f, 0.85f, 0.85f, 1), "%s", shown.c_str());
            ImGui::TableNextColumn();
            if (ImGui::SmallButton("Cambiar")) {
                a.cap_action = i;
                a.cap_add = false;
                stop_pad_capture(a);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("+")) {
                a.cap_action = i;
                a.cap_add = true;
                stop_pad_capture(a);
            }
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(!changed);
            if (ImGui::SmallButton("Restaurar")) {
                restore_key(a.s, a.keys_text, i);
                a.dirty = true;
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("Los botones del ratón y la rueda se editan en keys.ini (F1 en el juego abre el menú rápido). Verde = cambiado desde el launcher.");

    ImGui::Separator();
    ImGui::TextWrapped("Mando: elige un botón y pulsa el botón físico del mando que lo va a activar. Se aplica al lanzar el juego (SDL_GAMECONTROLLERCONFIG). Cruceta, caras, L1/R1, L2/R2, L3/R3, Start y Select.");
    if (a.pads.empty()) {
        ImGui::TextColored(kWarn, "No hay ningún mando conectado.");
        return;
    }
    {
        ImGui::SetNextItemWidth(360);
        const PadInfo &sel = a.pads[static_cast<size_t>(a.pad_sel)];
        if (ImGui::BeginCombo("Mando", sel.name.c_str())) {
            for (size_t i = 0; i < a.pads.size(); ++i)
                if (ImGui::Selectable(a.pads[i].name.c_str(), static_cast<int>(i) == a.pad_sel)) {
                    a.pad_sel = static_cast<int>(i);
                    stop_pad_capture(a);
                }
            ImGui::EndCombo();
        }
    }
    if (a.cap_field >= 0) ImGui::TextColored(kWarn, "Pulsa el botón del mando para «%s» (8 s)...", kActions[a.cap_field].label);
    else if (!a.pad_msg.empty()) ImGui::TextDisabled("%s", a.pad_msg.c_str());
    const PadInfo &pad = a.pads[static_cast<size_t>(a.pad_sel)];
    if (ImGui::BeginTable("pad", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY, ImVec2(0, 150))) {
        ImGui::TableSetupColumn("Botón");
        ImGui::TableSetupColumn("Mando", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Cambiar");
        ImGui::TableHeadersRow();
        for (int i = 0; i < kActionCount; ++i) {
            if (!*kActions[i].sdl_field) continue;
            ImGui::TableNextRow();
            ImGui::PushID(1000 + i);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kActions[i].label);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(pad_element_text(mapping_get(pad.mapping, kActions[i].sdl_field)).c_str());
            ImGui::TableNextColumn();
            if (ImGui::SmallButton("Cambiar")) {
                stop_pad_capture(a);
                a.cap_action = -1;
                a.cap_js = SDL_JoystickOpen(pad.index);
                a.cap_field = a.cap_js ? i : -1;
                a.cap_started = SDL_GetTicks();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (ImGui::Button("Restaurar este mando")) {
        for (size_t i = 0; i < a.s.padmaps.size(); ++i)
            if (mapping_guid(a.s.padmaps[i]) == pad.guid) {
                a.s.padmaps.erase(a.s.padmaps.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        a.pad_msg = "Mando restaurado: se aplica al reabrir el launcher y al lanzar el juego";
        a.dirty = true;
    }
}

void tab_prepare(App &a, bool tool_running) {
    ImGui::TextWrapped("Prepara el juego a partir de tu ISO: baja el runtime (ps2-native-recomp) y le aplica los parches, extrae el ejecutable, lo traduce a C++ y lo compila. Tarda decenas de minutos la primera vez y usa varios GB de disco. Nada de esto se comparte ni se versiona.");
    std::string runtime = a.s.runtime_dir;
    if (text_field("Carpeta del runtime", runtime, a.dirty)) set_runtime_dir(a.s, runtime);  // ps2run y la carpeta del juego la siguen
    ImGui::TextDisabled("al cambiarla, «ps2run» y «Carpeta del juego» (pestaña Jugar) pasan a los de esta carpeta");
    text_field("bash (vacío = buscarlo)", a.s.bash, a.dirty);
    ImGui::Separator();
    ImGui::TextUnformatted("Programas necesarios");
    for (const auto &p : a.prereqs) ImGui::TextColored(p.ok ? kGood : kWarn, "%s  %s  %s", p.ok ? "OK " : "FALTA", p.name.c_str(), p.detail.c_str());
    ImGui::Separator();
    ImGui::Text("Runtime: %s    Juego preparado: %s    ps2run: %s", a.ready.runtime_ready ? "sí" : "no", a.ready.game_ready ? "sí" : "no", std::filesystem::exists(std::filesystem::u8path(a.s.ps2run)) ? "sí" : "no");
    for (const auto &p : a.ready.prepare_problems) ImGui::TextColored(kWarn, "- %s", p.c_str());
    bool prereqs_ok = true;
    for (const auto &p : a.prereqs) prereqs_ok = prereqs_ok && p.ok;
    ImGui::BeginDisabled(!a.ready.can_prepare || !prereqs_ok || tool_running);
    if (ImGui::Button("Preparar el juego", ImVec2(200, 36))) run_tool(a, "preparar", prepare_command(a.s));
    ImGui::EndDisabled();
    if (tool_running) {
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", ImVec2(100, 36))) a.tool.stop();
        ImGui::SameLine();
        ImGui::TextUnformatted("preparando...");
    }
    if (!prereqs_ok) ImGui::TextColored(kWarn, "Faltan programas: en PowerShell, powershell -ExecutionPolicy Bypass -File tools/setup/install-deps-windows.ps1 -Install");
    ImGui::TextDisabled("%s", display_line(prepare_command(a.s)).c_str());
}

// Barra fija de abajo (visible en todas las pestanas): lo que falta y el boton de jugar.
void play_bar(App &a, bool game_running) {
    ImGui::Separator();
    for (const auto &p : a.ready.play_problems) ImGui::TextColored(kWarn, "- %s", p.c_str());
    ImGui::BeginDisabled(!a.ready.can_play || game_running);
    if (ImGui::Button("Jugar", ImVec2(140, 36))) {
        std::error_code ec;  // la carpeta de la memory card tiene que existir antes de lanzar
        std::filesystem::create_directories(std::filesystem::u8path(a.s.memcard).parent_path(), ec);
        std::string message;
        a.keys_text = read_file(keys_ini_path(a.s));
        if (!apply_keys_file(a.s, message)) a.add("AVISO: " + message);
        else a.add(message);
        const Command c = play_command(a.s);
        a.add("> " + display_line(c));
        const std::string err = a.game.start(c);
        if (!err.empty()) a.add("ERROR: " + err);
    }
    ImGui::EndDisabled();
    if (game_running) {
        ImGui::SameLine();
        if (ImGui::Button("Detener", ImVec2(100, 36))) a.game.stop();
        ImGui::SameLine();
        ImGui::TextUnformatted("en ejecución");
    }
    ImGui::TextDisabled("%s", display_line(play_command(a.s)).c_str());
}

void ui(App &a) {
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

    for (const auto &l : a.game.take_lines()) a.add("[juego] " + l);
    for (const auto &l : a.tool.take_lines()) a.add("[" + a.tool_name + "] " + l);
    const bool game_running = a.game.running(), tool_running = a.tool.running();
    if (a.game_was_running && !game_running) a.add("[juego] terminó con código " + std::to_string(a.game.exit_code()));
    if (a.tool_was_running && !tool_running) {
        a.add("[" + a.tool_name + "] terminó con código " + std::to_string(a.tool.exit_code()));
        if (a.tool.exit_code() == 0 && a.tool_name == "preparar") {
            adopt_prepared_runtime(a.s);  // el ps2run nuevo y la carpeta del juego recien generada
            a.dirty = true;
        }
        a.refresh();
    }
    a.game_was_running = game_running;
    a.tool_was_running = tool_running;
    if (a.frame++ % 30 == 0) a.refresh();
    if (a.frame % 60 == 0) refresh_pads(a);
    if (a.cap_field >= 0 && SDL_GetTicks() - a.cap_started > 8000) {
        a.pad_msg = "Tiempo agotado: no se pulsó ningún botón";
        stop_pad_capture(a);
    }

    ImGui::TextUnformatted("Saint Seiya: The Sanctuary - port nativo");
    const float log_height = 110.0f;
    if (ImGui::BeginTabBar("tabs")) {
        const ImVec2 area(0, ImGui::GetContentRegionAvail().y - log_height - 125);
        if (ImGui::BeginTabItem("Jugar")) {
            if (ImGui::BeginChild("play", area)) tab_play(a, game_running, tool_running);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Controles")) {
            if (ImGui::BeginChild("controls", area)) tab_controls(a);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Preparación")) {
            if (ImGui::BeginChild("prepare", area)) tab_prepare(a, tool_running);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    play_bar(a, game_running);
    ImGui::Separator();
    if (ImGui::BeginChild("log", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
        for (const auto &l : a.log) ImGui::TextUnformatted(l.c_str());
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4) ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();

    if (a.ask_quit) {
        ImGui::OpenPopup("Cerrar");
        a.ask_quit = false;
    }
    if (ImGui::BeginPopupModal("Cerrar", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("El juego sigue abierto. Si cerrás el launcher, se cierra el juego\ny se pierde lo que no guardaste en la memory card.");
        if (ImGui::Button("Cerrar todo")) a.quit = true;
        ImGui::SameLine();
        if (ImGui::Button("Volver")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::End();
}

// Un evento de SDL que no es de ImGui: captura de teclas y de botones del mando.
void handle_capture(App &a, const SDL_Event &e) {
    if (e.type == SDL_KEYDOWN && a.cap_action >= 0 && !e.key.repeat) {
        const int sc = static_cast<int>(e.key.keysym.scancode);
        if (sc == SDL_SCANCODE_ESCAPE) {
            a.key_msg = "Cancelado";
        } else {
            std::string msg;
            if (assign_key(a.s, a.keys_text, a.cap_action, sc, a.cap_add, msg)) a.dirty = true;
            a.key_msg = msg;
        }
        a.cap_action = -1;
    }
    if (a.cap_field >= 0 && a.cap_js && !a.pads.empty()) {
        const SDL_JoystickID id = SDL_JoystickInstanceID(a.cap_js);
        std::string element;
        if (e.type == SDL_JOYBUTTONDOWN && e.jbutton.which == id) element = "b" + std::to_string(e.jbutton.button);
        else if (e.type == SDL_JOYHATMOTION && e.jhat.which == id && e.jhat.value != SDL_HAT_CENTERED) element = "h" + std::to_string(e.jhat.hat) + "." + std::to_string(e.jhat.value);
        else if (e.type == SDL_JOYAXISMOTION && e.jaxis.which == id && (e.jaxis.value > 20000 || e.jaxis.value < -20000))
            element = std::string(e.jaxis.value < 0 ? "-" : "") + "a" + std::to_string(e.jaxis.axis);
        if (!element.empty()) {
            set_pad_element(a, element);
            stop_pad_capture(a);
        }
    }
}

}  // namespace

int main(int argc, char **argv) {
    bool print_only = false;
    std::string ini = "launcher.ini";
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--print-command") == 0) print_only = true;
        else ini = argv[i];
    }
    App app;
    app.ini = ini;
    app.s = default_settings(".");
    load_settings(ini, app.s);
    autodetect_paths(app.s);
    app.refresh();

    if (print_only) {
        std::printf("%s\n", display_line(play_command(app.s)).c_str());
        for (const auto &p : app.ready.play_problems) std::printf("falta: %s\n", p.c_str());
        std::printf("puede_jugar=%d puede_extraer=%d puede_preparar=%d\n", app.ready.can_play ? 1 : 0, app.ready.can_extract ? 1 : 0, app.ready.can_prepare ? 1 : 0);
        return app.ready.can_play ? 0 : 3;
    }

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    for (const auto &m : app.s.padmaps) SDL_GameControllerAddMapping(m.c_str());  // para que la lista muestre lo ya reasignado
    app.log_file.open(std::filesystem::u8path(ini + ".log"), std::ios::trunc);
    SDL_Window *window = SDL_CreateWindow("Saint Seiya: The Sanctuary - launcher", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 900, 650, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED) : nullptr;
    if (!renderer && window) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!window || !renderer) {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);
    refresh_pads(app);

    while (!app.quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL2_ProcessEvent(&e);
            handle_capture(app, e);
            if (e.type == SDL_QUIT) {
                if (app.game.running()) app.ask_quit = true;
                else app.quit = true;
            }
            if (e.type == SDL_DROPFILE) {
                app.s.iso = e.drop.file;
                app.dirty = true;
                SDL_free(e.drop.file);
            }
        }
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        ui(app);
        if (app.dirty) {
            app.dirty = false;
            app.refresh();
            if (!save_settings(app.ini, app.s)) app.add("No pude guardar " + app.ini);
        }
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 18, 20, 26, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }
    stop_pad_capture(app);
    app.game.stop();  // cerrar el launcher cierra el juego que lanzo (el juego guarda en su memory card al salir del menu, no al ser terminado)
    app.tool.stop();
    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
