#include "core.h"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace launcher {

namespace {

bool is_file(const std::string &p) {
    std::error_code e;
    return !p.empty() && fs::is_regular_file(fs::u8path(p), e);
}
bool is_dir(const std::string &p) {
    std::error_code e;
    return !p.empty() && fs::is_directory(fs::u8path(p), e);
}

// Ruta absoluta (el programa se lanza con otra carpeta de trabajo, y una ruta relativa cambiaria de significado). Vacia queda vacia.
std::string absolute_path(const std::string &p) {
    if (p.empty()) return p;
    std::error_code e;
    const fs::path a = fs::absolute(fs::u8path(p), e).lexically_normal();
    return e ? p : a.generic_string();
}

std::string join(const std::string &dir, const std::string &name) { return (fs::u8path(dir) / fs::u8path(name)).generic_string(); }

std::string find_repo(const std::string &start) {
    std::error_code e;
    fs::path p = fs::absolute(fs::u8path(start.empty() ? "." : start), e).lexically_normal();
    if (!p.empty() && !p.has_filename()) p = p.parent_path();  // sin la barra final
    for (int i = 0; i < 8 && !p.empty(); ++i) {
        if (fs::is_regular_file(p / "tools" / "iso" / "extract.py", e)) return p.generic_string();
        if (p == p.parent_path()) break;
        p = p.parent_path();
    }
    return {};
}

bool int_in(const std::string &text, int count, int &out) {
    if (text.empty() || text.size() > 3) return false;
    int v = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
    }
    if (v >= count) return false;
    out = v;
    return true;
}

bool clean(const std::string &v) { return v.find('\n') == std::string::npos && v.find('\r') == std::string::npos; }

std::string trim(const std::string &s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s) {
    for (auto &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> split(const std::string &s, char sep) {
    std::vector<std::string> out;
    size_t pos = 0;
    for (;;) {
        const size_t next = s.find(sep, pos);
        out.push_back(s.substr(pos, next == std::string::npos ? std::string::npos : next - pos));
        if (next == std::string::npos) break;
        pos = next + 1;
    }
    return out;
}

const char *env_or_empty(const char *name) {
    const char *v = std::getenv(name);
    return v ? v : "";
}

bool known_action(const std::string &name) {
    for (const auto &a : kActions)
        if (name == a.name) return true;
    return false;
}

// Escribe a un temporal y mueve al final: un fallo no deja el archivo a medias.
bool write_atomic(const std::string &path, const std::string &text) {
    std::error_code e;
    const fs::path target = fs::u8path(path);
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), e);
    const fs::path tmp = fs::u8path(path + ".tmp");
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << text;
        if (!f) return false;
    }
    fs::rename(tmp, target, e);
    return !e;
}

std::string read_all(const std::string &path) {
    std::ifstream f(fs::u8path(path), std::ios::binary);
    if (!f) return {};
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

std::string find_llvm_mingw_clang() {
#ifdef _WIN32
    const std::string local = env_or_empty("LOCALAPPDATA");
    if (local.empty()) return {};
    std::error_code e;
    const fs::path packages = fs::u8path(local) / "Microsoft" / "WinGet" / "Packages";
    for (const auto &pkg : fs::directory_iterator(packages, e)) {
        if (pkg.path().filename().string().rfind("MartinStorsjo.LLVM-MinGW.UCRT_", 0) != 0) continue;
        for (const auto &sub : fs::directory_iterator(pkg.path(), e)) {
            const fs::path exe = sub.path() / "bin" / "clang++.exe";
            if (fs::is_regular_file(exe, e)) return exe.generic_string();
        }
    }
#endif
    return {};
}

bool is_builtin_name(const std::string &name) {
    for (const auto &p : builtin_profiles())
        if (lower(p.name) == lower(name)) return true;
    return false;
}

}  // namespace

std::string find_in_path(const std::string &name) {
    const std::string path = env_or_empty("PATH");
#ifdef _WIN32
    const char sep = ';';
    const std::string file = name + ".exe";
#else
    const char sep = ':';
    const std::string file = name;
#endif
    for (const auto &dir : split(path, sep)) {
        if (dir.empty()) continue;
        const std::string candidate = join(dir, file);
        if (is_file(candidate)) return candidate;
    }
    return {};
}

