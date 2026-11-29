"""Compose the 0.11 type maps into one 0.10.7 -> 0.11 map, with enumerators (#79, rc2).

The three maps record one plan each: `type_map_0_11.json` (plan 3: moves), `type_map_0_11_sqe.json` (plan 5) and
`type_map_0_11_streams.json` (plan 6). Applied one at a time, a chained move ends on an intermediate name
(`tcnart_msgs::msg::SRNodeScope` -> `sqe_msgs::...` -> `tcn_types::...`). Renaming types alone also leaves C++
uncompilable: an unscoped enumerator is named through its enum's namespace (`tcnart_msgs::msg::MARKER_TYPE_ARUCO_MARKER`).

`compose` follows every 0.10.7 name through the three maps to its final name, and lists every enumerator whose
qualified name changed: the enum moved, the enumerator was renamed (plan 4 and plan 5 rename tables), or both. An
enumerator that is new in 0.11 has no 0.10.7 name and is not listed.

Output: {"from": "0.10.7", "to": "0.11", "types": [{old, new, new_header, status}], "enumerators": [{old, new}]}.
status is moved | relocated | reshaped | deleted. `new` and `new_header` are absent for a deleted type.
"""


def _ns(qualified: str) -> str:
    return qualified.rsplit("::", 1)[0]


def compose(maps: list, renames: list, enums_doc: dict) -> dict:
    """maps: the three type-map documents in plan order; renames: the plan 4 and plan 5 enum rename tables."""
    # name -> (new name, header, status), stage by stage.
    entries = {}   # 0.10.7 name -> dict(current, header, status)
    current_to_origin = {}

    def origin_of(name: str) -> str:
        return current_to_origin.get(name, name)

    for doc in maps:
        stage_moves = {}
        for m in doc.get("moved", []):
            stage_moves[m["old"]] = (m["new"], m["new_header"])
        for m in doc.get("moved", []):
            o = origin_of(m["old"])
            e = entries.setdefault(o, {"current": m["old"], "header": m.get("old_header"), "status": "moved"})
            e.update(current=m["new"], header=m["new_header"], status="moved")
            current_to_origin[m["new"]] = o
        for r in doc.get("relocated", []):
            o = origin_of(r["name"])
            e = entries.setdefault(o, {"current": r["name"], "header": r["new_header"], "status": "relocated"})
            e["header"] = r["new_header"]
            if e["status"] not in ("moved",):
                e["status"] = "relocated"
            current_to_origin[r["name"]] = o
        for r in doc.get("reshaped", []):
            o = origin_of(r["name"])
            e = entries.setdefault(o, {"current": r["name"], "header": r["header"], "status": "reshaped"})
            if e["status"] == "relocated":
                e["status"] = "reshaped"
            current_to_origin[r["name"]] = o
        for d in doc.get("deleted", []):
            o = origin_of(d["old"])
            entries[o] = {"current": None, "header": None, "status": "deleted"}

    types = []
    for old in sorted(entries):
        e = entries[old]
        row = {"old": old, "status": e["status"]}
        if e["current"] is not None:
            row["new"] = e["current"]
            row["new_header"] = e["header"]
        types.append(row)

    # Enumerators. A rename table is keyed by the enum's name when its plan ran: plan 4 after plan 3's moves,
    # plan 5 before its own moves -- in both cases the name after plan 3.
    after_plan3 = {}
    for m in maps[0].get("moved", []):
        after_plan3[m["old"]] = m["new"]
    final_of = {old: e["current"] for old, e in entries.items() if e["current"] is not None}
    rename = {}   # enum name after plan 3 -> {final enumerator: 0.10.7 enumerator}
    for table in renames:
        for enum_name, rows in table["enums"].items():
            back = rename.setdefault(enum_name, {})
            for old_e, new_e in rows:
                if old_e is None:
                    back[new_e] = None
                    continue
                # Compose plan 4 then plan 5: if plan 4 already renamed old_e from something, keep the original.
                earlier = next((k for k, v in back.items() if k == old_e), None)
                back[new_e] = back.pop(earlier) if earlier is not None else old_e

    final_enums = {e["name"]: e for e in enums_doc["enums"]}
    # Every enum whose 0.10.7 name or enumerators differ: walk the 0.10.7 names that end on a current enum, plus the
    # enums renamed in place (no type-map entry).
    origins = {}
    for old, new in final_of.items():
        if new in final_enums:
            origins[new] = old
    for table in renames:
        for enum_name in table["enums"]:
            final = final_of.get(origin_of(enum_name), enum_name)
            if final in final_enums:
                origins.setdefault(final, origin_of(enum_name))

    enumerators = []
    for final, old in sorted(origins.items()):
        stage = after_plan3.get(old, old)
        back = rename.get(stage, {})
        for x in final_enums[final]["enumerators"]:
            new_e = x["name"]
            old_e = back.get(new_e, new_e)
            if old_e is None:
                continue  # new in 0.11
            o, n = f"{_ns(old)}::{old_e}", f"{_ns(final)}::{new_e}"
            if o != n:
                enumerators.append({"old": o, "new": n})
    enumerators.sort(key=lambda r: r["old"])
    return {"from": "0.10.7", "to": "0.11", "types": types, "enumerators": enumerators}

