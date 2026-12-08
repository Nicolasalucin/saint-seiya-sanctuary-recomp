#!/usr/bin/env python3
"""Pasa un borrador mecanico (skeleton.tidy) a C++20 con variables locales y, si llama o corta, a corrutina.

Que se promueve (lo demas sigue en la CPU porque es la interfaz con otras funciones):
  hoja (sin llamadas ni cortes): at, a0-a3, t0-t9, f1-f19.
  corrutina: at, t4-t9, f1-f11 y los s0-s8 / f20-f31 que la funcion guarda y repone en su pila.
Los decimales quedan como sus 32 bits: la FPU de la PS2 no es la de la PC.
Solo cambia lo que quien llama no puede mirar; lo prueba el comparador (override_check.py) en modo de contrato.
`rewrite` lanza Skip con el motivo cuando la funcion no entra en estas reglas: se queda en el pasaje mecanico.
"""
import re

NAMES = ("zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp s8 ra").split()
SAVED = ["s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8"]
LEAF = ["at", "a0", "a1", "a2", "a3"] + [f"t{i}" for i in range(10)]
CORO = ["at", "t4", "t5", "t6", "t7", "t8", "t9"]


class Skip(ValueError):
    pass


def local_name(register):
    if register.startswith("f"):
        return "fp" + register[1:]
    kind = {"s": "saved", "t": "temp", "a": "arg"}
    return "asm_tmp" if register == "at" else kind[register[0]] + register[1:]


def arguments(text, open_at):
    """Argumentos de la llamada cuyo parentesis esta en open_at, y la posicion siguiente al que cierra."""
    depth, start, parts = 0, open_at + 1, []
    for i in range(open_at, len(text)):
        ch = text[i]
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
            if depth == 0:
                parts.append(text[start:i].strip())
                return parts, i + 1
        elif ch == "," and depth == 1:
            parts.append(text[start:i].strip())
            start = i + 1
    raise Skip("parentesis sin cerrar")


def replace_calls(text, name, build):
    out, at = [], 0
    for found in re.finditer(rf"(?<![\w:.]){name}\(", text):
        if found.start() < at:
            continue
        parts, end = arguments(text, found.end() - 1)
        replacement = build(parts)
        if replacement is None:
            continue
        out += [text[at:found.start()], replacement]
        at = end
    return "".join(out) + text[at:]


def expand(body):
    body = re.sub(r"\blw\(c, (\w+), (\w+), (\w+)\);", r"set32(c.r[\1], ld32((c.r[\2].w[0] + \3u)));", body)
    body = re.sub(r"\bli\(c, (\w+), (\w+)\);", r"set32(c.r[\1], \2u);", body)
    body = re.sub(r"\bmove\(c, (\w+), (\w+)\);", r"c.r[\1].d[0] = c.r[\2].d[0];", body)
    return body.replace("uu)", "u)").replace("uu;", "u;")


def stack_slot(offset):
    return rf"\(c\.r\[sp\]\.w\[0\] \+ {offset}u\)" if offset else r"\(c\.r\[sp\]\.w\[0\](?: \+ 0u)?\)"


SAVE = re.compile(r"st(?:128|64|32)\((?:\(c\.r\[sp\]\.w\[0\](?: \+ (\d+)u)?\))(?: & ~15u)?, "
                  r"(?:c\.r\[(s[0-8]|ra)\](?:\.(?:d|w)\[0\])?|c\.f\[(2\d|3[01])\])\);")


def drop_saves(body):
    """Quita el guardado en el prologo y la reposicion de s0-s8, ra y f20-f31. Devuelve (cuerpo, guardados)."""
    saved = {}
    for found in SAVE.finditer(body):
        register = found.group(2) or "f" + found.group(3)
        saved.setdefault(register, (int(found.group(1) or 0), found.group(0)))
    for register, (offset, statement) in saved.items():
        body = body.replace(statement, "", 1)
        address = r"\(c\.r\[sp\]\.w\[0\] \+ %du\)" % offset if offset else r"\(c\.r\[sp\]\.w\[0\]\)"
        if register.startswith("f"):
            restore = rf"c\.f\[{register[1:]}\] = ld32\({address}\);"
        else:
            restore = (rf"(?:ld128\({address} & ~15u, c\.r\[{register}\]\);"
                       rf"|c\.r\[{register}\]\.d\[0\] = ld64\({address}\);)")
        body = re.sub(restore, "", body)
    return body, set(saved)


