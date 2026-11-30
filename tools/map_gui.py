#!/usr/bin/env python3
"""Overlay reviewed GUI surfaces on the executable catalog and export a local atlas."""
import argparse
from contextlib import closing
import json
from pathlib import Path
import re
import sqlite3
from tempfile import TemporaryDirectory

import capstone

from extract_gui import Image, ProfileError, extract
from index_gui import disassembly, operand_target


ROOT = Path(__file__).resolve().parent.parent
VALID_STATES = {"static", "runtime", "inferred"}
SCHEMA = """
CREATE TABLE gui_surfaces (
    id TEXT PRIMARY KEY, domain TEXT NOT NULL, title TEXT NOT NULL,
    status TEXT NOT NULL, evidence TEXT NOT NULL, notes TEXT NOT NULL
);
CREATE TABLE gui_surface_owners (
    surface_id TEXT NOT NULL REFERENCES gui_surfaces(id), rva INTEGER NOT NULL,
    owner INTEGER NOT NULL, PRIMARY KEY (surface_id, rva)
);
CREATE INDEX gui_surface_owners_group ON gui_surface_owners(owner);
CREATE TABLE gui_anchors (
    surface_id TEXT NOT NULL REFERENCES gui_surfaces(id), rva INTEGER NOT NULL,
    owner INTEGER NOT NULL, role TEXT NOT NULL, kind TEXT NOT NULL,
    symbol TEXT NOT NULL, label TEXT NOT NULL, catalog_label TEXT NOT NULL,
    bytes TEXT NOT NULL, instruction TEXT NOT NULL, target INTEGER,
    hookable INTEGER NOT NULL, adapter TEXT NOT NULL, PRIMARY KEY (surface_id, rva)
);
CREATE INDEX gui_anchors_rva ON gui_anchors(rva);
CREATE TABLE gui_related_groups (
    owner INTEGER NOT NULL, surface_id TEXT NOT NULL REFERENCES gui_surfaces(id),
    direction TEXT NOT NULL, call_rva INTEGER NOT NULL, call_count INTEGER NOT NULL,
    PRIMARY KEY (owner, surface_id, direction)
);
CREATE INDEX gui_related_groups_surface ON gui_related_groups(surface_id);
CREATE TABLE gui_code_references (
    rva INTEGER PRIMARY KEY, owner INTEGER NOT NULL, target INTEGER NOT NULL,
    target_owner INTEGER NOT NULL, field_store INTEGER, field_offset INTEGER
);
CREATE INDEX gui_code_references_target ON gui_code_references(target_owner);
CREATE VIEW gui_group_coverage AS SELECT c.*,
    CASE WHEN EXISTS (SELECT 1 FROM gui_surface_owners o
                      JOIN gui_surfaces s ON s.id = o.surface_id
                      WHERE o.owner = c.owner AND s.status != 'inferred') THEN 'mapped'
         WHEN EXISTS (SELECT 1 FROM gui_surface_owners o WHERE o.owner = c.owner) THEN 'inferred'
         WHEN EXISTS (SELECT 1 FROM gui_related_groups r WHERE r.owner = c.owner) THEN 'linked'
         ELSE 'open' END AS coverage
    FROM components c;
"""
RELATIONS = """
INSERT INTO gui_related_groups
SELECT owner, surface_id, direction, MIN(call_rva), COUNT(DISTINCT call_rva)
FROM (
    SELECT target.owner AS owner, o.surface_id, 'called from' AS direction, c.rva AS call_rva
    FROM calls c
    JOIN gui_surface_owners o ON o.owner = c.owner
    JOIN gui_surfaces s ON s.id = o.surface_id AND s.status != 'inferred'
    JOIN functions target ON target.rva = c.target
    JOIN components component ON component.owner = target.owner
    WHERE c.mnemonic = 'call' AND target.owner != o.owner
    UNION
    SELECT c.owner, o.surface_id, 'calls into', c.rva
    FROM calls c
    JOIN functions target ON target.rva = c.target
    JOIN gui_surface_owners o ON o.owner = target.owner
    JOIN gui_surfaces s ON s.id = o.surface_id AND s.status != 'inferred'
    JOIN components component ON component.owner = c.owner
    WHERE c.mnemonic = 'call' AND c.owner != o.owner
    UNION
    SELECT r.target_owner, o.surface_id, 'function address referenced from', r.rva
    FROM gui_code_references r
    JOIN gui_surface_owners o ON o.owner = r.owner
    JOIN gui_surfaces s ON s.id = o.surface_id AND s.status != 'inferred'
)
GROUP BY owner, surface_id, direction
"""


