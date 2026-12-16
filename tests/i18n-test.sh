#!/bin/bash
# Validates Qt (.ts) and GNU gettext (.po) translation catalogs across uygulamalar/.
# Usage: ./tests/i18n-test.sh
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
PASS=0; FAIL=0
assert_ok() {
    local label="$1"; shift
    if "$@"; then
        echo "  [PASS] $label"; PASS=$((PASS + 1))
    else
        echo "  [FAIL] $label"; FAIL=$((FAIL + 1))
    fi
}

echo "== i18n catalog checks (.ts / .po / .qrc)"
assert_ok "pardusm-kabuk Turkish .ts is well-formed and non-empty" \
    python3 - "$ROOT_DIR/uygulamalar/pardusm-kabuk/translations/pardusm_kabuk_tr.ts" <<'PY'
import sys, xml.etree.ElementTree as ET
tree = ET.parse(sys.argv[1])
root = tree.getroot()
assert root.tag == "TS", root.tag
msgs = root.findall(".//message")
translated = [m for m in msgs if (m.findtext("translation") or "").strip()]
assert len(msgs) >= 10, f"too few messages: {len(msgs)}"
assert len(translated) == len(msgs), f"untranslated entries: {len(msgs) - len(translated)}"
PY

assert_ok "pardusm-kabuk translations.qrc references existing files" \
    python3 - "$ROOT_DIR/uygulamalar/pardusm-kabuk/translations/translations.qrc" <<'PY'
import os, sys, xml.etree.ElementTree as ET
qrc_path = sys.argv[1]
base = os.path.dirname(qrc_path)
root = ET.parse(qrc_path).getroot()
files = [el.text.strip() for el in root.findall(".//file") if el.text]
assert files, "empty qrc"
for rel in files:
    assert os.path.isfile(os.path.join(base, rel)), f"missing qrc asset: {rel}"
PY

for app in pardusm-merkez pardusm-hosgeldin; do
    po="$ROOT_DIR/uygulamalar/$app/po/tr.po"
    assert_ok "$app: po/tr.po parses with non-empty Turkish translations" \
        python3 - "$po" <<'PY'
import sys
path = sys.argv[1]
entries = 0
translated = 0
cur_id = []
cur_str = []
mode = None
def flush():
    global entries, translated, cur_id, cur_str
    mid = "".join(cur_id)
    mstr = "".join(cur_str)
    if mid:
        entries += 1
        if mstr:
            translated += 1
    cur_id = []
    cur_str = []

with open(path, encoding="utf-8") as fh:
    for line in fh:
        s = line.strip()
        if not s or s.startswith("#"):
            if not s:
                flush()
                mode = None
            continue
        if s.startswith("msgid "):
            flush()
            mode = "id"
            cur_id.append(eval(s[6:]))
        elif s.startswith("msgstr "):
            mode = "str"
            cur_str.append(eval(s[7:]))
        elif s.startswith('"') and mode in ("id", "str"):
            val = eval(s)
            (cur_id if mode == "id" else cur_str).append(val)
flush()
assert entries >= 10, f"too few .po entries in {path}: {entries}"
assert translated == entries, f"untranslated .po entries in {path}: {entries - translated}"
PY
done

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
