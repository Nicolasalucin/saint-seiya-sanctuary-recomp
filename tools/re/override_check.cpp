// Compara cada reemplazo de src/overrides/ con la traduccion automatica de la misma funcion, con memoria y llamadas falsas:
// mismas entradas al azar -> deben coincidir todo el estado de la CPU, las escrituras y cada llamada (destino y estado).
// Lo compila tools/re/override_check.py, que genera orig.inc desde el codigo traducido (no se versiona).
#include "ps2/generated.hpp"
#include "ps2/memory.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <vector>

namespace fake {
std::uint64_t seed, counter;
std::map<std::uint32_t, std::uint8_t> written;
std::vector<std::uint64_t> events;
bool contract;            // funcion limpia: solo se compara lo observable
std::uint32_t stack_top;  // sp de entrada; debajo esta la pila propia, que no se observa
std::uint32_t last_back;  // retorno de la ultima llamada
std::uint64_t last_sp;    // y su sp
std::uint32_t function;   // direccion que se esta comparando
bool latin_on, latin_chosen;  // --latino simulado
// Bytes de la pila que no son datos (los calcula override_check.py). Todo lo demas de la pila se compara.
std::set<std::uint32_t> hidden;

std::uint64_t mix(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
std::uint64_t next() { return mix(seed * 1000003ull + ++counter); }

// Memoria sin escribir: por palabra, un tercio cero, un tercio chica (estados 0..7), un tercio cualquiera.
std::uint8_t byte(std::uint32_t a) {
    if (auto it = written.find(a); it != written.end()) return it->second;
    const std::uint64_t h = mix(seed ^ (static_cast<std::uint64_t>(a >> 2) << 8));
    const std::uint32_t kind = h % 3, word = kind == 0 ? 0u : kind == 1 ? (h >> 8) & 7u : static_cast<std::uint32_t>(h >> 16);
    return static_cast<std::uint8_t>(word >> ((a & 3u) * 8));
}
template <class T> T load(std::uint32_t a) {
    std::uint64_t v = 0;
    for (unsigned i = 0; i < sizeof(T); ++i) v |= static_cast<std::uint64_t>(byte(a + i)) << (8 * i);
    return static_cast<T>(v);
}
void store(std::uint32_t a, const void *from, unsigned n) {
    for (unsigned i = 0; i < n; ++i) written[a + i] = static_cast<const std::uint8_t *>(from)[i];
}
std::uint64_t digest(const void *p, std::size_t n, std::uint64_t h) {
    for (std::size_t i = 0; i < n; ++i) h = (h ^ static_cast<const std::uint8_t *>(p)[i]) * 0x100000001B3ull;
    return h;
}
std::uint64_t memory_digest() {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (auto &[a, b] : written) {
        if (contract && hidden.count(a)) continue;
        h = digest(&a, 4, h);
        h = digest(&b, 1, h);
    }
    return h;
}

std::uint8_t ld8(std::uint32_t a) { return load<std::uint8_t>(a); }
std::uint16_t ld16(std::uint32_t a) { return load<std::uint16_t>(a); }
std::uint32_t ld32(std::uint32_t a) { return load<std::uint32_t>(a); }
std::uint64_t ld64(std::uint32_t a) { return load<std::uint64_t>(a); }
template <class R> void ld128(std::uint32_t a, R &r) { r.d[0] = ld64(a); r.d[1] = ld64(a + 8); }
void st8(std::uint32_t a, std::uint8_t v) { store(a, &v, 1); }
void st16(std::uint32_t a, std::uint16_t v) { store(a, &v, 2); }
void st32(std::uint32_t a, std::uint32_t v) { store(a, &v, 4); }
void st64(std::uint32_t a, std::uint64_t v) { store(a, &v, 8); }
template <class R> void st128(std::uint32_t a, const R &r) { store(a, &r.d[0], 8); store(a + 8, &r.d[1], 8); }

// Una llamada: anota destino, CPU y memoria; ensucia los registros que el llamado puede pisar y a veces "no vuelve".
void call(ps2::Cpu &c, std::uint32_t target, std::uint32_t) {
    events.push_back(target);
    ps2::Cpu seen = c;
    seen.pc = 0;  // el llamado no lo lee: la traduccion no lo escribe en las llamadas directas
    std::uint64_t h = memory_digest();
    if (contract) {
        // FUN_00355780 llama metodos que solo reciben `this` (y 352690, nada): lo demas son sobras de sus bucles.
        const int args = function != 0x00355780u ? 8 : target == 0x00352690u ? 0 : 1;
        for (int i = 4; i < 4 + args; ++i) h = digest(&c.r[i].d[0], 8, h);  // argumentos
        h = digest(&c.r[28].d[0], 8, h);
        h = digest(&c.f[12], 8 * 4, h);
        h = digest(&c.facc, 4, h);
        h = digest(&c.r[31].d[0], 8, h);
        h = digest(&c.r[29].d[0], 8, h);
        h = digest(&c.budget, 4, h);
    } else {
        h = digest(&seen, sizeof seen, h);
    }
    events.push_back(h);
    last_back = c.r[31].w[0];
    for (int i : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25}) c.r[i].d[0] = next();
    if (next() % 2) c.r[2].d[0] = next() % 3;
    // el estado de reproduccion que consultan estas dos llega hasta 4
    if ((function == 0x003158A0u || function == 0x00315AC0u) && seed % 2) c.r[2].d[0] = next() % 6;
    // y en la mitad de sus semillas ninguna llamada devuelve 0: hace falta que 29 sprites seguidos terminen.
    if (function == 0x00353E70u && seed % 24 >= 12 && c.r[2].d[0] == 0) c.r[2].d[0] = 2;
    for (int i = 0; i < 20; ++i) c.f[i] = static_cast<std::uint32_t>(next());
    c.facc = static_cast<std::uint32_t>(next());
    c.budget -= static_cast<std::int32_t>(next() % 50);
    last_sp = c.r[29].d[0];
    c.pc = next() % 16 == 0 ? 0xDEAD0001u : c.r[31].w[0];
    // Si no vuelve, los registros son de donde se corto (mas adentro, u otro hilo): sp no es el de quien llamo.
    if (contract && c.pc == 0xDEAD0001u) c.r[29].d[0] = 0x01E00000u + (next() % 64) * 16u;
}
bool preempt(ps2::Cpu &) { events.push_back(0xFEEDu); return next() % 2; }
void stop(ps2::Cpu &, std::uint32_t, const char *) { std::abort(); }
}  // namespace fake

