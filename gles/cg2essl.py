#!/usr/bin/env python3
"""OpenSK-Vita's Cg programs as GLSL ES 3.10, for the SceGxm layer in this folder (gxm_gles.c).

  cg2essl.py --upstream DIR --c OUT.c [--dump DIR] [--only NAME]

The sources are read from an OpenSK-Vita checkout, nothing of them is kept here. OUT.c holds
  - gxc_program_table[]: what every program reads, in the format of upstream's engine/gfx/gxmcheck/program_table.py, which
    works most of it out. Uniforms of the default buffer are laid out as GLSL ES wants them (std140), 16 bytes each.
  - kes_programs[]: name, GLSL ES text, and the varyings with their sizes.

How a program is carried over:
  - half is mediump, float is highp.
  - BUFFER[0], BUFFER[1] and the default buffer are uniform blocks at bindings 0, 1, 2 (vertex) and 4, 5, 3 (fragment): SceGxm
    can give the two stages different memory. Two blocks of a program must not have a member of the same name, so those of a
    fragment program get an f_.
  - main keeps its body and becomes a function; a new main hands it the inputs. GXM's clip space has z in 0..w and its
    pictures start at the top, so the new main turns y over and stretches z.
  - A varying is as wide as the vertex program writes it. gxm_gles.c puts T_<semantic> (type) and G_<semantic>(v) (what the
    fragment program asked for) before the text of a fragment program."""
import argparse
import concurrent.futures
import glob
import os
import re
import sys

import cpp

HERE = os.path.dirname(os.path.abspath(__file__))
RENAME = {"lerp": "mix", "frac": "fract", "rsqrt": "inversesqrt", "tex2D": "texture", "texCUBE": "texture", "ddx": "dFdx",
          "ddy": "dFdy", "samplerCUBE": "samplerCube", "fmod": "cg_fmod", "atan2": "atan"}
RESERVED = {"flat", "sample", "smooth", "patch", "input", "output", "filter", "common", "active", "buffer", "shared", "noise",
            "varying", "attribute", "texture", "mix", "fract", "partition", "resource", "centroid", "coherent", "image", "using"}
TYPE = re.compile(r"(float|half|fixed|int|bool)([234])?(?:x([234]))?$")
IDENT = re.compile(r"[A-Za-z_]\w*$")
NUMBER = re.compile(r"(?:\d|\.\d)")
COMPARE = {"==": "equal", "!=": "notEqual", "<": "lessThan", ">": "greaterThan", "<=": "lessThanEqual", ">=": "greaterThanEqual"}

PRELUDE = """
#define saturate(x) clamp(x, 0.0, 1.0)
vec4 tex2Dlod(sampler2D s, vec4 t) { return textureLod(s, t.xy, t.w); }
vec4 mul(mat4 m, vec4 v) { return v * m; }
mediump float h_1(mediump float v) { return v; }
mediump vec2 h_2(mediump vec2 v) { return v; }
mediump vec2 h_2(mediump float v) { return vec2(v); }
mediump vec2 h_2(mediump vec3 v) { return v.xy; }
mediump vec2 h_2(mediump vec4 v) { return v.xy; }
mediump vec3 h_3(mediump vec3 v) { return v; }
mediump vec3 h_3(mediump float v) { return vec3(v); }
mediump vec3 h_3(mediump vec4 v) { return v.xyz; }
mediump vec4 h_4(mediump vec4 v) { return v; }
mediump vec4 h_4(mediump float v) { return vec4(v); }
vec3 cg_xxx(float v) { return vec3(v); }
mediump float kes_fade(mediump float k) { if (k <= 0.0) return 1.0; highp float w = 1.0 / gl_FragCoord.w; return clamp((w * (1.0 - gl_FragCoord.z) / max(1.0 - KES_LAST_DEPTH, 1e-6) - w) * k, 0.0, 1.0) * clamp(w * 0.004 - 0.1, 0.0, 1.0); }
mediump vec4 kes_land(sampler2D s, highp vec2 t) { return texture(s, t, KES_LAND < 2 ? 0.0 : -0.75); }
mediump vec4 kes_lean(sampler2D s, highp vec2 t) { return texture(s, t, KES_LAND < 2 ? 0.0 : -0.5); }
"""


def glsl_type(t):
    m = TYPE.match(t)
    if not m:
        return RENAME.get(t, t)
    base, n, cols = m[1], m[2], m[3]
    if cols:
        return "mat" + n if n == cols else "mat%sx%s" % (cols, n)
    if base in ("int", "bool"):
        return base if not n else ("ivec" if base == "int" else "bvec") + n
    return "vec" + n if n else "float"


def comps(t):
    m = TYPE.match(t)
    return int(m[2] or 1)


def is_half(t):
    return t.startswith(("half", "fixed"))


