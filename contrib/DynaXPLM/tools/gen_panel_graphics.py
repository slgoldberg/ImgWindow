#!/usr/bin/env python3
"""Generate contrib/DynaXPLM/dyna_XPLMPanelGraphics.h from Laminar's XPLMPanelGraphics.h."""
import os
import re
import sys

SDK_HEADER = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    os.path.dirname(__file__), "..", "..", "..", "SDK440b4", "CHeaders", "XPLM", "XPLMPanelGraphics.h"
)
OUT_HEADER = sys.argv[2] if len(sys.argv) > 2 else os.path.join(
    os.path.dirname(__file__), "..", "dyna_XPLMPanelGraphics.h"
)

SAFE_PARAM_RENAMES = {
    "min": "outMin",
    "max": "outMax",
    "near": "nearVal",
    "far": "farVal",
}

def clean_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text

def parse_params(raw_params):
    raw_params = " ".join(raw_params.split()).strip()
    if not raw_params or raw_params == "void":
        return []
    parts = [p.strip() for p in raw_params.split(",") if p.strip()]
    parsed = []
    for p in parts:
        # Handle array syntax like `const XPLMVertex_t pts[]` or `const float data[4]`
        m_arr = re.match(r"^(.*\S)\s+(\w+)(\[[^\]]*\])$", p)
        if m_arr:
            ptype, pname, arr = m_arr.group(1), m_arr.group(2), m_arr.group(3)
            pname = SAFE_PARAM_RENAMES.get(pname, pname)
            parsed.append((f"{ptype} {pname}{arr}", pname))
            continue
        # Standard `type name` (handle pointers attached to type or name)
        m = re.match(r"^(.*?[\s*])(\w+)$", p)
        if m:
            ptype, pname = m.group(1).strip(), m.group(2).strip()
            pname = SAFE_PARAM_RENAMES.get(pname, pname)
            parsed.append((f"{ptype} {pname}", pname))
        else:
            parsed.append((p, ""))
    return parsed

def default_return_expr(ret_type):
    r = " ".join(ret_type.split())
    if r == "void":
        return None
    if "*" in r or r.endswith("Handle") or r.endswith("Ref") or r == "XPLMRetainedDrawing_t":
        return "nullptr"
    if r == "float":
        return "0.0f"
    if r == "double":
        return "0.0"
    if r == "uint32_t":
        return "0u"
    return f"static_cast<{r}>(0)"