#define ld8 fake::ld8
#define ld16 fake::ld16
#define ld32 fake::ld32
#define ld64 fake::ld64
#define ld128 fake::ld128
#define st8 fake::st8
#define st16 fake::st16
#define st32 fake::st32
#define st64 fake::st64
#define st128 fake::st128
#define call fake::call
#define preempt fake::preempt
#define stop fake::stop

#include "ps2/custom_audio.hpp"
namespace ps2::latino {
bool enabled() { return fake::latin_on; }
bool selected() { return fake::latin_chosen; }
void select(bool value) { fake::latin_chosen = value; }
}

#include OVERRIDES_CPP
#include "orig.inc"

namespace {
struct Result {
    ps2::Cpu cpu;
    std::vector<std::uint64_t> events;
    std::uint64_t memory;
};

template <class F> Result play(const ps2::Cpu &start, std::uint64_t seed, F f) {
    fake::seed = seed;
    fake::counter = 0;
    fake::written.clear();
    fake::events.clear();
    // La memoria al azar solo da estados 0..7: a la maquina de estados de la pantalla se le siembran los suyos.
    if (fake::function == 0x00353E70u) {
        constexpr std::uint16_t kStates[] = {0, 10, 20, 30, 31, 32, 40, 41, 100, 101, 1000, 5};
        const std::uint16_t state = kStates[seed % 12];
        fake::store(start.r[4].w[0], &state, 2);
    }
    // Lo mismo con FUN_00353AD0: sus estados esperan valores concretos del fondo.
    if (fake::function == 0x00353AD0u) {
        const std::uint16_t state = static_cast<std::uint16_t>(seed % 5);
        const std::uint32_t background = 0x00700000u, loaded = 1u + static_cast<std::uint32_t>(seed / 5 % 2), faded = seed / 10 % 2 ? 4u : 3u;
        fake::store(start.r[4].w[0], &state, 2);
        fake::store(start.r[4].w[0] + 68u, &background, 4);
        fake::store(background + 1816u, &loaded, 4);
        fake::store(background + 48u, &faded, 4);
    }
    // FUN_00315300 recorre tantos elementos como diga +24: al azar serian miles de millones.
    if (fake::function == 0x00315300u) {
        const std::uint32_t count = static_cast<std::uint32_t>(static_cast<int>(seed % 7) - 1);
        fake::store(start.r[4].w[0] + 24u, &count, 4);
    }
    Result r{start, {}, 0};
    f(r.cpu);
    r.events = fake::events;
    r.memory = fake::memory_digest();
    return r;
}

// Deja la CPU como la dejaria el runtime al volver a entrar.
std::map<std::uint32_t, int> suspensions;
std::set<std::uint32_t> unlisted, waited;
void reenter(ps2::Cpu &c) {
    if (c.pc != 0xDEAD0001u && (c.pc & ps2::kUnwind)) {
        c.pc &= ~ps2::kUnwind;  // corte al final de una vuelta
    } else {
        c.pc = fake::last_back;
        c.r[29].d[0] = fake::last_sp;
    }
    ++suspensions[c.pc];
    waited.insert(c.pc);  // acumulado de toda la corrida, para la cobertura
}

#ifdef OVERRIDES_HAS_CLEAN
// Prueba sintetica: bucle de espera con llamada adentro y decimales. `poll_original` esta escrita como la traduccion.
constexpr std::uint32_t kLoop = 0x00900010u, kBack = 0x00900018u, kAfter = 0x00900030u;
void poll_original(ps2::Cpu &c, std::uint32_t) {
    if (c.pc == kLoop) goto top;
    if (c.pc == kBack) goto back;
    if (c.pc == kAfter) goto after;
    c.r[29].d[0] -= 32;
    st64(c.r[29].w[0] + 16u, c.r[31].d[0]);
    st64(c.r[29].w[0], c.r[16].d[0]);
    c.r[16].d[0] = c.r[4].d[0];
top:
    c.budget -= 3;
    c.r[4].d[0] = c.r[16].d[0];
    c.r[31].d[0] = kBack;
    c.pc = 0x00800000u;
    call(c, 0x00800000u, 1);
    if (c.pc != kBack) return;
back:
    c.budget -= 2;
    if (c.r[2].d[0] != 0) {
        if (c.budget < 0 && preempt(c)) { c.pc = kLoop | ps2::kUnwind; return; }
        goto top;
    }
    c.f[12] = c.f[0];
    c.f[13] = 0x3F000000u;
    c.r[4].d[0] = c.r[16].d[0];
    c.r[31].d[0] = kAfter;
    c.pc = 0x00800100u;
    call(c, 0x00800100u, 1);
    if (c.pc != kAfter) return;
after:
    c.budget -= 4;
    c.r[31].d[0] = ld64(c.r[29].w[0] + 16u);
    c.r[16].d[0] = ld64(c.r[29].w[0]);
    c.r[29].d[0] += 32;
    c.pc = c.r[31].w[0];
}
ps2::Task poll_clean(ps2::Guest &g) {
    const std::uint64_t object = g.arg(0);
    ps2::Float value;
    for (;;) {
        g.cycles(3);
        const ps2::Result r = co_await g.invoke(0x00800000u, kBack, object);
        g.cycles(2);
        value = r.f0;
        if (r.v0 == 0) break;
        co_await g.loop(kLoop);
    }
    const ps2::Result r = co_await g.invoke(0x00800100u, kAfter, value, ps2::Float{0x3F000000u}, object);
    g.cycles(4);
    co_return r;
}
#endif

void hide(std::uint32_t address, std::uint32_t entry_sp) {
    fake::hidden.clear();
    for (const auto &[at, offset] : hidden_stack)
        if (at == address) fake::hidden.insert(entry_sp + static_cast<std::uint32_t>(offset));
}

// Funcion limpia: registros que quien llama puede mirar.
bool same_contract(const ps2::Cpu &a, const ps2::Cpu &b) {
    for (int i = 20; i < 32; ++i)
        if (a.f[i] != b.f[i]) return false;
    if (a.f[0] != b.f[0] || a.fcr31 != b.fcr31 || a.sa != b.sa || std::memcmp(&a.hi, &b.hi, sizeof a.hi) || std::memcmp(&a.lo, &b.lo, sizeof a.lo)) return false;
    for (int i : {2, 3, 16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30, 31})
        if (a.r[i].d[0] != b.r[i].d[0]) return false;
    return a.pc == b.pc && a.budget == b.budget;
}
}  // namespace