def decl_type(t, stage):
    if t.startswith("sampler"):
        return RENAME.get(t, t)
    g = glsl_type(t)
    return "mediump " + g if is_half(t) else g


class Translator:
    def __init__(self, pt, stage):
        self.pt, self.stage = pt, stage
        self.width = {}  # of the variables seen so far

    def operand(self, ts, i):
        """end of the unary expression that starts at i"""
        while ts[i] in ("-", "+", "!"):
            i += 1
        if ts[i] == "(":
            i = self.pt.match(ts, i, ")") + 1
            # a cast in front of another operand
            if i < len(ts) and TYPE.match(ts[i - 2]) and ts[i - 3] == "(" and (ts[i] == "(" or IDENT.match(ts[i]) or NUMBER.match(ts[i])):
                return self.operand(ts, i)
        else:
            i += 1
        while i < len(ts):
            if ts[i] == ".":
                i += 2
            elif ts[i] == "[":
                i = self.pt.match(ts, i, "]") + 1
            elif ts[i] == "(":
                i = self.pt.match(ts, i, ")") + 1
            else:
                break
        return i

    def fits(self, t, value):
        """does the start value of a declaration have the declared width? Cg cuts a longer vector, and spreads a number"""
        n = comps(t)
        if len(value) == 1 and NUMBER.match(value[0]):
            return n == 1
        k = self.width.get(value[0], 0)
        return k <= n or (len(value) > 1 and value[1] in (".", "["))

    def expr(self, ts):
        out, i = [], 0
        while i < len(ts):
            t = ts[i]
            if TYPE.match(t) and i + 3 < len(ts) and IDENT.match(ts[i + 1]):
                self.width[ts[i + 1]] = comps(t)
                if ts[i + 2] == "=":
                    end, depth = i + 3, 0
                    while not (depth == 0 and ts[end] in (";", ",")):
                        depth += (ts[end] in "([{") - (ts[end] in ")]}")
                        end += 1
                    if not self.fits(t, ts[i + 3:end]):
                        ts = ts[:i + 3] + [t, "("] + ts[i + 3:end] + [")"] + ts[end:]
            if t == "(" and not (i and (IDENT.match(ts[i - 1]) and ts[i - 1] != "return")):
                end = self.pt.match(ts, i, ")")
                if ts[end + 1:end + 3] == [".", "xxx"]:
                    out += ["cg_xxx", "("] + self.expr(ts[i + 1:end]) + [")"]
                    i = end + 3
                    continue
            prev = ts[i - 1] if i else ""
            nxt = ts[i + 1] if i + 1 < len(ts) else ""
            if t == "(" and nxt and TYPE.match(nxt) and i + 2 < len(ts) and ts[i + 2] == ")":
                end = self.operand(ts, i + 3)
                inner = ts[i + 3:end]
                out += self.cast(nxt, inner)
                i = end
                continue
            if TYPE.match(t):
                if nxt == "(":
                    out.append(glsl_type(t))
                else:
                    out.append(decl_type(t, self.stage))
            elif t == "const" and prev in ("", ";", "{", "}", ")"):
                pass  # GLSL ES wants a constant expression behind it
            elif NUMBER.match(t):
                out.append(self.number(t))
            elif prev == "." or not IDENT.match(t):
                out.append(t)
            elif t in RENAME:
                out.append(RENAME[t])
            elif t in RESERVED:
                out.append(t + "_")
            else:
                out.append(t)
            i += 1
        return out

    @staticmethod
    def number(t):
        t = re.sub(r"[fhx]$", "", t)
        return t

    def cast(self, t, inner):
        n = comps(t)
        if inner[0] == "(" and self.pt.match(inner, 0, ")") == len(inner) - 1 and n > 1:
            depth = 0
            for k in range(1, len(inner) - 1):
                depth += (inner[k] in "([{") - (inner[k] in ")]}")
                if depth == 0 and inner[k] in COMPARE:
                    return [glsl_type(t), "(", COMPARE[inner[k]], "("] + self.expr(inner[1:k]) + [","] + self.expr(inner[k + 1:-1]) + [")", ")"]
        name = "h_%d" % n if is_half(t) and self.stage == "f" else glsl_type(t)
        return [name, "("] + self.expr(inner) + [")"]


def join(ts):
    out = ""
    for t in ts:
        if t in (";", "{", "}"):
            out += t + "\n"
        else:
            if out and out[-1] not in "\n(.[" and t not in (")", "]", ".", "[", ",", "("):
                out += " "
            out += t
    # no line breaks inside for (;;)
    return re.sub(r"for\(([^{\n]*;)\n ?([^{\n]*;)\n ?", r"for (\1 \2 ", out)


