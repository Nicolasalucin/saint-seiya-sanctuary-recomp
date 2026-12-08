// Funciones del juego reescritas a mano (Saint Seiya: The Sanctuary, SLES-53201): pantalla de idiomas (0x353000-0x358000) y 0x315040-0x316040.
// eerecomp --overrides <lista> pone una llamada a override_run() en la entrada de cada direccion; si devuelve true, el codigo
// traducido de la funcion no corre. Apagados por defecto: PS2_OVERRIDES=1 activa todos; PS2_OVERRIDES=353460,353640 solo esos.
// PS2_OVERRIDE_COUNT=1 avisa cuando una direccion enganchada llega a 1, 2, 4, 8... entradas.
//
// Reglas de cada reemplazo (la prueba es comparar capturas, ciclos EE y arranques de VU1):
//  - descuenta de c.budget lo mismo que la traduccion y deja registros y pila del juego igual que ella;
//  - si una funcion llamada no vuelve (cambio de hilo), devuelve true sin tocar c.pc: la traduccion sigue desde la etiqueta
//    de retorno, por eso el estado en cada llamada tiene que ser el mismo.
// Los nombres de las funciones son descriptivos y nuestros; FUN_xxxxxxxx es la direccion en el ejecutable.
#include "ps2/custom_audio.hpp"
#include "ps2/generated.hpp"
#include "ps2/memory.hpp"

#include <algorithm>
#include <coroutine>
#include <iterator>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

namespace ps2 {
namespace {

enum Reg { zero, at, v0, v1, a0, a1, a2, a3, t0, t1, t2, t3, t4, t5, t6, t7, s0, s1, s2, s3, s4, s5, s6, s7, t8, t9, k0, k1, gp, sp, s8, ra };

std::uint32_t reg(const Cpu &c, Reg r) { return c.r[r].w[0]; }
void li(Cpu &c, Reg r, std::uint32_t value) { set32(c.r[r], value); }
void move(Cpu &c, Reg to, Reg from) { c.r[to].d[0] = c.r[from].d[0]; }
void lw(Cpu &c, Reg to, Reg base, std::uint32_t off) { set32(c.r[to], ld32(reg(c, base) + off)); }
void sw(Cpu &c, std::uint32_t value, Reg base, std::uint32_t off) { st32(reg(c, base) + off, value); }

// Abre un marco de pila de `size` bytes y guarda ra en `ra_off`.
void enter(Cpu &c, std::uint32_t size, std::uint32_t ra_off) {
    li(c, sp, reg(c, sp) - size);
    st64(reg(c, sp) + ra_off, c.r[ra].d[0]);
}
void save(Cpu &c, Reg r, std::uint32_t off) { st128((reg(c, sp) + off) & ~15u, c.r[r]); }
void restore(Cpu &c, Reg r, std::uint32_t off) { ld128((reg(c, sp) + off) & ~15u, c.r[r]); }
void restore_ra(Cpu &c, std::uint32_t off) { c.r[ra].d[0] = ld64(reg(c, sp) + off); }

// jr ra (cerrando `frame` bytes de pila).
bool leave(Cpu &c, std::uint32_t frame = 0) {
    const std::uint32_t to = reg(c, ra);
    if (frame) li(c, sp, reg(c, sp) + frame);
    c.pc = to;
    return true;
}

// Llamada a una funcion del juego. false = no volvio: hay que salir del reemplazo sin tocar nada.
bool jal(Cpu &c, std::uint32_t target, std::uint32_t back, std::uint32_t depth) {
    c.r[ra].sd[0] = static_cast<std::int32_t>(back);
    c.pc = target;
    call(c, target, depth + 1u);
    return c.pc == back;
}
// Llamada virtual: t9 = tabla[off], donde la tabla es el puntero en obj + vtable_off.
bool jalv(Cpu &c, std::uint32_t back, std::uint32_t depth) { return jal(c, reg(c, t9), back, depth); }
// Salto de cola a codigo de otra funcion (j, o una rama que sale): lo que siga vuelve directo a quien llamo a esta.
[[maybe_unused]] bool tail(Cpu &c, std::uint32_t target, std::uint32_t depth) {
    // depth + 1: un bucle entre bloques no es una llamada de cola real; call() corta en kMaxDepth y deja c.pc.
    call(c, target, depth + 1u);
    return true;
}
#define CALL(target, back) do { if (!jal(c, target, back, depth)) return true; } while (0)
#define VCALL(back) do { if (!jalv(c, back, depth)) return true; } while (0)

// C++ limpio. La funcion es una corrutina: sus variables locales viven en un bloque propio y sobreviven a un cambio de hilo.
//
// El runtime no conserva la pila nativa: ante un cambio de hilo pone kUnwind en pc, todas las funciones retornan y mas
// tarde entra por la direccion de retorno del juego. Por eso cada punto de retorno de una funcion limpia va tambien en
// config/overrides.txt: al entrar por ahi se reanuda la corrutina que espera, identificada por (retorno, sp del juego).
//
// Reglas: no tocar s0-s7 (asi quedan como los dejo quien llamo); reservar el mismo marco de pila que el original; cargar
// con cycles() lo que cuesta cada tramo. Limite: un estado guardado en medio de una llamada pendiente no se puede retomar.
constexpr std::uint32_t kCleanMark = 0x4E4C4343u;  // "CCLN" al pie del marco: delata un reanudado sin corrutina

// Retornos de todas las llamadas de funciones limpias (van tambien en config/overrides.txt; lo comprueba test_overrides).
// Retornos de llamada y destinos de salto atras (Guest::loop) de las funciones limpias.
constexpr std::uint32_t kCleanReturns[] = {0x003557C0u, 0x003558FCu, 0x00355980u, 0x003559E4u, 0x00355A00u, 0x00355A80u, 0x00355B28u,
                                           0x0035348Cu, 0x00353498u, 0x003534A8u, 0x003532ACu, 0x003532B4u, 0x003532DCu, 0x003532ECu,
                                           0x00355850u, 0x00355958u, 0x00355998u, 0x00355B10u, 0x00355C30u, 0x00355C48u,
    0x003530ACu, 0x003530B8u, 0x003530C8u, 0x003530F8u, 0x003531CCu, 0x003531ECu,
    0x00353218u, 0x00353228u, 0x00353234u, 0x0035324Cu, 0x0035339Cu, 0x003533B8u,
    0x003533DCu, 0x003533ECu, 0x0035341Cu, 0x0035342Cu, 0x0035343Cu, 0x00353748u,
    0x00353A1Cu, 0x00353A3Cu, 0x00353A5Cu, 0x00353A94u, 0x00353AACu, 0x00353DB8u,
    0x0035635Cu, 0x00356368u, 0x00356374u, 0x00356380u, 0x003563A0u, 0x003563CCu,
    0x003563DCu, 0x003563E4u, 0x003563F0u, 0x00356404u, 0x00356418u, 0x00356438u,
    0x0035679Cu, 0x003567BCu, 0x003567DCu, 0x003567FCu, 0x0035681Cu, 0x0035683Cu,
    0x0035685Cu, 0x00356868u, 0x00356E68u, 0x00356E88u, 0x00356EECu,
    0x00353874u, 0x00353884u, 0x003538A0u, 0x003538A8u, 0x003538BCu, 0x003538D4u,
    0x003538ECu, 0x003538FCu, 0x0035391Cu, 0x0035386Cu, 0x003552B8u, 0x0035537Cu,
    0x003552D0u, 0x003552B0u, 0x00356684u, 0x003566A0u, 0x003566C0u, 0x003566F4u,
    0x00356708u, 0x0035671Cu, 0x00356730u, 0x0035673Cu, 0x00356630u, 0x003566A8u,
    0x00356D08u, 0x00356D40u, 0x00356D5Cu, 0x00356D7Cu, 0x00356DF0u, 0x00356D20u,
    0x00356D4Cu, 0x0035734Cu, 0x003577DCu, 0x0035780Cu, 0x0035783Cu, 0x0035786Cu,
    0x0035789Cu, 0x003578E0u, 0x003578FCu, 0x00357950u, 0x0035796Cu, 0x003579C0u,
    0x003579DCu, 0x00357A30u, 0x00357A4Cu, 0x00357AA0u, 0x00357ABCu, 0x00357DDCu,
    0x003572F4u, 0x00357E18u,
    0x00353B20u, 0x00353B34u, 0x00353B40u, 0x00353B60u, 0x00353B68u, 0x00353B78u,
    0x00353B84u, 0x00353B94u, 0x00353BA4u, 0x00353BB0u, 0x00353BBCu, 0x00353BC8u,
    0x00353BFCu, 0x00353C10u, 0x00353C18u, 0x00353C30u, 0x00353C48u, 0x00353C54u,
    0x00353C64u, 0x00353C8Cu, 0x00353CA0u, 0x00353CD8u, 0x00353CF4u, 0x00353D18u,
    0x00353D38u, 0x00353D58u, 0x00353D64u, 0x0035689Cu, 0x003568ACu, 0x003568C4u,
    0x003568E0u, 0x003568ECu, 0x003568F4u, 0x00356908u, 0x00356918u, 0x00356928u,
    0x00356948u, 0x00356954u, 0x00356964u, 0x0035697Cu, 0x00356988u, 0x00356990u,
    0x003569A0u, 0x003569ACu, 0x003569C0u, 0x003569CCu, 0x003569F0u, 0x00356A08u,
    0x00356A1Cu, 0x00356A34u, 0x00356A44u, 0x00356A54u, 0x00356A5Cu, 0x00356A6Cu,
    0x00356A84u, 0x00356AACu, 0x00356ACCu, 0x00356AF4u, 0x00356B08u, 0x00356B18u,
    0x003545A0u, 0x003545A8u, 0x003545C0u, 0x00354644u, 0x00354714u, 0x00354770u,
    0x00354814u, 0x0035482Cu, 0x003548B0u, 0x00354974u, 0x00354A10u, 0x00354AB4u,
    0x00354ACCu, 0x00354B50u,
    0x00354C50u, 0x00354CF4u, 0x00354D54u, 0x00354DB0u, 0x00354DDCu, 0x00354DF4u,
    0x00354E50u, 0x00354F70u, 0x00354F88u, 0x00354FA8u, 0x00355028u, 0x003550CCu,
    0x003550E4u, 0x00355168u,
    0x00353E98u, 0x00353EA4u, 0x00353EACu, 0x00353EB8u, 0x00353ED0u, 0x00353ED8u,
    0x00353EE0u, 0x00353EECu, 0x00353EF4u, 0x00353F10u, 0x00353F1Cu, 0x00353F44u,
    0x00353F4Cu, 0x00353F64u, 0x00353F6Cu, 0x00353F80u, 0x00353F98u, 0x0035400Cu,
    0x003540B8u, 0x003540C4u, 0x003540ECu, 0x003540F4u, 0x00354118u, 0x00354120u,
    0x00354134u, 0x0035414Cu, 0x003541CCu, 0x0035427Cu, 0x00354288u, 0x00354290u,
    0x003542B0u, 0x003542C0u, 0x003542C8u, 0x003542D8u, 0x003542E8u, 0x003542F8u,
    0x0035431Cu, 0x00354330u, 0x003543D0u, 0x003543D8u, 0x003543E0u, 0x00354480u,
    0x003544B4u, 0x00354500u, 0x00354030u, 0x003541F0u, 0x00354020u, 0x003541E0u, 0x003544A0u, 0x003544E0u, 0x00354040u, 0x00354200u, 0x00354018u, 0x003541D8u, 0x00354060u, 0x00354220u, 0x0035433Cu, 0x0035406Cu, 0x0035422Cu, 0x00354348u, 0x00354088u, 0x00354248u, 0x00354364u, 0x003543A0u, 0x003543C0u,
    0x003553D4u, 0x0035546Cu, 0x003554F8u, 0x00355510u, 0x003555A0u, 0x0035563Cu,
    0x003556CCu, 0x003556E4u, 0x00355CB4u, 0x00355CBCu, 0x00355D40u, 0x00355D48u,
    0x00355DBCu, 0x00355DC4u, 0x00355DD0u, 0x00355DD8u, 0x00355DF0u, 0x00355DF8u,
    0x00355E10u, 0x00355E2Cu, 0x00355E40u, 0x00355E58u, 0x00355E70u, 0x00355E84u,
    0x00355E8Cu, 0x00355E98u, 0x00355EA8u, 0x00355EBCu, 0x00355ED0u, 0x00355ED8u,
    0x00355EE8u, 0x00355F04u, 0x00355F0Cu, 0x00355F14u, 0x00355F28u, 0x00355F38u,
    0x00355F40u, 0x00355F60u, 0x00355F70u, 0x00355F88u, 0x00355F90u, 0x00355FB8u,
    0x00355FC8u, 0x00355FF0u, 0x00356008u, 0x00356034u, 0x0035604Cu, 0x003560D8u,
    0x00356118u, 0x00356130u, 0x00356198u, 0x003561B0u, 0x003561C8u, 0x003561ECu,
    0x00356208u, 0x0035629Cu, 0x003562C4u, 0x003562CCu, 0x003562E4u, 0x00355D7Cu, 0x00355D9Cu, 0x00355D84u, 0x00355DA4u,
    0x00356B7Cu, 0x00356B94u, 0x00356BB4u, 0x00356BC0u, 0x00356BE0u, 0x00356C00u,
    0x00356C44u, 0x00356C5Cu, 0x00356F38u, 0x00356F58u, 0x00356F9Cu, 0x00356FA4u, 0x00356FC4u, 0x0035704Cu,
    0x00315058u, 0x00315064u, 0x00315074u, 0x00315134u, 0x00315150u, 0x0031515Cu,
    0x00315168u, 0x00315204u, 0x00315210u, 0x00315228u, 0x00315264u, 0x003152C8u,
    0x003152E4u, 0x00315334u, 0x00315348u, 0x0031557Cu, 0x00315590u, 0x003155A8u,
    0x003155DCu, 0x00315624u, 0x00315634u, 0x00315844u, 0x00315868u, 0x003158D8u,
    0x00315920u, 0x0031593Cu, 0x0031598Cu, 0x00315AE8u, 0x00315B2Cu, 0x00315B48u,
    0x00315B50u, 0x00315DF4u, 0x00315E08u, 0x00315E10u, 0x00315E20u, 0x00315E30u,
    0x00315E48u, 0x00315EB4u, 0x00315EC8u, 0x00315ED4u, 0x00315EF0u, 0x00315F08u,
    0x00315F70u, 0x00315FBCu, 0x00315FC8u, 0x00316028u};

struct Guest;
struct Task {
    struct promise_type {
        std::uint64_t result = 0;
        Task get_return_object() { return Task{std::coroutine_handle<promise_type>::from_promise(*this)}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_value(std::uint64_t v) { result = v; }
        void unhandled_exception() { std::abort(); }
    };
    std::coroutine_handle<promise_type> handle{};
    Task() = default;
    explicit Task(std::coroutine_handle<promise_type> h) : handle(h) {}
    Task(Task &&o) noexcept : handle(o.handle) { o.handle = {}; }
    Task &operator=(Task &&o) noexcept { std::swap(handle, o.handle); return *this; }
    ~Task() { if (handle) handle.destroy(); }
};

// Un valor de 32 bits tal como lo deja el procesador en un registro de 64 (con signo extendido).
std::uint64_t word(std::uint32_t v) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(v))); }

// Un decimal de 32 bits tal como lo guarda el juego. La aritmetica va por Guest (la del PS2 no es la de la PC).
struct Float {
    std::uint32_t bits = 0;
};
// Lo que devuelve una llamada: entero (v0) y decimal (f0).
struct Result {
    std::uint64_t v0;
    Float f0;
    operator std::uint64_t() const { return v0; }
};

// Lo que una funcion limpia ve del juego.
struct Guest {
    Cpu *c;
    std::uint32_t depth;
    std::uint32_t waiting = 0;  // retorno pendiente; 0 = ninguno

    std::uint64_t arg(int n) const { return c->r[a0 + n].d[0]; }
    std::uint32_t read32(std::uint64_t address) const { return ld32(static_cast<std::uint32_t>(address)); }
    void cycles(int n) { c->budget -= n; }

    std::uint32_t read8(std::uint64_t address) const { return ld8(static_cast<std::uint32_t>(address)); }
    std::uint32_t read16(std::uint64_t address) const { return ld16(static_cast<std::uint32_t>(address)); }
    void write8(std::uint64_t address, std::uint32_t v) { st8(static_cast<std::uint32_t>(address), static_cast<std::uint8_t>(v)); }
    void write16(std::uint64_t address, std::uint32_t v) { st16(static_cast<std::uint32_t>(address), static_cast<std::uint16_t>(v)); }
    void write32(std::uint64_t address, std::uint32_t v) { st32(static_cast<std::uint32_t>(address), v); }
    static Float from_int(std::uint32_t v) { return Float{fp::cvt_s_w(v)}; }
    Float sub(Float x, Float y) { return Float{fp::ee::sub(c->fcr31, x.bits, y.bits)}; }
    Float div(Float x, Float y) { return Float{fp::ee::div(c->fcr31, x.bits, y.bits)}; }
    // base + a * b + x * y, con el acumulador del procesador.
    Float sum_of_products(Float base, Float a, Float b, Float x, Float y) {
        c->facc = fp::ee::add(c->fcr31, 0u, base.bits);
        c->facc = fp::ee::madd(c->fcr31, c->facc, a.bits, b.bits);
        return Float{fp::ee::madd(c->fcr31, c->facc, x.bits, y.bits)};
    }
    Float read_float(std::uint64_t address) const { return Float{read32(address)}; }
    void write_float(std::uint64_t address, Float v) { st32(static_cast<std::uint32_t>(address), v.bits); }
    Float add(Float x, Float y) { return Float{fp::ee::add(c->fcr31, x.bits, y.bits)}; }
    Float mul(Float x, Float y) { return Float{fp::ee::mul(c->fcr31, x.bits, y.bits)}; }
    // base + x * y con la suma y el producto encadenados del procesador (acumulador): base se suma a 0 primero.
    Float mul_add(Float base, Float x, Float y) {
        c->facc = fp::ee::add(c->fcr31, 0u, base.bits);
        return Float{fp::ee::madd(c->fcr31, c->facc, x.bits, y.bits)};
    }

    // Argumentos: los enteros van a a0..a3 y t0..t3, los Float a f12 en adelante, cada grupo en su orden.
    void pass(int &integers, int &, std::uint64_t v) { c->r[a0 + integers++].d[0] = v; }
    void pass(int &, int &floats, Float v) { c->f[12 + floats++] = v.bits; }

    struct Call {
        Guest &g;
        std::uint32_t target, back;
        bool await_ready() {
            Cpu &c = *g.c;
            if (!jal(c, target, back, g.depth)) return false;
            static const bool force = std::getenv("PS2_FORCE_YIELD") != nullptr;  // prueba: desarmar la pila igual
            // con un evento ya vencido no se fuerza: el original no corta aca y el evento caeria unos ciclos antes
            if (!force || c.budget < 0) return true;
            c.pc = back | kUnwind;
            return false;
        }
        void await_suspend(std::coroutine_handle<>) { g.waiting = back; }
        Result await_resume() { return Result{g.c->r[v0].d[0], Float{g.c->f[0]}}; }
    };
    // Llama a una funcion del juego. `back` es la direccion siguiente a la llamada en el original.
    template <class... A> Call invoke(std::uint32_t target, std::uint32_t back, A... values) {
        static_assert(sizeof...(A) <= 8, "mas de 8 argumentos no esta soportado");
        [[maybe_unused]] int integers = 0, floats = 0;
        (pass(integers, floats, normalise(values)), ...);
        return Call{*this, target, back};
    }
    static Float normalise(Float v) { return v; }
    static std::uint64_t normalise(std::uint64_t v) { return v; }
    static std::uint64_t normalise(const Result &r) { return r.v0; }
    static std::uint64_t normalise(int v) { return word(static_cast<std::uint32_t>(v)); }
    static std::uint64_t normalise(std::uint32_t v) { return word(v); }

    // Final de una vuelta de bucle: el juego puede cortar aca. `label` es el destino del salto hacia atras del original.
    struct Loop {
        Guest &g;
        std::uint32_t label;
        bool await_ready() {
            Cpu &c = *g.c;
            if (!(c.budget < 0 && preempt(c))) return true;
            c.pc = label | kUnwind;
            return false;
        }
        void await_suspend(std::coroutine_handle<>) { g.waiting = label; }
        void await_resume() {}
    };
    Loop loop(std::uint32_t label) { return Loop{*this, label}; }
};

struct Activation {
    Guest guest;
    std::uint32_t frame;
    std::uint64_t caller;  // ra de quien llamo
    std::uint32_t serial;  // tambien en la pila del juego (sp+4): un estado cargado no coincide y no reanuda otra
    std::uint32_t stack;   // sp propio: al desarmarse la pila, el del procesador es el de otro punto u otro hilo
    Task task;
};
std::map<std::pair<std::uint32_t, std::uint32_t>, std::unique_ptr<Activation>> pending;  // (retorno, sp propio)

