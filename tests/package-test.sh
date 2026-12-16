#!/bin/bash
# Debian packaging tests for paketler/* (builds without modifying repo and
# verifies metadata, permissions, systemd units, nftables, Flatpak, and health gate).
# Usage: ./tests/package-test.sh
set -uo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

PASS=0; FAIL=0
assert_ok() {
    local label="$1"; shift
    if "$@"; then
        PASS=$((PASS + 1))
    else
        printf '  [FAIL] %s\n' "$label"
        FAIL=$((FAIL + 1))
    fi
}

echo "== Dependencies and Debian package build"
if bash "$ROOT_DIR/scripts/build-packages.sh" --deb-dir "$TMP/deb" >"$TMP/build.log" 2>&1; then
    assert_ok "build-packages --deb-dir succeeded" true
else
    assert_ok "build-packages --deb-dir succeeded" false
    cat "$TMP/build.log"
fi

PKG_COUNT=$(find "$ROOT_DIR/paketler" -mindepth 2 -maxdepth 3 -path '*/DEBIAN/control' | wc -l)
assert_ok "one .deb per package ($PKG_COUNT)" [ "$(ls "$TMP"/deb/*.deb 2>/dev/null | wc -l)" -eq "$PKG_COUNT" ]

for deb in "$TMP"/deb/*.deb; do
    name=$(dpkg-deb -f "$deb" Package)
    echo "== $name $(dpkg-deb -f "$deb" Version)"
    EX="$TMP/ex/$name"
    mkdir -p "$EX"
    dpkg-deb -R "$deb" "$EX"
    LIST=$(dpkg-deb -c "$deb")

    assert_ok "$name: files owned root:root" bash -c '! grep -vq " root/root " <<< "$1"' _ "$LIST"
    assert_ok "$name: no world-writable files" bash -c '! awk "{print \$1}" <<< "$1" | grep -q "^.\{8\}w"' _ "$LIST"
    assert_ok "$name: Maintainer/Description present" bash -c '[ -n "$(dpkg-deb -f "$1" Maintainer)" ] && [ -n "$(dpkg-deb -f "$1" Description)" ]' _ "$deb"
    assert_ok "$name: Architecture all" [ "$(dpkg-deb -f "$deb" Architecture)" = "all" ]
    assert_ok "$name: DEP-5 GPL-3.0-or-later copyright" bash -c 'grep -q "^Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/" "$1" && grep -q "^License: GPL-3.0-or-later" "$1"' _ "$EX/usr/share/doc/$name/copyright"
    assert_ok "$name: changelog.gz matches Version" bash -c 'zcat "$1" | head -1 | grep -qF "$2 ($3) "' _ "$EX/usr/share/doc/$name/changelog.gz" "$name" "$(dpkg-deb -f "$deb" Version)"
    if command -v dpkg-parsechangelog >/dev/null; then
        assert_ok "$name: changelog parses cleanly" bash -c 'zcat "$1" > "$2" && dpkg-parsechangelog -l "$2" >/dev/null' _ "$EX/usr/share/doc/$name/changelog.gz" "$TMP/cl-$name"
    fi

    for maint in preinst postinst prerm postrm; do
        [ -f "$EX/DEBIAN/$maint" ] || continue
        assert_ok "$name: $maint executable" [ -x "$EX/DEBIAN/$maint" ]
        assert_ok "$name: $maint sh syntax" sh -n "$EX/DEBIAN/$maint"
        assert_ok "$name: $maint has set -e" grep -q '^set -e' "$EX/DEBIAN/$maint"
    done

    if [ -f "$EX/DEBIAN/conffiles" ]; then
        while read -r cf; do
            [ -n "$cf" ] && assert_ok "$name: conffile exists: $cf" [ -f "$EX$cf" ]
        done < "$EX/DEBIAN/conffiles"
    fi
    while read -r f; do
        assert_ok "$name: /etc file listed in conffiles: ${f#"$EX"}" grep -qx "${f#"$EX"}" "$EX/DEBIAN/conffiles" 2>/dev/null
    done < <(find "$EX/etc" -type f 2>/dev/null)

    while read -r f; do
        assert_ok "$name: executable: ${f#"$EX"}" [ -x "$f" ]
        case "$(head -c 20 "$f")" in
            '#!/bin/sh'*) assert_ok "$name: sh syntax: ${f#"$EX"}" sh -n "$f" ;;
            '#!/bin/bash'*) assert_ok "$name: bash syntax: ${f#"$EX"}" bash -n "$f" ;;
            '#!/usr/bin/python3'*) assert_ok "$name: python syntax: ${f#"$EX"}" \
                python3 -c 'import ast, sys; ast.parse(open(sys.argv[1]).read())' "$f" ;;
        esac
    done < <(find "$EX/usr/bin" "$EX/usr/sbin" "$EX/usr/lib/pardusm" "$EX/etc/kernel" "$EX/etc/initramfs" -type f 2>/dev/null)

    while read -r f; do
        case "$f" in
            *.service) assert_ok "$name: [Unit]/[Service] in ${f##*/}" bash -c 'grep -q "^\[Unit\]" "$1" && grep -q "^\[Service\]" "$1"' _ "$f" ;;
            *.path) assert_ok "$name: [Unit]/[Path] in ${f##*/}" bash -c 'grep -q "^\[Unit\]" "$1" && grep -q "^\[Path\]" "$1"' _ "$f" ;;
        esac
        if grep -q '^\[Install\]' "$f"; then
            assert_ok "$name: ${f##*/} handled in postinst" grep -q "${f##*/}" "$EX/DEBIAN/postinst"
        fi
        exec_bin=$(sed -n 's/^ExecStart=//p' "$f" | awk '{print $1}')
        case "$exec_bin" in
            /usr/lib/pardusm/*|/usr/sbin/pardusm*) assert_ok "$name: ExecStart shipped: $exec_bin" [ -x "$EX$exec_bin" ] ;;
        esac
    done < <(find "$EX/usr/lib/systemd/system" -maxdepth 1 \( -name '*.service' -o -name '*.path' \) 2>/dev/null)

    if [ "$name" = pardusm-cihaz-sdm845 ]; then
        assert_ok "$name: early qbootctl confirm disabled" grep -q '^ConditionPathExists=/nonexistent$' "$EX/usr/lib/systemd/system/qbootctl.service.d/pardusm.conf"
        assert_ok "$name: acilis-onayla requires A/B slot_suffix" grep -q '^ConditionKernelCommandLine=androidboot\.slot_suffix$' "$EX/usr/lib/systemd/system/pardusm-acilis-onayla.service"
        assert_ok "$name: acilis-onayla waits for pardusm-guvenlik-duvari" grep -q 'After=.*pardusm-guvenlik-duvari\.service' "$EX/usr/lib/systemd/system/pardusm-acilis-onayla.service"
    fi
    if [ "$name" = pardusm-ayarlar ]; then
        assert_ok "$name: geoclue BeaconDB URL configured" grep -q '^url=https://api\.beacondb\.net/v1/geolocate$' "$EX/etc/geoclue/conf.d/90-pardusm.conf"
    fi
    if [ "$name" = pardusm-uygulamalar ]; then
        repo_cfg="$EX/usr/share/pardusm/flathub.flatpakrepo"
        assert_ok "$name: flathub Url= valid" grep -qx 'Url=https://dl\.flathub\.org/repo/' "$repo_cfg"
        assert_ok "$name: flathub Description= valid" grep -qx 'Description=Central repository of Flatpak applications' "$repo_cfg"
        assert_ok "$name: postinst configures flathub" grep -q 'flatpak remote-add' "$EX/DEBIAN/postinst"
    fi

    while read -r f; do
        if command -v desktop-file-validate >/dev/null; then
            assert_ok "$name: desktop-file-validate ${f##*/}" desktop-file-validate "$f"
        fi
        exec_bin=$(sed -n 's/^Exec=//p' "$f" | awk '{print $1}')
        assert_ok "$name: ${f##*/} Exec exists ($exec_bin)" bash -c '[ -x "$1/usr/bin/$2" ] || [ -x "$1/usr/sbin/$2" ]' _ "$EX" "$exec_bin"
    done < <(find "$EX/usr/share/applications" "$EX/etc/xdg/autostart" -name '*.desktop' 2>/dev/null)

    while read -r f; do
        assert_ok "$name: gschema header format" bash -c '! grep -E "^\[" "$1" | grep -vqE "^\[[a-z0-9.-]+\]$"' _ "$f"
    done < <(find "$EX/usr/share/glib-2.0/schemas" -name '*.gschema.override' 2>/dev/null)

    if [ "$name" = pardusm-archive-keyring ]; then
        assert_ok "$name: valid OpenPGP key" bash -c 'gpg --batch --show-keys "$1" 2>/dev/null | grep -q "^pub"' _ "$EX/usr/share/keyrings/pardusm-depo.gpg"
    fi

    while read -r f; do
        assert_ok "$name: apt.conf syntax: ${f##*/}" apt-config -c "$f" dump >/dev/null
    done < <(find "$EX/etc/apt/apt.conf.d" -type f 2>/dev/null)

    while read -r f; do
        if command -v nft >/dev/null && sudo -n true 2>/dev/null; then
            assert_ok "$name: nft -c ${f##*/}" sudo -n nft -c -f "$f"
        fi
        assert_ok "$name: ${f##*/} input default drop" grep -q 'hook input priority filter; policy drop;' "$f"
        assert_ok "$name: ${f##*/} forward default drop" grep -q 'hook forward priority filter; policy drop;' "$f"
        assert_ok "$name: ${f##*/} allows USB DHCP/DNS" grep -q 'iifname "usb0" ip saddr 172.16.42.0/24 ip daddr 172.16.42.1 udp dport { 53, 67 } accept' "$f"
    done < <(find "$EX" -name '*.nft' 2>/dev/null)

    while read -r f; do
        assert_ok "$name: ${f##*/} mode 0600" [ "$(stat -c %a "$f")" = "600" ]
    done < <(find "$EX" -name '*.nmconnection' 2>/dev/null)