def functions_in_order(pt, text):
    """(return type, name, parameter tokens, semantic, body tokens) of every function, and the other top-level declarations"""
    ts = pt.TOKEN.findall(text)
    out, i = [], 0
    while i < len(ts):
        if ts[i] == ";":
            i += 1
            continue
        j = i
        while ts[j] not in ";({=":
            j += 1
        if ts[j] == "(" and ts[j - 1] != "BUFFER":
            end = pt.match(ts, j, ")")
            k = end + 1
            sem = []
            while ts[k] not in "{;":
                sem.append(ts[k])
                k += 1
            if ts[k] == ";":
                i = k + 1
                continue
            stop = pt.match(ts, k, "}")
            out.append(("f", [t for t in ts[i:j - 1] if t not in ("inline", "static")], ts[j - 1], ts[j + 1:end], "".join(sem[1:]), ts[k + 1:stop]))
            i = stop + 1
            continue
        j = i
        while ts[j] != ";":
            j = pt.match(ts, j, "}") + 1 if ts[j] == "{" else j + 1
        if "uniform" not in ts[i:j]:
            out.append(("d", ts[i:j]))
        i = j + 1
    return out


def sem_name(s):
    return {"COLOR": "COLOR0", "TEXCOORD": "TEXCOORD0"}.get(s, s)


