#!/usr/bin/env python3
"""Verifica conflitos de registradores e de binding nos shaders, sem GPU.

O que checa:
  1) HLSL: dois recursos com o mesmo tipo e numero de registrador no mesmo shader (ex.: t15 usado por
     IblBrdfLut e Instances). O D3D11/D3D12 rejeita isso, e o GLSL gerado recebe um binding repetido.
     Cada variante com #define (ex.: PBR_LEGACY_OBJECT) e checada separadamente.
  2) GLSL (assets/shaders/glsl/*.glsl): dois layout(binding = N) iguais no mesmo arquivo.
  3) Limite por pipeline grafico: VS + PS somam no maximo 8 cbuffers e 8 buffers de armazenamento (limite de buffers
     dinamicos da RX 6500 XT no Vulkan). Um buffer lido nos dois estagios conta duas vezes. pbr_object esta em 8.
  4) Samplers: todo SamplerState precisa ser imutavel (PipelineDesc::immutableSamplers). Fora disso ele gasta o heap de
     samplers do D3D12 a cada desenho; o heap tem teto de 2048 na API e, cheio, derruba o programa.

  5) Limite de SSBO: cada entrada de compute que a engine carrega usa no maximo 8 buffers de armazenamento. O Diligent os
     cria como dinamicos, e a RX 6500 XT aceita 8 por pipeline (maxDescriptorSetStorageBuffersDynamic).

Uso: python3 tools/shaders/check_bindings.py   (sai com 1 se achar conflito)
"""
import os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SHADERS = os.path.join(ROOT, "assets", "shaders")
HLSL = os.path.join(SHADERS, "hlsl")
INCLUDE = re.compile(r'^\s*#include\s+"([^"]+)"', re.M)
DIRECTIVE = re.compile(r'^\s*#\s*(ifdef|ifndef|else|endif|define)\b\s*(\w+)?', re.M)
DECL = re.compile(r'(\w+)\s*(?:\[[^\]]*\])?\s*:\s*register\(\s*([a-zA-Z])(\d+)\s*(?:,[^)]*)?\)')
# Recursos que o pipeline monta: tipo 'cbuffer' e 'Texture'/'StructuredBuffer' etc. so importam pelo registrador.

# Variantes do pbr.hlsl: a principal e a de objeto legado (usada no emissivo e no transparente).
VARIANTS = {
    "pbr.hlsl": [set(), {"PBR_LEGACY_OBJECT"}],
    "pbr_object.hlsl": [set()],
}
# Arquivos de passe com entradas diferentes; checamos todos os .hlsl de primeiro nivel.
UBO_LIMIT = 8
SSBO_LIMIT = 8
# So a IblEvaluate da Light Prism o le, e nenhum shader da engine a chama: o compilador o remove.
UNUSED_SAMPLERS = {"IblSampler"}


def flatten(path, seen):
    path = os.path.normpath(path)
    if path in seen:
        return ""
    seen.add(path)
    text = open(path, encoding="utf-8").read()
    base = os.path.dirname(path)
    return INCLUDE.sub(lambda m: flatten(os.path.join(base, m.group(1)), seen), text)


def active_lines(text, defines):
    """Mantem so as linhas de ramos ativos (#ifdef/#ifndef/#else/#endif), com 'defines' definidos."""
    out, stack = [], []  # stack: [parent_active, cond, taken]
    active = True
    for line in text.splitlines():
        m = DIRECTIVE.match(line)
        if m:
            kind, name = m.group(1), m.group(2)
            if kind in ("ifdef", "ifndef"):
                cond = (name in defines) if kind == "ifdef" else (name not in defines)
                stack.append([active, cond, cond])
                active = active and cond
                continue
            if kind == "else" and stack:
                parent, cond, _ = stack[-1]
                stack[-1][2] = True
                active = parent and not cond
                continue
            if kind == "endif" and stack:
                parent, _, _ = stack.pop()
                active = parent
                continue
            if kind == "define" and active and name:
                defines.add(name)
                continue
        if active:
            out.append(line)
    return "\n".join(out)