def rows(db, statement, parameters=()):
    return [dict(row) for row in db.execute(statement, parameters)]


def load_maps(directory, identity):
    result = {}
    for path in sorted(directory.glob("*.json")):
        if path.name == "build.json":
            continue
        source = json.loads(path.read_text(encoding="utf-8"))
        if source["build"] != identity["version"] or source.get("executable_sha256", identity["sha256"]) != identity["sha256"]:
            raise ValueError(f"{path.name} belongs to a different executable")
        for item in source["surfaces"]:
            key = item["id"]
            if key in result or not re.fullmatch(r"[a-z][a-z0-9_-]*(\.[a-z0-9_-]+)+", key):
                raise ValueError(f"{path.name} has invalid or duplicate ID {key!r}")
            if item["status"] not in VALID_STATES or not item["title"] or not item["evidence"]:
                raise ValueError(f"{key} requires a title, supported status, and evidence")
            if item["status"] != "inferred" and (not item["owners"] or not item.get("anchors")):
                raise ValueError(f"{key} requires at least one owner and anchor")
            result[key] = {**item, "domain": path.stem}
    if not result:
        raise ValueError(f"no surface records under {directory}")
    return result


class Instructions:
    def __init__(self, db, image):
        self.db = db
        self.image = image
        self.decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.decoder.skipdata = True
        self.cache = {}

    def location(self, rva):
        segment = self.db.execute(
            "SELECT rva, end_rva, owner FROM functions WHERE rva <= ? ORDER BY rva DESC LIMIT 1", (rva,)
        ).fetchone()
        if segment is None or rva >= segment["end_rva"]:
            raise ValueError(f"{rva:#x} outside executable code inventory")
        start = segment["rva"]
        if start not in self.cache:
            block = self.image.pe.get_data(start, segment["end_rva"] - start)
            self.cache[start] = {
                address: (size, f"{mnemonic} {operands}".rstrip())
                for address, size, mnemonic, operands in self.decoder.disasm_lite(block, start)
                if mnemonic != ".byte"
            }
        if rva not in self.cache[start]:
            raise ValueError(f"{rva:#x} is not a decoded instruction boundary in {start:#x}")
        size, instruction = self.cache[start][rva]
        return segment["owner"], self.image.pe.get_data(rva, size).hex(" "), instruction


def adapter_spans(profile):
    for name, span in profile["patches"].items():
        if name.startswith("toolbar_") or name in ("load_gui_textures", "main_menu_entry", "main_menu_end", "main_menu_after_workshop", "menu_canvas", "popup_body"):
            yield name, span["rva"], span["resume_rva"]


def call_encoding(code):
    value = bytes.fromhex(code)
    return (len(value) == 5 and value[0] == 0xe8) or (len(value) == 6 and value[:2] == b"\xff\x15")


FIELD_STORE = re.compile(r"qword ptr \[[a-z][a-z0-9]*(?: \+ (0x[0-9a-f]+))?\], ([a-z][a-z0-9]*)$")


def code_references(db, image):
    """Find exact addresses of indexed GUI routines loaded into registers."""
    targets = dict(db.execute("SELECT f.rva, f.owner FROM functions f JOIN components c ON c.owner=f.owner"))
    references = []
    for _, _, owner, _, instructions in disassembly(image):
        live = {}
        for rva, size, mnemonic, operands in instructions:
            if mnemonic == "lea" and "[rip" in operands:
                target = operand_target(operands, rva + size)
                target_owner = targets.get(target)
                if target_owner is not None and target_owner != owner:
                    record = [rva, owner, target, target_owner, None, None]
                    references.append(record)
                    live[operands.split(",", 1)[0]] = record
                    continue
            if not live:
                continue
            if mnemonic == "mov" and (match := FIELD_STORE.fullmatch(operands)):
                if (record := live.pop(match[2], None)) and rva - record[0] < 48:
                    record[4:6] = [rva, int(match[1], 16) if match[1] else 0]
            if mnemonic in ("call", "ret") or mnemonic.startswith("j"):
                live.clear()
            elif mnemonic not in ("test", "cmp"):
                live.pop(operands.split(",", 1)[0], None)
    db.executemany("INSERT INTO gui_code_references VALUES (?,?,?,?,?,?)", references)


