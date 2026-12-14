#!/bin/bash
# build.sh'i günlük dosyasına yazarak çalıştırır; sonuna çıkış kodunu ekler.
# Kullanım: ./scripts/arkaplanda-derle.sh [--ayrik] [cihaz]   Günlük: /var/tmp/pardusm-build.log
#   --ayrik: derlemeyi WSL içinde terminalden bağımsız (setsid + nohup) başlatıp
#            hemen döner. wsl.exe ya da onu başlatan kabuk kapansa bile derleme sürer.
#   PARDUSM_* ortam değişkenleri build.sh'e aktarılır, ör.:
#     PARDUSM_GEREKEN_GB=1 ./scripts/arkaplanda-derle.sh --ayrik qemu
KOK="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
GUNLUK=/var/tmp/pardusm-build.log

if [ "${1:-}" = "--ayrik" ]; then
    shift
    sudo -v || exit 1   # parolayı şimdi sor; ayrık süreç soramaz
    rm -f "$GUNLUK" 2>/dev/null || sudo rm -f "$GUNLUK"
    # WSL, wsl.exe dönünce oturumun süreçlerini (setsid/nohup dahil) öldürebilir.
    # systemd varsa derlemeyi geçici bir servis olarak başlat: oturumdan tamamen bağımsız.
    if [ -d /run/systemd/system ] && command -v systemd-run >/dev/null; then
        mapfile -t AYAR < <(env | grep -E '^PARDUSM_[A-Z0-9_]+=' | sed 's/^/--setenv=/' || true)
        BIRIM="pardusm-derleme-$(date +%s)"
        sudo systemd-run --unit="$BIRIM" --collect --quiet "${AYAR[@]}" \
            --setenv=PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
            bash "$KOK/scripts/arkaplanda-derle.sh" "${1:-qemu}" || exit 1
        echo "Derleme systemd birimi olarak başlatıldı ($BIRIM). İzlemek için: tail -f $GUNLUK"
        exit 0
    fi
    setsid nohup bash "$0" "${1:-qemu}" >/dev/null 2>&1 < /dev/null &
    echo "Derleme ayrık başlatıldı (pid $!). İzlemek için: tail -f $GUNLUK"
    exit 0
fi

# sudo ortamı temizler: PARDUSM_* ayarlarını (ör. PARDUSM_GEREKEN_GB) açıkça aktar
mapfile -t ORTAM < <(env | grep -E '^PARDUSM_[A-Z0-9_]+=' || true)
# Günlük dosyasını kullanıcı yazar (root değil); bilinçli olarak sudo dışında
# shellcheck disable=SC2024
sudo env "${ORTAM[@]}" "$KOK/build.sh" "${1:-qemu}" > "$GUNLUK" 2>&1
kod=$?
echo "CIKIS_KODU=$kod" >> "$GUNLUK"
exit $kod