def convert(pt, path, defines, name):
    text = source(path, defines)
    prog = from_text(pt, path, defines, name)
    stage = prog.stage
    tr = Translator(pt, stage)
    globals_, functions = pt.parse_file(text)
    main = functions["main"]
    live = {a[0] for a in prog.attrs} | {u[0] for u in prog.uniforms} | {s[0] for s in prog.samplers}
    blocks, dead = {}, []

    used, todo = set(), ["main"]
    while todo:
        f = todo.pop()
        if f not in used:
            used.add(f)
            todo += [t for t in functions[f].body if t in functions]

    # the default buffer: every uniform in whole float4, in the table's order
    uniforms, words = [], 0
    for (uname, buf, off, t, c, array, mask) in prog.uniforms:
        q = next(p for p in globals_ + main.params if p.name == uname)
        if buf == pt.DEFAULT_BUFFER:
            m = TYPE.match(q.type)
            rows = array
            uniforms.append((uname, buf, words, "f32", c, array, mask))
            size = 16 * rows if q.dims or m[3] or c > 2 else 16
            decl = "layout(row_major) highp %s %s" % (glsl_type(q.type), uname) if m[3] else \
                "%s%s %s%s" % ("highp ", glsl_type(q.type), uname, "[%d]" % array if q.dims else "")
            if q.dims and c != 4:
                raise SystemExit(name + ": array of " + q.type)
            blocks.setdefault(buf, []).append(decl)
            if not m[3] and c < 4: # up to the next 16 bytes
                blocks[buf].append("highp %s pad_%s%d" % ({1: "float", 2: "vec2", 3: "vec3"}[4 - c] if c != 1 else "float", stage, words))
                if c == 1:
                    blocks[buf] += ["highp float pad_%s%d" % (stage, words + 1), "highp float pad_%s%d" % (stage, words + 2)]
            words += size // 4
        else:
            uniforms.append((uname, buf, off, t, c, array, mask))
            blocks.setdefault(buf, []).append("highp vec4 %s[%d]" % (uname, array))
    prog.uniforms, prog.default = uniforms, words

    out = []
    if stage == "v":
        out.append("precision highp float;\nprecision highp int;\nprecision highp sampler2D;")
    else:
        hi = "highp" if name.startswith("shadow") else "mediump"
        out.append("precision highp float;\nprecision highp int;\nprecision %s sampler2D;\nprecision mediump samplerCube;" % hi)
    out.append(PRELUDE)
    for buf, members in sorted(blocks.items()):
        binding = {0: 0, 1: 1, pt.DEFAULT_BUFFER: 2}[buf] if stage == "v" else {0: 4, 1: 5, pt.DEFAULT_BUFFER: 3}[buf]
        if stage == "f":
            out += ["#define %s f_%s" % (u[0], u[0]) for u in uniforms if u[1] == buf]
        out.append("layout(std140, binding = %d) uniform B%d { %s; };" % (binding, binding, "; ".join(members)))

    def dead_decl(q):
        g = glsl_type(q.type)
        if q.dims:
            return "const %s %s[%d] = %s[%d](%s);" % (g, q.name, q.dims[0], g, q.dims[0], ", ".join([g + "(0.0)"] * q.dims[0]))
        return "const %s %s = %s(0.0);" % (g, q.name, g)

    varyings, call = [], []
    params = []
    body_pre, body_post = [], []
    for q in globals_:
        if q.name not in live and not q.type.startswith("sampler"):
            out.append(dead_decl(q))
    for q in list(globals_) + main.params:
        if q.type.startswith("sampler") and ("uniform" in q.quals or q in globals_):
            if stage == "v":  # both programs may name one sampler, and have it in different places: Mesa does not link that
                out.append("#define %s v_%s" % (q.name, q.name))
            if q.name in live:
                unit = next(s[1] for s in prog.samplers if s[0] == q.name)
                out.append("layout(binding = %d) uniform %s %s;" % (unit + (8 if stage == "v" else 0), RENAME.get(q.type, q.type), q.name))
            else:
                out.append("uniform %s %s;" % (RENAME.get(q.type, q.type), q.name))
    for q in main.params:
        if q.type.startswith("sampler"):
            continue
        if "uniform" in q.quals:
            if q.name not in live:
                out.append(dead_decl(q))
            continue
        g, sem, n = glsl_type(q.type), sem_name(q.semantic), comps(q.type)
        pname = q.name + "_" if q.name in RESERVED else q.name
        params.append("%s%s %s" % ("out " if "out" in q.quals else "", decl_type(q.type, stage), pname))
        local = "p_" + q.name
        if stage == "v":
            if "out" in q.quals:
                body_pre.append("%s %s;" % (decl_type(q.type, stage), local))
                if sem == "POSITION":
                    body_post.append("gl_Position = vec4(%s.x, -%s.y, 2.0 * %s.z - %s.w, %s.w);" % ((local,) * 5))
                else:
                    varyings.append((sem, n))
                    out.append("out %s%s v_%s;" % ("mediump " if is_half(q.type) else "highp ", g, sem))
                    body_post.append("v_%s = %s;" % (sem, local))
                call.append(local)
            elif q.name in live:
                reg = next(a[1] for a in prog.attrs if a[0] == q.name)
                out.append("layout(location = %d) in highp %s a_%s;" % (reg // 4, g, q.name))
                call.append("a_" + q.name)
            else:
                call.append(g + "(0.0)")
        else:
            if sem == "DEPTH":
                call.append("gl_FragDepth")
            elif sem == "WPOS":
                call.append("vec4(gl_FragCoord.xy * KES_WPOS, gl_FragCoord.zw)")
            elif sem == "FACE":
                call.append("(gl_FrontFacing ? 1.0 : -1.0)")
            else:
                varyings.append((sem, n))
                out.append("in %s T_%s v_%s;" % ("mediump" if is_half(q.type) else "highp", sem, sem))
                call.append("G_%s(v_%s)" % (sem, sem))

    for item in functions_in_order(pt, text):
        if item[0] == "d":
            ts = [x for x in item[1] if x != "static"] + [";"]
            out.append(join(["const" if x == "const" else y for x, y in zip(ts, tr.expr(ts))][:-1]) + ";")
            continue
        _, ret, fname, ptoks, _, body = item
        if fname not in used:
            continue
        rtype = decl_type(ret[-1], stage) if ret[-1] != "void" else "void"
        tr.width = {}
        for p in functions[fname].params:
            if TYPE.match(p.type):
                tr.width[p.name] = comps(p.type)
        if fname == "main":
            plist = ", ".join(params)
            fname = "cg_main"
        else:
            ps = []
            for p in pt.split_commas(ptoks):
                if p == ["void"]:
                    continue
                q = pt.parse_param(p)
                dims = "".join("[%d]" % d for d in q.dims)
                qual = "inout " if "inout" in q.quals else "out " if "out" in q.quals else ""
                pname = q.name + "_" if q.name in RESERVED else q.name
                ps.append("%s%s %s%s" % (qual, decl_type(q.type, stage), pname, dims))
            plist = ", ".join(ps)
        out.append("%s %s(%s)\n{\n%s}" % (rtype, fname, plist, join(tr.expr(body))))
        if fname == "cg_main":
            main_ret = rtype
    if stage == "v":
        out.append("void main()\n{\n%s\ncg_main(%s);\n%s\n}" % ("\n".join(body_pre), ", ".join(call), "\n".join(body_post)))
    else:
        n = {"float": 1, "vec2": 2, "vec3": 3, "vec4": 4}[main_ret.split()[-1]]
        out.insert(1, "layout(location = 0) out mediump vec4 kes_colour;")
        pad = {1: "vec4(%s, 0.0, 0.0, 1.0)", 2: "vec4(%s, 0.0, 1.0)", 3: "vec4(%s, 1.0)", 4: "%s"}[n]
        out.append("void main()\n{\nkes_colour = %s;\n}" % (pad % ("cg_main(%s)" % ", ".join(call))))
    if stage == "f":
        out = plain_constants(out, name)
    at = out.index(PRELUDE)
    rest = "\n".join(out[at + 1:])
    out[at] = "\n".join(l for l in PRELUDE.splitlines() if l and re.search(r"\b%s\b" % re.search(r"(\w+)\(", l)[1], rest))
    prog.essl = "\n".join(out) + "\n"
    prog.vary = varyings
    return prog


FINE = {"kF17", "kF34"}  # the sky's sun: a power of something very near 1


def plain_constants(out, name):
    """Uniform blocks in a fragment program cost libmali 5 us of processor and 1.5 us of graphics chip for every draw; a handful of
    plain uniforms of half precision cost nothing. No program reads more than eight float4, so each becomes a uniform of its own,
    named after its buffer (F: uFrame, M: uMat, D: the default buffer) and place, which gxm_gles.c goes by."""
    found, keep, short = {}, [], {}
    for l in out:
        m = re.match(r"layout\(std140, binding = (\d)\) uniform B\d \{ (.*); \};$", l)
        if not m:
            if not re.match(r"#define (\w+) f_\1$", l):
                keep.append(l)
            continue
        letter, word = {"4": "F", "5": "M", "3": "D"}[m[1]], 0
        for d in m[2].split("; "):
            q = re.fullmatch(r"highp (float|vec[234]) (\w+)(\[\d+\])?", d)
            if not q or (q[3] and letter == "D"):
                raise SystemExit("%s: what to do with %s?" % (name, d))
            if letter != "D":
                short[q[2]] = letter
                continue
            n = 1 if q[1] == "float" else int(q[1][3])
            if not q[2].startswith("pad_"):
                k = "kD%d" % (word // 4)
                found[k] = "highp"
                keep.append("#define %s %s%s" % (q[2], k, "" if n == 4 else "." + "xyzw"[word % 4:word % 4 + n]))
            word += n

    def one(m):
        k = "k%s%d" % (short[m[1]], sum(int(x) for x in m[2].split("+")))
        found[k] = "highp" if k in FINE else "mediump"
        return k
    if short:
        keep = [re.sub(r"\b(%s)\[([\d +]+)\]" % "|".join(short), one, l) for l in keep]
        if any(re.search(r"\b(%s)\b" % "|".join(short), l) for l in keep):
            raise SystemExit(name + ": a constant that is not read by number")
    at = keep.index(PRELUDE) + 1
    return keep[:at] + ["uniform %s vec4 %s;" % (p, k) for k, p in sorted(found.items())] + keep[at:]


class FakeRun:
    """program_table.py runs a C compiler for its preprocessor; ours answers instead"""

    def __init__(self, text):
        self.stdout = text


# the local map's picture has our size, and goes to the screen's edges (kes_screen.c)
CHANGES = {"localmap_f.cg": [("float2(0.5 / 640.0, 0.5 / 368.0)", "0.5 / float2(textureSize(uFont, 0))"), (" * rim.x * rim.y", "")],
           # snow on distant rock ends where the rock's own picture has its cracks and edges, and is not one flat colour
           "lodsnowpx_f.cg": [("vSnowDir.yz) + vSnowDir.w)", "vSnowDir.yz) + vSnowDir.w + 0.7 - 4.0 * d.g)"),
                              ("vSnow, w)", "vSnow * (0.8 + 0.5 * d.g), w)")]}


def softened(path, text, defines):
    """Skyrim fades mist out before what stands behind it and what it is about to pass through; upstream has no depth to do so.
    kes_fade (PRELUDE) does, by what gfx_resource.c puts into the material (screen.py)"""
    abi = open(os.path.join(os.path.dirname(path), "shader_abi.h"), encoding="utf-8").read()
    row = re.search(r"#define\s+OSK_M_EXTRA1\s+(\d+)", abi)
    head, main, body = text.rpartition("half4 main(")
    if not main or not row:
        raise SystemExit(path + ": another version of OpenSK-Vita?")
    all_of_it = "OSK_OVER=1" in defines or path.endswith("_sum_f.cg")  # what is written is colour x alpha
    kept = "c * kes_fade(k)" if all_of_it else "half4(c.rgb, c.a * kes_fade(k))"
    body = re.sub(r"\breturn\s+([^;]+);", r"return kes_softened(\1, (half)uMat[%s].z);" % row[1], body)
    return head + "half4 kes_softened(half4 c, half k) { return %s; }\n" % kept + main + body


def slanted(path, text):
    """The land lies flat before the eye, and one sample of its texture is a smear there. The original filters it along its slant
    (iMaxAnisotropy); a Vita cannot, and neither can a Mali-G31. kes_land (PRELUDE) takes its sample from a sharper level (gxm_gles.c: KES_LAND is 1,
    nothing of this, where the chip has such a filter itself). To work the slant out for every pixel cost that chip 1.6 ms of a picture."""
    text, n = re.subn(r"tex2D\((uLayer\d|uDiffuse), vUV\)", r"kes_land(\1, vUV)", text)
    if not n:
        raise SystemExit(path + ": another version of OpenSK-Vita?")
    return text


def soft_skin(path, text):
    """Light goes a little into skin and comes out behind the edge of the shade. The original adds that for every lamp, upstream for the
    sun only: a lamp from the side drew its edge down the middle of a face. The formula is the sun's (inc_litnm_vert.cg)"""
    abi = open(os.path.join(os.path.dirname(path), "shader_abi.h"), encoding="utf-8").read()
    row = re.search(r"#define\s+OSK_M_PARAMS\s+(\d+)", abi)
    lamp = r"(\(half3\)uFrame\[[^]]+\]\.rgb)"
    two = (r"half2 nd = max\((half2\(dot\(n, vL0\.xyz\), dot\(n, vL1\.xyz\)\)), \(half2\)0\.0\);\s*half2 k = [^;]+;\s*direct \+= " + lamp + r" \* k\.x \+\s*" + lamp + r" \* k\.y;",
           r"half2 kes_a = \1 * rsqrt(max(dd, (half2)0.0001)), kes_f = saturate((half2)1.0 - dd);"
           r" half2 k = kes_f * max(kes_a, (half2)0.0), kes_s = kes_f * kes_soft(kes_a, (half)uMat[%s].z);"
           r" direct += \2 * k.x + \3 * k.y + ss.rgb * (\2 * kes_s.x + \3 * kes_s.y);")
    one = (r"direct \+= " + lamp + r" \* \(saturate\(\(half\)1\.0 - d0\) \* rsqrt\(max\(d0, \(half\)0\.0001\)\) \* max\(dot\(n, vL0\.xyz\), \(half\)0\.0\)\);",
           r"half kes_a = dot(n, vL0.xyz) * rsqrt(max(d0, (half)0.0001)), kes_f = saturate((half)1.0 - d0);"
           r" direct += \1 * (kes_f * max(kes_a, (half)0.0)) + ss.rgb * \1 * (kes_f * kes_soft((half2)kes_a, (half)uMat[%s].z).x);")
    head, main, body = text.rpartition("half4 main(")
    found = 0
    for old, new in (two, one):
        if row:
            body, n = re.subn(old, new.replace("%s", row[1]), body)
            found += n
    if not main or found != 1:
        raise SystemExit(path + ": another version of OpenSK-Vita?")
    return head + """half2 kes_soft(half2 a, half w) {
    half2 s = saturate((a + w) / ((half)1.0 + w)), c = saturate(a);
    return saturate(s * s * ((half)3.0 - (half)2.0 * s) - c * c * ((half)3.0 - (half)2.0 * c));
}
""" + main + body


def snowy(path, text):
    """Snow, moss and ice that lie on rocks and roofs (osk/snow.h). The original decides for every pixel: the slope of the surface there, its normal map
    included, against the game's noise, and what is over the line is snow and nothing else. Upstream mixes the snow's colour in by the vertex, a quarter
    of it at least and never all: a smooth grey lump. Here the vertex hands on the slope, and the pixel decides. Far off, where nothing has its normal
    map, what the texture paints darker than its surroundings is a crack and bare first"""
    abi = open(os.path.join(os.path.dirname(path), "shader_abi.h"), encoding="utf-8").read()
    row = {k: re.search(r"#define\s+%s\s+(\d+)" % k, abi) for k in ("OSK_M_POS_SCALE", "OSK_M_POS_BIAS")}
    near = os.path.basename(path).startswith("litnm_")
    def sub(old, new, text, count=1):
        text, n = re.subn(old, new, text)
        if n != count:
            raise SystemExit(path + ": another version of OpenSK-Vita? (%s)" % old)
        return text
    if not all(row.values()):
        raise SystemExit(path + ": another version of OpenSK-Vita?")
    if path.endswith("_v.cg"):
        m = re.search(r"float cover = osk_snow_mean\((?:dot\(n, (uDraw\[[\d +]+\])\.xyz\)|n\.z \* uSnow\.x) \* aColor\.a \+ ([\w\[\]. +]+)\);", text)
        tint = re.search(r"osk_cover_tint\(([^,]+), cover\)", text)
        if not m or not tint:
            raise SystemExit(path + ": another version of OpenSK-Vita?")
        up = (lambda v: "dot(%s, %s.xyz)" % (v, m[1])) if m[1] else (lambda v: "%s.z * uSnow.x" % v)
        slope = "%s, %s, %s" % (up("t"), up("b"), up("n")) if near else "0.0, 0.0, " + up("n")
        text = text.replace(tint[0], "half3(1.0, 1.0, 1.0)")
        text = text.replace(m[0], m[0] + """
    kSnow = half4((half3)(float3(%s) * aColor.a), (half)(%s));
    kSnowAt = (aPos.xy * uMat[%s].xy + uMat[%s].xy) * 0.02;
    kSnowRgb = half3(0.445, 0.483, 0.525) * osk_cover_tint(%s, 1.0);""" % (slope, m[2], row["OSK_M_POS_SCALE"][1], row["OSK_M_POS_BIAS"][1], tint[1]))
        return sub(r"(out float2 vUV : TEXCOORD0,)", r"\1 out half4 kSnow : TEXCOORD10, out float2 kSnowAt : TEXCOORD11, out half3 kSnowRgb : TEXCOORD12,", text)
    text = sub(r"main\(float2 vUV : TEXCOORD0,", "main(float2 vUV : TEXCOORD0, half4 kSnow : TEXCOORD10, float2 kSnowAt : TEXCOORD11, half3 kSnowRgb : TEXCOORD12, "
               "uniform sampler2D uSnowNoise : TEXUNIT5,", text)
    # the noise's values from 0.161 to 0.688 are 0 to 1 of the ramp
    slope = "dot(n, kSnow.xyz)" if near else "kSnow.z + (half)12.0 * (d.g - (half)tex2Dlod(uDiffuse, float4(vUV, 0.0, 6.0)).g)"
    text = sub(r"d\.rgb = lerp\(d\.rgb, half3\(0\.445, 0\.483, 0\.525\), v(?:VC|Sun)\.a\);", """{
        float kes_s = %s + kSnow.w - ((half)tex2D(uSnowNoise, kSnowAt).r * (half)1.8975 - (half)0.3055);
        d.rgb = lerp(d.rgb, kSnowRgb, (half)saturate(kes_s / max(abs(ddx(kes_s)) + abs(ddy(kes_s)), 0.1) + 0.5));
    }""" % slope, text)
    if not near and "uShadowMap" not in text: # lit_snow_nosh_v does not hand this on
        text = sub(r"half4 vSun : TEXCOORD6,", "", text)
    return text


def relief(path, text):
    """What is carved or cracked shows it in the shade, too: the light from all around is another for every slope (DirectionalAmbient), and the original
    takes the normal map's. Upstream takes the vertex's: under a cloud, in the shadow and at night all was flat. Here the vertex hands on by how much that
    light changes with the slope (its brightness, as a share of what arrives there), and the pixel goes by its own normal. Nothing handed on = no change"""
    abi = open(os.path.join(os.path.dirname(path), "shader_abi.h"), encoding="utf-8").read()
    if path.endswith("_v.cg"):
        own = "osk_d_ambient(uDraw, n)" in text
        row = re.search(r"#define\s+%s\s+(\d+)" % ("OSK_D_AMB" if own else "OSK_F_AMBIENT"), abi)
        text, n = re.subn(r"(?<!\w)(vAmb = half4\(\(half3\)amb \* )", r"""{
        float3 kes_w = %s;
        kAmb = (half4)(float4(dot(kes_w, t), dot(kes_w, b), dot(kes_w, %s), -dot(kes_w, n)) / max(dot(amb, float3(0.3, 0.59, 0.11)), 0.001));
    }
    \1""" % (" + ".join("%s[%d].xyz * %s" % ("uDraw" if own else "uFrame", int(row[1]) + i, k) for i, k in enumerate(("0.3", "0.59", "0.11"))),
            "bn" if re.search(r"float3 bn\b", text) else "n"), text)
        text, m = re.subn(r"(out float2 vUV : TEXCOORD0,)", r"\1 out half4 kAmb : TEXCOORD13,", text)
    else:
        text, n = re.subn(r"half3 c = d\.rgb \* \(vAmb\.rgb \+", "half3 c = d.rgb * (vAmb.rgb * max((half)1.0 + dot(n, kAmb.xyz) + kAmb.w, (half)0.0) +", text)
        text, m = re.subn(r"main\(float2 vUV : TEXCOORD0,", "main(float2 vUV : TEXCOORD0, half4 kAmb : TEXCOORD13,", text)
    if n != 1 or m != 1:
        raise SystemExit(path + ": another version of OpenSK-Vita?")
    return text


def source(path, defines):
    """the program's text, with our changes"""
    text = cpp.run(path, [os.path.dirname(path)], defines)
    for old, new in CHANGES.get(os.path.basename(path), []):
        if text.count(old) != 1:
            raise SystemExit(path + ": another version of OpenSK-Vita?")
        text = text.replace(old, new)
    if re.fullmatch(r"effect2?_(?!at_).*f\.cg|effect2?_f\.cg", os.path.basename(path)):
        text = softened(path, text, defines)
    if re.fullmatch(r"terrain\d?(_nosh)?_f\.cg|lodmsn(_cut)?_f\.cg", os.path.basename(path)):
        text = slanted(path, text)
    if re.fullmatch(r"lit(nm)?_(?!.*(at_|facegen|tint|eye|veil)).*f\.cg", os.path.basename(path)) and "OSK_ALPHA_TEST=1" not in defines: # paving, floors, walls: one sample, but a sharper one
        text = text.replace("tex2D(uDiffuse, vUV)", "kes_lean(uDiffuse, vUV)")
    if re.fullmatch(r"litnm_.*[vf]\.cg", os.path.basename(path)):
        text = relief(path, text)
    if re.fullmatch(r"lit(nm)?_snow_.*[vf]\.cg", os.path.basename(path)):
        text = snowy(path, text)
    if re.fullmatch(r"litnm_.*_ss_.*pl[12]_.*f\.cg", os.path.basename(path)):
        text = soft_skin(path, text)
    if os.path.basename(path).startswith("lit_decal_at_"): # paving, straw, dirt laid over the ground: blended, but there or not there, in steps
        text, n = re.subn(r"\ba = \(a > (\(half\)uMat\[[^]]+\]\.x)\) \? \(half\)1\.0 : \(half\)0\.0;",
                          r"float kes_a = a; a = (half)saturate((kes_a - \1) / max(abs(ddx(kes_a)) + abs(ddy(kes_a)), 0.004) + 0.5);", text)
        if n != 1:
            raise SystemExit(path + ": another version of OpenSK-Vita?")
    return text


def from_text(pt, path, defines, name):
    class Sub:
        @staticmethod
        def run(cmd, **kw):
            return FakeRun(source(cmd[-1], [d[2:] for d in cmd if d.startswith("-D")]))
    keep, pt.subprocess = pt.subprocess, Sub
    try:
        p = pt.from_cg(path, ["cpp"], ["-D" + d for d in defines])
    finally:
        pt.subprocess = keep
    p.name = name
    return p


def over_twins(cg, files):
    """as upstream's engine/shaders/CMakeLists.txt: programs that are ever blended get a twin that writes colour x alpha"""
    out = []
    for f in files:
        name = os.path.basename(f)[:-3]
        if not name.endswith("_f"):
            continue
        text = open(f, encoding="utf-8").read()
        if re.search(r"inc_(lit|litnm|effect|effect2|effect2_pal|membrane)_frag[.]cg|OSK_OUT", text) and not re.search(r"_(add|sum|mlp)_", name):
            out.append((f, ["OSK_OVER=1"], name[:-2] + "_over_f"))
    return out


def c_string(s):
    return "\n".join('"%s\\n"' % l.replace("\\", "\\\\").replace('"', '\\"') for l in s.splitlines() if l.strip())


def job(args):
    upstream, path, defines, name = args
    sys.path.insert(0, os.path.join(upstream, "engine", "gfx", "gxmcheck"))
    import program_table as pt
    return convert(pt, path, defines, name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--upstream", required=True)
    ap.add_argument("--c")
    ap.add_argument("--dump")
    ap.add_argument("--only")
    ap.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    a = ap.parse_args()
    sys.path.insert(0, os.path.join(a.upstream, "engine", "gfx", "gxmcheck"))
    import program_table as pt
    cg = os.path.join(a.upstream, "engine", "shaders")
    files = sorted(glob.glob(os.path.join(cg, "*_v.cg")) + glob.glob(os.path.join(cg, "*_f.cg")))
    jobs = [(f, [], os.path.basename(f)[:-3]) for f in files]
    jobs += over_twins(cg, files)
    if a.only:
        jobs = [j for j in jobs if re.fullmatch(a.only, j[2])]
    if len(jobs) < 4 or a.jobs < 2:
        progs = [job((a.upstream,) + j) for j in jobs]
    else:
        with concurrent.futures.ProcessPoolExecutor(a.jobs) as pool:
            progs = list(pool.map(job, [(a.upstream,) + j for j in jobs], chunksize=8))
    progs.sort(key=lambda p: p.name)
    if a.dump:
        os.makedirs(a.dump, exist_ok=True)
        for p in progs:
            head = "#version 310 es\n"
            if p.stage == "f":
                head += "#define KES_WPOS vec2(1.0)\n"
                for sem, n in p.vary:
                    head += "#define T_%s %s\n#define G_%s(v) v\n" % (sem, "vec%d" % n if n > 1 else "float", sem)
            with open(os.path.join(a.dump, p.name + (".vert" if p.stage == "v" else ".frag")), "w", encoding="utf-8", newline="\n") as f:
                f.write(head + p.essl)
    if len(progs) > 2048:
        raise SystemExit("%d programs: the lists have room for 2048 (screen.py, s_registered in gxm_gles.c)" % len(progs))
    if a.c:
        with open(a.c, "w", encoding="utf-8", newline="\n") as f:
            f.write("/* generated by cg2essl.py from OpenSK-Vita's Cg sources */\n#include \"kes_programs.h\"\n")
            f.write("const char *const gxc_program_table[] = {\n")
            for line in pt.write(progs, "cg2essl.py").splitlines():
                if line and line[0] != "#":
                    f.write('"%s",\n' % line)
            f.write("0};\nconst KesProgram kes_programs[] = {\n")
            for p in progs:
                f.write('{"%s", "%s",\n%s},\n' % (p.name, " ".join("%s:%d" % v for v in p.vary), c_string(p.essl)))
            f.write("{0, 0, 0}};\n")
    print("%d programs, %d KB of GLSL ES" % (len(progs), sum(len(p.essl) for p in progs) >> 10))


if __name__ == "__main__":
    main()