// Despues de correr la corrutina: o termino (se vuelve a quien llamo) o queda anotada esperando un retorno.
void settle(std::unique_ptr<Activation> a) {
    Cpu &c = *a->guest.c;
    if (a->task.handle.done()) {
        c.r[v0].d[0] = a->task.handle.promise().result;
        c.r[ra].d[0] = a->caller;
        li(c, sp, reg(c, sp) + a->frame);
        c.pc = static_cast<std::uint32_t>(a->caller);
        return;
    }
    const auto key = std::make_pair(a->guest.waiting, a->stack);
    pending[key] = std::move(a);
}

bool start(Cpu &c, std::uint32_t depth, std::uint32_t frame, Task (*body)(Guest &)) {
    auto a = std::make_unique<Activation>(Activation{{&c, depth}, frame, c.r[ra].d[0], 0, reg(c, sp) - frame, {}});
    li(c, sp, reg(c, sp) - frame);
    static std::uint32_t serials = 0;
    a->serial = ++serials;
    st32(reg(c, sp), kCleanMark);
    st32(reg(c, sp) + 4u, a->serial);
    a->task = body(a->guest);
    settle(std::move(a));
    return true;
}

// Entrada por un punto de retorno enganchado.
bool resume(Cpu &c, std::uint32_t pc, std::uint32_t depth) {
    const auto it = pending.find({pc, reg(c, sp)});
    if (it == pending.end()) return false;
    std::unique_ptr<Activation> a = std::move(it->second);
    pending.erase(it);
    if (ld32(a->stack) != kCleanMark || ld32(a->stack + 4u) != a->serial) return false;  // vieja (estado cargado): se descarta
    static std::set<std::uint32_t> told;
    if (told.insert(pc).second) std::fprintf(stderr, "[override] reanudado en %06X\n", pc);
    a->guest.depth = depth;
    a->guest.waiting = 0;
    a->task.handle.resume();
    settle(std::move(a));
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------

// FUN_002b5720: guarda el idioma elegido (u16 en gp-0x7120 = 0x4EE0D0).
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
// Con --latino, la fila 1 (ingles de EE. UU., apagada en este disco) es «Latino»: se guarda como espanol (6) y se anota
// la marca. Elegir cualquier otra fila la borra. Sin --latino hace lo mismo que el original. F-0116, F-0119.
bool set_language(Cpu &c) {
    std::uint32_t language = reg(c, a0);
    if (latino::enabled()) {
        const bool latin = (language & 0xFFFFu) == 1u;
        latino::select(latin);
        if (latin) language = 6;
    }
    st16(reg(c, gp) - 28960u, static_cast<std::uint16_t>(language));
    c.budget -= 2;
    return leave(c);
}

// FUN_00353460: vacia.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool nothing(Cpu &c) {
    c.budget -= 2;
    return leave(c);
}

// FUN_00353640: devuelve el campo +0x4C.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool get_child(Cpu &c) {
    c.budget -= 2;
    const std::uint32_t to = reg(c, ra);
    lw(c, v0, a0, 0x4C);
    c.pc = to;
    return true;
}

// FUN_00353760: estado = 3.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool set_state_3(Cpu &c) {
    li(c, v1, 3);
    c.budget -= 3;
    st16(reg(c, a0), static_cast<std::uint16_t>(reg(c, v1)));
    return leave(c);
}

// FUN_00353770: estado = 1 y llama al metodo virtual +0x54 (el de ese estado).
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool start_state_1(Cpu &c, std::uint32_t depth) {
    li(c, sp, reg(c, sp) - 16u);
    li(c, v0, 1);
    st64(reg(c, sp), c.r[ra].d[0]);
    st16(reg(c, a0), static_cast<std::uint16_t>(reg(c, v0)));
    lw(c, t9, a0, 0x38);
    lw(c, t9, t9, 0x54);
    c.budget -= 8;
    VCALL(0x00353790u);
    restore_ra(c, 0);
    c.budget -= 3;
    return leave(c, 16);
}

// FUN_00353550: si el metodo +0x18 del objeto (this->hijo->+0x0C) devuelve distinto de 0, FUN_00136940(this).
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool finish_if_done(Cpu &c, std::uint32_t depth) {
    enter(c, 32, 16);
    save(c, s0, 0);
    lw(c, v0, a0, 0x4C);
    move(c, s0, a0);
    lw(c, a0, v0, 0x0C);
    lw(c, t9, a0, 0x10);
    lw(c, t9, t9, 0x18);
    c.budget -= 10;
    VCALL(0x00353578u);
    c.r[v1].d[0] = c.r[v0].d[0] & 255u;
    c.budget -= 3;
    if (c.r[v1].d[0] != 0) {
        move(c, a0, s0);
        c.budget -= 2;
        CALL(0x00136940u, 0x00353594u);
        c.budget -= 2;
        if (c.budget < 0 && preempt(c)) {
            c.pc = 0x00353584u | kUnwind;
            return true;
        }
    }
    c.budget -= 2;
    restore_ra(c, 16);
    restore(c, s0, 0);
    c.budget -= 3;
    return leave(c, 32);
}

// FUN_003535b0: si FUN_0013ee30(this->hijo->+0x0C) == 1 llama al metodo +0x2C del hijo; despues estado = 4.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool wait_then_state_4(Cpu &c, std::uint32_t depth) {
    enter(c, 32, 16);
    save(c, s0, 0);
    lw(c, v0, a0, 0x4C);
    move(c, s0, a0);
    lw(c, a0, v0, 0x0C);
    c.budget -= 7;
    CALL(0x0013EE30u, 0x003535CCu);
    li(c, v1, 1);
    c.budget -= 3;
    if (c.r[v0].d[0] != c.r[v1].d[0]) {
        li(c, v1, 4);
        c.budget -= 1;
    } else {
        lw(c, a0, s0, 0x4C);
        lw(c, t9, a0, 8);
        lw(c, t9, t9, 0x2C);
        c.budget -= 5;
        VCALL(0x003535F8u);
        li(c, v1, 4);
        c.budget -= 2;
        if (c.budget < 0 && preempt(c)) {
            c.pc = 0x003535DCu | kUnwind;
            return true;
        }
    }
    c.budget -= 2;
    st16(reg(c, s0), static_cast<std::uint16_t>(reg(c, v1)));
    restore_ra(c, 16);
    restore(c, s0, 0);
    c.budget -= 4;
    return leave(c, 32);
}

// FUN_00356450: destructor. Repone las tres tablas virtuales, libera recursos (FUN_00356340), destruye la base y, si el
// argumento (s16) es > 0, libera la memoria.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool destroy_menu(Cpu &c, std::uint32_t depth) {
    enter(c, 48, 32);
    save(c, s1, 16);
    save(c, s0, 0);
    move(c, s1, a0);
    c.budget -= 7;
    const bool null = c.r[s1].d[0] == 0;
    move(c, s0, a1);
    if (!null) {
        c.r[v0].sd[0] = 0x004D0000;
        c.r[v1].sd[0] = 0x004D0000;
        li(c, v0, reg(c, v0) - 7056u);
        li(c, v1, reg(c, v1) - 7048u);
        sw(c, reg(c, v0), s1, 0x38);
        c.r[v0].sd[0] = 0x004D0000;
        sw(c, reg(c, v1), s1, 0x14);
        li(c, v0, reg(c, v0) - 7036u);
        c.budget -= 10;
        sw(c, reg(c, v0), s1, 0x24);
        CALL(0x00356340u, 0x00356494u);
        move(c, a0, s1);
        c.r[a1].d[0] = 0;
        c.budget -= 3;
        CALL(0x00136DC0u, 0x003564A0u);
        c.r[v0].d[0] = c.r[s0].d[0] << 48;
        c.r[v0].sd[0] = c.r[v0].sd[0] >> 48;
        c.budget -= 4;
        if (c.r[v0].sd[0] > 0) {
            move(c, a0, s1);
            c.budget -= 2;
            CALL(0x00100400u, 0x003564B8u);
        }
    }
    move(c, v0, s1);
    restore_ra(c, 32);
    restore(c, s1, 16);
    restore(c, s0, 0);
    c.budget -= 6;
    return leave(c, 48);
}

// FUN_003564d0: constructor. Base (FUN_00136ed0 con 0x600), tablas virtuales y campos +0x3C..+0x6C a cero.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool construct_menu(Cpu &c, std::uint32_t depth) {
    li(c, sp, reg(c, sp) - 32u);
    li(c, a1, 0x600);
    st64(reg(c, sp) + 16u, c.r[ra].d[0]);
    save(c, s0, 0);
    c.budget -= 6;
    move(c, s0, a0);
    CALL(0x00136ED0u, 0x003564E8u);
    c.r[v1].sd[0] = 0x004D0000;
    c.r[v0].sd[0] = 0x004D0000;
    li(c, v1, reg(c, v1) - 7056u);
    li(c, v0, reg(c, v0) - 7048u);
    sw(c, reg(c, v1), s0, 0x38);
    c.r[v1].sd[0] = 0x004D0000;
    sw(c, reg(c, v0), s0, 0x14);
    li(c, v1, reg(c, v1) - 7036u);
    move(c, v0, s0);
    sw(c, reg(c, v1), s0, 0x24);
    st8(reg(c, s0) + 0x3C, 0);
    for (std::uint32_t off = 0x48; off <= 0x6C; off += 4) sw(c, 0, s0, off);
    sw(c, 0, s0, 0x44);
    sw(c, 0, s0, 0x40);
    restore_ra(c, 16);
    restore(c, s0, 0);
    c.budget -= 27;
    return leave(c, 32);
}

// FUN_003534c0: constructor de la tarea: base, tablas virtuales (dos niveles de clase), color 0xFF7FFFFF y campos a cero.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool construct_task(Cpu &c, std::uint32_t depth) {
    li(c, sp, reg(c, sp) - 32u);
    li(c, a1, 0x600);
    st64(reg(c, sp) + 16u, c.r[ra].d[0]);
    save(c, s0, 0);
    c.budget -= 6;
    move(c, s0, a0);
    CALL(0x00136ED0u, 0x003534D8u);
    c.r[v1].sd[0] = 0x004D0000;
    c.r[v0].sd[0] = 0x004D0000;
    li(c, v1, reg(c, v1) - 7248u);
    c.r[a1].sd[0] = 0x004D0000;
    sw(c, reg(c, v1), s0, 0x38);
    li(c, v0, reg(c, v0) - 7240u);
    c.r[v1].sd[0] = 0x004D0000;
    sw(c, reg(c, v0), s0, 0x14);
    li(c, v1, reg(c, v1) - 7228u);
    c.r[v0].sd[0] = static_cast<std::int32_t>(0xFF7F0000u);
    sw(c, reg(c, v1), s0, 0x24);
    c.r[v0].d[0] |= 0xFFFFu;
    sw(c, reg(c, v0), s0, 0x3C);
    c.r[a0].sd[0] = 0x004D0000;
    st8(reg(c, s0) + 0x40, 0);
    c.r[v1].sd[0] = 0x004D0000;
    sw(c, 0, s0, 0x44);
    li(c, a1, reg(c, a1) - 7360u);
    sw(c, 0, s0, 0x48);
    li(c, a0, reg(c, a0) - 7352u);
    sw(c, 0, s0, 0x4C);
    li(c, v1, reg(c, v1) - 7340u);
    sw(c, reg(c, a1), s0, 0x38);
    move(c, v0, s0);
    sw(c, reg(c, a0), s0, 0x14);
    sw(c, reg(c, v1), s0, 0x24);
    restore_ra(c, 16);
    restore(c, s0, 0);
    c.budget -= 30;
    return leave(c, 32);
}

// FUN_003537a0: destruye los tres objetos hijos (+0x4C, +0x48 y +0x44, este solo si +0x40 es 0) y FUN_00136940(this).
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool release_children(Cpu &c, std::uint32_t depth) {
    enter(c, 32, 16);
    save(c, s0, 0);
    move(c, s0, a0);
    lw(c, a0, a0, 0x4C);
    c.budget -= 7;
    if (c.r[a0].d[0] != 0) {
        lw(c, t9, a0, 8);
        lw(c, t9, t9, 8);
        c.budget -= 4;
        li(c, a1, 1);
        VCALL(0x003537CCu);
    }
    sw(c, 0, s0, 0x4C);
    lw(c, a0, s0, 0x48);
    c.budget -= 4;
    if (c.r[a0].d[0] != 0) {
        lw(c, t9, a0, 0x3C);
        lw(c, t9, t9, 8);
        c.budget -= 4;
        li(c, a1, 1);
        VCALL(0x003537ECu);
    }
    sw(c, 0, s0, 0x48);
    c.r[v0].d[0] = ld8(reg(c, s0) + 0x40);
    c.budget -= 4;
    if (c.r[v0].d[0] == 0) {
        lw(c, a0, s0, 0x44);
        c.budget -= 3;
        if (c.r[a0].d[0] != 0) {
            lw(c, t9, a0, 0x0C);
            lw(c, t9, t9, 8);
            c.budget -= 4;
            li(c, a1, 1);
            VCALL(0x00353818u);
        }
    }
    sw(c, 0, s0, 0x44);
    move(c, a0, s0);
    c.budget -= 4;
    st8(reg(c, s0) + 0x40, 0);
    CALL(0x00136940u, 0x00353828u);
    restore_ra(c, 16);
    restore(c, s0, 0);
    c.budget -= 4;
    return leave(c, 32);
}

// FUN_00353650: actualizacion por estado. Estado 0..4 -> metodo virtual +0x50, +0x54, +0x58, +0x5C o +0x60.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0114, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (14 iguales) y corridas Shun/Hyoga con PS2_OVERRIDES=1.
bool update_by_state(Cpu &c, std::uint32_t depth) {
    li(c, sp, reg(c, sp) - 16u);
    li(c, v1, 4);
    st64(reg(c, sp), c.r[ra].d[0]);
    c.r[a1].d[0] = ld16(reg(c, a0));
    c.budget -= 6;
    const std::uint64_t state = c.r[a1].d[0];
    std::uint32_t method = 0, back = 0;
    if (state == 4) {
        method = 0x60; back = 0x0035370Cu;
    } else {
        li(c, v1, 3);
        c.budget -= 3;
        if (state == 3) {
            method = 0x5C; back = 0x003536F4u;
        } else {
            li(c, v1, 2);
            c.budget -= 3;
            if (state == 2) {
                method = 0x58; back = 0x003536DCu;
            } else {
                li(c, v1, 1);
                c.budget -= 3;
                if (state == 1) {
                    method = 0x54; back = 0x003536C4u;
                } else {
                    c.budget -= 2;
                    if (state == 0) {
                        method = 0x50; back = 0x003536ACu;
                    }
                }
            }
        }
    }
    if (method) {
        lw(c, t9, a0, 0x38);
        lw(c, t9, t9, method);
        c.budget -= 4;
        VCALL(back);
        if (method != 0x60) c.budget -= 2;
        restore_ra(c, 0);
        c.budget -= 1;
    } else {
        c.budget -= 2;
        restore_ra(c, 0);
    }
    c.budget -= 2;
    return leave(c, 16);
}


// ---------------------------------------------------------------------------------------------------------------------------
// --- Lote 1 de la pantalla de idiomas (2026-12-07, F-0120): 13 funciones vecinas.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0120, config/symbols/language.csv.
// Verificación: tools/re/override_check.py y corridas Shun/Hyoga con PS2_OVERRIDES=1.

constexpr std::uint32_t kDelete = 0x00100400u, kDeleteArray = 0x00100380u, kDestroyEach = 0x00101F90u;
constexpr std::uint32_t kConstructBase = 0x00136ED0u, kDestroyBase = 0x00136DC0u;

// Llama a un metodo virtual: `table_at` es donde el objeto guarda su tabla y `slot` el metodo dentro de ella.
auto call_method(Guest &g, std::uint64_t object, std::uint32_t table_at, std::uint32_t slot, std::uint32_t back) {
    const std::uint32_t method = g.read32(g.read32(object + table_at) + slot);
    return g.invoke(method, back, object);
}
auto destroy_member(Guest &g, std::uint64_t member, std::uint32_t table_at, std::uint32_t slot, std::uint32_t back) {
    const std::uint32_t method = g.read32(g.read32(member + table_at) + slot);
    return g.invoke(method, back, member, 1);
}
// Las tres tablas de metodos de una clase, en +0x38, +0x14 y +0x24.
void set_tables(Guest &g, std::uint64_t object, std::uint32_t first, std::uint32_t second, std::uint32_t third) {
    g.write32(object + 0x38, first);
    g.write32(object + 0x14, second);
    g.write32(object + 0x24, third);
}

// FUN_00353090: crea el hijo del menu en el heap 5 (FUN_00353470 hace lo mismo con el 6).
Task create_in_heap_5(Guest &g) {
    const std::uint64_t screen = g.arg(0), option = g.arg(1);
    g.cycles(7);
    const std::uint64_t manager = co_await g.invoke(0x001363C0u, 0x003530ACu);
    g.cycles(3);
    const std::uint64_t heap = co_await g.invoke(0x0025CB30u, 0x003530B8u, word(g.read32(manager)), 5);
    g.cycles(4);
    const std::uint64_t child = co_await g.invoke(0x00353840u, 0x003530C8u, screen, heap, option);
    g.cycles(5);
    co_return child;
}

// FUN_003530E0: construye la tarea de la animacion del menu de idiomas.
Task construct_glow_task(Guest &g) {
    const std::uint64_t task = g.arg(0);
    g.cycles(6);
    co_await g.invoke(kConstructBase, 0x003530F8u, task, 0x600);
    set_tables(g, task, 0x004CE3B0u, 0x004CE3B8u, 0x004CE3C4u);
    g.write32(task + 0x3C, 0xFF7FFFFFu);  // fase inicial: -FLT_MAX
    g.write8(task + 0x40, 0);
    g.write32(task + 0x44, 0);
    g.write32(task + 0x48, 0);
    g.write32(task + 0x4C, 0);
    set_tables(g, task, 0x004CE2D0u, 0x004CE2D8u, 0x004CE2E4u);
    g.c->r[v1].d[0] = 0x004CE2E4u;
    g.cycles(30);
    co_return task;
}

// FUN_00353170: destruye esa tarea y sus tres hijos; con `free` > 0 libera tambien la memoria.
Task destroy_glow_task(Guest &g) {
    const std::uint64_t task = g.arg(0), free = g.arg(1);
    g.cycles(7);
    if (task) {
        set_tables(g, task, 0x004CE3B0u, 0x004CE3B8u, 0x004CE3C4u);
        std::uint32_t child = g.read32(task + 0x4C);
        g.cycles(12);
        if (child) { g.cycles(4); co_await destroy_member(g, word(child), 8, 8, 0x003531CCu); }
        g.write32(task + 0x4C, 0);
        child = g.read32(task + 0x48);
        g.cycles(4);
        if (child) { g.cycles(4); co_await destroy_member(g, word(child), 0x3C, 8, 0x003531ECu); }
        g.write32(task + 0x48, 0);
        g.cycles(4);
        if (!g.read8(task + 0x40)) {
            child = g.read32(task + 0x44);
            g.cycles(3);
            if (child) { g.cycles(4); co_await destroy_member(g, word(child), 12, 8, 0x00353218u); }
        }
        g.write32(task + 0x44, 0);
        g.write8(task + 0x40, 0);
        g.cycles(4);
        co_await g.invoke(0x00136940u, 0x00353228u, task);
        g.cycles(3);
        co_await g.invoke(kDestroyBase, 0x00353234u, task, 0);
        g.cycles(4);
        if (static_cast<std::int16_t>(free) > 0) { g.cycles(2); co_await g.invoke(kDelete, 0x0035324Cu, task); }
    }
    g.cycles(6);
    co_return task;
}