def coroutine(body, address):
    """Marco de pila, llamadas, cortes y retorno. Devuelve (cuerpo, marco, guardados, retornos)."""
    frames = re.findall(r"set32\(c\.r\[sp\], c\.r\[sp\]\.w\[0\] - (\d+)u\);", body)
    if len(frames) != 1:
        raise Skip("llama o corta sin un unico marco de pila")
    frame = int(frames[0])
    if "tail(" in body:
        raise Skip("salto de cola")
    body, saved = drop_saves(body)
    if "ra" not in saved:
        raise Skip("no guarda ra")
    first_sp = body.index("c.r[sp]")
    if not body.startswith("set32(c.r[sp], c.r[sp].w[0] - ", first_sp - len("set32(")):
        raise Skip("usa sp antes de abrir el marco")
    body = re.sub(rf"set32\(c\.r\[sp\], c\.r\[sp\]\.w\[0\] [-+] {frame}u\);", "", body)
    for found in re.finditer(r"c\.r\[sp\](\.w\[0\](?: \+ (\d+)u)?)?", body):
        if found.group(2) is None or int(found.group(2)) < 8:
            raise Skip("usa los primeros 8 bytes del marco o sp suelto")
    # jr ra
    body = re.sub(r"\{ const std::uint32_t t = c\.r\[ra\]\.w\[0\];(.*?)c\.pc = t; return true; \}",
                  r"{\1co_return c.r[v0].d[0]; }", body)
    returns = []

    def call(match):
        returns.append(int(match.group(2), 16))
        return f"co_await g.invoke({match.group(1)}, {match.group(2)}u);"

    body = re.sub(r"CALL\((0x[0-9A-F]+u), (0x[0-9A-F]+)u\);", call, body)
    body = re.sub(r"if \(!jal\(c, (t), (0x[0-9A-F]+)u, depth\)\) return true;", call, body)

    def cut(match):
        returns.append(int(match.group(1), 16))
        return f"co_await g.loop({match.group(1)}u);"

    body = re.sub(r"if \(c\.budget < 0 && preempt\(c\)\) \{ c\.pc = (0x[0-9A-F]+)u \| kUnwind; return true; \}", cut, body)
    if re.search(r"c\.pc\b|\breturn true\b|\bpreempt\(|\bjal\(|CALL\(|\bdepth\b", body):
        raise Skip("salto indirecto o forma de llamada sin soporte")
    if "c.r[ra]" in body:
        raise Skip("usa ra como dato")
    return body, frame, saved, sorted(set(returns))


def promote(body, registers):
    """Cambia c.r[X] / c.f[N] por variables locales. Devuelve (cuerpo, declaraciones)."""
    helpers = {NAMES[int(n)] for n in re.findall(r"mmi::\w+\(c, (\d+),", body)}
    declarations = []
    for register in registers:
        name = local_name(register)
        if register.startswith("f"):
            token = rf"c\.f\[{register[1:]}\]"
            if not re.search(token, body):
                continue
            body = re.sub(token, name, body)
            declarations.append(f"    std::uint32_t {name} = c.f[{register[1:]}];")
            continue
        token = f"c.r[{register}]"
        if token not in body or register in helpers:
            continue
        # solo se promueve si todo uso es uno de los conocidos
        rest = re.sub(rf"set32\(c\.r\[{register}\],|c\.r\[{register}\]\.(?:d|sd|w)\[0\]", "", body)
        if token in rest:
            continue
        narrow = not re.search(rf"c\.r\[{register}\]\.(?:d|sd)\[0\]", body)
        body = replace_calls(body, "set32", lambda p: None if p[0] != token else
                             f"{name} = {p[1]}" if narrow else f"{name} = word({p[1]})")
        if not narrow:
            body = re.sub(rf"c\.r\[{register}\]\.sd\[0\] = ([^;]+);", rf"{name} = static_cast<std::uint64_t>(\1);", body)
            body = re.sub(rf"c\.r\[{register}\]\.d\[0\]", name, body)
            body = body.replace(f"{token}.sd[0]", f"static_cast<std::int64_t>({name})")
            body = body.replace(f"{token}.w[0]", f"static_cast<std::uint32_t>({name})")
            kind, part = "std::uint64_t", "d"
        else:
            body = body.replace(f"{token}.w[0]", name)
            kind, part = "std::uint32_t", "w"
        declarations.append(f"    {kind} {name} = c.r[{register}].{part}[0];")
    return body, declarations


def drop_unread(body, declarations):
    """Variables que nunca se leen: fuera la declaracion y las asignaciones puras (una lectura de memoria se queda)."""
    kept = []
    for line in declarations:
        name = line.split()[1]
        pure = re.compile(rf"(?<![\w.]){name} = (?![^;]*\b(?:ld\d+|mmi::|fp::ee))[^;=]*;")
        without = pure.sub("", body)
        if re.search(rf"\b{name}\b", without):
            kept.append(line)
        else:
            body = without
    return body, kept


