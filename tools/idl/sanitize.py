"""Generate `<pkg>/sanitize.h`: E6 for C++ readers (#81, rc2).

E6 says a reader treats an enumerator it does not know as the enum's first enumerator (`..._UNKNOWN`). fast-cdr does
not: it casts the int32 to the enum without a range check, so a C++ reader of a value appended in a later 0.11.x holds
an out-of-range enum. Every C++ consumer wrote its own walker for this (tcnart's `tcnart_sanitize_enums`); this one is
generated once, from types.json and enums.json, for every tcn package:

    namespace tcn { namespace sanitize {
        bool known(E) noexcept;     // one per enum: is the value one of E's enumerators?
        void sanitize(T&) noexcept; // one per struct and union: map every unknown enumerator inside T to UNKNOWN
    } }

`sanitize` walks members, sequences, arrays and present optionals. A union whose discriminator is unknown becomes its
UNKNOWN case (`Unset`, #81); otherwise its selected member is sanitized. ROS types carry no enums and are skipped.
"""
import json
import re
from pathlib import Path, PurePosixPath

_SEQ = re.compile(r"^sequence<(.+?)(?:,\s*\d+)?>$")


def _element(type_name: str):
    """`sequence<T[, N]>` -> T, else None."""
    m = _SEQ.match(type_name)
    return m.group(1).strip() if m else None


def _innermost(type_name: str) -> str:
    """The element type under any number of `sequence<>` levels."""
    while (e := _element(type_name)) is not None:
        type_name = e
    return type_name


def _qualify(name: str) -> str:
    return "::" + name


def _enumerator(enum_name: str, enumerator: str) -> str:
    # Unscoped enums: the enumerator lives in the enum's namespace.
    return _qualify(enum_name.rsplit("::", 1)[0] + "::" + enumerator)


class _Model:
    def __init__(self, types_doc: dict, enums_doc: dict):
        self.types = {t["name"]: t for t in types_doc["types"]}
        self.enums = {e["name"]: e for e in enums_doc["enums"] if e["family"] == "tcn"}
        for e in self.enums.values():
            values = [x["value"] for x in e["enumerators"]]
            if values != list(range(len(values))):
                raise ValueError(f"{e['name']}: enumerators are not 0..n-1 ({values})")

    def is_tcn_aggregate(self, name: str) -> bool:
        t = self.types.get(name)
        return t is not None and t["family"] == "tcn" and t["kind"] in ("struct", "union")

    def first(self, enum_name: str) -> str:
        return _enumerator(enum_name, self.enums[enum_name]["enumerators"][0]["name"])

    def fix(self, type_name: str, lvalue: str, depth: int = 0) -> list:
        """Statements that sanitize `lvalue` of IDL type `type_name`; [] when there is nothing to do."""
        elem = _element(type_name)
        if elem is not None:
            var = f"e{depth}"
            inner = self.fix(elem, var, depth + 1)
            return [f"for (auto& {var} : {lvalue}) {{ {' '.join(inner)} }}"] if inner else []
        if type_name in self.enums:
            return [f"if (!known({lvalue})) {{ {lvalue} = {self.first(type_name)}; }}"]
        if self.is_tcn_aggregate(type_name):
            return [f"sanitize({lvalue});"]
        return []

    def fix_member(self, member: dict, lvalue: str) -> list:
        dims = member.get("array") or []
        depth = 0
        target = lvalue
        loops = []
        for _ in dims:
            var = f"a{depth}"
            loops.append(f"for (auto& {var} : {target})")
            target = var
            depth += 1
        if member.get("optional") and dims:
            # Not in the schema today; the loops below would sit outside the presence check.
            raise ValueError(f"{member['name']}: an @optional array is not supported by the sanitize generator")
        if member.get("optional"):
            inner = self.fix(member["type"], f"{target}.value()", depth)
            if not inner:
                return []
            body = [f"if ({target}.has_value()) {{ {' '.join(inner)} }}"]
        else:
            body = self.fix(member["type"], target, depth)
            if not body:
                return []
        stmt = " ".join(body)
        for loop in reversed(loops):
            stmt = f"{loop} {{ {stmt} }}"
        return [stmt]