// FUN_00353300: centra el resaltado de la opcion elegida segun el tamano de su sprite y lo enciende.
Task show_highlight(Guest &g) {
    constexpr std::uint32_t kScreenWidth = 0x003526A0u, kScreenHeight = 0x00352690u;
    constexpr Float kHalf{0x3F000000u}, kOne{0x3F800000u};
    const std::uint64_t task = g.arg(0);
    g.c->r[v0].d[0] = 2;
    st16(static_cast<std::uint32_t>(task), 2);  // estado 2
    const std::uint64_t item = word(g.read32(task + 0x4C));
    const std::uint32_t sprite = g.read32(task + 0x48);
    const Float width = Guest::from_int(g.read16(sprite + 52));
    const Float height = Guest::from_int(g.read16(sprite + 54));
    g.cycles(25);
    const Result screen_w = co_await g.invoke(kScreenWidth, 0x0035339Cu, word(sprite));  // a0 queda con el sprite
    g.write_float(item + 0x20, g.mul(kHalf, g.sub(screen_w.f0, width)));
    g.cycles(7);
    const Result screen_h = co_await g.invoke(kScreenHeight, 0x003533B8u);
    g.write_float(item + 0x24, g.mul(kHalf, g.sub(screen_h.f0, height)));
    g.cycles(9);
    co_await g.invoke(0x0014C5F0u, 0x003533DCu, item, g.read_float(task + 0x3C));
    g.cycles(4);
    co_await g.invoke(0x0015F010u, 0x003533ECu, word(static_cast<std::uint32_t>(item) + 0xC0), Float{0x3E800000u});
    g.write_float(item + 0xA4, width);  // recorte: ancho, alto, 0, 0, ancho - 1, alto - 1
    const Float right = g.sub(width, kOne);
    g.write_float(item + 0xA8, height);
    g.write32(item + 0xAC, 0);
    const Float bottom = g.sub(height, kOne);
    g.write32(item + 0xB0, 0);
    g.write_float(item + 0xB4, right);
    g.write_float(item + 0xB8, bottom);
    g.cycles(12);
    co_await g.invoke(0x0014C6E0u, 0x0035341Cu, item);
    g.cycles(4);
    co_await call_method(g, item, 8, 36, 0x0035342Cu);
    g.cycles(4);
    const Result shown = co_await call_method(g, item, 8, 40, 0x0035343Cu);
    g.write32(task + 80, 0);  // fase de la animacion
    g.cycles(8);
    co_return shown;
}

// FUN_00353720: si el menu tiene hijo, pregunta a su objeto (+12) y devuelve el byte; si no, 0.
Task query_child(Guest &g) {
    const std::uint32_t child = g.read32(g.arg(0) + 0x4C);
    g.c->r[v1].d[0] = word(child);
    std::uint64_t answer = 0;
    g.cycles(5);
    if (child) {
        const std::uint64_t object = word(g.read32(child + 12));
        g.cycles(5);
        const Result r = co_await call_method(g, object, 16, 24, 0x00353748u);
        answer = r.v0 & 0xFF;
        g.cycles(1);
    }
    g.cycles(3);
    co_return answer;
}

// FUN_003539C0: destruye la pantalla de idiomas y sus tres hijos; con `free` > 0 libera tambien la memoria.
Task destroy_language_screen(Guest &g) {
    const std::uint64_t screen = g.arg(0), free = g.arg(1);
    g.cycles(7);
    if (screen) {
        set_tables(g, screen, 0x004CE420u, 0x004CE428u, 0x004CE434u);
        std::uint32_t child = g.read32(screen + 0x44);
        g.cycles(12);
        if (child) { g.cycles(4); co_await destroy_member(g, word(child), 0x38, 44, 0x00353A1Cu); }
        g.write32(screen + 0x44, 0);
        child = g.read32(screen + 0x48);
        g.cycles(4);
        if (child) { g.cycles(4); co_await destroy_member(g, word(child), 0x38, 44, 0x00353A3Cu); }
        g.write32(screen + 0x48, 0);
        child = g.read32(screen + 0x4C);
        g.cycles(4);
        if (child) { g.cycles(4); co_await destroy_member(g, word(child), 0x38, 44, 0x00353A5Cu); }
        g.write32(screen + 0x4C, 0);
        set_tables(g, screen, 0x004C36C0u, 0x004C36C8u, 0x004C36D4u);  // las de la clase base
        g.cycles(14);
        co_await g.invoke(kDestroyBase, 0x00353A94u, screen, 0);
        g.cycles(4);
        if (static_cast<std::int16_t>(free) > 0) { g.cycles(2); co_await g.invoke(kDelete, 0x00353AACu, screen); }
    }
    g.cycles(6);
    co_return screen;
}

// FUN_00353D90: reinicia la pantalla de idiomas (estado 0).
bool reset_language_screen(Cpu &c) {
    st16(reg(c, a0), 0);
    st16(reg(c, a0) + 64u, static_cast<std::uint16_t>(reg(c, a1)));
    st8(reg(c, a0) + 80u, 0);
    c.budget -= 4;
    return leave(c);
}

// FUN_00353DA0: construye la pantalla de idiomas.
Task construct_language_screen(Guest &g) {
    const std::uint64_t screen = g.arg(0);
    g.cycles(6);
    co_await g.invoke(kConstructBase, 0x00353DB8u, screen, 0x600);
    set_tables(g, screen, 0x004C36C0u, 0x004C36C8u, 0x004C36D4u);
    st16(static_cast<std::uint32_t>(screen) + 0x3C, 0);
    set_tables(g, screen, 0x004CE420u, 0x004CE428u, 0x004CE434u);
    g.write32(screen + 0x44, 0);
    g.write32(screen + 0x48, 0);
    g.write32(screen + 0x4C, 0);
    g.c->r[v1].d[0] = 0x004CE434u;
    g.cycles(27);
    co_return screen;
}

// FUN_00356340: libera lo que armo FUN_00355C80 (mascaras, cursores, fondo, texturas, sprites).
Task release_language_assets(Guest &g) {
    const std::uint64_t screen = g.arg(0);
    const auto field = [&](std::uint32_t at) { return word(g.read32(screen + at)); };
    g.cycles(7);
    co_await g.invoke(kDelete, 0x0035635Cu, field(0x50));
    g.write32(screen + 0x50, 0);
    g.cycles(3);
    co_await g.invoke(kDelete, 0x00356368u, field(0x64));  // cursor de idiomas
    g.write32(screen + 0x64, 0);
    g.cycles(3);
    co_await g.invoke(kDelete, 0x00356374u, field(0x68));  // cursor de voces
    g.write32(screen + 0x68, 0);
    g.cycles(3);
    co_await g.invoke(kDelete, 0x00356380u, field(0x48));  // mascara de idiomas
    g.write32(screen + 0x48, 0);
    std::uint64_t object = field(0x60);
    g.cycles(4);
    if (object) { g.cycles(4); co_await destroy_member(g, object, 8, 8, 0x003563A0u); }
    g.write32(screen + 0x60, 0);
    object = field(0x6C);
    g.cycles(4);
    if (object) {
        g.write32(object + 388, 0x004BD310u);
        g.cycles(7);
        const std::uint32_t method = g.read32(g.read32(object + 72) + 24);
        const std::uint64_t part = word(static_cast<std::uint32_t>(object) + 64);
        co_await g.invoke(method, 0x003563CCu, part);
        g.write8(object + 384, 0);
        g.cycles(4);
        co_await g.invoke(0x0014AC40u, 0x003563DCu, part, -1);
        g.cycles(2);
        co_await g.invoke(kDelete, 0x003563E4u, object);
    }
    g.write32(screen + 0x6C, 0);
    g.cycles(3);
    co_await g.invoke(kDelete, 0x003563F0u, field(0x4C));  // mascara de voces
    g.write32(screen + 0x4C, 0);
    g.cycles(5);
    co_await g.invoke(kDestroyEach, 0x00356404u, field(0x5C), 0x0014C0B0);  // 29 sprites
    g.write32(screen + 0x5C, 0);
    g.cycles(5);
    co_await g.invoke(kDestroyEach, 0x00356418u, field(0x58), 0x0014D560);  // 29 texturas
    g.write32(screen + 0x58, 0);
    object = field(0x54);
    g.cycles(4);
    if (object) { g.cycles(4); co_await destroy_member(g, object, 12, 8, 0x00356438u); }
    g.write32(screen + 0x54, 0);
    g.cycles(6);
    co_return g.c->r[v0].d[0];
}

// FUN_00356770: destruye los siete miembros de un menu y su arreglo (+0x68).
Task release_menu_members(Guest &g) {
    struct Member { std::uint32_t at, table_at, back; };
    static constexpr Member kMembers[] = {{0x40, 8, 0x0035679Cu},   {0x44, 0x44, 0x003567BCu}, {0x48, 0x88, 0x003567DCu},
                                          {0x4C, 8, 0x003567FCu},   {0x50, 0x18, 0x0035681Cu}, {0x54, 8, 0x0035683Cu},
                                          {0x58, 0x14, 0x0035685Cu}};
    const std::uint64_t menu = g.arg(0);
    g.cycles(3);
    for (const Member &m : kMembers) {
        const std::uint64_t object = word(g.read32(menu + m.at));
        g.cycles(4);
        if (object) { g.cycles(4); co_await destroy_member(g, object, m.table_at, 8, m.back); }
        g.write32(menu + m.at, 0);
    }
    g.cycles(3);
    co_await g.invoke(kDeleteArray, 0x00356868u, word(g.read32(menu + 0x68)));
    g.write32(menu + 0x68, 0);
    g.cycles(5);
    co_return g.c->r[v0].d[0];
}

// FUN_00356E20: byte +101 del objeto en +176; 1 si no hay objeto.
bool child_flag_or_one(Cpu &c) {
    const std::uint32_t object = ld32(reg(c, a0) + 176u);
    c.r[v0].d[0] = object ? ld8(object + 101u) : 1u;
    c.budget -= object ? 7 : 6;
    return leave(c);
}

// FUN_00356E40: crea un nodo de 20 bytes ligado a `owner` + 0xA4 y se lo entrega a `owner`.
Task attach_new_node(Guest &g) {
    const std::uint64_t owner = g.arg(0);
    const std::uint32_t frame = g.c->r[sp].w[0];
    g.cycles(10);
    const std::uint64_t node = co_await g.invoke(0x003205E0u, 0x00356E68u, 20);
    g.cycles(2);
    if (node) {
        g.write32(frame + 100, frame);  // dato en la pila propia que el original tambien deja
        const std::uint32_t linked = owner ? static_cast<std::uint32_t>(owner) + 164u : 0u;
        g.cycles(owner ? 6 : 5);
        co_await g.invoke(0x00322DF0u, 0x00356E88u, node);
        g.write32(node, 0x004BD750u);
        g.write32(node + 4, 0);
        g.write32(node, 0x004CC5A0u);
        g.write32(node + 8, linked);
        g.write32(node + 12, 32);
        g.write32(node + 16, 0);
        g.write32(node, 0x004CE610u);
        g.cycles(15);
    }
    g.cycles(3);
    const Result done = co_await g.invoke(0x00321590u, 0x00356EECu, owner, node);
    g.cycles(8);
    co_return done;
}

// --- Cuatro mas de la pantalla de idiomas (2026-12-08, F-0124).
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0124, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (47 funciones, 0 distintas) y corridas Shun/Hyoga con PS2_OVERRIDES=1.

// FUN_00353840: prepara la pantalla hija. Con una opcion (a2) monta su sprite; sin ella crea primero el recurso por
// defecto y despues sigue igual.
Task build_child_screen(Guest &g) {
    const std::uint64_t screen = g.arg(0), heap = g.arg(1), option = g.arg(2);
    g.cycles(8);
    if (option) {
        g.write32(screen + 68, static_cast<std::uint32_t>(option));
        g.write8(screen + 64, 1);
        g.cycles(3);
    } else {
        g.cycles(2);
        const std::uint64_t resource = co_await g.invoke(0x00100590u, 0x003538ECu, 16);
        g.cycles(2);
        if (resource) {
            g.cycles(2);
            co_await g.invoke(0x0014D940u, 0x003538FCu, resource);
        }
        g.write32(screen + 68, static_cast<std::uint32_t>(resource));
        g.write8(screen + 64, 0);
        const std::uint32_t width = g.read16(heap + 36), height = g.read16(heap + 38);
        g.cycles(8);
        co_await g.invoke(0x0014D7B0u, 0x0035391Cu, word(g.read32(screen + 68)), width, height, 0, 1);
        g.cycles(2);
        co_await g.loop(0x0035386Cu);
    }
    g.cycles(2);
    const std::uint64_t sprite = co_await g.invoke(0x00100590u, 0x00353874u, 64);
    g.cycles(2);
    if (sprite) {
        g.cycles(2);
        co_await g.invoke(0x0014D5C0u, 0x00353884u, sprite);
    }
    g.write32(screen + 72, static_cast<std::uint32_t>(sprite));
    g.cycles(7);
    co_await g.invoke(0x0014CD50u, 0x003538A0u, word(g.read32(screen + 72)), heap, word(g.read32(screen + 68)), -1, 0);
    g.cycles(2);
    const std::uint64_t view = co_await g.invoke(0x00100590u, 0x003538A8u, 384);
    g.cycles(2);
    if (view) {
        g.cycles(3);
        co_await g.invoke(0x0014C240u, 0x003538BCu, view, 1);
    }
    g.write32(screen + 76, static_cast<std::uint32_t>(view));
    const std::uint64_t made = word(g.read32(screen + 76));
    g.cycles(6);
    const Result done = co_await call_method(g, made, 8, 20, 0x003538D4u);
    const std::uint32_t linked = g.read32(screen + 72), target = g.read32(screen + 76);
    g.write32(target + 160u, linked);
    g.c->r[v1].d[0] = word(target);
    g.cycles(10);
    co_return done;
}

// FUN_00355240: avanza la fase del cursor (9,5 grados por paso, con vuelta en el limite global) y sube o baja con
// sinf la fila elegida: busca cual de las 7 filas visibles es la seleccionada y la redibuja.
Task bob_selected_row(Guest &g) {
    constexpr Float kDegrees{0x41180000u}, kPi{0x40490FDBu}, kHalfTurn{0x43340000u}, kHeight{0x41000000u};  // 9.5, pi, 180, 8
    constexpr std::uint32_t kFrameStep = 0x005116E4u, kSinf = 0x0011D110u;
    const std::uint64_t menu = g.arg(0);
    const Float step = g.div(g.mul(kPi, g.mul(kDegrees, g.read_float(kFrameStep))), kHalfTurn);
    const Float phase = g.add(g.read_float(menu + 68), step);
    g.write_float(menu + 68, phase);
    const Float limit = g.div(g.mul(kPi, g.read_float(g.c->r[gp].w[0] - 29816u)), kHalfTurn);
    const bool below = fp::key(phase.bits) < fp::key(limit.bits);
    fpu_compare(*g.c, below);
    g.cycles(28);
    if (!below) {
        g.write_float(menu + 68, g.sub(phase, limit));
        g.cycles(3);
        co_await g.loop(0x003552B0u);
    }
    g.cycles(2);
    const Result wave = co_await g.invoke(kSinf, 0x003552B8u, g.read_float(menu + 68));
    const std::uint32_t selected = g.read32(g.read32(menu + 100));
    const std::uint32_t mask = g.read32(menu + 72);
    std::uint32_t shown = 0xFFFFFFFFu, row = 0;  // cuantas filas visibles van, y la fila que se mira
    g.cycles(6);
    for (;;) {
        g.cycles(11);
        if (g.read8(mask + (row >> 3)) & (1u << (row & 7u))) {
            ++shown;
            g.cycles(1);
        }
        g.cycles(2);
        if (shown == selected) break;
        ++row;
        g.cycles(4);
        if (row >= 7) {
            row = 0xFFFFFFFFu;
            g.cycles(1);
            break;
        }
        co_await g.loop(0x003552D0u);
    }
    const std::uint32_t offset = row * 3u * 128u;
    const Float y = g.mul_add(g.read_float(menu + 64), kHeight, wave.f0);
    g.write_float(g.read32(menu + 92) + offset + 36u, y);
    const std::uint32_t item = g.read32(menu + 92) + offset;
    const std::uint32_t draw = g.read32(g.read32(item + 8) + 36);
    g.cycles(19);
    const Result done = co_await g.invoke(draw, 0x0035537Cu, word(item), word(selected), word(mask), word(shown), word(row));
    g.cycles(5);
    co_return done;
}

// FUN_003565F0: dibuja un menu si esta activo (+36): ajusta su brillo (+95, bajando de a 2 mientras sea mayor que 1
// cuando +101 esta puesto) y despues recorre sus elementos desde +96.
Task draw_menu(Guest &g) {
    const std::uint64_t menu = g.arg(0);
    std::uint64_t target = g.arg(1);
    const std::uint32_t active = g.read8(menu + 36);
    g.cycles(8);
    if (!active) {
        g.c->r[v1].d[0] = 0;
        g.cycles(5);
        co_return g.c->r[v0].d[0];
    }
    const std::uint32_t fading = g.read8(menu + 101);
    g.cycles(3);
    if (fading) {
        std::uint32_t level = g.read8(menu + 95);
        g.cycles(4);
        if (level < 2) {
            g.cycles(1);
        } else {
            g.write8(menu + 95, level - 2);
            g.write8(menu + 92, g.read8(menu + 95));
            g.write8(menu + 94, g.read8(menu + 95));
            g.write8(menu + 93, g.read8(menu + 95));
            g.cycles(11);
            co_await g.invoke(0x0031DD70u, 0x003566F4u, word(g.read32(menu + 84)), word(static_cast<std::uint32_t>(menu) + 92u));
            g.cycles(5);
            co_await call_method(g, word(g.read32(menu + 84)), 8, 12, 0x00356708u);
            level = g.read8(menu + 95);
            g.cycles(2);
            co_await g.loop(0x00356630u);
        }
        const Float alpha = g.div(Guest::from_int(level), Float{0x43000000u});  // /128
        g.cycles(14);
        co_await g.invoke(0x003157A0u, 0x00356684u, alpha, word(g.read32(menu + 68)));
    }
    const std::uint32_t other = g.read32(menu + 44);
    g.cycles(3);
    if (other) {
        target = word(other);
        g.cycles(1);
    }
    const std::uint64_t entries = word(g.read32(menu + 72));
    g.cycles(3);
    const std::uint64_t first = co_await g.invoke(0x00315650u, 0x003566A0u, word(g.read32(menu + 68)), entries);
    g.cycles(2);
    if (first) {  // hay un elemento que dibujar aparte
        g.cycles(3);
        co_await g.invoke(0x00315380u, 0x0035671Cu, word(g.read32(menu + 76)), word(g.read32(menu + 72)));
        const std::uint64_t cursor = word(g.read32(menu + 76));
        const std::uint32_t draw = g.read32(g.read32(cursor + 8) + 16);
        g.cycles(5);
        co_await g.invoke(draw, 0x00356730u, cursor, target);
        g.cycles(3);
        co_await g.invoke(0x00315610u, 0x0035673Cu, word(g.read32(menu + 68)), word(g.read32(menu + 72)));
        const std::uint32_t next = (g.read32(menu + 96) + 1u) & 0x00FFFFFFu;  // contador de 24 bits
        g.write32(menu + 96, next);
        g.cycles(6);
        co_await g.loop(0x003566A8u);
    }
    const std::uint32_t last = g.read32(menu + 96);
    g.c->r[v1].d[0] = word(last);
    g.cycles(3);
    if (static_cast<std::int32_t>(last) < 0) {
        g.cycles(5);
        co_return g.c->r[v0].d[0];
    }
    g.cycles(3);
    const Result done = co_await g.invoke(0x003172D0u, 0x003566C0u, menu, target);
    g.cycles(6);
    co_return done;
}

// FUN_00356CC0: devuelve 0 si no hay menu hijo (+176), si esta apagado (+184) o si el hijo se esta atenuando (+101).
// Si no, devuelve 1; y solo cuando FUN_00315820 da 0, el byte +100 del hijo es 0 y FUN_00315890 de su +68 da distinto
// de 0 entrega antes a `owner` un nodo nuevo de 20 bytes (como FUN_00356E40).
Task close_child_menu(Guest &g) {
    const std::uint64_t owner = g.arg(0);
    const std::uint32_t frame = g.c->r[sp].w[0];
    const std::uint64_t child = word(g.read32(owner + 176));
    g.cycles(10);
    bool usable = child != 0;
    if (usable) {
        usable = g.read8(owner + 184) != 0;
        g.cycles(3);
    }
    if (usable) {
        usable = g.read8(child + 101) == 0;
        g.cycles(3);
    }
    if (!usable) {
        g.cycles(9);
        co_return 0;
    }
    g.cycles(2);
    const std::uint64_t moving = co_await g.invoke(0x00315820u, 0x00356D08u, word(g.read32(child + 68)));
    g.cycles(2);
    bool wait = moving != 0;
    if (!wait) {
        wait = g.read8(child + 100) != 0;
        g.cycles(3);
        if (!wait) g.cycles(1);
    }
    if (wait) {
        g.cycles(2);
        co_await g.loop(0x00356D20u);
    }
    g.cycles(2);
    if (!wait) {
        const std::uint64_t shown = word(g.read32(g.read32(owner + 176) + 68));
        g.cycles(4);
        bool ended = false;
        if (shown) {
            g.cycles(2);
            ended = co_await g.invoke(0x00315890u, 0x00356D40u, shown) != 0;
            g.cycles(2);
        }
        if (ended) {
            g.cycles(1);
        } else {
            g.cycles(2);
            co_await g.loop(0x00356D4Cu);
        }
        g.cycles(2);
        if (ended) {
            g.cycles(2);
            const std::uint64_t node = co_await g.invoke(0x003205E0u, 0x00356D5Cu, 20);
            g.cycles(2);
            if (node) {
                g.write32(frame + 100, frame);
                const std::uint32_t linked = static_cast<std::uint32_t>(owner) + 164u;
                g.cycles(4);
                g.cycles(2);
                co_await g.invoke(0x00322DF0u, 0x00356D7Cu, node);
                g.write32(node, 0x004BD750u);
                g.write32(node + 4, 0);
                g.write32(node, 0x004CC5A0u);
                g.write32(node + 8, linked);
                g.write32(node + 12, 32);
                g.write32(node + 16, 0);
                g.write32(node, 0x004CE610u);
                g.cycles(15);
            }
            g.cycles(3);
            co_await g.invoke(0x00321590u, 0x00356DF0u, owner, node);
        }
    }
    g.cycles(10);
    co_return 1;
}