std::string find_bash(const Settings &s) {
    if (is_file(s.bash)) return s.bash;
#ifdef _WIN32
    // El bash del PATH de Windows suele ser el de WSL (System32), que no sirve: se prefiere Git for Windows.
    for (const char *var : {"ProgramFiles", "ProgramW6432", "ProgramFiles(x86)", "LOCALAPPDATA"}) {
        const std::string base = env_or_empty(var);
        if (base.empty()) continue;
        for (const char *rel : {"Git/bin/bash.exe", "Programs/Git/bin/bash.exe"}) {
            const std::string candidate = join(base, rel);
            if (is_file(candidate)) return candidate;
        }
    }
    const std::string any = find_in_path("bash");
    if (!any.empty() && lower(any).find("system32") == std::string::npos) return any;
    return {};
#else
    return find_in_path("bash");
#endif
}

std::string to_bash_path(const std::string &path) {
    if (path.size() >= 3 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) {
        std::string out = "/";
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(path[0]))));
        for (size_t i = 2; i < path.size(); ++i) out.push_back(path[i] == '\\' ? '/' : path[i]);
        return out;
    }
    return path;
}

void autodetect_paths(Settings &s) {
    if (s.runtime_dir.empty()) return;
#ifdef _WIN32
    const char *exe = "ps2run.exe";
#else
    const char *exe = "ps2run";
#endif
    if (!is_file(s.ps2run)) {
        const std::string candidates[] = {join(join(s.runtime_dir, "build-sse42"), exe), join(join(join(s.runtime_dir, "build"), "native-saintseiya"), exe)};
        s.ps2run = candidates[1];
        for (const auto &c : candidates)
            if (is_file(c)) {
                s.ps2run = c;
                break;
            }
    }
    if (!is_dir(s.game_dir)) s.game_dir = join(join(s.runtime_dir, "games"), "saintseiya");
}

void set_runtime_dir(Settings &s, const std::string &dir) {
    if (dir == s.runtime_dir) return;
    s.runtime_dir = dir;
    s.ps2run.clear();
    s.game_dir.clear();
    autodetect_paths(s);
}

void adopt_prepared_runtime(Settings &s) {
    if (s.runtime_dir.empty()) return;
#ifdef _WIN32
    const char *exe = "ps2run.exe";
#else
    const char *exe = "ps2run";
#endif
    const std::string built = join(join(join(s.runtime_dir, "build"), "native-saintseiya"), exe);  // el que deja prepare-game.sh
    s.ps2run = is_file(built) ? built : std::string();
    s.game_dir.clear();
    autodetect_paths(s);
}

Settings default_settings(const std::string &start_dir) {
    Settings s;
#ifndef _WIN32
    s.python = "python3";  // en Linux y macOS suele existir solo python3
#endif
    s.repo_dir = find_repo(start_dir);
    if (const char *root = std::getenv("SS_ROOT"); root && *root) s.runtime_dir = root;
    else if (is_dir("C:/ss-exp/ps2-native-recomp")) s.runtime_dir = "C:/ss-exp/ps2-native-recomp";
#ifdef _WIN32
    else s.runtime_dir = "C:/ss-port/ps2-native-recomp";  // corto a proposito: la compilacion genera rutas muy largas
#else
    else if (const char *home = std::getenv("HOME"); home && *home) s.runtime_dir = join(home, ".local/share/ss-port/ps2-native-recomp");
#endif
    autodetect_paths(s);
    if (!s.runtime_dir.empty() && s.iso.empty() && is_file(join(s.game_dir, "disc.iso"))) s.iso = join(s.game_dir, "disc.iso");
    if (!s.repo_dir.empty()) s.elf = join(join(s.repo_dir, "extracted"), "SLES_532.01");
    s.memcard = join(join(s.repo_dir.empty() ? "." : s.repo_dir, "saves"), "memcard.ps2");
    return s;
}

std::string quote_windows(const std::string &arg) {
    // Reglas de CommandLineToArgvW: comillas si hay espacio, tab o comillas o esta vacio; las barras antes de una comilla se duplican.
    if (!arg.empty() && arg.find_first_of(" \t\"") == std::string::npos) return arg;
    std::string out = "\"";
    size_t slashes = 0;
    for (char c : arg) {
        if (c == '\\') {
            ++slashes;
            continue;
        }
        if (c == '"') out.append(slashes * 2 + 1, '\\');
        else out.append(slashes, '\\');
        slashes = 0;
        out.push_back(c);
    }
    out.append(slashes * 2, '\\');
    out.push_back('"');
    return out;
}