int main(int argc, char **argv) {
    const int rounds = argc > 1 ? std::atoi(argv[1]) : 2000;
    int bad = 0;
    long truncated = 0;
    for (const auto &[address, original] : originals) {
        int failed = -1;
        for (int n = 0; n < rounds && failed < 0; ++n) {
            ps2::Cpu start;
            std::memset(static_cast<void *>(&start), 0, sizeof start);
            fake::seed = n;
            fake::counter = 1000000;
            for (int i = 1; i < 32; ++i) { start.r[i].d[0] = fake::next(); start.r[i].d[1] = fake::next(); }
            for (int i = 0; i < 32; ++i) start.f[i] = static_cast<std::uint32_t>(fake::next());
            start.r[29].d[0] = 0x01F00000u;
            start.budget = static_cast<std::int32_t>(fake::next() % 200) - 50;
            bool clean = false, suspends = false;  // solo las corrutinas se suspenden y se reentran
#ifdef OVERRIDES_HAS_CLEAN
            suspends = ps2::is_clean(address);
            clean = suspends || ps2::is_relaxed(address);
#endif
            fake::contract = clean;
            fake::function = address;
            hide(address, start.r[29].w[0]);
            if (n & 1) start.r[5].d[0] = 0;  // el segundo argumento en cero tambien
            if (n % 3 == 0) start.r[6].d[0] = 0;  // y el tercero
            if (address == 0x00354740u || address == 0x003553A0u) start.r[5].d[0] = n % 3;  // mover atras, adelante o nada
            fake::stack_top = start.r[29].w[0];
            const std::uint32_t done = start.r[31].w[0];
            start.pc = address;
            // Con memoria al azar un bucle puede dar miles de millones de vueltas: se corta tras kHops reentradas en los dos
            // lados y entonces se comparan escrituras, llamadas, pc y ciclos (a mitad de camino los registros no dicen nada).
            constexpr int kHops = 64;
            const Result a = play(start, n, [&](ps2::Cpu &c) {
                original(c, 0);
                for (int hops = 0; suspends && c.pc != done && hops < kHops; ++hops) {  // el runtime entra despues por el retorno
                    reenter(c);
                    original(c, 0);
                }
            });
            bool handled = true;
            const Result b = play(start, n, [&](ps2::Cpu &c) {
                handled = ps2::run(c, address, 0);
#ifdef OVERRIDES_HAS_CLEAN
                for (int hops = 0; handled && suspends && c.pc != done && hops < kHops; ++hops) {
                    reenter(c);
                    // Todo punto donde una funcion limpia puede quedar esperando tiene que estar en la guardia.
                    if (!ps2::is_clean_return(c.pc)) { unlisted.insert(c.pc); }
                    handled = ps2::resume(c, c.pc, 0);
                }
#endif
            });
            const bool cut = suspends && a.cpu.pc != done;
            truncated += cut;
            const bool same = cut     ? a.cpu.pc == b.cpu.pc && a.cpu.budget == b.cpu.budget
                              : clean ? same_contract(a.cpu, b.cpu)
                                      : !std::memcmp(&a.cpu, &b.cpu, sizeof a.cpu);
            if (!handled || a.memory != b.memory || a.events != b.events || !same) failed = n;
            if (failed == n && std::getenv("OC_DEBUG")) {  // que difiere: original / reemplazo
                std::size_t e = 0;
                while (e < a.events.size() && e < b.events.size() && a.events[e] == b.events[e]) ++e;
                std::printf("  eventos %zu/%zu, primero distinto %zu (anterior %llx); memoria %s; v0 %llx/%llx v1 %llx/%llx ciclos %d/%d\n",
                            a.events.size(), b.events.size(), e, e ? static_cast<unsigned long long>(a.events[e - 1]) : 0ull,
                            a.memory == b.memory ? "igual" : "distinta", static_cast<unsigned long long>(a.cpu.r[2].d[0]),
                            static_cast<unsigned long long>(b.cpu.r[2].d[0]), static_cast<unsigned long long>(a.cpu.r[3].d[0]),
                            static_cast<unsigned long long>(b.cpu.r[3].d[0]), static_cast<int>(a.cpu.budget), static_cast<int>(b.cpu.budget));
                for (std::size_t k = e > 4 ? e - 4 : 0; k < e + 3; ++k)
                    std::printf("  [%zu] %llx / %llx\n", k, k < a.events.size() ? static_cast<unsigned long long>(a.events[k]) : 0ull,
                                k < b.events.size() ? static_cast<unsigned long long>(b.events[k]) : 0ull);
            }
        }
        if (failed >= 0) { ++bad; std::printf("%08X DISTINTO (semilla %d)\n", address, failed); }
    }
#ifdef OVERRIDES_HAS_CLEAN
    // Un estado cargado deja otra serie en la pila: la corrutina vieja no se debe reanudar.
    int checked = 0;
    for (const auto &[address, original] : originals) {
        if (!ps2::is_clean(address)) continue;
        for (int n = 0; n < rounds; ++n) {
            ps2::Cpu c;
            std::memset(static_cast<void *>(&c), 0, sizeof c);
            c.r[29].d[0] = 0x01F00000u;
            c.r[31].d[0] = 0x00100000u;
            fake::seed = n;
            fake::counter = 0;
            fake::written.clear();
            fake::contract = true;
            ps2::run(c, address, 0);
            if (c.pc == 0x00100000u) continue;  // termino sin suspenderse
            c.pc = fake::last_back;
            c.r[29].d[0] = fake::last_sp;
            const std::uint32_t other = 0xFFFFFFFFu;
            st32(c.r[29].w[0] + 4u, other);
            ++checked;
            if (ps2::resume(c, c.pc, 0)) { ++bad; std::printf("%08X reanuda una corrutina vieja\n", address); }
            break;
        }
    }
    for (const auto &[address, original] : originals)
        if (ps2::is_clean(address) && !checked) ++bad;  // sin haber probado el caso no se da por bueno
    {
        int failed = -1, repeated = 0;
        // Su propio marco de 32 bytes: sin esto hereda los huecos de la ultima funcion comparada.
        fake::hidden.clear();
        for (std::uint32_t a = 0x01F00000u - 32u; a < 0x01F00000u; ++a) fake::hidden.insert(a);
        for (int n = 0; n < rounds && failed < 0; ++n) {
            ps2::Cpu start;
            std::memset(static_cast<void *>(&start), 0, sizeof start);
            start.r[4].d[0] = 0x00600000u;
            start.r[29].d[0] = 0x01F00000u;
            start.r[31].d[0] = 0x00100000u;
            start.budget = n % 40 - 10;
            fake::contract = true;
            fake::stack_top = 0x01F00000u;
            suspensions.clear();
            const Result a = play(start, n, [&](ps2::Cpu &c) {
                poll_original(c, 0);
                while (c.pc != 0x00100000u) { reenter(c); poll_original(c, 0); }
            });
            const Result b = play(start, n, [&](ps2::Cpu &c) {
                ps2::start(c, 0, 32, poll_clean);
                while (c.pc != 0x00100000u) {
                    reenter(c);
                    if (!ps2::resume(c, c.pc, 0)) break;
                }
            });
            for (const auto &[at, times] : suspensions)
                if ((at == kLoop || at == kBack) && times > 1) ++repeated;
            if (a.memory != b.memory || a.events != b.events || !same_contract(a.cpu, b.cpu)) failed = n;
        }
        if (failed >= 0) { ++bad; std::printf("bucle sintetico DISTINTO (semilla %d)\n", failed); }
        if (!repeated) { ++bad; std::printf("bucle sintetico: nunca se corto dos veces en el mismo punto\n"); }
        std::printf("bucle sintetico: %d cortes repetidos en el mismo punto\n", repeated);
    }
    std::printf("series viejas probadas: %d\n", checked);
#ifndef OVERRIDES_HARNESS  // lo que sigue prueba reemplazos escritos a mano
    // Con --latino: elegir la fila 1 guarda 6 (espanol) y la marca; cualquier otra fila guarda su numero y la borra.
    {
        fake::latin_on = true;
        for (std::uint32_t row = 0; row < 7; ++row) {
            ps2::Cpu c;
            std::memset(static_cast<void *>(&c), 0, sizeof c);
            c.r[28].d[0] = 0x00500000u;
            c.r[4].d[0] = row;
            fake::latin_chosen = row != 1;
            ps2::set_language(c);
            if (ld16(0x00500000u - 28960u) != (row == 1 ? 6u : row) || fake::latin_chosen != (row == 1)) {
                ++bad;
                std::printf("latino: fila %u mal guardada\n", row);
            }
        }
        fake::latin_on = false;
        std::printf("latino: 7 filas probadas\n");
        // La pantalla con «Latino» y sin mostrar las filas ocultas: la fila 1 encendida y la 0 apagada.
        {
            fake::latin_on = true;
            fake::seed = 1;
            fake::counter = 0;
            fake::written.clear();
            fake::contract = true;
            fake::function = 0x00355780u;
            ps2::Cpu c;
            std::memset(static_cast<void *>(&c), 0, sizeof c);
            c.r[4].d[0] = 0x00600000u;
            c.r[29].d[0] = 0x01F00000u;
            c.r[31].d[0] = 0x00100000u;
            c.budget = 1000000;
            st32(0x00600048u, 0x00610000u);
            st32(0x00600064u, 0x00620000u);
            st32(0x00620000u, 0u);
            st8(0x00610000u, 0x7Fu);
            ps2::run(c, 0x00355780u, 0);
            for (int i = 0; i < 100 && c.pc != 0x00100000u; ++i) { reenter(c); ps2::resume(c, c.pc, 0); }
            if (c.pc != 0x00100000u || ld8(0x00610000u) != 0x7Eu) { ++bad; std::printf("latino: mascara de filas mal\n"); }
            else std::printf("latino: fila 1 encendida\n");
            fake::latin_on = false;
        }
    }
#endif
#endif
    for (const std::uint32_t at : unlisted) { ++bad; std::printf("%08X: punto de espera fuera de kCleanReturns\n", at); }
#ifdef OVERRIDES_HAS_CLEAN
    int never = 0;
    for (const std::uint32_t r : ps2::kCleanReturns)
        if (!waited.count(r)) {
            ++never;
            std::printf("sin ejercitar: %08X\n", r);
        }
    std::printf("puntos de espera sin ejercitar: %d de %zu\n", never, std::size(ps2::kCleanReturns));
#endif
    std::printf("rondas cortadas por tope de reentradas: %ld\n", truncated);
    std::printf("%zu funciones, %d distintas\n", std::size(originals), bad);
    return bad ? 1 : 0;
}