// --- Lote 2 (2026-12-08): 15 vecinas por direccion de la pantalla de idiomas, de 0x357000 en adelante.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0124, config/symbols/language.csv.
// Verificación: tools/re/override_check.py (47 funciones, 0 distintas) y corridas Shun/Hyoga con PS2_OVERRIDES=1.

// FUN_00357330: marca el menu hijo (+176, byte +100) y llama FUN_003159B0 con su +68.
Task mark_child_menu(Guest &g) {
    const std::uint32_t child = g.read32(g.arg(0) + 176);
    g.write8(child + 100, 1);
    g.cycles(7);
    co_await g.invoke(0x003159B0u, 0x0035734Cu, word(g.read32(child + 68)));
    g.cycles(4);
    co_return 1;
}

// FUN_003577C0, 3577F0, 357820, 357850 y 357880: reenvian la llamada al metodo +12 del objeto en +8.
template <std::uint32_t Back> Task forward_to_member(Guest &g) {
    const std::uint64_t member = word(g.read32(g.arg(0) + 8));
    g.cycles(7);
    const Result done = co_await call_method(g, member, 0, 12, Back);
    g.cycles(3);
    co_return done;
}

// FUN_003578B0, 357920, 357990, 357A00 y 357A70: destructor de cinco clases de nodo de 20 bytes; con `free` > 0
// libera la memoria.
template <std::uint32_t Table, std::uint32_t AfterBase, std::uint32_t AfterFree> Task destroy_node(Guest &g) {
    const std::uint64_t node = g.arg(0), free = g.arg(1);
    g.cycles(7);
    if (node) {
        g.write32(node, Table);
        g.cycles(5);
        co_await g.invoke(0x003207E0u, AfterBase, node, 0);
        g.cycles(4);
        if (static_cast<std::int16_t>(free) > 0) {
            g.cycles(3);
            co_await g.invoke(0x003205A0u, AfterFree, node, 20);
        }
    }
    g.cycles(6);
    co_return node;
}

// FUN_00357DB0: suelta el objeto en +68 (metodo +8 con 1) y lo olvida.
Task release_held_object(Guest &g) {
    const std::uint64_t owner = g.arg(0);
    const std::uint64_t held = word(g.read32(owner + 68));
    g.cycles(7);
    if (held) {
        const std::uint32_t method = g.read32(g.read32(held) + 8);
        g.cycles(4);
        co_await g.invoke(method, 0x00357DDCu, held, 1);
    }
    g.write32(owner + 68, 0);
    g.cycles(5);
    co_return g.c->r[v0].d[0];
}

// FUN_003572C0: si hay algo abierto (+172), destruye el menu hijo (+176) y lo olvida; devuelve si habia algo.
Task discard_child_menu(Guest &g) {
    const std::uint64_t owner = g.arg(0);
    const std::uint32_t open = g.read32(owner + 172);
    g.cycles(6);
    if (!open) {
        g.cycles(5);
        co_return 0;
    }
    const std::uint64_t child = word(g.read32(owner + 176));
    g.cycles(3);
    if (child) {
        const std::uint32_t method = g.read32(g.read32(child + 4) + 8);
        g.cycles(4);
        co_await g.invoke(method, 0x003572F4u, child, 1);
    }
    g.write32(owner + 176, 0);
    g.write32(owner + 172, 0);
    g.write8(owner + 185, 0);
    g.cycles(9);
    co_return 1;
}

// FUN_00357E00: constructor de una tarea (base con 0x600, dos niveles de tablas, +60 y +68 a cero).
Task construct_holder_task(Guest &g) {
    const std::uint64_t task = g.arg(0);
    g.cycles(6);
    co_await g.invoke(kConstructBase, 0x00357E18u, task, 0x600);
    set_tables(g, task, 0x004C36C0u, 0x004C36C8u, 0x004C36D4u);
    g.write16(task + 60, 0);
    set_tables(g, task, 0x004CE660u, 0x004CE668u, 0x004CE674u);
    g.write32(task + 68, 0);
    g.c->r[v1].d[0] = 0x004CE674u;
    g.cycles(25);
    co_return task;
}

// FUN_00357DF0: reinicia un registro (+0 y +72 a cero, +64 = el argumento).
bool reset_record(Cpu &c) {
    st16(reg(c, a0), 0);
    st16(reg(c, a0) + 64u, static_cast<std::uint16_t>(reg(c, a1)));
    st8(reg(c, a0) + 72u, 0);
    c.budget -= 4;
    return leave(c);
}

// --- Sub-lote 1A (2026-12-08, F-0125).
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0125, config/symbols/language.csv.
// Verificación: tools/re/override_check.py y corridas con PS2_OVERRIDES=1.

// FUN_00353AD0: maquina de estados (+0) de una pantalla de la misma familia (no se ejecuta en el arranque ni en la
// eleccion de idioma, F-0127): 0 crea un fondo y dos tareas hijas; 1 espera la carga y las hace entrar; 2 espera
// (+80 = 1 si esta apretado el boton de mascara 8) y las hace salir; 3 espera la salida, destruye todo y termina.
Task update_two_task_screen(Guest &g) {
    const std::uint64_t screen = g.arg(0);
    const std::uint32_t state = g.read16(screen);
    auto next_state = [&] {
        const std::uint32_t v = g.read16(screen) + 1u;
        g.write16(screen, v);
        g.c->r[v1].d[0] = word(v);
        g.cycles(4);
    };
    g.cycles(8);
    if (state != 3) g.cycles(3);
    if (state != 3 && state != 2) g.cycles(3);
    if (state == 0) {
        g.cycles(2);  // comparacion con 0
        g.cycles(2);
        const std::uint64_t back = co_await g.invoke(0x00100590u, 0x00353B20u, 1824, 0);
        g.cycles(2);
        if (back) {
            g.cycles(3);
            co_await g.invoke(0x001BED40u, 0x00353B34u, back, screen);
        }
        g.write32(screen + 68, static_cast<std::uint32_t>(back));
        g.cycles(3);
        co_await g.invoke(0x001BE3B0u, 0x00353B40u, word(g.read32(screen + 68)));
        const std::uint32_t entry = g.c->r[gp].w[0] - 29824u + (g.read16(screen + 64) << 2);
        g.cycles(8);
        co_await g.invoke(0x001BE290u, 0x00353B60u, word(g.read32(screen + 68)), word(g.read32(entry)), 0);
        g.cycles(2);
        const std::uint64_t child = co_await g.invoke(0x00100590u, 0x00353B68u, 84);
        g.cycles(2);
        if (child) {
            g.cycles(2);
            co_await g.invoke(0x003534C0u, 0x00353B78u, child);
        }
        g.write32(screen + 72, static_cast<std::uint32_t>(child));
        g.cycles(3);
        const std::uint64_t glow = co_await g.invoke(0x00100590u, 0x00353B84u, 80);
        g.cycles(2);
        if (glow) {
            g.cycles(2);
            co_await g.invoke(0x003530E0u, 0x00353B94u, glow);
        }
        g.write32(screen + 76, static_cast<std::uint32_t>(glow));
        g.cycles(4);
        co_await g.invoke(0x00353470u, 0x00353BA4u, word(g.read32(screen + 72)), 0);
        g.cycles(3);
        co_await g.invoke(0x00353090u, 0x00353BB0u, word(g.read32(screen + 76)), 0);
        g.cycles(3);
        co_await g.invoke(0x00137320u, 0x00353BBCu, screen, word(g.read32(screen + 72)));
        g.cycles(3);
        co_await g.invoke(0x00137320u, 0x00353BC8u, screen, word(g.read32(screen + 76)));
        next_state();
    } else if (state == 1) {
        const std::uint32_t loaded = g.read32(g.read32(screen + 68) + 1816);
        g.c->r[v1].d[0] = word(loaded);
        g.c->r[a1].d[0] = 1;
        g.cycles(4);
        if (loaded != 1) {
            g.cycles(5);
            co_return g.c->r[v0].d[0];
        }
        g.cycles(5);
        co_await call_method(g, word(g.read32(screen + 72)), 56, 100, 0x00353BFCu);
        g.cycles(5);
        co_await call_method(g, word(g.read32(screen + 76)), 56, 100, 0x00353C10u);
        g.cycles(2);
        const std::uint64_t item = co_await g.invoke(0x00353640u, 0x00353C18u, word(g.read32(screen + 72)));
        g.write32(item + 36, 0x43780000u);  // y = 248
        g.cycles(6);
        co_await call_method(g, item, 8, 36, 0x00353C30u);
        next_state();
    } else if (state == 2) {
        g.cycles(2);
        const std::uint64_t pad = co_await g.invoke(0x00135C90u, 0x00353C48u, screen, 2);
        g.cycles(3);
        const std::uint64_t pressed = co_await g.invoke(0x0013B180u, 0x00353C54u, pad, -1);
        g.c->r[v1].d[0] = pressed & 8u;
        g.cycles(4);
        if (pressed & 8u) {
            g.c->r[v1].d[0] = 1;
            g.write8(screen + 80, 1);
            g.cycles(3);
            co_await g.loop(0x00353C64u);
        }
        const std::uint32_t shown = g.read32(g.read32(screen + 68) + 1816);
        g.c->r[v1].d[0] = 2;
        g.cycles(5);
        if (shown != 2) {
            g.c->r[a0].d[0] = word(shown);
            g.cycles(5);
            co_return g.c->r[v0].d[0];
        }
        g.cycles(5);
        co_await call_method(g, word(g.read32(screen + 72)), 56, 104, 0x00353C8Cu);
        g.cycles(5);
        co_await call_method(g, word(g.read32(screen + 76)), 56, 104, 0x00353CA0u);
        next_state();
    } else if (state == 3) {
        const std::uint32_t faded = g.read32(g.read32(screen + 68) + 48);
        g.c->r[v1].d[0] = 4;
        g.c->r[a1].d[0] = 3;
        g.cycles(5);
        if (faded != 4) {
            g.cycles(5);
            co_return g.c->r[v0].d[0];
        }
        g.cycles(5);
        const std::uint64_t first = co_await call_method(g, word(g.read32(screen + 72)), 56, 108, 0x00353CD8u);
        g.cycles(2);
        std::uint64_t second = 0;
        if (first) {
            g.cycles(5);
            second = co_await call_method(g, word(g.read32(screen + 76)), 56, 108, 0x00353CF4u);
            g.cycles(2);
        }
        if (!second) {
            g.cycles(5);
            co_return g.c->r[v0].d[0];
        }
        const std::uint64_t back = word(g.read32(screen + 68));
        g.cycles(3);
        if (back) {
            g.cycles(4);
            co_await destroy_member(g, back, 56, 44, 0x00353D18u);
        }
        g.write32(screen + 68, 0);
        const std::uint64_t child = word(g.read32(screen + 72));
        g.cycles(4);
        if (child) {
            g.cycles(4);
            co_await destroy_member(g, child, 56, 44, 0x00353D38u);
        }
        g.write32(screen + 72, 0);
        const std::uint64_t glow = word(g.read32(screen + 76));
        g.cycles(4);
        if (glow) {
            g.cycles(4);
            co_await destroy_member(g, glow, 56, 44, 0x00353D58u);
        }
        g.write32(screen + 76, 0);
        g.cycles(3);
        co_await g.invoke(0x00136940u, 0x00353D64u, screen);
    } else {
        g.c->r[v1].d[0] = 2;
        g.cycles(2);  // comparacion con 0
        g.cycles(2);
    }
    g.cycles(6);
    co_return g.c->r[v0].d[0];
}

// FUN_00356880: crea los recursos graficos de un menu (+68 lista, +72/+76 cursor, +80 textura, +84 fondo, +88 sprite)
// y lo deja registrado. Las medidas salen de FUN_003526B0 y FUN_00352680.
Task create_menu_resources(Guest &g) {
    const std::uint64_t menu = g.arg(0);
    const std::uint32_t frame = g.c->r[sp].w[0];
    auto address = [&](std::uint32_t offset) { return word(frame + offset); };
    g.cycles(7);
    const Result width = co_await g.invoke(0x003526B0u, 0x0035689Cu);
    const std::uint32_t wide = fp::cvt_w_s(width.f0.bits);
    g.cycles(4);
    const Result height = co_await g.invoke(0x00352680u, 0x003568ACu);
    g.write32(frame + 108, wide);
    g.write32(frame + 104, fp::cvt_w_s(height.f0.bits));
    g.cycles(6);
    std::uint64_t made = co_await g.invoke(0x00100590u, 0x003568C4u, 72);
    g.cycles(2);
    if (made) {
        g.cycles(5);
        co_await g.invoke(0x00315F20u, 0x003568E0u, made, address(104), Float{0x41000000u});
    }
    g.write32(menu + 68, static_cast<std::uint32_t>(made));
    g.cycles(3);
    const std::uint64_t count = co_await g.invoke(0x00315E70u, 0x003568ECu, word(g.read32(menu + 68)));
    g.cycles(2);
    const std::uint64_t buffer = co_await g.invoke(0x00100270u, 0x003568F4u, word(static_cast<std::uint32_t>(count) + 128u));
    g.write32(menu + 104, static_cast<std::uint32_t>(buffer));
    g.cycles(5);
    co_await call_method(g, menu, 4, 16, 0x00356908u);
    const std::uint32_t shared = g.read32(g.c->r[gp].w[0] - 28672u) + 48u;
    g.cycles(4);
    co_await g.invoke(0x00317330u, 0x00356918u, menu, word(shared));
    g.write8(g.read32(menu + 44) + 324, 0);
    g.cycles(4);
    made = co_await g.invoke(0x00100590u, 0x00356928u, 28);
    g.cycles(2);
    if (made) {
        g.cycles(6);
        co_await g.invoke(0x00326920u, 0x00356948u, made, word(g.read32(frame + 104)), word(g.read32(frame + 108)), 0, 0);
    }
    g.write32(menu + 80, static_cast<std::uint32_t>(made));
    g.cycles(3);
    made = co_await g.invoke(0x00100590u, 0x00356954u, 20);
    g.cycles(2);
    if (made) {
        g.cycles(2);
        const std::uint64_t items = co_await g.invoke(0x00315E70u, 0x00356964u, word(g.read32(menu + 68)));
        g.cycles(6);
        co_await g.invoke(0x00321F80u, 0x0035697Cu, made, word(g.read32(menu + 104)), items, 128, 0);
    }
    g.cycles(3);
    co_await g.invoke(0x00315DD0u, 0x00356988u, word(g.read32(menu + 68)), made);
    g.cycles(2);
    made = co_await g.invoke(0x00100590u, 0x00356990u, 144);
    g.cycles(2);
    if (made) {
        g.cycles(2);
        co_await g.invoke(0x00316040u, 0x003569A0u, made);
    }
    g.write32(menu + 72, static_cast<std::uint32_t>(made));
    g.cycles(3);
    made = co_await g.invoke(0x00100590u, 0x003569ACu, 28);
    g.cycles(2);
    if (made) {
        g.cycles(3);
        co_await g.invoke(0x003155C0u, 0x003569C0u, made, word(g.read32(menu + 80)));
    }
    g.write32(menu + 76, static_cast<std::uint32_t>(made));
    g.cycles(3);
    made = co_await g.invoke(0x00100590u, 0x003569CCu, 256);
    g.cycles(2);
    if (made) {
        const std::uint32_t texture = g.read32(menu + 80);
        const std::uint32_t t4 = g.read32(texture + 4), t8 = g.read32(texture + 8), t12 = g.read32(texture + 12);
        g.cycles(7);
        co_await g.invoke(0x003263E0u, 0x003569F0u, made, word(t8), word(t12), word(t4), word(t4));
    }
    g.write32(menu + 88, static_cast<std::uint32_t>(made));
    {
        const std::uint64_t sprite = word(g.read32(menu + 88));
        const std::uint32_t method = g.read32(g.read32(sprite + 20) + 16);
        g.cycles(6);
        co_await g.invoke(method, 0x00356A08u, sprite, word(g.read32(menu + 80)));
    }
    g.cycles(5);
    co_await call_method(g, word(g.read32(menu + 88)), 20, 24, 0x00356A1Cu);
    const std::uint64_t state = word(g.read32(menu + 88) + 32u);
    g.cycles(6);
    co_await g.invoke(0x00328270u, 0x00356A34u, state, 1, 0, 0);
    g.cycles(4);
    co_await g.invoke(0x00328230u, 0x00356A44u, state, 0, 0);
    g.cycles(4);
    co_await g.invoke(0x003281F0u, 0x00356A54u, state, 0, 1);
    g.cycles(2);
    const std::uint64_t custom = co_await g.invoke(0x003527C0u, 0x00356A5Cu);
    g.cycles(2);
    Float second{0x44000000u};  // 512
    if (custom) {
        g.cycles(2);
        const Result r = co_await g.invoke(0x003526B0u, 0x00356A6Cu);
        second = r.f0;
    }
    g.cycles(2);
    g.cycles(2);
    const Result first = co_await g.invoke(0x00352680u, 0x00356A84u);
    g.write32(frame + 80, 0);
    g.write32(frame + 84, 0);
    g.write32(frame + 88, fp::cvt_w_s(first.f0.bits));
    g.write32(frame + 92, fp::cvt_w_s(second.bits));
    g.cycles(10);
    made = co_await g.invoke(0x00100590u, 0x00356AACu, 144);
    g.cycles(2);
    if (made) {
        g.cycles(6);
        co_await g.invoke(0x0031DEB0u, 0x00356ACCu, made, address(80), word(g.read32(menu + 88)),
                          word(static_cast<std::uint32_t>(menu) + 92u), 0);
    }
    g.write32(menu + 84, static_cast<std::uint32_t>(made));
    g.write32(frame + 72, 512);
    g.write32(frame + 64, 0);
    g.write32(frame + 76, 448);
    g.write32(frame + 68, 0);
    g.cycles(10);
    co_await g.invoke(0x0031DDF0u, 0x00356AF4u, word(g.read32(menu + 84)), address(64));
    g.cycles(5);
    co_await call_method(g, word(g.read32(menu + 84)), 8, 12, 0x00356B08u);
    const std::uint64_t list = word(g.read32(menu + 8));
    const std::uint32_t head = g.read32(list + 16);
    g.cycles(4);
    const Result done = co_await g.invoke(0x00321C40u, 0x00356B18u, list, word(g.read32(menu + 84)), word(head));
    g.write8(menu + 108, 0);
    g.cycles(7);
    co_return done;
}

// --- Cursor de la pantalla de idiomas. Las filas visibles se guardan en una mascara de bits y la seleccion se cuenta
// sobre las visibles, asi que varias funciones buscan «cual es la fila de la n-esima visible».
struct RowSearch {
    std::uint32_t mask, wanted, limit;
    std::uint32_t shown = 0xFFFFFFFFu, row = 0;  // visibles vistas menos una, y fila que se mira
    // Mira una fila y devuelve si la busqueda termino (row = 0xFFFFFFFF si no estaba). `found` y `missing` son los
    // ciclos de salida, que cambian segun la posicion del bucle en el original.
    bool step(Guest &g, int found, int missing) {
        g.cycles(11);
        if (g.read8(mask + (row >> 3)) & (1u << (row & 7u))) {
            ++shown;
            g.cycles(1);
        }
        g.cycles(2);
        if (shown == wanted) {
            g.cycles(found);
            return true;
        }
        ++row;
        g.cycles(4);
        if (row >= limit) {
            row = 0xFFFFFFFFu;
            g.cycles(missing);
            return true;
        }
        return false;
    }
};
// Mascara de filas (+72) y de columnas (+76) con sus selecciones (+100 y +104).
RowSearch find_row(Guest &g, std::uint64_t menu) { return {g.read32(menu + 72), g.read32(g.read32(menu + 100)), 7}; }
RowSearch find_column(Guest &g, std::uint64_t menu) { return {g.read32(menu + 76), g.read32(g.read32(menu + 104)), 2}; }
// Sprite (384 bytes) de la fila: indice directo en la tabla de 0x47A320, o por columna y fila en la de 0x4071E0.
std::uint32_t row_sprite(Guest &g, std::uint64_t menu, std::uint32_t row) {
    return g.read32(menu + 92) + g.read16(0x0047A320u + (row & 0xFFFFu) * 2u) * 384u;
}
std::uint32_t cell_offset(Guest &g, std::uint32_t column, std::uint32_t row) {
    return g.read16(g.read32(0x004071E0u + (row & 0xFFFFu) * 4u) + (column & 0xFFFFu) * 2u) * 384u;
}