std::string quote_posix(const std::string &arg) {
    if (!arg.empty() && arg.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-+=./:,@%") == std::string::npos) return arg;
    std::string out = "'";
    for (char c : arg) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

std::string display_line(const Command &c) {
#ifdef _WIN32
    auto q = quote_windows;
#else
    auto q = quote_posix;
#endif
    std::string line;
    for (const auto &e : c.env) line += e.first + "=" + (e.second.find('\n') == std::string::npos ? q(e.second) : std::string("<varias lineas>")) + " ";
    line += q(c.exe);
    for (const auto &a : c.args) line += " " + q(a);
    return line;
}

void set_fps(Settings &s, int fps) {
    s.fps = fps;
    if (fps_speeds_up_game(fps)) s.smooth_fps = true;
}

Command play_command(const Settings &s) {
    Command c;
    c.exe = absolute_path(s.ps2run);
    c.cwd = fs::u8path(c.exe).parent_path().generic_string();  // las DLL (SDL2) estan junto al programa
    c.args = {absolute_path(s.elf), "--disc", absolute_path(s.iso), "--game-dir", absolute_path(s.game_dir), "--memcard", absolute_path(s.memcard)};
    c.args.push_back("--mode");
    c.args.push_back(kModes[s.mode >= 0 && s.mode < kModeCount ? s.mode : 0]);
    c.args.push_back("--fps");
    c.args.push_back(kFps[s.fps >= 0 && s.fps < kFpsCount ? s.fps : 0]);
    if (s.language > 0 && s.language < kLanguageCount) {
        c.args.push_back("--language");
        c.args.push_back(kLanguageCodes[s.language]);
    }
    c.args.push_back(s.fullscreen ? "--fullscreen" : "--window");
    if (s.widescreen) c.args.push_back("--widescreen");
    if (s.res_scale > 0 && s.res_scale < kResScaleCount) {
        c.args.push_back("--res-scale");
        c.args.push_back(std::to_string(s.res_scale + 1));
    }
    if (s.audio_hd) c.args.push_back("--audio-hd");
    if (s.fps_counter) c.args.push_back("--fps-counter");
    if (s.sharp_upscale) c.args.push_back("--sharp-upscale");
    if (s.smooth_fps) c.args.push_back("--smooth-fps");
    if (s.light_particles) c.args.push_back("--light-particles");
    if (s.dump_textures && !textures_dir(s).empty()) c.args.insert(c.args.end(), {"--dump-textures", absolute_path(textures_dir(s))});
    if (s.load_textures && !textures_dir(s).empty()) c.args.insert(c.args.end(), {"--load-textures", absolute_path(textures_dir(s))});
    if (s.custom_audio && !audio_dir(s).empty()) c.args.insert(c.args.end(), {"--custom-audio", absolute_path(audio_dir(s))});
    if (s.latino && latino_ready(s)) c.args.insert(c.args.end(), {"--latino", latino_dir(s)});
    const std::string pads = pad_config_env(s);
    if (!pads.empty()) c.env.emplace_back("SDL_GAMECONTROLLERCONFIG", pads);
    return c;
}

Command verify_command(const Settings &s) {
    return Command{s.python, {join(join(absolute_path(s.repo_dir), "tools"), "iso/verify.py"), "--iso", absolute_path(s.iso)}, absolute_path(s.repo_dir), {}};
}

Command extract_command(const Settings &s) {
    return Command{s.python, {join(join(absolute_path(s.repo_dir), "tools"), "iso/extract.py"), "--iso", absolute_path(s.iso)}, absolute_path(s.repo_dir), {}};
}

Command prepare_command(const Settings &s) {
    Command c;
    const std::string bash = find_bash(s);
    c.exe = bash.empty() ? "bash" : bash;
    const std::string repo = absolute_path(s.repo_dir);
    c.args = {to_bash_path(join(join(join(repo, "tools"), "run"), "prepare-game.sh"))};
    c.cwd = repo;
    c.env.emplace_back("SS_ISO", to_bash_path(absolute_path(s.iso)));
    c.env.emplace_back("SS_ROOT", to_bash_path(absolute_path(s.runtime_dir)));
    return c;
}

// ---------------------------------------------------------------- perfiles

std::vector<Profile> builtin_profiles() {
    return {
        {"Clásico / Exacto", 0, 0, 0, false, false},     // fiel a la PS2, a su velocidad original, en ventana
        {"Rápido (PC modesta)", 1, 0, 0, false, false},  // perfil rapido de ps2run: NO exacto
        {"Competitivo", 0, 0, 0, true, false},           // exacto y a velocidad original (los combos dependen del ritmo), en pantalla completa
        {"HD (GPU potente)", 0, 0, 0, false, true, 1, true},  // 2x de resolucion interna, 16:9 y audio HD: NO es identico a la PS2 (el audio y la imagen cambian)
    };
}

bool valid_profile_name(const std::string &name) {
    if (name.empty() || name.size() > 32 || name.front() == ' ' || name.back() == ' ') return false;
    for (unsigned char c : name)
        if (!(std::isalnum(c) && c < 128) && c != ' ' && c != '_' && c != '-') return false;
    return true;
}

Profile profile_from(const Settings &s, const std::string &name) {
    for (const auto &p : builtin_profiles())
        if (p.name == name) return p;
    for (const auto &p : s.profiles)
        if (p.name == name) return p;
    return {};
}

void apply_profile(Settings &s, const Profile &p) {
    s.mode = p.mode;
    set_fps(s, p.fps);
    s.language = p.language;
    s.fullscreen = p.fullscreen;
    s.widescreen = p.widescreen;
    s.res_scale = p.res_scale;
    s.audio_hd = p.audio_hd;
    s.profile = p.name;
}

bool save_user_profile(Settings &s, const std::string &name) {
    if (!valid_profile_name(name) || is_builtin_name(name)) return false;
    const Profile p{name, s.mode, s.fps, s.language, s.fullscreen, s.widescreen, s.res_scale, s.audio_hd};
    for (auto &e : s.profiles)
        if (e.name == name) {
            e = p;
            s.profile = name;
            return true;
        }
    s.profiles.push_back(p);
    s.profile = name;
    return true;
}

bool delete_user_profile(Settings &s, const std::string &name) {
    for (size_t i = 0; i < s.profiles.size(); ++i)
        if (s.profiles[i].name == name) {
            s.profiles.erase(s.profiles.begin() + static_cast<std::ptrdiff_t>(i));
            if (s.profile == name) s.profile.clear();
            return true;
        }
    return false;
}

// ---------------------------------------------------------------- teclado (keys.ini)

std::string merge_keys_ini(const std::string &text, const std::map<std::string, std::string> &values) {
    const bool crlf = text.find("\r\n") != std::string::npos;
    const std::string eol = crlf ? "\r\n" : "\n";
    std::string out;
    std::map<std::string, bool> done;
    size_t pos = 0;
    while (pos < text.size()) {
        const size_t nl = text.find('\n', pos);
        const bool has_nl = nl != std::string::npos;
        std::string body = text.substr(pos, has_nl ? nl - pos : std::string::npos);
        pos = has_nl ? nl + 1 : text.size();
        if (!body.empty() && body.back() == '\r') body.pop_back();
        const std::string t = trim(body);
        bool replaced = false;
        if (!t.empty() && t[0] != '#') {
            const size_t eq = t.find('=');
            if (eq != std::string::npos) {
                const std::string name = lower(trim(t.substr(0, eq)));
                auto it = values.find(name);
                if (it != values.end() && !done[name]) {
                    out += name + " = " + it->second + eol;
                    done[name] = true;
                    replaced = true;
                }
            }
        }
        if (!replaced) out += body + (has_nl ? eol : "");
    }
    if (!out.empty() && out.back() != '\n') out += eol;
    for (const auto &kv : values)
        if (!done[kv.first]) out += kv.first + " = " + kv.second + eol;
    return out;
}

std::string keys_ini_value(const std::string &text, const std::string &name) {
    size_t pos = 0;
    while (pos < text.size()) {
        const size_t nl = text.find('\n', pos);
        const std::string line = trim(text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos));
        pos = nl == std::string::npos ? text.size() : nl + 1;
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq != std::string::npos && lower(trim(line.substr(0, eq))) == name) return trim(line.substr(eq + 1));
    }
    return {};
}