def generate(types_doc: dict, enums_doc: dict, package: str) -> str:
    model = _Model(types_doc, enums_doc)
    own = [t for t in types_doc["types"] if t["package"] == package]
    families = {t["family"] for t in own}
    if families != {"tcn"}:
        raise ValueError(f"{package}: sanitize.h is generated for tcn packages only, got {sorted(families)}")
    enums = [e for e in enums_doc["enums"] if e["package"] == package]
    aggregates = [t for t in own if t["kind"] in ("struct", "union")]

    files = []
    for t in own + enums:
        if t["kind"] in ("struct", "union", "enum") and t["file"] not in files:
            files.append(t["file"])
    deps = set()
    for t in aggregates:
        members = t.get("members", []) + [c["member"] for c in t.get("cases", [])]
        refs = [t.get("discriminator", "")] + [m["type"] for m in members]
        for r in refs:
            r = _innermost(r)
            other = model.types.get(r) or model.enums.get(r)
            if other is not None and other["family"] == "tcn" and other["package"] != package:
                deps.add(other["package"])

    guard = f"TCN_SANITIZE_{package.upper()}_H"
    out = [f"// Generated by tools/idl/sanitize.py from types.json and enums.json; do not edit.",
           f"//",
           f"// E6 for C++ readers of {package} (#81): `known(E)` says whether a value is one of E's enumerators, and",
           f"// `sanitize(T&)` maps every unknown enumerator inside a decoded T to its enum's first enumerator (UNKNOWN),",
           f"// and an unknown union discriminator to the union's UNKNOWN case. fast-cdr does neither. Call",
           f"// `tcn::sanitize::sanitize(value)` after every decode.",
           f"#ifndef {guard}", f"#define {guard}", "", "#include <cstdint>", ""]
    for d in sorted(deps):
        out.append(f'#include "{d}/sanitize.h"')
    for f in files:
        out.append(f'#include "{PurePosixPath(f).with_suffix(".h")}"')
    out += ["", "namespace tcn {", "namespace sanitize {", ""]

    for e in enums:
        n = len(e["enumerators"])
        out.append(f"inline bool known({_qualify(e['name'])} e) noexcept {{ "
                   f"return static_cast<std::uint32_t>(e) < {n}u; }}")
    if enums:
        out.append("")
    for t in aggregates:
        out.append(f"inline void sanitize({_qualify(t['name'])}& v) noexcept;")
    if aggregates:
        out.append("")

    for t in aggregates:
        out.append(f"inline void sanitize({_qualify(t['name'])}& v) noexcept")
        out.append("{")
        body = []
        if t["kind"] == "struct":
            for m in t["members"]:
                body += model.fix_member(m, f"v.{m['name']}()")
        else:
            disc = t["discriminator"]
            unknown_case = None
            if disc in model.enums:
                first = model.enums[disc]["enumerators"][0]["name"]
                for c in t["cases"]:
                    if first in c["labels"] and c["member"]["type"] == "tcn_types::msg::Unset":
                        unknown_case = c["member"]["name"]
                if unknown_case is not None:
                    body.append(f"if (!known(v._d())) {{ v.{unknown_case}(::tcn_types::msg::Unset()); return; }}")
            cases = []
            for c in t["cases"]:
                stmts = model.fix_member(c["member"], f"v.{c['member']['name']}()")
                if stmts:
                    labels = " ".join(f"case {_enumerator(disc, l)}:" for l in c["labels"])
                    cases.append(f"    {labels} {' '.join(stmts)} break;")
            if cases:
                body.append("switch (v._d())")
                body.append("{")
                body += cases
                body.append("    default: break;")
                body.append("}")
        if not body:
            body = ["(void)v;"]
        out += ["    " + b for b in body]
        out.append("}")
        out.append("")

    out += ["}  // namespace sanitize", "}  // namespace tcn", "", f"#endif  // {guard}", ""]
    return "\n".join(out)


def write(types_json: Path, enums_json: Path, out_dir: Path, packages: list) -> None:
    types_doc = json.loads(types_json.read_text(encoding="utf-8"))
    enums_doc = json.loads(enums_json.read_text(encoding="utf-8"))
    for pkg in packages:
        src = generate(types_doc, enums_doc, pkg)
        out = out_dir / pkg / "sanitize.h"
        if not out.exists() or out.read_text(encoding="utf-8") != src:
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(src, encoding="utf-8")
        else:
            out.touch()  # newer than types.json, so the build does not rerun this step every time