// FUN_00354530: como FUN_00355240 pero para dos columnas: avanza la fase y mueve con sinf la celda elegida.
Task bob_selected_cell(Guest &g) {
    constexpr Float kDegrees{0x41180000u}, kPi{0x40490FDBu}, kHalfTurn{0x43340000u}, kHeight{0x41000000u};
    constexpr std::uint32_t kFrameStep = 0x005116E4u, kSinf = 0x0011D110u;
    const std::uint64_t menu = g.arg(0);
    const Float step = g.div(g.mul(kPi, g.mul(kDegrees, g.read_float(kFrameStep))), kHalfTurn);
    const Float phase = g.add(g.read_float(menu + 68), step);
    g.write_float(menu + 68, phase);
    const Float limit = g.div(g.mul(kPi, g.read_float(g.c->r[gp].w[0] - 29812u)), kHalfTurn);
    const bool below = fp::key(phase.bits) < fp::key(limit.bits);
    fpu_compare(*g.c, below);
    g.cycles(28);
    if (!below) {
        g.write_float(menu + 68, g.sub(phase, limit));
        g.cycles(3);
        co_await g.loop(0x003545A0u);
    }
    g.cycles(2);
    const Result wave = co_await g.invoke(kSinf, 0x003545A8u, g.read_float(menu + 68));
    RowSearch column = find_column(g, menu);
    g.cycles(6);
    while (!column.step(g, 2, 2)) co_await g.loop(0x003545C0u);
    RowSearch row = find_row(g, menu);
    g.cycles(6);
    while (!row.step(g, 0, 1)) co_await g.loop(0x00354644u);
    const std::uint32_t offset = cell_offset(g, column.row, row.row);
    g.write_float(g.read32(menu + 92) + offset + 36u, g.mul_add(g.read_float(menu + 64), kHeight, wave.f0));
    const std::uint32_t item = g.read32(menu + 92) + offset;
    const std::uint32_t draw = g.read32(g.read32(item + 8) + 36);
    g.c->r[v1].d[0] = word(offset);
    g.cycles(28);
    const Result done = co_await g.invoke(draw, 0x00354714u, word(item), word((column.row & 0xFFFFu) * 2u), word(row.mask),
                                          word(column.row & 0xFFFFu), word(row.shown), word(row.row));
    g.cycles(5);
    co_return done;
}

// Mueve una seleccion {valor, minimo, maximo, da_la_vuelta}: paso 0 hacia atras, 1 hacia adelante.
void step_selection(Guest &g, std::uint64_t menu, std::uint64_t direction, std::uint32_t field = 104) {
    g.cycles(2);
    if (direction == 0) {
        const std::uint32_t s = g.read32(menu + field);
        g.write32(s, g.read32(s) - 1u);
        const std::uint32_t low = g.read32(s + 4);
        g.cycles(9);
        if (static_cast<std::int32_t>(g.read32(s)) < static_cast<std::int32_t>(low)) {
            g.cycles(3);
            std::uint32_t value = low;
            if (g.read8(s + 12)) {
                value = g.read32(s + 8);
                g.cycles(1);
            }
            g.write32(s, value);
            g.cycles(1);
        }
    }
    g.cycles(3);
    if (direction == 1) {
        const std::uint32_t s = g.read32(menu + field);
        g.write32(s, g.read32(s) + 1u);
        const std::uint32_t high = g.read32(s + 8);
        g.cycles(9);
        if (static_cast<std::int32_t>(high) < static_cast<std::int32_t>(g.read32(s))) {
            g.cycles(3);
            std::uint32_t value = high;
            if (g.read8(s + 12)) {
                value = g.read32(s + 4);
                g.cycles(1);
            }
            g.write32(s, value);
            g.cycles(1);
        }
    }
}

// FUN_00354740: cambia de columna (`direction` 0 o 1). Apaga la fila, repone la altura de la celda elegida, mueve la
// columna, enciende la fila otra vez y reinicia la animacion desde la celda nueva.
Task move_column(Guest &g) {
    const std::uint64_t menu = g.arg(0), direction = g.arg(1);
    RowSearch row = find_row(g, menu);
    g.cycles(12);
    while (!row.step(g, 2, 2)) co_await g.loop(0x00354770u);
    std::uint32_t item = row_sprite(g, menu, row.row);
    std::uint32_t method = g.read32(g.read32(item + 8) + 44);
    g.cycles(14);
    co_await g.invoke(method, 0x00354814u, word(item), word(row.wanted), word(row.mask), word(row.shown), word(row.row));

    RowSearch column = find_column(g, menu);
    g.cycles(6);
    while (!column.step(g, 2, 2)) co_await g.loop(0x0035482Cu);
    RowSearch current = find_row(g, menu);
    g.cycles(6);
    while (!current.step(g, 2, 2)) co_await g.loop(0x003548B0u);
    std::uint32_t offset = cell_offset(g, column.row, current.row);
    g.write32(g.read32(menu + 92) + offset + 36u, g.read32(menu + 64));
    item = g.read32(menu + 92) + offset;
    method = g.read32(g.read32(item + 8) + 36);
    g.cycles(22);
    co_await g.invoke(method, 0x00354974u, word(item), word((current.row & 0xFFFFu) * 4u), word(current.mask),
                      word(column.row & 0xFFFFu), word(current.shown), word(current.row));

    step_selection(g, menu, direction);

    row = find_row(g, menu);
    g.cycles(6);
    while (!row.step(g, 2, 2)) co_await g.loop(0x00354A10u);
    item = row_sprite(g, menu, row.row);
    method = g.read32(g.read32(item + 8) + 40);
    g.cycles(14);
    co_await g.invoke(method, 0x00354AB4u, word(item), word(row.wanted), word(row.mask), word(row.shown), word(row.row));

    column = find_column(g, menu);
    g.cycles(6);
    while (!column.step(g, 2, 2)) co_await g.loop(0x00354ACCu);
    current = find_row(g, menu);
    g.cycles(6);
    while (!current.step(g, 0, 1)) co_await g.loop(0x00354B50u);
    offset = cell_offset(g, column.row, current.row);
    item = g.read32(menu + 92) + offset;
    const std::uint32_t height = g.read32(item + 36);
    g.write32(menu + 64, height);
    g.write32(menu + 68, 0);
    g.c->f[0] = height;
    g.c->r[v1].d[0] = word(item);
    g.cycles(23);
    co_return g.c->r[v0].d[0];
}

// FUN_00354C10: reparte las columnas de la fila elegida a lo ancho de la pantalla, deja la seleccion de columna en la
// primera (rango 0..visibles-1), enciende la fila y reinicia la animacion desde la celda elegida.
Task arrange_columns(Guest &g) {
    const std::uint64_t menu = g.arg(0);
    RowSearch row = find_row(g, menu);
    g.cycles(16);
    while (!row.step(g, 2, 2)) co_await g.loop(0x00354C50u);
    std::uint32_t item = row_sprite(g, menu, row.row);
    std::uint32_t method = g.read32(g.read32(item + 8) + 44);
    g.cycles(14);
    co_await g.invoke(method, 0x00354CF4u, word(item), word(row.wanted), word(row.mask), word(row.shown), word(row.row));

    const Float label = Guest::from_int(g.read16(g.read32(menu + 88) + 950));
    const Float left = g.add(Float{0x42000000u}, g.add(Float{0x41400000u}, label));  // 32 + (12 + ancho)
    const std::uint32_t columns = g.read32(menu + 76);
    std::uint32_t visible = 0, column = 0, bits = 0;
    g.cycles(17);
    for (;;) {
        bits = g.read8(columns + (column >> 3));
        g.cycles(11);
        if (bits & (1u << (column & 7u))) {
            ++visible;
            g.cycles(1);
        }
        ++column;
        g.cycles(4);
        if (column >= 2) break;
        co_await g.loop(0x00354D54u);
    }
    g.cycles(2);
    const Result screen = co_await g.invoke(0x00352690u, 0x00354DB0u, word(bits), word(columns), 2);
    const Float used = g.add(Float{0x42000000u}, g.add(Float{0x42000000u}, left));
    const Float count = Guest::from_int(visible);
    const Float spacing = g.div(g.sub(screen.f0, used), count);
    std::uint32_t placed = 0;
    g.cycles(11);
    for (column = 0;;) {
        item = g.read32(menu + 92) + column * 384u;
        method = g.read32(g.read32(item + 8) + 44);
        g.cycles(6);
        co_await g.invoke(method, 0x00354DF4u, word(item));
        const bool shown = g.read8(g.read32(menu + 76) + (column >> 3)) & (1u << (column & 7u));
        g.c->r[a2].d[0] = 1;  // queda puesto para la proxima llamada
        g.cycles(13);
        if (shown) {
            RowSearch current = find_row(g, menu);
            g.cycles(5);
            while (!current.step(g, 2, 2)) co_await g.loop(0x00354E50u);
            const Float width = Guest::from_int(g.read16(g.read32(menu + 88) + 54));
            const std::uint32_t offset = cell_offset(g, column, current.row);
            const Float order = Guest::from_int(placed);
            const Float slack = g.sub(spacing, width);
            const Float x = g.sum_of_products(left, spacing, order, Float{0x3F000000u}, slack);  // centrada en su hueco
            g.write_float(g.read32(menu + 92) + offset + 36u, x);
            item = g.read32(menu + 92) + offset;
            method = g.read32(g.read32(item + 8) + 36);
            g.cycles(38);
            ++placed;
            co_await g.invoke(method, 0x00354F70u, word(item), word(0x3F000000u), 1, word(current.shown), word(current.row));
            item = g.read32(menu + 92) + offset;
            method = g.read32(g.read32(item + 8) + 40);
            g.cycles(6);
            co_await g.invoke(method, 0x00354F88u, word(item));
        }
        ++column;
        g.cycles(4);
        if (column >= 2) break;
        co_await g.loop(0x00354DDCu);
    }
    visible = 0;
    g.cycles(4);
    for (column = 0;;) {
        g.cycles(11);
        if (g.read8(g.read32(menu + 76) + (column >> 3)) & (1u << (column & 7u))) {
            ++visible;
            g.cycles(1);
        }
        ++column;
        g.cycles(4);
        if (column >= 2) break;
        co_await g.loop(0x00354FA8u);
    }
    const std::uint32_t selection = g.read32(menu + 104);
    g.write32(selection + 4, 0);
    g.write32(selection + 8, visible - 1u);
    g.write32(selection, 0);
    row = find_row(g, menu);
    g.cycles(11);
    while (!row.step(g, 2, 2)) co_await g.loop(0x00355028u);
    item = row_sprite(g, menu, row.row);
    method = g.read32(g.read32(item + 8) + 40);
    g.cycles(14);
    co_await g.invoke(method, 0x003550CCu, word(item), word(row.wanted), word(row.mask), word(row.shown), word(row.row));

    RowSearch chosen = find_column(g, menu);
    g.cycles(6);
    while (!chosen.step(g, 2, 2)) co_await g.loop(0x003550E4u);
    RowSearch current = find_row(g, menu);
    g.cycles(6);
    while (!current.step(g, 0, 1)) co_await g.loop(0x00355168u);
    item = g.read32(menu + 92) + cell_offset(g, chosen.row, current.row);
    const std::uint32_t height = g.read32(item + 36);
    g.write32(menu + 64, height);
    g.write32(menu + 68, 0);
    g.c->f[0] = height;
    g.c->r[v1].d[0] = word(item);
    g.cycles(28);
    co_return g.c->r[v0].d[0];
}

// FUN_00353E70: un fotograma de la pantalla de idiomas. El estado (+0) avanza asi:
//   0 crea los recursos (FUN_00355C80) -> 10 espera la entrada -> 20 elegir idioma de textos -> 100 -> 101 -> 1000
//   30/31 y 40/41 cambian entre la lista de idiomas y la de voces (32), animando los 29 sprites.
// «Latino» no necesita nada aca: la fila elegida va a SetLanguage (FUN_002B5720) y su reemplazo (set_language) es el
// que trata la fila nueva; la fila extra la enciende arrange_language_rows (FUN_00355780).
Task language_screen_frame(Guest &g) {
    constexpr std::uint32_t kPadRepeat = 0x0013B120u, kPadPressed = 0x0013B180u, kPadOf = 0x00135C90u;
    constexpr std::uint32_t kSetLanguage = 0x002B5720u, kSetVoice = 0x002B5730u, kSystem = 0x001363C0u;
    constexpr std::uint32_t kPlaySound = 0x001CC8C0u, kAnimationDone = 0x0013EE30u;
    constexpr std::uint32_t kSprites = 29, kLeft = 16, kRight = 64, kBack = 0x2000, kConfirm = 0x4000;
    const std::uint64_t screen = g.arg(0);
    auto set_v1 = [&](std::uint32_t v) { g.c->r[v1].d[0] = word(v); };
    auto set_state = [&](std::uint32_t value, int cycles) {
        g.write16(screen, value);
        set_v1(value);
        g.cycles(cycles);
    };

    g.cycles(10);
    std::uint64_t pad = co_await g.invoke(kPadOf, 0x00353E98u);
    g.cycles(3);
    const std::uint32_t repeat = static_cast<std::uint32_t>(co_await g.invoke(kPadRepeat, 0x00353EA4u, pad, -1)) & 0xFFFFu;
    g.cycles(2);
    pad = co_await g.invoke(kPadOf, 0x00353EACu);
    g.cycles(3);
    const std::uint32_t pressed = static_cast<std::uint32_t>(co_await g.invoke(kPadPressed, 0x00353EB8u, pad, -1)) & 0xFFFFu;
    const std::uint64_t effect = word(g.read32(screen + 108));
    g.c->r[a0].d[0] = effect;
    g.cycles(3);
    std::uint32_t state;
    if (effect) {
        g.cycles(3);
        co_await g.invoke(0x00188AC0u, 0x00353ED0u, effect, g.read_float(0x00511710u));
        state = g.read16(screen);
        g.cycles(2);
    } else {
        state = g.read16(screen);
        g.cycles(1);
    }
    g.c->r[a0].d[0] = state;

    // Seleccion del estado: comparaciones en este orden.
    constexpr std::uint32_t kOrder[] = {1000, 101, 100, 41, 40, 32, 31, 30, 20, 10};
    bool known = false;
    for (const std::uint32_t value : kOrder) {
        set_v1(value);
        g.cycles(3);
        if (state == value) {
            known = true;
            break;
        }
    }
    if (!known) {
        g.cycles(2);
        known = state == 0;
        if (!known) g.cycles(2);
    }

    bool store = true;  // casi todos los caminos terminan pasando por 0x3543E0
    bool from_31 = false;
    if (!known) {
        co_await g.loop(0x003543E0u);
    } else if (state == 0) {
        co_await g.loop(0x00353ED8u);
        g.cycles(2);
        co_await g.invoke(0x00355C80u, 0x00353EE0u, screen);
        set_state(10, 3);
    } else if (state == 10) {
        co_await g.loop(0x00353EECu);
        g.cycles(2);
        const std::uint64_t ready = co_await g.invoke(0x00188A10u, 0x00353EF4u, word(g.read32(screen + 108)));
        g.cycles(2);
        if (!ready) {
            store = false;
        } else {
            const std::uint64_t object = word(g.read32(screen + 108));
            g.cycles(5);
            co_await call_method(g, object, 388, 12, 0x00353F10u);
            set_state(20, 3);
        }
    } else if (state == 20) {
        co_await g.loop(0x00353F1Cu);
        set_v1(repeat);
        g.cycles(4);
        if (repeat & kLeft) {
            g.cycles(3);
            co_await g.invoke(0x003553A0u, 0x00354480u, screen, 0);
            g.cycles(2);
            co_await g.loop(0x00353F44u);
        } else {
            g.cycles(3);
            if (repeat & kRight) {
                g.cycles(3);
                co_await g.invoke(0x003553A0u, 0x00353F44u, screen, 1);
            }
        }
        g.cycles(2);
        co_await g.invoke(0x00355240u, 0x00353F4Cu, screen);
        set_v1(pressed & kConfirm);
        g.cycles(4);
        if (!(pressed & kConfirm)) {
            store = false;
        } else {
            g.cycles(2);
            co_await g.invoke(kSystem, 0x00353F64u);
            g.cycles(2);
            const std::uint64_t system = co_await g.invoke(kSystem, 0x00353F6Cu);
            g.cycles(5);
            co_await g.invoke(kPlaySound, 0x00353F80u, word(g.read32(system + 16)), 2, 127, 64);
            RowSearch row = find_row(g, screen);
            g.cycles(6);
            while (!row.step(g, 2, 2)) co_await g.loop(0x00353F98u);
            g.cycles(2);
            co_await g.invoke(kSetLanguage, 0x0035400Cu, word(row.row & 0xFFFFu), word(row.wanted), word(row.mask),
                              word(row.shown), word(row.row));
            set_state(100, 3);
        }
    } else if (state == 30 || state == 40) {  // apaga lo que haya terminado de animarse y pasa al estado siguiente
        const std::uint32_t top = state == 30 ? 0x00354020u : 0x003541E0u, after = state == 30 ? 0x00354030u : 0x003541F0u;
        const std::uint32_t hidden = state == 30 ? 0x003544A0u : 0x003544E0u, next = state == 30 ? 0x00354040u : 0x00354200u;
        co_await g.loop(state == 30 ? 0x00354018u : 0x003541D8u);
        g.cycles(2);
        for (std::uint32_t i = 0;;) {
            g.cycles(4);
            const std::uint64_t done = co_await g.invoke(kAnimationDone, after, word(g.read32(g.read32(screen + 92) + i * 384 + 12)));
            set_v1(1);
            g.cycles(3);
            if (done == 1) {
                const std::uint64_t item = word(g.read32(screen + 92) + i * 384);
                g.cycles(6);
                co_await call_method(g, item, 8, 44, hidden);
                g.cycles(2);
                co_await g.loop(next);
            } else {
                g.cycles(1);
            }
            ++i;
            set_v1(i < kSprites);
            g.cycles(4);
            if (i >= kSprites) break;
            co_await g.loop(top);
        }
        set_state((g.read16(screen) + 1u) & 0xFFFFu, 4);
    } else if (state == 31 || state == 41 || state == 1000) {  // espera que terminen los 29 sprites
        const std::uint32_t entry = state == 31 ? 0x00354060u : state == 41 ? 0x00354220u : 0x0035433Cu;
        const std::uint32_t top = state == 31 ? 0x0035406Cu : state == 41 ? 0x0035422Cu : 0x00354348u;
        const std::uint32_t after = state == 31 ? 0x00354088u : state == 41 ? 0x00354248u : 0x00354364u;
        co_await g.loop(entry);
        bool all = true;
        g.cycles(3);
        for (std::uint32_t i = 0;;) {
            const std::uint64_t sprite = word(g.read32(g.read32(screen + 92) + i * 384 + 12));
            g.cycles(7);
            const std::uint64_t idle = co_await call_method(g, sprite, 16, 24, after);
            g.cycles(2);
            if (!idle) {
                all = false;
                g.cycles(state == 1000 ? 1 : 2);
            }
            ++i;
            set_v1(i < kSprites);
            g.cycles(4);
            if (i >= kSprites) break;
            co_await g.loop(top);
        }
        g.cycles(2);
        if (!all) {
            store = false;
        } else if (state == 31) {
            g.cycles(2);
            co_await g.invoke(0x00354C10u, 0x003540B8u, screen);
            g.write16(screen, g.read16(screen) + 1u);
            g.cycles(3);
            state = 32;  // sigue de largo en el codigo de las voces
            from_31 = true;
        } else if (state == 41) {
            g.cycles(3);
            co_await g.invoke(0x00355780u, 0x0035427Cu, screen, 0);
            set_state(20, 3);
        } else {
            const std::uint64_t cursor = word(g.read32(g.read32(screen + 96) + 12));
            g.cycles(6);
            store = co_await call_method(g, cursor, 16, 24, 0x003543A0u) != 0;
            g.cycles(2);
            if (store) {
                const std::uint64_t fade = word(g.read32(g.read32(screen + 108) + 76));
                g.cycles(6);
                store = co_await call_method(g, fade, 16, 24, 0x003543C0u) != 0;
                g.cycles(2);
            }
            if (store) {
                g.cycles(2);
                co_await g.invoke(0x00356340u, 0x003543D0u, screen);
                g.cycles(2);
                co_await g.invoke(0x00136940u, 0x003543D8u, screen);
                set_state(0xFFFFu, 2);
            }
        }
    } else if (state == 100) {
        co_await g.loop(0x00354288u);
        g.cycles(2);
        const std::uint64_t system = co_await g.invoke(kSystem, 0x00354290u);
        std::uint32_t camera = g.read32(system + 8);
        g.cycles(3);
        if (camera) {
            camera += 672u;
            g.cycles(1);
        }
        const Float time = g.read_float(0x004654D0u);
        g.cycles(4);
        co_await g.invoke(0x00188F20u, 0x003542B0u, word(g.read32(screen + 108)), word(camera), time);
        set_state((g.read16(screen) + 1u) & 0xFFFFu, 4);
    } else if (state == 101) {
        co_await g.loop(0x003542C0u);
        g.cycles(2);
        const std::uint64_t ready = co_await g.invoke(0x00188A10u, 0x003542C8u, word(g.read32(screen + 108)));
        g.cycles(2);
        if (!ready) {
            store = false;
        } else {
            g.cycles(2);
            for (std::uint32_t i = 0;;) {
                g.cycles(4);
                const std::uint64_t done =
                    co_await g.invoke(kAnimationDone, 0x003542E8u, word(g.read32(g.read32(screen + 92) + i * 384 + 12)));
                set_v1(1);
                g.cycles(3);
                if (done == 1) {
                    const std::uint64_t item = word(g.read32(screen + 92) + i * 384);
                    g.cycles(6);
                    co_await call_method(g, item, 8, 44, 0x00354500u);
                    g.cycles(2);
                    co_await g.loop(0x003542F8u);
                } else {
                    g.cycles(1);
                }
                ++i;
                g.cycles(4);
                if (i >= kSprites) break;
                co_await g.loop(0x003542D8u);
            }
            const std::uint64_t cursor = word(g.read32(screen + 96));
            g.cycles(5);
            co_await call_method(g, cursor, 8, 44, 0x0035431Cu);
            const std::uint64_t object = word(g.read32(screen + 108));
            g.cycles(5);
            co_await call_method(g, object, 388, 12, 0x00354330u);
            set_state(1000, 3);
        }
    }
    if (state == 32) {  // lista de voces (se llega por la seleccion o de largo desde el estado 31)
        if (!from_31) co_await g.loop(0x003540C4u);
        set_v1(repeat);
        g.cycles(4);
        if (repeat & kLeft) {
            g.cycles(3);
            co_await g.invoke(0x00354740u, 0x003544B4u, screen, 0);
            g.cycles(2);
            co_await g.loop(0x003540ECu);
        } else {
            g.cycles(3);
            if (repeat & kRight) {
                g.cycles(3);
                co_await g.invoke(0x00354740u, 0x003540ECu, screen, 1);
            }
        }
        g.cycles(2);
        co_await g.invoke(0x00354530u, 0x003540F4u, screen);
        g.c->r[a0].d[0] = pressed;  // queda puesto para la llamada siguiente
        set_v1(pressed & kBack);
        g.cycles(4);
        if (pressed & kBack) {
            set_state(40, 3);
            co_await g.loop(0x003543E0u);
        } else {
            set_v1(pressed & kConfirm);
            g.cycles(3);
            if (!(pressed & kConfirm)) {
                store = false;
            } else {
                g.cycles(2);
                co_await g.invoke(kSystem, 0x00354118u);
                g.cycles(2);
                const std::uint64_t system = co_await g.invoke(kSystem, 0x00354120u);
                g.cycles(5);
                co_await g.invoke(kPlaySound, 0x00354134u, word(g.read32(system + 16)), 2, 127, 64);
                RowSearch column = find_column(g, screen);
                g.cycles(6);
                while (!column.step(g, 2, 1)) co_await g.loop(0x0035414Cu);
                const std::uint32_t voice = g.read16(0x0047A330u + column.row * 2u);
                g.cycles(6);
                co_await g.invoke(kSetVoice, 0x003541CCu, voice, word(column.wanted), word(column.mask), word(column.shown),
                                  word(column.row));
                set_state(100, 3);
            }
        }
    }
    if (store) g.cycles(2);
    g.cycles(9);
    co_return g.c->r[v0].d[0];
}