std::string textures_dir(const Settings &s) {
    if (s.memcard.empty()) return {};
    return (fs::u8path(absolute_path(s.memcard)).parent_path() / "textures").generic_string();
}

std::string audio_dir(const Settings &s) {
    if (s.memcard.empty()) return {};
    return (fs::u8path(absolute_path(s.memcard)).parent_path() / "audio").generic_string();
}

std::string latino_dir(const Settings &s) {
    if (s.memcard.empty()) return {};
    return (fs::u8path(absolute_path(s.memcard)).parent_path() / "latino").generic_string();
}

bool latino_ready(const Settings &s) {
    std::error_code error;
    const std::string dir = latino_dir(s);
    return !dir.empty() && fs::is_regular_file(fs::u8path(dir) / "siempre" / "8288.bin", error);
}

Command latino_command(const Settings &s) {
    const std::string repo = absolute_path(s.repo_dir);
    return Command{s.python, {join(join(repo, "tools"), "latino/build.py"), "--iso", absolute_path(s.iso), "--out", latino_dir(s)}, repo, {}};
}

std::string keys_ini_path(const Settings &s) {
    if (s.memcard.empty()) return {};
    return (fs::u8path(absolute_path(s.memcard)).parent_path() / "keys.ini").generic_string();
}

bool apply_keys_file(const Settings &s, std::string &message) {
    if (s.keys.empty()) {
        message = "teclado: sin cambios del launcher (se usa el keys.ini del juego tal cual)";
        return true;
    }
    const std::string path = keys_ini_path(s);
    if (path.empty()) {
        message = "teclado: falta la ruta de la memory card (el keys.ini va a su lado)";
        return false;
    }
    const std::string before = read_all(path);
    std::string text = before;
    if (text.empty()) text = "# keys.ini escrito por el launcher: solo las teclas que cambiaste (el resto son las de siempre).\n";
    const std::string merged = merge_keys_ini(text, s.keys);
    if (merged == before) {
        message = "teclado: keys.ini ya tenia esas teclas";
        return true;
    }
    if (!write_atomic(path, merged)) {
        message = "teclado: no pude escribir " + path;
        return false;
    }
    message = "teclado: " + std::to_string(s.keys.size()) + " accion(es) escritas en " + path;
    return true;
}