def add_maps(db, image, surfaces, profile):
    instructions = Instructions(db, image)
    spans = list(adapter_spans(profile))
    db.executescript(SCHEMA)
    for key, item in surfaces.items():
        db.execute("INSERT INTO gui_surfaces VALUES (?,?,?,?,?,?)",
                   (key, item["domain"], item["title"], item["status"], item["evidence"], item.get("notes", "")))
        for value in item["owners"]:
            rva = int(value, 0)
            try:
                owner, _, _ = instructions.location(rva)
            except ValueError as exc:
                raise ValueError(f"{key} owner: {exc}") from exc
            db.execute("INSERT INTO gui_surface_owners VALUES (?,?,?)", (key, rva, owner))
        for anchor in item.get("anchors", []):
            rva = int(anchor["rva"], 0)
            try:
                owner, code, instruction = instructions.location(rva)
            except ValueError as exc:
                raise ValueError(f"{key} anchor: {exc}") from exc
            site = db.execute("SELECT * FROM sites WHERE rva = ?", (rva,)).fetchone()
            edge = db.execute("SELECT target FROM calls WHERE rva = ?", (rva,)).fetchone()
            resource = db.execute("SELECT path FROM resource_refs WHERE rva = ? ORDER BY path LIMIT 1", (rva,)).fetchone()
            kind = site["kind"] if site else "resource" if resource else "call edge" if edge else "code"
            symbol = site["name"] if site else resource["path"] if resource else ""
            if anchor.get("symbol") and symbol != anchor["symbol"]:
                raise ValueError(f"{key} at {rva:#x}: expected {anchor['symbol']!r}, found {symbol!r}")
            label = (site["text"] or site["action_id"] or "") if site else ""
            if site and code != site["bytes"]:
                raise ValueError(f"{key} at {rva:#x}: catalog bytes differ from the binary")
            is_call = call_encoding(code) and instruction.startswith("call ")
            end = rva + len(bytes.fromhex(code))
            adapter = next((name for name, start, stop in spans if rva < stop and start < end), "")
            db.execute("INSERT INTO gui_anchors VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)",
                       (key, rva, owner, anchor["role"], kind, symbol, anchor.get("label", ""),
                        label, code, instruction, edge["target"] if edge else None, is_call and not adapter, adapter))
    code_references(db, image)
    db.executescript(RELATIONS)


def coverage(db):
    return {
        "surfaces": dict(db.execute("SELECT status, COUNT(*) FROM gui_surfaces GROUP BY status")),
        "anchors": db.execute("SELECT COUNT(*) FROM gui_anchors").fetchone()[0],
        "call_anchors": db.execute("SELECT COUNT(DISTINCT rva) FROM gui_anchors WHERE hookable").fetchone()[0],
        "code_references": db.execute("SELECT COUNT(*) FROM gui_code_references").fetchone()[0],
        "groups": rows(db, "SELECT coverage AS status, COUNT(*) AS groups, SUM(sites) AS sites "
                           "FROM gui_group_coverage GROUP BY coverage"),
        "total_sites": db.execute("SELECT COUNT(*) FROM sites").fetchone()[0],
    }


