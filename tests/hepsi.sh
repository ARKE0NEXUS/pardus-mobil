#!/bin/bash
# Bütün hızlı testleri çalıştırır (imaj derlemesi gerektirmez).
# İmaj testi ayrıdır: ./scripts/qemu-test.sh
set -uo pipefail
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
SONUC=0
for t in "$KOK"/tests/*-test.sh; do
    echo "################ $(basename "$t")"
    if bash "$t"; then echo ">> GEÇTİ: $(basename "$t")"; else echo ">> KALDI: $(basename "$t")"; SONUC=1; fi
done
echo "################ söz dizimi / shellcheck"
if command -v shellcheck >/dev/null; then
    mapfile -t EK_BETIK < <(grep -rlE '^#!/bin/(ba)?sh' "$KOK/paketler" "$KOK/uygulamalar"/*/veri 2>/dev/null || true)
    shellcheck -S warning -x "$KOK"/build.sh "$KOK"/hooks/*.sh "$KOK"/scripts/*.sh "$KOK"/tests/*.sh "${EK_BETIK[@]}" \
        && echo ">> GEÇTİ: shellcheck" || { echo ">> KALDI: shellcheck"; SONUC=1; }
else
    echo ">> ATLANDI: shellcheck yok"
fi
echo "################ python söz dizimi"
PY_DOSYALAR=("$KOK"/scripts/*.py "$KOK"/tanitim/*.py)
while read -r f; do PY_DOSYALAR+=("$f"); done < <(grep -rl '^#!/usr/bin/python3' "$KOK/paketler" 2>/dev/null)
if python3 -c 'import ast,sys
for f in sys.argv[1:]:
    ast.parse(open(f, encoding="utf-8").read(), f)' "${PY_DOSYALAR[@]}"; then
    echo ">> GEÇTİ: python (${#PY_DOSYALAR[@]} dosya)"
else
    echo ">> KALDI: python"; SONUC=1
fi
exit $SONUC