// ---------------------------------------------------------------- mando (mapeo de SDL)

std::string mapping_guid(const std::string &mapping) { return mapping.substr(0, mapping.find(',')); }

std::string mapping_get(const std::string &mapping, const std::string &field) {
    const auto parts = split(mapping, ',');
    for (size_t i = 2; i < parts.size(); ++i) {
        const size_t colon = parts[i].find(':');
        if (colon != std::string::npos && parts[i].substr(0, colon) == field) return parts[i].substr(colon + 1);
    }
    return {};
}

std::string mapping_set(const std::string &mapping, const std::string &field, const std::string &element) {
    const auto parts = split(mapping, ',');
    if (parts.size() < 2) return mapping;
    std::vector<std::string> out(parts.begin(), parts.begin() + 2);
    std::string platform;
    bool done = false;
    for (size_t i = 2; i < parts.size(); ++i) {
        if (parts[i].empty()) continue;
        const size_t colon = parts[i].find(':');
        const std::string key = colon == std::string::npos ? parts[i] : parts[i].substr(0, colon);
        if (key == "platform") {
            platform = parts[i];
            continue;
        }
        if (key == field) {
            if (!element.empty() && !done) out.push_back(field + ":" + element);
            done = true;
            continue;
        }
        out.push_back(parts[i]);
    }
    if (!done && !element.empty()) out.push_back(field + ":" + element);
    if (!platform.empty()) out.push_back(platform);
    std::string text;
    for (size_t i = 0; i < out.size(); ++i) text += (i ? "," : "") + out[i];
    return text + ",";  // SDL escribe sus cadenas con una coma al final
}

void set_padmap(Settings &s, const std::string &mapping) {
    const std::string guid = mapping_guid(mapping);
    for (auto &m : s.padmaps)
        if (mapping_guid(m) == guid) {
            m = mapping;
            return;
        }
    s.padmaps.push_back(mapping);
}

std::string pad_config_env(const Settings &s) {
    std::string out;
    for (const auto &m : s.padmaps) out += (out.empty() ? "" : "\n") + m;
    return out;
}

// ---------------------------------------------------------------- ajustes