def fold(body):
    """lui + ori sobre el mismo destino -> una sola constante."""
    def constant(m):
        return f"word(0x{int(m.group(2), 16) | int(m.group(3)):08X}u);"

    body = re.sub(r"(\w+) = static_cast<std::uint64_t>\(static_cast<std::int32_t>\(0x([0-9A-F]+)u\)\);\n\s*"
                  r"\1 = \1 \| (\d+)ull;", lambda m: f"{m.group(1)} = " + constant(m), body)
    return re.sub(r"c\.r\[(\w+)\]\.sd\[0\] = static_cast<std::int32_t>\(0x([0-9A-F]+)u\);\n\s*"
                  r"c\.r\[\1\]\.d\[0\] = c\.r\[\1\]\.d\[0\] \| (\d+)ull;",
                  lambda m: f"c.r[{m.group(1)}].d[0] = " + constant(m), body)


def simplify(body):
    """Saltos incondicionales, retorno de hoja, sumas con cero y etiquetas a las que nadie salta."""
    body = re.sub(r"\{ const bool t = 0ull == 0ull;(.*?)if \(t\) \{ (.*?goto L_[0-9A-F]{8};) \} \}", r"{\1\2 }", body)
    body = re.sub(r"\{ const std::uint32_t t = c\.r\[ra\]\.w\[0\];((?:(?!c\.r\[ra\]).)*?)c\.pc = t; return true; \}",
                  r"{\1return leave(c); }", body)
    body = re.sub(r"\b0ull \+ 0ull\b", "0ull", body)
    used = set(re.findall(r"goto (L_[0-9A-F]{8});", body))
    return "\n".join(line for line in body.splitlines()
                     if not (re.fullmatch(r"L_[0-9A-F]{8}:", line) and line[:-1] not in used))


def fields(body, struct):
    """Offsets con nombre (docs/re/STRUCTS.json) sobre las variables que solo reciben el primer argumento."""
    owners = {n for n in re.findall(r"\b(saved\d) = c\.r\[a0\]\.d\[0\];", body)
              if len(re.findall(rf"\b{n} = ", body)) == 1}
    for owner in owners:
        for offset, name in struct["campos"].items():
            body = re.sub(rf"(static_cast<std::uint32_t>\({owner}\)|\b{owner}\b) \+ {offset}u\b",
                          rf"\1 + {struct['nombre']}::{name}", body)
    return body


def tidy_lines(body):
    lines = [re.sub(r"(?<=\S) {2,}", " ", line).rstrip() for line in body.splitlines()]
    return "\n".join(line for line in lines if line.strip() not in ("", "(void)depth;", "{ }"))


def inner(block):
    """Cuerpo de un bloque mecanico, sin la firma, la llave final ni el salto de cola inalcanzable."""
    lines = block.rstrip("\n").splitlines()[1:-1]
    if len(lines) > 1 and lines[-1].strip().startswith("return tail("):
        previous = lines[-2].strip()
        if previous.endswith("return true; }") and "if (" not in previous or previous.endswith("if (t) { goto L; } }") and "t = 0ull == 0ull" in previous:
            lines.pop()
    return "\n".join(lines).replace("    (void)depth;\n", "")


def rewrite(block, address, struct=None):
    """(texto, {"tipo", "marco", "retornos"}) a partir del bloque mecanico."""
    body = expand(inner(block))
    if re.search(r"c\.(?:vu0|cop0|pcr)\b|\bstop\(|\bunit_", body):
        raise Skip("registros de sistema o vectoriales")
    calls = re.search(r"CALL\(|\bjal\(|\bpreempt\(", body)
    if calls:
        body, frame, saved, returns = coroutine(body, address)
        for register in SAVED:
            if f"c.r[{register}]" in body and register not in saved:
                raise Skip(f"usa {register} sin guardarlo")
        registers = CORO + [f"f{i}" for i in range(1, 12)] + [r for r in SAVED if r in saved] \
            + sorted(r for r in saved if r.startswith("f"))
    else:
        if "tail(" in body:
            raise Skip("salto de cola")
        frame, returns = 0, []
        registers = LEAF + [f"f{i}" for i in range(1, 20)]
    body, declarations = promote(body, registers)
    if calls:
        for register in saved:
            if register != "ra" and (f"c.r[{register}]" in body or register.startswith("f") and f"c.f[{register[1:]}]" in body):
                raise Skip(f"{register} no se pudo promover")
    body, declarations = drop_unread(fold(body), declarations)
    if struct:
        body = fields(body, struct)
    body = tidy_lines(simplify(body))
    head = "\n".join(declarations)
    if calls:
        if not re.search(r"(?:co_return [^;]*|goto L_[0-9A-F]{8}); \}\s*$", body):
            body += "\n    co_return c.r[v0].d[0];"
        text = (f"static Task a_{address:08X}(Guest &g) {{\n    Cpu &c = *g.c;\n" + (head + "\n" if head else "")
                + body + "\n}\n")
        return text, {"tipo": "coro", "marco": frame, "retornos": returns}
    text = (f"static bool a_{address:08X}(Cpu &c, std::uint32_t depth) {{\n    (void)depth;\n" + (head + "\n" if head else "")
            + body + "\n}\n")
    return text, {"tipo": "hoja", "marco": 0, "retornos": []}