// --- Sub-lote 1B (2026-12-08, F-0126).
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0126, config/symbols/language.csv.
// Verificación: tools/re/override_check.py y corridas con PS2_OVERRIDES=1.

// FUN_003553A0: cambia de fila en la lista de idiomas (`direction` 0 sube, 1 baja). Repone la altura de la fila
// elegida, apaga su resaltado (sprite fila+7), mueve la seleccion y enciende la fila nueva.
Task move_row(Guest &g) {
    const std::uint64_t menu = g.arg(0), direction = g.arg(1);
    const std::uint32_t rest = g.read32(menu + 64);
    g.c->f[0] = rest;
    RowSearch row = find_row(g, menu);
    g.cycles(13);
    while (!row.step(g, 2, 2)) co_await g.loop(0x003553D4u);
    g.write32(g.read32(menu + 92) + row.row * 384u + 36u, rest);
    auto sprite = [&](std::uint32_t index) { return g.read32(menu + 92) + index * 384u; };
    auto method = [&](std::uint32_t item, std::uint32_t slot) { return g.read32(g.read32(item + 8) + slot); };

    row = find_row(g, menu);
    g.cycles(11);
    while (!row.step(g, 2, 2)) co_await g.loop(0x0035546Cu);
    std::uint32_t item = sprite(row.row), slot = method(item, 36);
    g.cycles(8);
    co_await g.invoke(slot, 0x003554F8u, word(item), word(row.wanted), word(row.mask), word(row.shown), word(row.row));

    row = find_row(g, menu);
    g.cycles(6);
    while (!row.step(g, 2, 2)) co_await g.loop(0x00355510u);
    item = sprite(row.row + 7u);
    slot = method(item, 44);
    g.cycles(9);
    co_await g.invoke(slot, 0x003555A0u, word(item), word(row.wanted), word(row.mask), word(row.shown), word(row.row));

    step_selection(g, menu, direction, 100);

    row = find_row(g, menu);
    g.cycles(6);
    while (!row.step(g, 2, 2)) co_await g.loop(0x0035563Cu);
    item = sprite(row.row + 7u);
    slot = method(item, 40);
    g.cycles(9);
    co_await g.invoke(slot, 0x003556CCu, word(item), word(row.wanted), word(row.mask), word(row.shown), word(row.row));

    row = find_row(g, menu);
    g.cycles(6);
    while (!row.step(g, 0, 1)) co_await g.loop(0x003556E4u);
    item = sprite(row.row);
    const std::uint32_t height = g.read32(item + 36);
    g.write32(menu + 64, height);
    g.write32(menu + 68, 0);
    g.c->f[0] = height;
    g.c->r[v1].d[0] = word(item);
    g.cycles(13);
    co_return g.c->r[v0].d[0];
}

// FUN_00355C80: crea todo lo que usa la pantalla de idiomas: mascaras de 7 filas y 2 columnas (+72, +76), las dos
// selecciones (+100, +104), el fondo animado (+108), el cursor (+96), y carga la entrada 8289 del disco en 29
// texturas (+88) con sus 29 sprites (+92).
// «Latino» no tiene codigo propio aca: sus imagenes entran al leer el disco (ps2::latino) y la fila extra la enciende
// arrange_language_rows, que se llama al final.
Task create_language_assets(Guest &g) {
    constexpr std::uint32_t kNew = 0x00100590u, kNewArray = 0x00100480u, kConstructEach = 0x001022A0u;
    constexpr std::uint32_t kSprites = 29;
    const std::uint64_t screen = g.arg(0);
    g.cycles(13);
    std::uint64_t made = co_await g.invoke(kNew, 0x00355CB4u, 1);
    g.cycles(2);
    if (made) {
        g.write8(made, 0);
        g.cycles(2);
        co_await g.loop(0x00355CBCu);
    }
    g.write32(screen + 72, static_cast<std::uint32_t>(made));
    g.write8(g.read32(screen + 72), 0);
    for (std::uint32_t bit = 0; bit < 7; ++bit) {
        const std::uint32_t mask = g.read32(screen + 72);
        g.write8(mask, g.read8(mask) | (1u << bit));
    }
    g.cycles(33);
    made = co_await g.invoke(kNew, 0x00355D40u, 1);
    g.cycles(2);
    if (made) {
        g.write8(made, 0);
        g.cycles(2);
        co_await g.loop(0x00355D48u);
    }
    g.write32(screen + 76, static_cast<std::uint32_t>(made));
    g.write8(g.read32(screen + 76), 0);
    for (std::uint32_t bit = 0; bit < 2; ++bit) {
        const std::uint32_t mask = g.read32(screen + 76);
        g.write8(mask, g.read8(mask) | (1u << bit));
    }
    g.cycles(13);

    // Las dos selecciones: {valor 0, minimo 0, maximo 1, da la vuelta}.
    const std::uint32_t fields[] = {100, 104}, calls[] = {0x00355D7Cu, 0x00355D9Cu}, joins[] = {0x00355D84u, 0x00355DA4u};
    made = co_await g.invoke(kNew, calls[0], 16);
    for (int i = 0; i < 2; ++i) {
        g.cycles(2);
        if (made) {
            g.write32(made + 4, 0);
            g.write32(made + 8, 1);
            g.write32(made, 0);
            g.write8(made + 12, 0);
            g.cycles(6);
            co_await g.loop(joins[i]);
        }
        g.write32(screen + fields[i], static_cast<std::uint32_t>(made));
        g.write8(g.read32(screen + fields[i]) + 12, 1);
        g.cycles(6);
        if (i == 0) made = co_await g.invoke(kNew, calls[1], 16);
    }

    std::uint64_t background = co_await g.invoke(kNew, 0x00355DBCu, 400);
    g.cycles(2);
    if (background) {
        g.write32(background + 388, 0x004BD310u);
        for (std::uint32_t offset = 16; offset <= 60; offset += 4)  // identidad de 3x4 a partir de +16
            g.write32(background + offset, offset == 28 || offset == 44 || offset == 60 ? 0x3F800000u : 0u);
        g.cycles(19);
        co_await g.invoke(0x0014AD90u, 0x0035629Cu, word(static_cast<std::uint32_t>(background) + 64u), 1);
        for (std::uint32_t offset = 368; offset <= 380; offset += 4) g.write32(background + offset, 0);
        g.write8(background + 384, 0);
        g.cycles(6);
        co_await g.loop(0x00355DC4u);
    }
    g.write32(screen + 108, static_cast<std::uint32_t>(background));
    g.cycles(3);
    co_await g.invoke(0x00189070u, 0x00355DD0u, word(g.read32(screen + 108)));
    g.cycles(2);
    const std::uint64_t system = co_await g.invoke(0x001363C0u, 0x00355DD8u);
    std::uint32_t camera = g.read32(system + 8);
    g.cycles(3);
    if (camera) {
        camera += 672u;
        g.cycles(2);
    }
    const Float time = g.read_float(0x004654D0u);
    g.cycles(4);
    co_await g.invoke(0x00189000u, 0x003562C4u, word(g.read32(screen + 108)), word(camera), time);

    g.cycles(2);
    const std::uint64_t cursor = co_await g.invoke(kNew, 0x003562CCu, 304);
    g.cycles(2);
    if (cursor) {
        g.cycles(2);
        co_await g.loop(0x00355DF0u);
        g.cycles(2);
        co_await g.invoke(0x0014AD90u, 0x00355DF8u, cursor, 1);
    } else {
        co_await g.loop(0x00355DF8u);
    }
    g.write32(screen + 96, static_cast<std::uint32_t>(cursor));
    auto cursor_now = [&] { return g.read32(screen + 96); };
    g.cycles(6);
    co_await call_method(g, word(cursor_now()), 8, 20, 0x00355E10u);
    g.write32(cursor_now() + 32, 0);
    g.write32(cursor_now() + 36, 0);
    g.cycles(7);
    co_await g.invoke(0x0014C5F0u, 0x00355E2Cu, word(cursor_now()), Float{0});
    // Color del cursor (+256): cuatro componentes.
    g.cycles(5);
    co_await g.invoke(0x0015F040u, 0x00355E40u, word(cursor_now() + 256u), Float{0x3F000000u});
    g.cycles(6);
    co_await g.invoke(0x0015F030u, 0x00355E58u, word(cursor_now() + 256u), Float{0x3EF0A3D7u});
    g.cycles(6);
    co_await g.invoke(0x0015F020u, 0x00355E70u, word(cursor_now() + 256u), Float{0x3EF0A3D7u});
    g.cycles(5);
    co_await g.invoke(0x0015F010u, 0x00355E84u, word(cursor_now() + 256u), Float{0x3F800000u});
    g.cycles(2);
    const Result width = co_await g.invoke(0x003526A0u, 0x00355E8Cu);
    g.write_float(cursor_now() + 240, width.f0);
    g.cycles(3);
    const Result height = co_await g.invoke(0x00352690u, 0x00355E98u);
    g.write_float(cursor_now() + 244, height.f0);
    g.cycles(4);
    co_await g.invoke(0x0014C6E0u, 0x00355EA8u, word(cursor_now()));
    g.cycles(5);
    co_await call_method(g, word(cursor_now()), 8, 36, 0x00355EBCu);
    g.cycles(5);
    co_await call_method(g, word(cursor_now()), 8, 40, 0x00355ED0u);

    g.cycles(2);
    const std::uint64_t surface = co_await g.invoke(kNew, 0x00355ED8u, 16);
    g.cycles(2);
    if (surface) {
        g.cycles(2);
        co_await g.invoke(0x0014D940u, 0x00355EE8u, surface);
    }
    g.write32(screen + 84, static_cast<std::uint32_t>(surface));
    g.cycles(7);
    co_await g.invoke(0x0014D7B0u, 0x00355F04u, word(g.read32(screen + 84)), 352, 64, 0, 1);

    g.cycles(2);
    const std::uint64_t file = co_await g.invoke(kNew, 0x00355F0Cu, 36);
    g.cycles(2);
    if (file) {
        g.cycles(2);
        co_await g.invoke(0x00154D40u, 0x003562E4u, file);
        g.write32(file + 16, 0x004BA650u);
        g.write32(file + 20, 0);
        g.write32(file + 24, 0);
        g.write32(file + 28, 0);
        g.write16(file + 32, 0);
        g.write16(file + 34, 0);
        g.cycles(9);
        co_await g.loop(0x00355F14u);
    }
    auto file_method = [&](std::uint32_t slot) { return g.read32(g.read32(file + 16) + slot); };
    std::uint32_t method = file_method(12);
    g.cycles(5);
    co_await g.invoke(method, 0x00355F28u, file, 8289);
    method = file_method(32);
    g.cycles(4);
    const std::uint64_t size = co_await g.invoke(method, 0x00355F38u, file);
    g.cycles(2);
    const std::uint64_t buffer = co_await g.invoke(kNewArray, 0x00355F40u, size);
    g.write32(screen + 80, static_cast<std::uint32_t>(buffer));
    method = file_method(20);
    g.cycles(8);
    co_await g.invoke(method, 0x00355F60u, file, word(g.read32(screen + 80)), 0, 0);
    for (;;) {  // espera la lectura
        method = file_method(24);
        g.cycles(4);
        const std::uint64_t busy = co_await g.invoke(method, 0x00355F70u, file);
        g.cycles(3);
        if (!busy) break;
        co_await g.loop(0x00355F60u);
    }
    g.cycles(3);
    co_await g.invoke(0x00153FE0u, 0x00355F88u, file, 0);

    g.cycles(2);
    std::uint64_t textures = co_await g.invoke(kNewArray, 0x00355F90u, 1872);
    g.cycles(2);
    if (textures) {
        g.cycles(8);
        textures = co_await g.invoke(kConstructEach, 0x00355FB8u, textures, 0x0014D5C0, 0x0014D560, 64, 29);
        g.cycles(1);
    }
    g.write32(screen + 88, static_cast<std::uint32_t>(textures));
    g.cycles(3);
    std::uint64_t sprites = co_await g.invoke(kNewArray, 0x00355FC8u, 11152);
    g.cycles(2);
    if (sprites) {
        g.cycles(8);
        sprites = co_await g.invoke(kConstructEach, 0x00355FF0u, sprites, 0x0014C240, 0x0014C0B0, 384, 29);
        g.cycles(1);
    }
    g.write32(screen + 92, static_cast<std::uint32_t>(sprites));
    g.cycles(5);

    for (std::uint32_t i = 0;;) {
        auto sprite = [&] { return g.read32(screen + 92) + i * 384u; };
        const std::uint32_t offsets = g.read32(file + 20), texture = g.read32(screen + 88) + i * 64u;
        const std::uint32_t data = g.read32(file + 24), surface_now = g.read32(screen + 84);
        const std::uint32_t start = data + g.read32(offsets + i * 4u);
        g.cycles(11);
        co_await g.invoke(0x0014CFD0u, 0x00356034u, word(texture), word(start), word(surface_now), word(i), 0);
        g.cycles(6);
        co_await call_method(g, word(sprite()), 8, 20, 0x0035604Cu);
        g.write32(sprite() + 160, g.read32(screen + 88) + i * 64u);
        const std::uint32_t source = g.read32(screen + 88) + i * 64u;
        const Float w = Guest::from_int(g.read16(source + 52)), h = Guest::from_int(g.read16(source + 54));
        g.cycles(21);  // 10 + 3 + 3 + 3 + 2
        const Result screen_width = co_await g.invoke(0x003526A0u, 0x003560D8u, word(source));
        const Float x = g.mul(Float{0x3F000000u}, g.sub(screen_width.f0, w));  // centrado
        g.write_float(sprite() + 32, x);
        g.write32(sprite() + 36, 0x40C00000u);  // y = 6
        g.cycles(16);
        co_await g.invoke(0x0014C5F0u, 0x00356118u, word(sprite()), word(0x3F000000u), Float{0x41200000u});
        g.cycles(6);
        co_await g.invoke(0x0015F010u, 0x00356130u, word(sprite() + 192u), Float{0x3F800000u});
        const Float right = g.sub(w, Float{0x3F800000u});
        g.write_float(sprite() + 164, w);
        const Float bottom = g.sub(h, Float{0x3F800000u});
        g.write_float(sprite() + 168, h);
        g.write32(sprite() + 172, 0);
        g.write32(sprite() + 176, 0);
        g.write_float(sprite() + 180, right);
        g.write_float(sprite() + 184, bottom);
        g.cycles(26);
        co_await g.invoke(0x0014C6E0u, 0x00356198u, word(sprite()));
        g.cycles(6);
        co_await call_method(g, word(sprite()), 8, 36, 0x003561B0u);
        g.cycles(6);
        co_await call_method(g, word(sprite()), 8, 44, 0x003561C8u);
        ++i;
        g.cycles(6);
        if (i >= kSprites) break;
        co_await g.loop(0x00356008u);
    }
    g.cycles(3);
    co_await g.invoke(0x00355780u, 0x003561ECu, screen, 0);
    g.cycles(2);
    if (file) {
        const std::uint32_t destroy = g.read32(g.read32(file + 16) + 8);
        g.cycles(5);
        co_await g.invoke(destroy, 0x00356208u, file, 1);
        g.cycles(2);
    } else {
        g.cycles(1);
    }
    g.cycles(10);
    co_return g.c->r[v0].d[0];
}

// FUN_00356F10: entrega a `owner` dos nodos nuevos de 20 bytes (uno colgado de +160 y otro de +152) y apaga +184.
Task open_child_menu(Guest &g) {
    constexpr std::uint32_t kAllocate = 0x003205E0u, kConstruct = 0x00322DF0u, kDeliver = 0x00321590u;
    const std::uint64_t owner = g.arg(0);
    const std::uint32_t frame = g.c->r[sp].w[0];
    const std::uint32_t back_1[] = {0x00356F38u, 0x00356F58u, 0x00356F9Cu}, back_2[] = {0x00356FA4u, 0x00356FC4u, 0x0035704Cu};
    g.cycles(10);
    for (int i = 0; i < 2; ++i) {
        const std::uint32_t *back = i ? back_2 : back_1;
        const std::uint64_t node = co_await g.invoke(kAllocate, back[0], 20);
        g.cycles(2);
        if (node) {
            g.write32(frame + (i ? 100 : 132), frame);
            const std::uint32_t linked = static_cast<std::uint32_t>(owner) + (i ? 152u : 160u);
            g.cycles(4);
            g.cycles(2);
            co_await g.invoke(kConstruct, back[1], node);
            g.write32(node, 0x004BD750u);
            g.write32(node + 4, 0);
            g.write32(node, 0x004CC5A0u);
            g.write32(node + 8, linked);
            g.write32(node + 12, 32);
            g.write32(node + 16, 0);
            g.write32(node, i ? 0x004CE620u : 0x004CE630u);
            g.cycles(i ? 15 : 14);
        }
        if (!i) {
            g.cycles(1);
            g.cycles(2);
        } else {
            g.cycles(3);
        }
        co_await g.invoke(kDeliver, back[2], owner, node);
        if (!i) g.cycles(2);
    }
    g.write8(owner + 184, 0);
    g.cycles(9);
    co_return g.c->r[v0].d[0];
}