bool save_settings(const std::string &path, const Settings &s) {
    const std::pair<const char *, const std::string *> text[] = {{"repo_dir", &s.repo_dir}, {"runtime_dir", &s.runtime_dir}, {"ps2run", &s.ps2run}, {"game_dir", &s.game_dir},
                                                                 {"elf", &s.elf},           {"iso", &s.iso},                 {"memcard", &s.memcard}, {"python", &s.python},
                                                                 {"bash", &s.bash},         {"profile_selected", &s.profile}};
    for (const auto &t : text)
        if (!clean(*t.second)) return false;
    for (const auto &m : s.padmaps)
        if (!clean(m)) return false;
    for (const auto &kv : s.keys)
        if (!known_action(kv.first) || !clean(kv.second)) return false;
    std::string out;
    for (const auto &t : text) out += std::string(t.first) + '=' + *t.second + '\n';
    out += "mode=" + std::to_string(s.mode) + "\nfps=" + std::to_string(s.fps) + "\nlanguage=" + std::to_string(s.language) + "\nfullscreen=" + (s.fullscreen ? "1" : "0") +
           "\nwidescreen=" + (s.widescreen ? "1" : "0") + "\nres_scale=" + std::to_string(s.res_scale) + "\naudio_hd=" + (s.audio_hd ? "1" : "0") + "\nfps_counter=" + (s.fps_counter ? "1" : "0") + "\nsharp_upscale=" + (s.sharp_upscale ? "1" : "0") + "\nsmooth_fps=" + (s.smooth_fps ? "1" : "0") + "\nsmooth_choice=1" + "\ndump_textures=" + (s.dump_textures ? "1" : "0") + "\nload_textures=" + (s.load_textures ? "1" : "0") + "\ncustom_audio=" + (s.custom_audio ? "1" : "0") + "\nlight_particles=" + (s.light_particles ? "1" : "0") + "\nlatino=" + (s.latino ? "1" : "0") + "\n";
    for (const auto &p : s.profiles) {
        if (!valid_profile_name(p.name)) return false;
        out += "profile." + p.name + "=" + std::to_string(p.mode) + "," + std::to_string(p.fps) + "," + std::to_string(p.language) + "," + (p.fullscreen ? "1" : "0") + "," +
               (p.widescreen ? "1" : "0") + "," + std::to_string(p.res_scale) + "," + (p.audio_hd ? "1" : "0") + "\n";
    }
    for (const auto &kv : s.keys) out += "key." + kv.first + "=" + kv.second + "\n";
    for (const auto &m : s.padmaps) out += "padmap=" + m + "\n";
    return write_atomic(path, out);
}

bool load_settings(const std::string &path, Settings &s) {
    std::ifstream f(fs::u8path(path), std::ios::binary);
    if (!f) return false;
    std::string line;
    bool smooth_choice = false;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        int n = 0;
        if (key == "repo_dir") s.repo_dir = val;
        else if (key == "runtime_dir") s.runtime_dir = val;
        else if (key == "ps2run") s.ps2run = val;
        else if (key == "game_dir") s.game_dir = val;
        else if (key == "elf") s.elf = val;
        else if (key == "iso") s.iso = val;
        else if (key == "memcard") s.memcard = val;
        else if (key == "python" && !val.empty()) s.python = val;
        else if (key == "bash") s.bash = val;
        else if (key == "profile_selected") s.profile = val;
        else if (key == "mode" && int_in(val, kModeCount, n)) s.mode = n;
        else if (key == "fps" && int_in(val, kFpsCount, n)) s.fps = n;
        else if (key == "language" && int_in(val, kLanguageCount, n)) s.language = n;
        else if (key == "fullscreen") s.fullscreen = val == "1";
        else if (key == "widescreen") s.widescreen = val == "1";
        else if (key == "res_scale" && int_in(val, kResScaleCount, n)) s.res_scale = n;
        else if (key == "audio_hd") s.audio_hd = val == "1";
        else if (key == "fps_counter") s.fps_counter = val == "1";
        else if (key == "sharp_upscale") s.sharp_upscale = val == "1";
        else if (key == "smooth_fps") s.smooth_fps = val == "1";
        else if (key == "light_particles") s.light_particles = val == "1";
        else if (key == "smooth_choice") smooth_choice = val == "1";
        else if (key == "dump_textures") s.dump_textures = val == "1";
        else if (key == "load_textures") s.load_textures = val == "1";
        else if (key == "custom_audio") s.custom_audio = val == "1";
        else if (key == "latino") s.latino = val == "1";
        else if (key.rfind("key.", 0) == 0) {
            const std::string name = key.substr(4);
            if (known_action(name) && !val.empty()) s.keys[name] = val;
        } else if (key == "padmap") {
            if (val.find(',') != std::string::npos) set_padmap(s, val);
        } else if (key.rfind("profile.", 0) == 0) {
            const std::string name = key.substr(8);
            const auto v = split(val, ',');
            int a = 0, b = 0, c = 0, d = 0;
            if (valid_profile_name(name) && !is_builtin_name(name) && (v.size() == 5 || v.size() == 7) && int_in(v[0], kModeCount, a) && int_in(v[1], kFpsCount, b) && int_in(v[2], kLanguageCount, c) &&
                (v.size() == 5 || int_in(v[5], kResScaleCount, d))) {
                // los perfiles de antes (5 campos) no tenian resolucion ni audio HD: quedan en 1x y sin HD
                const Profile p{name, a, b, c, v[3] == "1", v[4] == "1", d, v.size() == 7 && v[6] == "1"};
                bool replaced = false;
                for (auto &e : s.profiles)
                    if (e.name == name) {
                        e = p;
                        replaced = true;
                    }
                if (!replaced) s.profiles.push_back(p);
            }
        }
    }
    // Ajustes guardados antes de que la casilla se marcara sola (sin smooth_choice): con 60 FPS o mas se marca una vez.
    if (!smooth_choice && fps_speeds_up_game(s.fps)) s.smooth_fps = true;
    return true;
}