def details(db):
    data = {"coverage": coverage(db), "build": dict(db.execute("SELECT * FROM meta"))}
    data["surfaces"] = rows(db, "SELECT * FROM gui_surfaces ORDER BY domain, title")
    for item in data["surfaces"]:
        item["owners"] = rows(db, "SELECT rva,owner FROM gui_surface_owners WHERE surface_id = ? ORDER BY rva", (item["id"],))
        item["anchors"] = rows(db, "SELECT * FROM gui_anchors WHERE surface_id = ? ORDER BY rva", (item["id"],))
    data["groups"] = rows(db, "SELECT * FROM gui_group_coverage ORDER BY sites DESC, owner")
    links = {}
    for row in db.execute("SELECT * FROM gui_related_groups ORDER BY surface_id, direction"):
        links.setdefault(row["owner"], []).append({k: row[k] for k in ("surface_id", "direction", "call_rva", "call_count")})
    site_groups = {}
    for row in db.execute("SELECT owner, rva, text, action_id FROM sites WHERE text IS NOT NULL OR action_id IS NOT NULL ORDER BY rva"):
        site_groups.setdefault(row["owner"], {}).setdefault(row["text"] or row["action_id"], row["rva"])
    for item in data["groups"]:
        item["links"] = links.get(item["owner"], [])
        item["clues"] = list(site_groups.get(item["owner"], {}).items())
        item["references"] = rows(db, "SELECT rva, owner, field_store, field_offset FROM gui_code_references "
                                      "WHERE target_owner=? ORDER BY field_store DESC,rva", (item["owner"],))
    data["sites"] = [list(row) for row in db.execute(
        "SELECT rva, owner, return_rva, kind, name, COALESCE(text, action_id, ''), bytes, hookable "
        "FROM sites ORDER BY rva"
    )]
    return data


def write_html(db, output):
    template = (ROOT / "tools" / "gui_map.html").read_text(encoding="utf-8")
    payload = json.dumps(details(db), ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    output.write_text(template.replace("/*__GUI_DATA__*/", payload), encoding="utf-8")


def write_hooks(db, output):
    document = {
        "schema": 1,
        "build": dict(db.execute("SELECT * FROM meta")),
        "calls": rows(db, """
            SELECT surface_id AS surface, rva, role, bytes, instruction, symbol, catalog_label
            FROM gui_anchors WHERE hookable ORDER BY surface, rva
        """),
    }
    output.write_text(json.dumps(document, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def build(args):
    artifacts = [p.resolve() for p in (args.catalog, args.out, args.html, args.hooks) if p]
    if len(set(artifacts)) != len(artifacts):
        raise ValueError("the input catalog and each output need distinct paths")
    with closing(sqlite3.connect(f"{args.catalog.resolve().as_uri()}?mode=ro", uri=True)) as source:
        meta = dict(source.execute("SELECT * FROM meta"))
        image = Image(args.game / "SOVIET64.exe", [3])
        actual = image.build_identity()
        if actual["sha256"] != meta.get("executable_sha256"):
            raise ValueError("catalog and game executable are different builds")
        identity = json.loads((args.maps / "build.json").read_text(encoding="utf-8"))
        if identity["sha256"] != actual["sha256"] or identity["pe_timestamp"] != actual["timestamp"]:
            raise ValueError("surface definitions are for a different executable")
        surfaces = load_maps(args.maps, identity)
        profile = extract(args.game)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(prefix="gui-map-", dir=args.out.parent) as work:
            replacement = Path(work) / args.out.name
            with closing(sqlite3.connect(replacement)) as db, db:
                db.row_factory = sqlite3.Row
                source.backup(db)
                add_maps(db, image, surfaces, profile)
                db.execute("INSERT INTO meta VALUES (?,?)", ("map_build", identity["version"]))
                db.execute("INSERT INTO meta VALUES (?,?)", ("map_schema", "2"))
                report = coverage(db)
                if args.html:
                    args.html.parent.mkdir(parents=True, exist_ok=True)
                    write_html(db, args.html)
                if args.hooks:
                    args.hooks.parent.mkdir(parents=True, exist_ok=True)
                    write_hooks(db, args.hooks)
            replacement.replace(args.out)
    print(json.dumps(report, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", type=Path, required=True, help="input SQLite from index_gui.py")
    parser.add_argument("--game", type=Path, required=True, help="directory containing the matching executable")
    parser.add_argument("--out", type=Path, required=True, help="output SQLite with surface map")
    parser.add_argument("--maps", type=Path, default=ROOT / "data" / "gui-map")
    parser.add_argument("--html", type=Path, help="optional, self-contained browser")
    parser.add_argument("--hooks", type=Path, help="optional, validated call descriptors for SDK consumers")
    args = parser.parse_args()
    try:
        build(args)
    except (OSError, ValueError, TypeError, KeyError, sqlite3.Error, ProfileError) as exc:
        parser.exit(1, f"GUI map failed: {exc}\n")


if __name__ == "__main__":
    main()