done

echo "== pardusm-tani --health regression tests"
mkdir -p "$TMP/health-bin" "$TMP/health-pass" "$TMP/health-fail"
cat > "$TMP/health-bin/systemctl" <<'SC'
#!/bin/sh
if [ "$1" = "list-units" ]; then exit 0; fi
if [ "$1" = "is-active" ]; then
    case "$2" in
        pardusm-kabuk.service|NetworkManager.service) echo "active"; exit 0 ;;
        phosh.service) echo "inactive"; exit 3 ;;
        pardusm-guvenlik-duvari.service)
            if [ "${MOCK_FW:-1}" = 1 ]; then echo "active"; exit 0; fi
            echo "inactive"; exit 3 ;;
        nftables.service)
            # Always inactive when pardusm-guvenlik-duvari.service owns nftables
            echo "inactive"; exit 3 ;;
    esac
fi
echo "unknown"
exit 3
SC
chmod +x "$TMP/health-bin/systemctl"

assert_ok "pardusm-tani --health passes with pardusm-guvenlik active and nftables inactive" \
    bash -c 'out=$(PATH="$1:$PATH" MOCK_FW=1 sh "$2" --health); grep -qx "PARDUSM-HEALTH PASS" <<< "$out"' \
    _ "$TMP/health-bin" "$ROOT_DIR/paketler/pardusm-tani/usr/bin/pardusm-tani"

assert_ok "pardusm-tani --health fails with firewall_inactive when both firewall units inactive" \
    bash -c 'out=$(PATH="$1:$PATH" MOCK_FW=0 sh "$2" --health); [ $? -eq 1 ] && grep -q "firewall_inactive" <<< "$out"' \
    _ "$TMP/health-bin" "$ROOT_DIR/paketler/pardusm-tani/usr/bin/pardusm-tani"

echo "RESULT: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
