"""Compose the 0.11 type maps into one 0.10.7 -> 0.11 map, with enumerators (#79, rc2).

The steps of 0.11, in order, each recorded on its own:
  plan 3  `type_map_0_11.json`          moves, relocations, deletions
  plan 4  `fields_0_11.json` "delete"   deleted types (named as they were after plan 3), and the plan 4 enum renames
                                        (`enum_renames_0_11.json`)
  plan 5  `type_map_0_11_sqe.json`      moves, reshapes, deletions, and the plan 5 enum renames
                                        (`enum_renames_0_11_sqe.json`)
  plan 6  `type_map_0_11_streams.json`  reshapes, deletions
Applied one at a time, a chained move ends on an intermediate name (`tcnart_msgs::msg::SRNodeScope` -> `sqe_msgs::...`
-> `tcn_types::...`). Renaming types alone also leaves C++ uncompilable: an unscoped enumerator is named through its
enum's namespace (`tcnart_msgs::msg::MARKER_TYPE_ARUCO_MARKER`).

`compose` follows every 0.10.7 type through all steps to its final name, and maps every **0.10.7 enumerator** (from
`schema_0_10_7.json`, a snapshot of the v0.10.7 tag) forward to its final name: through its enum's moves and the
rename tables. An enumerator that no longer exists gets no row; one that is new in 0.11 never has one.

Output: {"from": "0.10.7", "to": "0.11", "types": [{old, status[, new, new_header]}], "enumerators": [{old, new}]}.
status: deleted | reshaped (the layout changed; it may also have moved) | moved | relocated (same name, new header).
"""

# Enumerators of enums that plan 5 reshaped rather than renamed (no rename table): 0.10.7 name -> final name. The
# `SRG_TRANSFORM_*_COV` cases are gone (the covariance is an optional member of SRPose6D / SRTranslation3D now).
RESHAPED_ENUMERATORS = {
    "tcnart_msgs::msg::SRTransformType": {
        "SRG_TRANSFORM_POSE6D": "SR_TRANSFORM_TYPE_POSE6D",
        "SRG_TRANSFORM_TRANSLATION3D": "SR_TRANSFORM_TYPE_TRANSLATION3D",
        "SRG_TRANSFORM_PROJECTION": "SR_TRANSFORM_TYPE_PROJECTION",
        "SRG_TRANSFORM_POINT2D": "SR_TRANSFORM_TYPE_POINT2D",
    },
}

_RANK = {"relocated": 0, "moved": 1, "reshaped": 2, "deleted": 3}


def _ns(qualified: str) -> str:
    return qualified.rsplit("::", 1)[0]


def compose(maps: list, plan4_deleted: list, renames: list, old_schema: dict, enums_doc: dict) -> dict:
    """maps: the plan 3, 5 and 6 type maps; plan4_deleted: fields_0_11.json["delete"]; renames: the plan 4 and plan 5
    enum rename tables; old_schema: schema_0_10_7.json; enums_doc: the current enums.json."""
    entries = {}   # 0.10.7 name -> {"current", "header", "status"}
    origin = {}    # current name -> 0.10.7 name

    def touch(name: str, header, status: str) -> dict:
        o = origin.get(name, name)
        e = entries.setdefault(o, {"current": name, "header": header, "status": status})
        if _RANK[status] > _RANK[e["status"]]:
            e["status"] = status
        return e

    plan3, plan5, plan6 = maps
    stages = [plan3, {"deleted": [{"old": n} for n in plan4_deleted]}, plan5, plan6]
    for doc in stages:
        for m in doc.get("moved", []):
            e = touch(m["old"], m.get("old_header"), "moved")
            e.update(current=m["new"], header=m["new_header"])
            origin[m["new"]] = origin.get(m["old"], m["old"])
        for r in doc.get("relocated", []):
            e = touch(r["name"], r["new_header"], "relocated")
            e["header"] = r["new_header"]
        for r in doc.get("reshaped", []):
            e = touch(r["name"], r["header"], "reshaped")
            e["header"] = r["header"]
        for d in doc.get("deleted", []):
            e = touch(d["old"], None, "deleted")
            e.update(current=None, header=None)

    types = []
    for old in sorted(entries):
        e = entries[old]
        row = {"old": old, "status": e["status"]}
        if e["status"] != "deleted":
            row["new"] = e["current"]
            row["new_header"] = e["header"]
        types.append(row)

    # Enumerators, forward from 0.10.7. Both rename tables are keyed by the enum's name after plan 3 (plan 4 ran
    # after plan 3's moves; plan 5 renamed before moving).
    after_plan3 = {m["old"]: m["new"] for m in plan3.get("moved", [])}
    forward = {}   # enum name after plan 3 -> {enumerator before: after}
    for table in renames:
        for enum_name, rows in table["enums"].items():
            f = forward.setdefault(enum_name, {})
            for before, after in rows:
                if before is None:
                    continue  # new in 0.11
                # Chain: plan 5 may rename what plan 4 produced.
                src = next((k for k, v in f.items() if v == before), before)
                f[src] = after
    final_enums = {e["name"]: {x["name"] for x in e["enumerators"]} for e in enums_doc["enums"]}

    enumerators = []
    for old_enum, old_values in sorted(old_schema["enums"].items()):
        e = entries.get(old_enum)
        if e is not None and e["status"] == "deleted":
            continue
        final = e["current"] if e is not None else old_enum
        if final not in final_enums:
            continue
        stage = after_plan3.get(old_enum, old_enum)
        renamed = forward.get(stage, {})
        reshaped = RESHAPED_ENUMERATORS.get(old_enum, {})
        for v in old_values:
            new_v = reshaped.get(v) or renamed.get(v, v)
            if new_v not in final_enums[final]:
                continue  # gone in 0.11
            o, n = f"{_ns(old_enum)}::{v}", f"{_ns(final)}::{new_v}"
            if o != n:
                enumerators.append({"old": o, "new": n})
    enumerators.sort(key=lambda r: r["old"])
    return {"from": "0.10.7", "to": "0.11", "types": types, "enumerators": enumerators}