def main():
    with open(SDK_HEADER, "r", encoding="utf-8") as f:
        raw = f.read()
    clean = clean_comments(raw)

    # Extract body inside #if defined(XPLM440) ... #endif
    m_body = re.search(r"#if\s+defined\(XPLM440\)(.*)#endif\s*$", clean, flags=re.S)
    body = m_body.group(1) if m_body else clean

    # Extract typedefs, structs, enums in source order
    type_decls = []
    for m in re.finditer(
        r"(typedef\s+struct\s*\{[^}]*\}\s*\w+\s*;|"
        r"enum\s*\{[^}]*\}\s*;|"
        r"typedef\s+[^;{]+\s*;)",
        body,
    ):
        decl = m.group(1).strip()
        # Normalize whitespace cleanly while keeping structs readable
        if decl.startswith("typedef struct"):
            m_s = re.match(r"typedef\s+struct\s*\{([^}]*)\}\s*(\w+)\s*;", decl, flags=re.S)
            fields = [
                "    " + " ".join(fld.split()) + ";"
                for fld in m_s.group(1).split(";")
                if fld.strip()
            ]
            type_decls.append(f"struct {m_s.group(2)} {{\n" + "\n".join(fields) + "\n};")
        elif decl.startswith("enum"):
            m_e = re.match(r"enum\s*\{([^}]*)\}\s*;", decl, flags=re.S)
            items = [
                "    " + " ".join(it.split())
                for it in m_e.group(1).split(",")
                if it.strip()
            ]
            type_decls.append("enum {\n" + ",\n".join(items) + "\n};")
        else:
            type_decls.append(" ".join(decl.split()))

    # Extract all XPLM_API functions
    func_decls = []
    for m in re.finditer(r"XPLM_API\s+([^;]+?)\s+(\w+)\s*\(([^)]*)\)\s*;", body, flags=re.S):
        ret = " ".join(m.group(1).split())
        name = m.group(2).strip()
        params = parse_params(m.group(3))
        func_decls.append((ret, name, params))

    out = []
    out.append("/*")
    out.append(" * DynaXPLM -- XPLMPanelGraphics.h Dynamic APIs (XPLM 440)")
    out.append(" *")
    out.append(f" * Auto-generated from Laminar XPLMPanelGraphics.h ({len(func_decls)} APIs).")
    out.append(" * Do NOT hand-edit -- re-run contrib/DynaXPLM/tools/gen_panel_graphics.py")
    out.append(" * against Laminar's official XPLMPanelGraphics.h to update.")
    out.append(" *")
    out.append(" * Does NOT require #include \"XPLMPanelGraphics.h\" or -DXPLM440=1.")
    out.append(" * Check DynaXPLM::HasSafePanelGraphics() before calling on XP 12.4.4b1/b2.")
    out.append(" *")
    out.append(" * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)")
    out.append(" * Conceived, architected, and maintained by Steven L. Goldberg")
    out.append(" * (developed with AI pair-programming assistance from Google Gemini / Antigravity).")
    out.append(" *")
    out.append(" * SPDX-License-Identifier: BSD-3-Clause")
    out.append(" */")
    out.append("#ifndef DYNA_XPLM_PANEL_GRAPHICS_H")
    out.append("#define DYNA_XPLM_PANEL_GRAPHICS_H")
    out.append("")
    out.append("#include \"dyna_XPLMCore.h\"")
    out.append("#include \"XPLMDisplay.h\"")
    out.append("")
    out.append("namespace DynaXPLM {")
    out.append("")
    out.append("// ---------------------------------------------------------------------------")
    out.append("// Panel Graphics Types, Enums & Structs (XPLM 440)")
    out.append("// ---------------------------------------------------------------------------")
    out.append("")
    for td in type_decls:
        out.append(td)
        out.append("")
    out.append("// ---------------------------------------------------------------------------")
    out.append(f"// Panel Graphics Dynamic Functions ({len(func_decls)} APIs, XPLM 440)")
    out.append("// ---------------------------------------------------------------------------")
    out.append("")
    for ret, name, params in func_decls:
        sig_params = ", ".join(p[0] for p in params) if params else "void"
        cpp_params = ", ".join(p[0] for p in params)
        call_args = ", ".join(p[1] for p in params)
        fn_t = f"{name}_f"
        out.append(f"typedef {ret} (*{fn_t})({sig_params});")
        out.append(f"inline {fn_t} Get_{name}() {{")
        out.append(f"    static {fn_t} s_fn = Detail::FindSymbol<{fn_t}>(\"{name}\");")
        out.append("    return s_fn;")
        out.append("}")
        out.append(f"inline bool Has_{name}() {{ return Get_{name}() != nullptr; }}")
        def_ret = default_return_expr(ret)
        if def_ret is None:
            out.append(f"inline void {name}({cpp_params}) {{")
            out.append(f"    {fn_t} fn = Get_{name}();")
            out.append(f"    if (fn != nullptr) fn({call_args});")
            out.append("}")
        else:
            out.append(f"inline {ret} {name}({cpp_params}) {{")
            out.append(f"    {fn_t} fn = Get_{name}();")
            out.append(f"    return (fn != nullptr) ? fn({call_args}) : {def_ret};")
            out.append("}")
        out.append("")
    out.append("} // namespace DynaXPLM")
    out.append("")
    out.append("#endif // DYNA_XPLM_PANEL_GRAPHICS_H")
    out.append("")

    with open(OUT_HEADER, "w", encoding="utf-8") as f:
        f.write("\n".join(out))
    print(f"Generated {OUT_HEADER}: {len(type_decls)} type decls, {len(func_decls)} APIs")

if __name__ == "__main__":
    main()