// FUN_00356B40: espera a que el menu hijo (+176) quede quieto, le entrega a `owner` un nodo que lo cierra si todavia
// no se esta atenuando y, si su brillo (+95) llego a 0, abre el siguiente (FUN_00356F10). Devuelve 1 cuando +185 es 0.
Task advance_child_menu(Guest &g) {
    const std::uint64_t owner = g.arg(0);
    const std::uint32_t frame = g.c->r[sp].w[0];
    const std::uint64_t child = word(g.read32(owner + 176));
    g.cycles(10);
    bool usable = child != 0;
    if (usable) {
        usable = g.read8(owner + 184) != 0;
        g.cycles(3);
    }
    if (usable) {
        g.cycles(2);
        const std::uint64_t moving = co_await g.invoke(0x00315820u, 0x00356B7Cu, word(g.read32(child + 68)));
        g.cycles(2);
        bool wait = moving != 0;
        if (!wait) {
            wait = g.read8(child + 100) != 0;
            g.cycles(3);
            if (!wait) g.cycles(1);
        }
        if (wait) {
            g.cycles(2);
            co_await g.loop(0x00356B94u);
        }
        g.cycles(2);
        if (!wait) {
            const std::uint64_t shown = word(g.read32(g.read32(owner + 176) + 68));
            g.cycles(4);
            bool ended = false;
            if (shown) {
                g.cycles(2);
                ended = co_await g.invoke(0x00315890u, 0x00356BB4u, shown) != 0;
                g.cycles(2);
            }
            if (ended) {
                g.cycles(1);
            } else {
                g.cycles(2);
                co_await g.loop(0x00356BC0u);
            }
            g.cycles(2);
            if (ended) {
                const std::uint32_t fading = g.read8(g.read32(owner + 176) + 101);
                g.cycles(4);
                if (!fading) {
                    g.cycles(2);
                    const std::uint64_t node = co_await g.invoke(0x003205E0u, 0x00356BE0u, 20);
                    g.cycles(2);
                    if (node) {
                        g.write32(frame + 100, frame);
                        const std::uint32_t linked = static_cast<std::uint32_t>(owner) + 164u;
                        g.cycles(4);
                        g.cycles(2);
                        co_await g.invoke(0x00322DF0u, 0x00356C00u, node);
                        g.write32(node, 0x004BD750u);
                        g.write32(node + 4, 0);
                        g.write32(node, 0x004CC5A0u);
                        g.write32(node + 8, linked);
                        g.write32(node + 12, 32);
                        g.write32(node + 16, 0);
                        g.write32(node, 0x004CE610u);
                        g.cycles(14);
                    }
                    g.cycles(1);
                    g.cycles(2);
                    co_await g.invoke(0x00321590u, 0x00356C44u, owner, node);
                }
            }
        }
        const std::uint32_t level = g.read8(g.read32(owner + 176) + 95);
        g.cycles(4);
        if (!level) {
            g.cycles(2);
            co_await g.invoke(0x00356F10u, 0x00356C5Cu, owner);
        }
    }
    const std::uint64_t result = g.read8(owner + 185) ? 0u : 1u;
    g.cycles(12);
    co_return result;
}

// --- Lote 3 (2026-12-08, F-0129): 18 funciones de 0x315040-0x316040. Envuelven llamadas del rango de CRI.
// Por qué: reescritura a mano para poder leer y modificar el juego. Evidencia: F-0129, config/symbols/wrappers.csv.
// Verificación: tools/re/override_check.py; en las puertas de menu y combate solo corren 315100 y 315240.
constexpr std::uint32_t kStreamLock = 0x00314BE0u, kStreamUnlock = 0x00314BD0u, kStreamState = 0x00527370u;
constexpr std::uint32_t kInstance = 28952u;  // gp - 28952: el unico gestor creado

// FUN_00315040: llama FUN_002F6920 sobre +48 y, si el byte +60 es 0, tambien FUN_002F6B08. Devuelve 1.
Task start_stream(Guest &g) {
    const std::uint64_t self = g.arg(1);
    g.cycles(6);
    co_await g.invoke(0x002F6920u, 0x00315058u, word(g.read32(self + 48)), self);
    const std::uint32_t held = g.read8(self + 60);
    g.cycles(3);
    if (!held) {
        g.cycles(2);
        co_await g.invoke(0x002F6B08u, 0x00315074u, word(g.read32(self + 48)));
        g.cycles(2);
        co_await g.loop(0x00315064u);
    }
    g.cycles(6);
    co_return 1;
}

// FUN_00315100: crea el gestor global (208 bytes) si no existe y lo registra; devuelve si lo creo ahora.
Task create_manager(Guest &g) {
    const std::uint64_t owner = g.arg(0);
    const Float rate{g.c->f[12]};
    const std::uint32_t slot = g.c->r[gp].w[0] - kInstance;
    const std::uint32_t existing = g.read32(slot);
    g.cycles(9);
    if (existing) {
        g.cycles(8);
        co_return 0;
    }
    g.cycles(2);
    std::uint64_t made = co_await g.invoke(0x00100590u, 0x00315134u, 208);
    g.cycles(2);
    if (made) {
        g.cycles(5);
        made = co_await g.invoke(0x00315240u, 0x00315150u, made, owner, 4096, rate);
        g.cycles(1);
    }
    g.cycles(2);
    g.write32(slot, static_cast<std::uint32_t>(made));
    const std::uint64_t list = co_await g.invoke(0x00321730u, 0x0031515Cu);
    g.cycles(3);
    co_await g.invoke(0x00321620u, 0x00315168u, list, made);
    g.cycles(7);
    co_return 1;
}

// Las siete tablas de metodos del gestor.
void set_manager_tables(Guest &g, std::uint64_t self) {
    constexpr std::uint32_t kAt[] = {0, 84, 88, 144, 148, 152, 156};
    constexpr std::uint32_t kTable[] = {0x004CBD20u, 0x004CBD30u, 0x004CBD40u, 0x004CBD58u, 0x004CBD68u, 0x004CBD78u, 0x004CBD88u};
    for (int i = 0; i < 7; ++i) g.write32(self + kAt[i], kTable[i]);
}
// FUN_00315190: destruye el gestor.
Task destroy_manager(Guest &g) {
    const std::uint64_t self = g.arg(0), free = g.arg(1);
    g.cycles(7);
    if (self) {
        set_manager_tables(g, self);
        g.c->r[v1].d[0] = 0x004CBD78u;
        g.cycles(22);
        co_await g.invoke(0x002F2798u, 0x00315204u);
        g.cycles(3);
        co_await g.invoke(0x003217A0u, 0x00315210u, self, 0);
        g.cycles(4);
        if (static_cast<std::int16_t>(free) > 0) {
            g.cycles(2);
            co_await g.invoke(0x00100400u, 0x00315228u, self);
            g.cycles(1);
        }
    } else {
        g.cycles(1);
    }
    g.cycles(5);
    co_return self;
}

// FUN_00315240: constructor del gestor (base FUN_00321840 con 33 y `size`; +160 recibe la frecuencia (f12); +164 y +168 quedan en 1 y +172 en 0).
Task construct_manager(Guest &g) {
    const std::uint64_t self = g.arg(0), owner = g.arg(1), size = g.arg(2);
    const std::uint32_t rate = g.c->f[12];
    g.cycles(9);
    co_await g.invoke(0x00321840u, 0x00315264u, self, owner, 33, size);
    set_manager_tables(g, self);
    g.cycles(25);
    co_await g.invoke(0x00124DC0u, 0x003152C8u, word(static_cast<std::uint32_t>(self) + 160u), 0, 32);  // memset
    g.write32(self + 164, 1);
    g.write32(self + 160, rate);
    g.write32(self + 168, 1);
    g.write32(self + 172, 0);
    g.cycles(7);
    co_await g.invoke(0x002F23F8u, 0x003152E4u, word(static_cast<std::uint32_t>(self) + 160u));
    g.cycles(6);
    co_return self;
}

// FUN_00315300: llama al metodo +16 de cada uno de los +24 elementos de 128 bytes que empiezan en +16 (consume +24).
Task call_each_element(Guest &g) {
    const std::uint64_t self = g.arg(0), value = g.arg(1);
    std::uint32_t left = g.read32(self + 24);
    g.cycles(9);
    if (static_cast<std::int32_t>(left) > 0) {
        std::uint64_t element = word(g.read32(self + 16));
        g.write32(self + 24, left - 1u);
        g.cycles(4);
        for (;;) {
            const std::uint32_t method = g.read32(g.read32(element + 8) + 16);
            g.cycles(5);
            co_await g.invoke(method, 0x00315348u, element, value);
            left = g.read32(self + 24);
            element = word(static_cast<std::uint32_t>(element) + 128u);
            g.write32(self + 24, left - 1u);
            g.c->r[v1].d[0] = word(left - 1u);
            g.cycles(5);
            if (static_cast<std::int32_t>(left) <= 0) break;
            co_await g.loop(0x00315334u);
        }
        g.cycles(1);
    }
    g.cycles(6);
    co_return g.c->r[v0].d[0];
}

// FUN_00315540: destructor de la lista de elementos (+16, destruidos uno a uno con FUN_00327670).
Task destroy_element_list(Guest &g) {
    const std::uint64_t self = g.arg(0), free = g.arg(1);
    g.cycles(7);
    if (self) {
        const std::uint64_t elements = word(g.read32(self + 16));
        g.write32(self + 8, 0x004CBDB0u);
        g.cycles(5);
        if (elements) {
            g.cycles(3);
            co_await g.invoke(0x00101F90u, 0x0031557Cu, elements, 0x00327670);
            g.write32(self + 16, 0);
            g.write32(self + 20, 0);
            g.cycles(2);
        }
        g.cycles(3);
        co_await g.invoke(0x00323F50u, 0x00315590u, self, 0);
        g.cycles(4);
        if (static_cast<std::int16_t>(free) > 0) {
            g.cycles(2);
            co_await g.invoke(0x00100400u, 0x003155A8u, self);
            g.cycles(1);
        }
    } else {
        g.cycles(1);
    }
    g.cycles(5);
    co_return self;
}

// FUN_003155C0: constructor de esa lista sobre la textura `source` (+12).
Task construct_element_list(Guest &g) {
    const std::uint64_t self = g.arg(0), source = g.arg(1);
    g.cycles(7);
    co_await g.invoke(0x00323FA0u, 0x003155DCu);
    g.write32(self + 12, static_cast<std::uint32_t>(source));
    g.write32(self + 16, 0);
    g.write32(self + 8, 0x004CBDB0u);
    g.write32(self + 20, 0);
    g.write32(self + 24, 0);
    g.cycles(13);
    co_return self;
}

// FUN_00315610: si la primera palabra de `item` no es 0, llama FUN_002F1AD8 sobre +48.
Task draw_if_present(Guest &g) {
    const std::uint32_t present = g.read32(g.arg(1));
    g.c->r[v1].d[0] = word(present);
    g.cycles(5);
    if (present) {
        g.cycles(2);
        co_await g.invoke(0x002F1AD8u, 0x00315634u, word(g.read32(g.arg(0) + 48)));
        g.cycles(2);
        co_await g.loop(0x00315624u);
    }
    g.cycles(4);
    co_return g.c->r[v0].d[0];
}

// FUN_00315820: pregunta el estado del objeto de +48 (metodo +32); en 1 o 2 devuelve si FUN_002F2E08 dio 0 (comparacion sin signo: un negativo da 0),
// en cualquier otro devuelve 0.
Task is_stream_idle(Guest &g) {
    const std::uint64_t self = g.arg(0);
    const std::uint64_t stream = word(g.read32(self + 48));
    const std::uint32_t method = g.read32(g.read32(stream) + 32);
    g.cycles(9);
    const std::uint64_t state = co_await g.invoke(method, 0x00315844u, stream);
    g.c->r[v1].d[0] = 1;
    g.cycles(3);
    if (state != 2) {
        g.cycles(2);
        if (state != 1) {
            g.cycles(6);
            co_return 0;
        }
    }
    g.cycles(2);
    const std::uint64_t pending_count = co_await g.invoke(0x002F2E08u, 0x00315868u, word(g.read32(self + 48)));
    g.cycles(7);
    co_return pending_count == 0 ? 1u : 0u;
}

// FUN_003158A0: si hay gestor y el estado del objeto es 1 a 4, le entrega un nodo de 20 bytes ligado a `self` y cuenta
// un pedido pendiente en +56.
Task queue_stream_request(Guest &g) {
    const std::uint64_t self = g.arg(0);
    const std::uint32_t manager = g.read32(g.c->r[gp].w[0] - kInstance);
    g.cycles(9);
    if (!manager) {
        g.cycles(7);
        co_return g.c->r[v0].d[0];
    }
    const std::uint64_t stream = word(g.read32(self + 48));
    const std::uint32_t method = g.read32(g.read32(stream) + 32);
    g.cycles(5);
    const std::uint64_t state = co_await g.invoke(method, 0x003158D8u, stream);
    auto set_v1 = [&](std::uint32_t v) { g.c->r[v1].d[0] = v; };
    set_v1(4);
    g.c->r[a0].d[0] = 20;
    g.cycles(3);
    if (state != 4) {
        set_v1(2);
        g.cycles(3);
        if (state != 3) {
            g.cycles(2);
            if (state != 2) {
                set_v1(1);
                g.cycles(3);
                if (state != 1) {
                    g.cycles(2);
                    if (state == 0) {
                        g.cycles(7);
                    } else {
                        g.cycles(2);
                        g.cycles(6);
                    }
                    co_return state;
                }
            }
        }
        g.cycles(1);
    }
    g.cycles(2);
    const std::uint64_t node = co_await g.invoke(0x003205E0u, 0x00315920u, 20);
    g.cycles(2);
    if (node) {
        const std::uint32_t linked = manager + 148u;
        g.cycles(3);
        g.cycles(2);
        co_await g.invoke(0x00322DF0u, 0x0031593Cu, node);
        g.write32(node, 0x004BD750u);
        g.write32(node + 4, 0);
        g.write32(node, 0x004CC5A0u);
        g.write32(node + 8, linked);
        g.write32(node + 12, 32);
        g.write32(node + 16, static_cast<std::uint32_t>(self));
        g.write32(node, 0x004CBE10u);
        g.write32(self + 56, g.read32(self + 56) + 1u);
        g.cycles(17);
    }
    g.cycles(3);
    const Result done = co_await g.invoke(0x00321590u, 0x0031598Cu, word(manager), node);
    g.cycles(7);
    co_return done;
}

// FUN_00315AC0: pausa (`paused` distinto de 0) o reanuda segun el estado: en 0 aplica y guarda +60; en 1 o 2 solo reanuda.
Task set_stream_pause(Guest &g) {
    const std::uint64_t self = g.arg(0), paused = g.arg(1);
    const std::uint64_t stream = word(g.read32(self + 48));
    const std::uint32_t method = g.read32(g.read32(stream) + 32);
    g.cycles(10);
    const std::uint64_t state = co_await g.invoke(method, 0x00315AE8u, stream);
    g.c->r[v1].d[0] = 3;
    g.cycles(3);
    if (state != 4) {
        g.cycles(2);
        if (state != 3) {
            g.c->r[v1].d[0] = 1;
            g.cycles(3);
            bool resume_only = state == 2;
            if (!resume_only) {
                g.cycles(2);
                resume_only = state == 1;
            }
            if (resume_only) {
                g.cycles(2);
                if (!paused) {
                    g.cycles(3);
                    co_await g.invoke(0x002F69B0u, 0x00315B48u, word(g.read32(self + 48)), 0);
                    g.cycles(2);
                    co_await g.invoke(0x002F6B08u, 0x00315B50u, word(g.read32(self + 48)));
                    g.write8(self + 60, 0);
                    g.cycles(1);
                }
                g.cycles(1);
            } else {
                g.cycles(2);
                if (state != 0) {
                    g.cycles(6);
                    co_return state;
                }
                g.cycles(3);
                co_await g.invoke(0x002F69B0u, 0x00315B2Cu, word(g.read32(self + 48)), paused & 255u);
                g.write8(self + 60, static_cast<std::uint32_t>(paused));
                g.cycles(3);
            }
            g.cycles(4);
            co_return g.c->r[v0].d[0];
        }
    }
    g.cycles(5);
    co_return g.c->r[v0].d[0];
}

// FUN_00315DD0: crea el objeto de reproduccion (+48) si no existe, sobre `output` (+52) o uno nuevo de 20 bytes (FUN_00100590; el 128 es el tercer argumento de FUN_00321FE0).
Task open_stream(Guest &g) {
    const std::uint64_t self = g.arg(0);
    std::uint64_t output = g.arg(1);
    const std::uint32_t existing = g.read32(self + 48);
    g.cycles(6);
    if (existing) {
        g.cycles(5);
        co_return 0;
    }
    g.c->r[a0].d[0] = 20;
    g.cycles(2);
    if (output) {
        g.write32(self + 52, static_cast<std::uint32_t>(output));
        g.cycles(1);
    } else {
        g.cycles(2);
        output = co_await g.invoke(0x00100590u, 0x00315E30u, 20);
        g.cycles(2);
        if (output) {
            g.cycles(4);
            output = co_await g.invoke(0x00321FE0u, 0x00315E48u, output, word(g.read32(self + 28)), 128);
            g.cycles(1);
        }
        g.write32(self + 52, static_cast<std::uint32_t>(output));
        g.cycles(2);
        co_await g.loop(0x00315DF4u);
    }
    g.write32(self + 24, g.read32(output + 4));
    g.cycles(5);
    co_await g.invoke(kStreamLock, 0x00315E08u, kStreamState, output);
    g.cycles(2);
    const std::uint64_t made = co_await g.invoke(0x002F0548u, 0x00315E10u, self);
    g.write32(self + 48, static_cast<std::uint32_t>(made));
    g.cycles(4);
    co_await g.invoke(kStreamUnlock, 0x00315E20u, kStreamState);
    g.cycles(6);
    co_return 1;
}

// FUN_00315E80: destructor del reproductor: lo cierra bajo candado, destruye su salida (+52) y libera con `free` > 0.
Task destroy_stream(Guest &g) {
    const std::uint64_t self = g.arg(0), free = g.arg(1);
    g.cycles(7);
    if (self) {
        g.write32(self + 68, 0x004CBDC8u);
        g.cycles(6);
        co_await g.invoke(kStreamLock, 0x00315EB4u, kStreamState);
        const std::uint64_t stream = word(g.read32(self + 48));
        const std::uint32_t close = g.read32(g.read32(stream) + 20);
        g.cycles(5);
        co_await g.invoke(close, 0x00315EC8u, stream);
        g.cycles(3);
        co_await g.invoke(kStreamUnlock, 0x00315ED4u, kStreamState);
        const std::uint64_t output = word(g.read32(self + 52));
        g.cycles(3);
        if (output) {
            g.cycles(4);
            co_await destroy_member(g, output, 16, 8, 0x00315EF0u);
            g.cycles(1);
        }
        g.cycles(3);
        if (static_cast<std::int16_t>(free) > 0) {
            g.cycles(2);
            co_await g.invoke(0x00100400u, 0x00315F08u, self);
            g.cycles(1);
        }
    } else {
        g.cycles(1);
    }
    g.cycles(5);
    co_return self;
}

// FUN_00315F20: constructor del reproductor a partir de {canales, frecuencia} y los segundos de buffer (f12):
// +4 = segundos * 1000 * 1000.
Task construct_stream(Guest &g) {
    const std::uint64_t self = g.arg(0), format = g.arg(1);
    const Float seconds{g.c->f[12]};
    g.write32(self + 48, 0);
    g.write32(self + 52, 0);
    g.write32(self + 56, 0);
    g.write32(self + 68, 0x004CBDC8u);
    g.write8(self + 60, 0);
    g.write16(self + 66, 0);
    g.write16(self + 64, 0);
    g.cycles(20);
    co_await g.invoke(0x00124DC0u, 0x00315F70u, self, 0, 48);  // memset
    const std::uint32_t first = g.read32(format);
    g.write32(self, 1);
    const std::uint32_t second = g.read32(format + 4);
    g.write32(self + 32, 0);
    const Float thousand{0x447A0000u};
    const Float millis = g.mul(thousand, seconds);
    g.write32(self + 16, 3);
    g.write32(self + 8, first);
    g.write32(self + 12, second);
    g.write32(self + 4, fp::cvt_w_s(g.mul(thousand, millis).bits));
    g.cycles(19);
    const std::uint64_t area = co_await g.invoke(0x00314BC0u, 0x00315FBCu, kStreamState, word(first));
    g.write32(self + 20, static_cast<std::uint32_t>(area));
    g.cycles(3);
    const std::uint64_t size = co_await g.invoke(0x002EF620u, 0x00315FC8u, self);
    g.write32(self + 28, static_cast<std::uint32_t>(size));
    g.cycles(8);
    co_return self;
}

// FUN_00315FF0: destructor del cursor de 144 bytes.
Task destroy_cursor_object(Guest &g) {
    const std::uint64_t self = g.arg(0), free = g.arg(1);
    g.cycles(6);
    if (self) {
        g.write32(self + 136, 0x004CBDD8u);
        g.c->r[v1].d[0] = 0x004CBDD8u;
        g.cycles(6);
        if (static_cast<std::int16_t>(free) > 0) {
            g.cycles(2);
            co_await g.invoke(0x00100400u, 0x00316028u);
        }
        g.cycles(1);
    }
    g.cycles(4);
    co_return self;
}