def check_hlsl(errors):
    names = sorted(f for f in os.listdir(HLSL) if f.endswith(".hlsl"))
    for name in names:
        variants = VARIANTS.get(name, [set()])
        for defs in variants:
            src = active_lines(flatten(os.path.join(HLSL, name), set()), set(defs))
            seen = {}
            for m in DECL.finditer(src):
                key = (m.group(2).lower(), int(m.group(3)))
                seen.setdefault(key, []).append(m.group(1))
            tag = name + ("" if not defs else " [" + ",".join(sorted(defs)) + "]")
            for key, owners in sorted(seen.items()):
                if len(owners) > 1:
                    errors.append(f"HLSL {tag}: registrador {key[0]}{key[1]} usado por {', '.join(owners)}")
            for kind, limit, stages in graphics_buffers(src):
                if sum(map(len, stages)) > limit:
                    errors.append(f"HLSL {tag}: VS + PS usam {sum(map(len, stages))} {kind} (limite {limit}): VS {stages[0]}, PS {stages[1]}")


def check_glsl(errors):
    """No OpenGL, UBO, SSBO e textura/imagem tem namespaces de binding separados: so comparamos dentro do tipo."""
    d = os.path.join(SHADERS, "glsl")
    if not os.path.isdir(d):
        return
    decl = re.compile(r'layout\s*\(\s*binding\s*=\s*(\d+)[^)]*\)\s*(uniform|buffer)\s+(\w+)?\s*(\w+)?')
    for name in sorted(os.listdir(d)):
        if not name.endswith(".glsl"):
            continue
        text = open(os.path.join(d, name), encoding="utf-8").read()
        seen = {}
        for m in decl.finditer(text):
            b, kw, a, c = int(m.group(1)), m.group(2), m.group(3) or "", m.group(4) or ""
            if kw == "buffer":
                kind = "ssbo"
            elif a.startswith("sampler") or a.startswith("image") or c.startswith("sampler") or c.startswith("image"):
                kind = "textura"
            else:
                kind = "ubo"
            seen.setdefault((kind, b), []).append(c or a)
        for (kind, b), owners in sorted(seen.items()):
            if len(owners) > 1:
                errors.append(f"GLSL {name}: {kind} binding {b} usado por {', '.join(owners)}")


def engine_code():
    code = ""
    for top in ("engine", "apps"):
        for base, _, files in os.walk(os.path.join(ROOT, top)):
            for f in files:
                if f.endswith((".hpp", ".cpp")):
                    code += open(os.path.join(base, f), encoding="utf-8", errors="replace").read()
    return code


def check_samplers(errors, code):
    fixed = set(re.findall(r'\{\s*"(\w+)"\s*,\s*\{\s*[\w:]*FilterMode::', code))
    for name in sorted(f for f in os.listdir(HLSL) if f.endswith(".hlsl")):
        src = active_lines(flatten(os.path.join(HLSL, name), set()), set())   # TOOL_COMBINED_SAMPLERS (OpenGL) fica de fora
        for s in sorted(set(re.findall(r'^\s*SamplerState\s+(\w+)', src, re.M)) - fixed - UNUSED_SAMPLERS):
            errors.append(f"HLSL {name}: sampler {s} fora de PipelineDesc::immutableSamplers")


SSBO = re.compile(r'\b(?:RW)?(?:StructuredBuffer|ByteAddressBuffer)\b\s*(?:<[^;>]*>)?\s*(\w+)\s*(?::\s*register|;)')
FUNC = re.compile(r'^[ \t]*(?:\[[^\]\n]*\]\s*)*(?:static\s+|inline\s+)*\w+\s+(\w+)\s*\([^;{}]*\)\s*(?::\s*\w+\s*)?\{', re.M)