// ---------------------------------------------------------------- comprobaciones

Readiness check(const Settings &s) {
    Readiness r;
    r.runtime_ready = is_file(join(join(s.runtime_dir, "scripts"), "port.sh"));
    r.game_ready = is_file(join(s.game_dir, "entries.txt"));
    if (!is_file(s.ps2run)) r.play_problems.push_back("Falta ps2run: " + (s.ps2run.empty() ? std::string("sin ruta") : s.ps2run) + " (pestaña Preparación)");
    r.elf_extracted = is_file(s.elf);
    if (!r.elf_extracted) r.play_problems.push_back("Falta el ejecutable del juego extraido (SLES_532.01): extraelo desde la ISO");
    if (!is_file(s.iso)) r.play_problems.push_back("Falta la imagen ISO");
    if (!r.game_ready) r.play_problems.push_back("Falta preparar el juego (traducirlo y compilarlo): pestaña Preparación");
    if (s.memcard.empty()) r.play_problems.push_back("Falta la ruta de la memory card");
    r.can_play = r.play_problems.empty();

    const std::string extract_py = join(join(s.repo_dir, "tools"), "iso/extract.py");
    if (s.repo_dir.empty() || !is_file(extract_py)) r.extract_problems.push_back("No encuentro tools/iso/extract.py del repo del port");
    if (!is_file(s.iso)) r.extract_problems.push_back("Falta la imagen ISO");
    if (s.python.empty()) r.extract_problems.push_back("Falta el ejecutable de Python");
    r.can_extract = r.extract_problems.empty();

    if (s.repo_dir.empty() || !is_file(join(join(join(s.repo_dir, "tools"), "run"), "prepare-game.sh"))) r.prepare_problems.push_back("No encuentro tools/run/prepare-game.sh del repo del port");
    if (!is_file(s.iso)) r.prepare_problems.push_back("Falta la imagen ISO");
    if (s.runtime_dir.empty()) r.prepare_problems.push_back("Falta la carpeta del runtime");
    if (find_bash(s).empty()) r.prepare_problems.push_back("No encuentro bash (instala Git for Windows)");
    r.can_prepare = r.prepare_problems.empty();
    return r;
}

std::vector<Prereq> check_prereqs(const Settings &s) {
    std::vector<Prereq> out;
    const std::string hint = "Instalalo con tools/setup/install-deps-windows.ps1 -Install";
    for (const char *tool : {"git", "cmake", "ninja"}) {
        const std::string p = find_in_path(tool);
        out.push_back({tool, !p.empty(), p.empty() ? hint : p});
    }
    std::string clang = find_in_path("clang++");
    if (clang.empty()) clang = find_llvm_mingw_clang();
    out.push_back({"clang++", !clang.empty(), clang.empty() ? hint : clang});
    const std::string bash = find_bash(s);
    out.push_back({"bash", !bash.empty(), bash.empty() ? std::string("Instala Git for Windows") : bash});
    const std::string py = find_in_path(s.python.empty() ? "python" : s.python);
    out.push_back({"python", !py.empty(), py.empty() ? hint : py});
    return out;
}

}  // namespace launcher
