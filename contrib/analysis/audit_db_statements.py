#!/usr/bin/env python3
"""Read-only prepared statement audit. Run from the TrinityCore repository root.
Heuristic only: inspect REVIEW lines, especially transactions passed to helpers.
No database, credentials, build or third-party modules required.
"""
from collections import Counter
from pathlib import Path
import re

ROOT = Path("src/server")
IMPL = ROOT / "database/Database/Implementation"
MODES = {}
COUNTS = Counter()
TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
DB = r"(?:Character|Login|World)Database"
GET = re.compile(r"(?:(\w+)\s*=\s*)?(" + DB + r")\s*\.\s*GetPreparedStatement\s*\(([^;]*?)\)")
REGISTER = re.compile(r"\bPrepareStatement\s*\(\s*(\w+)\s*,[^;]*?,\s*CONNECTION_(ASYNC|SYNCH|BOTH)\s*\)")
DIRECT = re.compile(r"(" + DB + r")\s*\.\s*DirectCommitTransaction\s*\(\s*(\w+)\s*\)")
OPS = r"DirectExecute|Query|Execute|AsyncQuery|ExecuteOrAppend"


def read(path):
    code = path.read_text(encoding="utf-8-sig", errors="replace")
    return TOKEN.sub(lambda m: " " + "\n" * m[0].count("\n"), code)


def check(db, key, mode, loc):
    registration = MODES.get((db, key))
    if registration is None:
        print("MISSING", loc, db, key)
        COUNTS["missing"] += 1
    elif registration not in (mode, "BOTH"):
        print("MISMATCH", loc, db, key, registration, "used as", mode)
        COUNTS["mismatch"] += 1
    else:
        COUNTS["matched"] += 1


def scan(path, code):
    def loc(m):
        return f"{path}:{code.count(chr(10), 0, m.start()) + 1}"

    for m in DIRECT.finditer(code):
        print("REVIEW direct transaction", loc(m), *m.groups())
        COUNTS["direct_transactions"] += 1

    for m in GET.finditer(code):
        COUNTS["calls"] += 1
        var, db, expr = m.groups()
        key = expr.strip()
        where = loc(m)
        if not re.fullmatch(r"(CHAR|WORLD|LOGIN)_\w+", key):
            print("REVIEW dynamic", where, " ".join(key.split())[:120])
            COUNTS["unresolved"] += 1
            continue
        if (db, key) not in MODES:
            check(db, key, None, where)
            continue
        op = None
        if not var:
            inline = re.search(r"\b" + db + r"\s*\.\s*(" + OPS + r")\s*\(\s*$",
                               code[max(0, m.start()-100):m.start()])
            if inline:
                op = inline[1]
        else:
            tail = code[m.end():m.end()+4096]
            # Stop at reassignment or the end of a top-level function.
            use = re.search(r"(?:" + db + r"\s*\.\s*(" + OPS + r")|(\w+)\s*->\s*(Append|SetPreparedQuery))"
                            r"\s*\([^;()]*?\b" + var + r"\s*[,)]|\b" + var + r"\s*=(?!=)|^}", tail, re.M)
            if use:
                op = use[1] or use[3]
                if op == "Append":
                    rest = tail[use.end():].split("\n}", 1)[0]
                    if re.search(db + r"\s*\.\s*DirectCommitTransaction\s*\(\s*" + use[2] + r"\s*\)", rest):
                        op = "DirectExecute"
                    elif not re.search(db + r"\s*\.\s*(?:Async)?CommitTransaction\s*\(\s*" + use[2] + r"\s*\)", rest):
                        op = None
        if op:
            check(db, key, "SYNCH" if op in ("DirectExecute", "Query") else "ASYNC", where)
        else:
            print("REVIEW unresolved", where, key)
            COUNTS["unresolved"] += 1


def main():
    for db in ("CharacterDatabase", "LoginDatabase", "WorldDatabase"):
        rows = REGISTER.findall(read(IMPL / (db + ".cpp")))
        if not rows:
            raise SystemExit("No registrations for " + db)
        for key, mode in rows:
            if (db, key) in MODES:
                print("REVIEW duplicate registration", db, key)
            MODES[db, key] = mode
        print(db, len(rows), dict(Counter(mode for _, mode in rows)))
        for key in re.findall(r"^\s*((?:CHAR|WORLD|LOGIN)_\w+)\s*[,=]", read(IMPL / (db + ".h")), re.M):
            if (db, key) not in MODES:
                print("REVIEW enum only", db, key)
    for path in sorted(ROOT.rglob("*")):
        if path.suffix in (".cpp", ".h", ".hpp", ".inl", ".cc", ".ipp", ".cxx") and path.is_file():
            COUNTS["files"] += 1
            scan(path, read(path))
    # Mail and item creation are appended inside helpers in the synchronous award path.
    for key in ("CHAR_REP_ITEM_INSTANCE", "CHAR_INS_MAIL", "CHAR_INS_MAIL_ITEM"):
        if MODES.get(("CharacterDatabase", key)) not in ("SYNCH", "BOTH"):
            check("CharacterDatabase", key, "SYNCH", "blackmarket-award")
        COUNTS["award_checks"] += 1
    print("SUMMARY", dict(COUNTS))
    return int(bool(COUNTS["missing"] or COUNTS["mismatch"]))


if __name__ == "__main__":
    raise SystemExit(main())