// FUN_00315890: 1 si no quedan pedidos pendientes (+56).
bool no_pending_requests(Cpu &c) {
    c.r[v0].d[0] = static_cast<std::int32_t>(ld32(reg(c, a0) + 56u)) > 0 ? 0u : 1u;
    c.budget -= 4;
    return leave(c);
}
// FUN_00315E70: devuelve el campo +28.
bool stream_buffer_size(Cpu &c) {
    c.r[v0].d[0] = word(ld32(reg(c, a0) + 28u));
    c.budget -= 2;
    return leave(c);
}
// FUN_00316040: constructor del cursor de 144 bytes (solo su tabla).
bool construct_cursor_object(Cpu &c) {
    st32(reg(c, a0) + 136u, 0x004CBDD8u);
    c.r[v0].d[0] = c.r[a0].d[0];
    c.budget -= 5;
    return leave(c);
}

// FUN_00355780: acomoda las filas de la pantalla de idiomas. La mascara de 7 bits en +0x48 dice que filas se ven;
// +0x5C son 29 sprites de 0x180 bytes (0-6 filas, 7-13 titulos) y +0x64 el cursor {elegida, primera, ultima}.
// `show_hidden` != 0 enciende las filas 0 (japones) y 1 (ingles EE. UU.); con --latino la 1 se enciende siempre.
// Por qué: ofrecer «Latino» en la fila 1 y poder leer la funcion. Evidencia: F-0116, F-0119.
// Verificación: tools/re/override_check.py y corridas con --latino y PS2_OVERRIDES=1.
Task arrange_language_rows(Guest &g) {
    constexpr std::uint32_t kScreenHeight = 0x00352690u;
    constexpr std::uint32_t kSprite = 0x180, kSpriteY = 36, kRows = 7;
    const std::uint64_t screen = g.arg(0), show_hidden = g.arg(1);

    const auto word_at = [&g](std::uint64_t address) { return g.read32(address); };
    const auto mask = [&](std::uint32_t row) { return g.read8(word_at(screen + 0x48) + row / 8) >> (row % 8) & 1u; };
    const auto sprite = [&](std::uint32_t index) { return word_at(screen + 0x5C) + index * kSprite; };
    const auto method = [&](std::uint32_t object, std::uint32_t slot) { return word_at(word_at(object + 8) + slot); };

    // Fila bajo el cursor: la (cursor+1)-esima visible, o -1. Se repite tres veces en el original.
    std::uint32_t cursor = word_at(word_at(screen + 0x64));
    std::uint32_t row = 0, seen = 0xFFFFFFFFu;
    g.cycles(16);
    for (;;) {
        const bool on = mask(row);
        seen += on;
        g.cycles(13 + on);
        if (seen == cursor) { g.cycles(2); break; }
        ++row;
        g.cycles(4);
        if (row >= kRows) { row = 0xFFFFFFFFu; g.cycles(2); break; }
        co_await g.loop(0x003557C0u);
    }
    std::uint32_t item = sprite(row + 7);
    g.cycles(9);
    co_await g.invoke(method(item, 44), 0x00355850u, word(item));  // apaga el titulo anterior

    const std::uint32_t flags = word_at(screen + 0x48);
    g.write8(flags, show_hidden ? g.read8(flags) | 1u : g.read8(flags) & 0xFEu);
    g.write8(flags, show_hidden || latino::enabled() ? g.read8(flags) | 2u : g.read8(flags) & 0xFDu);
    g.cycles(2 * (show_hidden ? 6 : 7));

    const Float top = g.add(Float{0x41400000u}, Guest::from_int(g.read16(word_at(screen + 0x58) + 502)));  // 12.0 + alto
    g.cycles(7 + 7);
    std::uint32_t visible = 0;
    for (row = 0;;) {
        const bool on = mask(row);
        visible += on;
        g.cycles(15 + on);
        if (++row >= kRows) break;
        co_await g.loop(0x003558FCu);
    }
    g.cycles(2);
    const Result height = co_await g.invoke(kScreenHeight, 0x00355958u);
    const Float used = g.add(Float{0x42000000u}, top);  // 32.0 + top
    const Float step = g.div(g.sub(height.f0, used), Guest::from_int(visible));
    g.cycles(10);

    std::uint32_t shown = 0;
    for (row = 0;;) {
        item = sprite(row);
        g.cycles(6);
        co_await g.invoke(method(item, 44), 0x00355998u, word(item));
        const bool on = mask(row);
        g.cycles(2 + 5 + 6);
        if (on) {
            const Float line = Guest::from_int(g.read16(word_at(screen + 0x58) + 54));  // alto de una fila
            const Float slack = g.sub(step, line);
            const Float y = g.sum_of_products(top, step, Guest::from_int(shown), Float{0x3F000000u}, slack);
            g.write_float(sprite(row) + kSpriteY, y);
            item = sprite(row);
            g.cycles(4 + 3 + 19);
            ++shown;
            co_await g.invoke(method(item, 36), 0x00355C30u, word(item));
            item = sprite(row);
            g.cycles(6);
            co_await g.invoke(method(item, 40), 0x00355C48u, word(item));
            ++row;
            g.cycles(2);
            co_await g.loop(0x003559E4u);
        } else {
            ++row;
            g.cycles(1);
        }
        g.cycles(3);
        if (row >= kRows) break;
        co_await g.loop(0x00355980u);
    }

    g.cycles(4);
    std::uint32_t count = 0;
    for (row = 0;;) {
        const bool on = mask(row);
        count += on;
        g.cycles(15 + on);
        if (++row >= kRows) break;
        co_await g.loop(0x00355A00u);
    }
    std::uint32_t menu = word_at(screen + 0x64);
    g.write32(menu + 4, 0);
    g.write32(menu + 8, count - 1);
    g.write32(menu, 0);
    cursor = word_at(word_at(screen + 0x64));
    g.cycles(11);
    for (row = 0, seen = 0xFFFFFFFFu;;) {
        const bool on = mask(row);
        seen += on;
        g.cycles(13 + on);
        if (seen == cursor) { g.cycles(2); break; }
        ++row;
        g.cycles(4);
        if (row >= kRows) { row = 0xFFFFFFFFu; g.cycles(2); break; }
        co_await g.loop(0x00355A80u);
    }
    item = sprite(row + 7);
    g.cycles(9);
    co_await g.invoke(method(item, 40), 0x00355B10u, word(item));  // titulo en el idioma de la fila elegida

    cursor = word_at(word_at(screen + 0x64));
    g.cycles(6);
    for (row = 0, seen = 0xFFFFFFFFu;;) {
        const bool on = mask(row);
        seen += on;
        g.cycles(11 + on + 2);
        if (seen == cursor) break;
        ++row;
        g.cycles(4);
        if (row >= kRows) { row = 0xFFFFFFFFu; g.cycles(1); break; }
        co_await g.loop(0x00355B28u);
    }
    g.write32(screen + 0x40, word_at(sprite(row) + kSpriteY));  // el resaltado va a la altura de la elegida
    g.write32(screen + 0x44, 0);
    g.cycles(9 + 9);
    g.c->r[v1].d[0] = word(sprite(row));  // quedan asi al volver el original
    g.c->f[0] = word_at(sprite(row) + kSpriteY);
    co_return g.c->r[v0].d[0];
}

// FUN_00353470: crea la pantalla hija en el monton que le corresponde.
// Por qué: prueba del mecanismo de C++ limpio. Evidencia: F-0114, F-0115.
// Verificación: tools/re/override_check.py (modo contrato, con reanudaciones) y corridas Shun/Hyoga, con PS2_FORCE_YIELD.
Task create_in_heap(Guest &g) {
    constexpr std::uint32_t kGetManager = 0x001363C0u, kGetHeap = 0x0025CB30u, kCreateChild = 0x00353840u;
    const std::uint64_t screen = g.arg(0);
    const std::uint64_t option = g.arg(1);

    g.cycles(7);
    const std::uint64_t manager = co_await g.invoke(kGetManager, 0x0035348Cu);
    g.cycles(3);
    const std::uint64_t heap = co_await g.invoke(kGetHeap, 0x00353498u, word(g.read32(manager)), 6);
    g.cycles(4);
    const std::uint64_t child = co_await g.invoke(kCreateChild, 0x003534A8u, screen, heap, option);
    g.cycles(5);
    co_return child;
}

// FUN_00353270: hace latir el brillo de la opcion elegida y la vuelve a dibujar.
// Por qué: prueba de decimales en C++ limpio. Evidencia: F-0114, F-0115. Las dos funciones matematicas son sinf y fabsf (F-0123).
// Verificación: tools/re/override_check.py (modo contrato) y corridas Shun/Hyoga.
Task animate_glow(Guest &g) {
    constexpr std::uint32_t kFrameStep = 0x005116E4u;  // paso de tiempo global
    constexpr std::uint32_t kSinf = 0x0011D110u, kFabsf = 0x0011CF48u, kSetBrightness = 0x0015F010u;
    constexpr Float kSpeed{0x3D4CCCCDu}, kBase{0x3E800000u}, kRange{0x3F400000u};  // 0.05, 0.25, 0.75
    const std::uint64_t menu = g.arg(0);

    const Float phase = g.add(g.read_float(menu + 0x50), g.read_float(kFrameStep));
    g.write_float(menu + 0x50, phase);
    const std::uint64_t item = word(g.read32(menu + 0x4C));

    g.cycles(15);
    const Result first = co_await g.invoke(kSinf, 0x003532ACu, g.mul(kSpeed, phase));
    g.cycles(2);
    const Result wave = co_await g.invoke(kFabsf, 0x003532B4u, first.f0);
    g.cycles(10);
    const Float brightness = g.mul_add(kBase, kRange, wave.f0);
    co_await g.invoke(kSetBrightness, 0x003532DCu, brightness, word(static_cast<std::uint32_t>(item) + 0xC0));
    g.cycles(4);
    const std::uint32_t draw = g.read32(g.read32(item + 8) + 0x24);
    const Result drawn = co_await g.invoke(draw, 0x003532ECu, item);
    g.cycles(4);
    co_return drawn;
}

#include "overrides_auto.inc"

bool run(Cpu &c, std::uint32_t pc, std::uint32_t depth) {
    switch (pc) {
    case 0x002B5720u: return set_language(c);
    case 0x00353270u: return start(c, depth, 32, animate_glow);
    case 0x00353460u: return nothing(c);
    case 0x00353470u: return start(c, depth, 48, create_in_heap);
    case 0x003534C0u: return construct_task(c, depth);
    case 0x00353550u: return finish_if_done(c, depth);
    case 0x003535B0u: return wait_then_state_4(c, depth);
    case 0x00353640u: return get_child(c);
    case 0x00353650u: return update_by_state(c, depth);
    case 0x00353760u: return set_state_3(c);
    case 0x00353770u: return start_state_1(c, depth);
    case 0x003537A0u: return release_children(c, depth);
    case 0x00356450u: return destroy_menu(c, depth);
    case 0x003564D0u: return construct_menu(c, depth);
    case 0x00355780u: return start(c, depth, 96, arrange_language_rows);
    case 0x00353090u: return start(c, depth, 48, create_in_heap_5);
    case 0x003530E0u: return start(c, depth, 32, construct_glow_task);
    case 0x00353170u: return start(c, depth, 48, destroy_glow_task);
    case 0x00353300u: return start(c, depth, 64, show_highlight);
    case 0x00353720u: return start(c, depth, 16, query_child);
    case 0x003539C0u: return start(c, depth, 48, destroy_language_screen);
    case 0x00353DA0u: return start(c, depth, 32, construct_language_screen);
    case 0x00356340u: return start(c, depth, 48, release_language_assets);
    case 0x00356770u: return start(c, depth, 32, release_menu_members);
    case 0x00356E40u: return start(c, depth, 112, attach_new_node);
    case 0x00353840u: return start(c, depth, 64, build_child_screen);
    case 0x00355240u: return start(c, depth, 32, bob_selected_row);
    case 0x003565F0u: return start(c, depth, 48, draw_menu);
    case 0x00356CC0u: return start(c, depth, 112, close_child_menu);
    case 0x003572C0u: return start(c, depth, 32, discard_child_menu);
    case 0x00357330u: return start(c, depth, 16, mark_child_menu);
    case 0x003577C0u: return start(c, depth, 16, forward_to_member<0x003577DCu>);
    case 0x003577F0u: return start(c, depth, 16, forward_to_member<0x0035780Cu>);
    case 0x00357820u: return start(c, depth, 16, forward_to_member<0x0035783Cu>);
    case 0x00357850u: return start(c, depth, 16, forward_to_member<0x0035786Cu>);
    case 0x00357880u: return start(c, depth, 16, forward_to_member<0x0035789Cu>);
    case 0x003578B0u: return start(c, depth, 48, destroy_node<0x004CE610u, 0x003578E0u, 0x003578FCu>);
    case 0x00357920u: return start(c, depth, 48, destroy_node<0x004CE620u, 0x00357950u, 0x0035796Cu>);
    case 0x00357990u: return start(c, depth, 48, destroy_node<0x004CE630u, 0x003579C0u, 0x003579DCu>);
    case 0x00357A00u: return start(c, depth, 48, destroy_node<0x004CE640u, 0x00357A30u, 0x00357A4Cu>);
    case 0x00357A70u: return start(c, depth, 48, destroy_node<0x004CE650u, 0x00357AA0u, 0x00357ABCu>);
    case 0x00357DB0u: return start(c, depth, 32, release_held_object);
    case 0x00357E00u: return start(c, depth, 32, construct_holder_task);
    case 0x00357DF0u: return reset_record(c);
    case 0x00353AD0u: return start(c, depth, 48, update_two_task_screen);
    case 0x00356880u: return start(c, depth, 112, create_menu_resources);
    case 0x00354530u: return start(c, depth, 32, bob_selected_cell);
    case 0x00354740u: return start(c, depth, 48, move_column);
    case 0x00354C10u: return start(c, depth, 112, arrange_columns);
    case 0x00353E70u: return start(c, depth, 112, language_screen_frame);
    case 0x003553A0u: return start(c, depth, 48, move_row);
    case 0x00355C80u: return start(c, depth, 128, create_language_assets);
    case 0x00356B40u: return start(c, depth, 112, advance_child_menu);
    case 0x00356F10u: return start(c, depth, 144, open_child_menu);
    case 0x00315040u: return start(c, depth, 32, start_stream);
    case 0x00315100u: return start(c, depth, 64, create_manager);
    case 0x00315190u: return start(c, depth, 48, destroy_manager);
    case 0x00315240u: return start(c, depth, 48, construct_manager);
    case 0x00315300u: return start(c, depth, 64, call_each_element);
    case 0x00315540u: return start(c, depth, 48, destroy_element_list);
    case 0x003155C0u: return start(c, depth, 48, construct_element_list);
    case 0x00315610u: return start(c, depth, 16, draw_if_present);
    case 0x00315820u: return start(c, depth, 32, is_stream_idle);
    case 0x003158A0u: return start(c, depth, 80, queue_stream_request);
    case 0x00315AC0u: return start(c, depth, 48, set_stream_pause);
    case 0x00315DD0u: return start(c, depth, 32, open_stream);
    case 0x00315E80u: return start(c, depth, 48, destroy_stream);
    case 0x00315F20u: return start(c, depth, 64, construct_stream);
    case 0x00315FF0u: return start(c, depth, 32, destroy_cursor_object);
    case 0x00315890u: return no_pending_requests(c);
    case 0x00315E70u: return stream_buffer_size(c);
    case 0x00316040u: return construct_cursor_object(c);
    case 0x00353080u: return nothing(c);
    case 0x00353D90u: return reset_language_screen(c);
    case 0x00356E20u: return child_flag_or_one(c);
    default: return run_auto(c, pc, depth);
    }
}

#define OVERRIDES_HAS_CLEAN 1
bool is_clean(std::uint32_t pc) { return pc == 0x00353270u || pc == 0x00353470u || pc == 0x00355780u ||
           pc == 0x00353090u || pc == 0x003530E0u || pc == 0x00353170u || pc == 0x00353300u || pc == 0x00353720u || pc == 0x003539C0u || pc == 0x00353DA0u || pc == 0x00356340u || pc == 0x00356770u || pc == 0x00356E40u ||
           pc == 0x00353840u || pc == 0x00355240u || pc == 0x003565F0u || pc == 0x00356CC0u || pc == 0x003572C0u || pc == 0x00357330u || pc == 0x003577C0u || pc == 0x003577F0u || pc == 0x00357820u || pc == 0x00357850u || pc == 0x00357880u || pc == 0x003578B0u || pc == 0x00357920u || pc == 0x00357990u || pc == 0x00357A00u || pc == 0x00357A70u || pc == 0x00357DB0u || pc == 0x00357E00u ||
           pc == 0x00353AD0u || pc == 0x00356880u ||
           pc == 0x00354530u || pc == 0x00354740u ||
           pc == 0x00354C10u ||
           pc == 0x00353E70u ||
           pc == 0x003553A0u || pc == 0x00355C80u ||
           pc == 0x00356B40u || pc == 0x00356F10u ||
           pc == 0x00315040u || pc == 0x00315100u || pc == 0x00315190u || pc == 0x00315240u || pc == 0x00315300u || pc == 0x00315540u || pc == 0x003155C0u || pc == 0x00315610u || pc == 0x00315820u || pc == 0x003158A0u || pc == 0x00315AC0u || pc == 0x00315DD0u || pc == 0x00315E80u || pc == 0x00315F20u || pc == 0x00315FF0u || auto_clean(pc); }
// Funciones automaticas sin llamadas que usan variables locales: no dejan los temporales como la traduccion.
bool is_relaxed(std::uint32_t pc) { return auto_relaxed(pc); }
bool is_clean_return(std::uint32_t pc) {
    for (const std::uint32_t r : kCleanReturns)
        if (r == pc) return true;
    return auto_return(pc);
}

struct Selection {
    bool all = false;
    std::set<std::uint32_t> some;
    Selection() {
        const char *e = std::getenv("PS2_OVERRIDES");
        if (!e) return;
        if (!std::strcmp(e, "1")) { all = true; return; }
        while (*e) {
            char *end;
            const unsigned long a = std::strtoul(e, &end, 16);
            if (end == e) break;
            if (a) some.insert(static_cast<std::uint32_t>(a));
            e = *end ? end + 1 : end;
        }
    }
};

}  // namespace

// PS2_CALL_TRACE=<archivo>: cuenta las entradas a cada direccion enganchada y las escribe al salir, en el orden de la
// primera entrada. Con todas las funciones enganchadas da la lista de lo que el juego ejecuta (tools/re/call_trace.py).
struct CallTrace {
    const char *path = std::getenv("PS2_CALL_TRACE");
    std::map<std::uint32_t, std::size_t> index;
    std::vector<std::pair<std::uint32_t, unsigned long long>> rows;
    void hit(std::uint32_t pc) {
        const auto [it, added] = index.try_emplace(pc, rows.size());
        if (added) rows.emplace_back(pc, 0ull);
        ++rows[it->second].second;
        if (!(++total & 0xFFFFFu)) write();  // el juego termina con _Exit: se pierden como mucho 2^20 entradas del final
    }
    unsigned long long total = 0;
    void write() const {
        std::FILE *f = path ? std::fopen(path, "w") : nullptr;
        if (!f) return;
        for (const auto &[pc, n] : rows) std::fprintf(f, "%06X %llu\n", pc, n);
        std::fclose(f);
    }
};

bool override_run(Cpu &c, std::uint32_t pc, std::uint32_t depth) {
    static CallTrace trace;
    if (trace.path) trace.hit(pc);
    static const bool count = std::getenv("PS2_OVERRIDE_COUNT") != nullptr;
    static const Selection selected;
    if (count) {
        static std::map<std::uint32_t, unsigned long long> counts;
        const unsigned long long k = ++counts[pc];
        if (!(k & (k - 1))) std::fprintf(stderr, "[override-count] %06X %llu\n", pc, k);
    }
    if (!pending.empty() && resume(c, pc, depth)) return true;
    // Entrada por un retorno de funcion limpia sin corrutina que lo espere (estado guardado a mitad): no se puede seguir.
    if (is_clean_return(pc) && ld32(reg(c, sp)) == kCleanMark) {
        stop(c, pc, "reemplazo limpio sin continuacion");
        return true;
    }
    // --latino enciende por si solo los dos reemplazos que necesita.
    const bool needed = latino::enabled() && (pc == 0x002B5720u || pc == 0x00355780u);
    if (!needed && !selected.all && !selected.some.count(pc)) return false;
    static std::set<std::uint32_t> seen;
    if (!run(c, pc, depth)) return false;
    if (seen.insert(pc).second) std::fprintf(stderr, "[override] activo %06X\n", pc);
    return true;
}

}  // namespace ps2

// El codigo traducido vive en el espacio de nombres gen y declara override_run ahi.
namespace gen {
bool override_run(ps2::Cpu &c, std::uint32_t pc, std::uint32_t depth) { return ps2::override_run(c, pc, depth); }
}  // namespace gen
