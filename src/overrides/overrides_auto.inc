// Reemplazos automaticos (tools/re/batch_recomp.py; no editar a mano). Pasaje mecanico de la traduccion al estilo de
// overrides.cpp: NO es codigo entendido. Las marcadas hoja/coro usan variables locales (emit_clean.py); las mec, no.
// Cada uno dio 0 diferencias en el comparador (override_check.py).

// Retornos de llamada y destinos de corte de las corrutinas, ordenados (terminan en un centinela).
constexpr std::uint32_t kAutoReturns[] = {0xFFFFFFFFu};
static bool auto_return(std::uint32_t pc) {
    return std::binary_search(std::begin(kAutoReturns), std::end(kAutoReturns), pc);
}
static bool auto_clean(std::uint32_t pc) {
    (void)pc;
    return false;
}
static bool auto_relaxed(std::uint32_t pc) {
    (void)pc;
    return false;
}

static bool run_auto(Cpu &c, std::uint32_t pc, std::uint32_t depth) {
    switch (pc) {
    default: return false;
    }
}