CBUFFER = re.compile(r'\bcbuffer\s+(\w+)[^{;]*\{(.*?)\}', re.S)
LOCAL = re.compile(r'\b(?:float|half|int|uint|bool)(?:\d(?:x\d)?)?\s+(\w+[^;(){]*)')
COMMENT = re.compile(r'//[^\n]*|/\*.*?\*/', re.S)


def words_by_entry(src, is_entry):
    """{entrada: palavras que ela alcanca, seguindo as chamadas de funcao}. src sem comentarios."""
    words, entries = {}, []
    for m in FUNC.finditer(src):
        depth, i = 1, m.end()
        while depth and i < len(src):
            depth += (src[i] == '{') - (src[i] == '}')
            i += 1
        # Fora da conta: x.campo e o que a funcao declara (parametro ou variavel), que esconde o nome global.
        local = {n for d in LOCAL.findall(src[m.start():i]) for n in re.findall(r'(\w+)\s*(?:=[^,;]*)?(?:,|$)', d)}
        words.setdefault(m.group(1), set()).update(set(re.findall(r'(?<![\w.])\w+', src[m.end():i])) - local)   # sobrecargas juntas
        if is_entry(m):
            entries.append(m.group(1))
    out = {}
    for e in entries:
        seen, todo = set(), [e]
        while todo:
            f = todo.pop()
            if f not in seen:
                seen.add(f)
                todo += words[f] & words.keys()
        out[e] = set().union(*(words[f] for f in seen))
    return out


def ssbos_by_entry(src):
    """{entrada de compute: buffers de armazenamento que ela alcanca}."""
    src = COMMENT.sub('', src)
    buffers = set(SSBO.findall(src))
    compute = lambda m: re.search(r'\[numthreads', src[max(0, m.start() - 80):m.start(1)], re.I)
    return {e: sorted(buffers & w) for e, w in words_by_entry(src, compute).items()}


def graphics_buffers(src):
    """[(tipo, limite, (pior VS, pior PS))]. Nao sabe quais entradas formam par: soma o pior caso de cada estagio."""
    src = COMMENT.sub('', src)
    members = {name: set(re.findall(r'(\w+)\s*(?:\[[^\]]*\])?\s*;', body)) for name, body in CBUFFER.findall(src)}
    ssbo = set(SSBO.findall(src))
    ubo_of = lambda w: sorted(n for n, m in members.items() if m & w)
    reach = {s: list(words_by_entry(src, lambda m, s=s: m.group(1).startswith(s) or m.group(1).endswith(s)).values()) or [set()]
             for s in ("VS", "PS")}
    worst = lambda f: tuple(max((f(w) for w in reach[s]), key=len) for s in ("VS", "PS"))
    return [("cbuffers", UBO_LIMIT, worst(ubo_of)), ("buffers de armazenamento", SSBO_LIMIT, worst(lambda w: sorted(ssbo & w)))]


def check_ssbos(errors, code):
    for base, _, files in os.walk(SHADERS):
        for f in sorted(files):
            if not f.endswith(".hlsl") or f.split(".")[0] not in code or base == SHADERS:   # os da raiz nao sao carregados
                continue
            src = active_lines(flatten(os.path.join(base, f), set()), set())
            for entry, used in ssbos_by_entry(src).items():
                if len(used) > SSBO_LIMIT:
                    errors.append(f"HLSL {f} [{entry}]: {len(used)} buffers de armazenamento (limite {SSBO_LIMIT}): {', '.join(used)}")


def main():
    errors = []
    code = engine_code()
    check_samplers(errors, code)
    check_ssbos(errors, code)
    check_hlsl(errors)
    check_glsl(errors)
    if errors:
        print("Conflitos de binding:")
        for e in errors:
            print("  " + e)
        return 1
    print("Bindings sem conflito (HLSL por variante e GLSL por arquivo).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
