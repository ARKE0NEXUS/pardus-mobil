#!/bin/bash
# Downloads external packages listed in config/dis-paketler*.conf after verifying
# GPG Release signatures and SHA256 checksums, and adds them to the local repo.
# Usage: ./scripts/fetch-external-pkgs.sh [list.conf ...]
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
# shellcheck source=../config/pardusm.conf
source "$ROOT_DIR/config/pardusm.conf"

ARCH="${PARDUSM_ARCH:-${PARDUSM_MIMARI:-$MIMARI}}"
PM_DATA_DIR="${PARDUSM_DATA:-$PARDUSM_VERI}"
PM_REPO_BRANCH="${PARDUSM_REPO_BRANCH:-$PARDUSM_DEPO_DALI}"
export GNUPGHOME="$PM_DATA_DIR/gpg"
REPREPRO=(reprepro --confdir "$ROOT_DIR/depo/conf" --dbdir "$PM_DATA_DIR/depo/db" --outdir "$PM_DATA_DIR/depo/www")
command -v gpgv >/dev/null || { echo "ERROR: gpgv not found" >&2; exit 1; }

TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT

# Verify and import the matching Debian source package (.dsc + tarballs) via
# Release -> Sources.gz -> Checksums-Sha256 (disable via PARDUSM_FETCH_SOURCE=0).
fetch_source_pkg() {
    local dir="$1" url="$2" suite="$3" comp="$4" src_name="$5" src_ver="$6"
    local rel_path expected src_dir sha size filename
    if "${REPREPRO[@]}" -A source list "$PM_REPO_BRANCH" "$src_name" | awk -v v="$src_ver" '$NF==v{ok=1} END{exit !ok}'; then
        echo "   source $src_name $src_ver already in repository"
        return 0
    fi
    if [ ! -f "$dir/Sources" ]; then
        rel_path="$comp/source/Sources.gz"
        expected=$(awk -v p="$rel_path" '/^SHA256:/{s=1;next} /^[^ ]/{s=0} s&&$3==p{print $1}' "$dir/Release")
        [ -n "$expected" ] || { echo "ERROR: $rel_path missing from Release" >&2; return 1; }
        curl -fsSL "$url/dists/$suite/$rel_path" -o "$dir/Sources.gz"
        echo "$expected  $dir/Sources.gz" | sha256sum -c --quiet - || { echo "ERROR: Sources.gz checksum mismatch" >&2; return 1; }
        zcat "$dir/Sources.gz" > "$dir/Sources"
    fi
    awk -v p="$src_name" -v v="$src_ver" '
        /^Package: /{f=($2==p); pv=""; dir=""; n=0; c=0; next}
        c&&/^ /{l[++n]=$1" "$2" "$3; next} {c=0}
        f&&/^Version: /{pv=$2} f&&/^Directory: /{dir=$2}
        f&&/^Checksums-Sha256:/{c=1; next}
        f&&/^$/{if(pv==v){print "DIR " dir; for(i=1;i<=n;i++) print l[i]; exit}}
        END{if(f&&pv==v&&n>0){print "DIR " dir; for(i=1;i<=n;i++) print l[i]}}
    ' "$dir/Sources" | awk '!seen[$0]++' > "$dir/src-$src_name"
    src_dir=$(sed -n 's/^DIR //p' "$dir/src-$src_name" | head -n1)
    [ -n "$src_dir" ] || { echo "ERROR: source $src_name $src_ver not found in Sources" >&2; return 1; }
    mkdir -p "$dir/src_dl"
    while read -r sha size filename; do
        case "$filename" in
            ""|*/*|*..* ) echo "ERROR: unsafe source filename: $filename" >&2; return 1 ;;
        esac
        echo "   fetching source: $filename ($((size / 1024 / 1024)) MB)"
        curl -fsSL "$url/$src_dir/$filename" -o "$dir/src_dl/$filename"
        echo "$sha  $dir/src_dl/$filename" | sha256sum -c --quiet - || { echo "ERROR: checksum mismatch for $filename" >&2; return 1; }
    done < <(grep -v '^DIR ' "$dir/src-$src_name")
    "${REPREPRO[@]}" includedsc "$PM_REPO_BRANCH" "$dir/src_dl/$(grep -o '[^ ]*\.dsc$' "$dir/src-$src_name")"
    rm -rf "$dir/src_dl"
    echo "   source $src_name $src_ver imported (signature + SHA256 verified)"
}

LISTS=("$@")
[ ${#LISTS[@]} -gt 0 ] || LISTS=("$ROOT_DIR"/config/dis-paketler*.conf)
for list_file in "${LISTS[@]}"; do [ -f "$list_file" ] || { echo "ERROR: list not found: $list_file" >&2; exit 1; }; done

cat "${LISTS[@]}" | grep -vE '^\s*(#|$)' | while read -r SRC_NAME URL SUITE COMP FINGERPRINT PKG PINNED_VER; do
    echo ">> $PKG  ($SRC_NAME $SUITE/$COMP)"
    if ! [[ "$FINGERPRINT" =~ ^[0-9A-F]{40}$ ]]; then
        echo "ERROR: invalid signing key fingerprint for $SRC_NAME ('$FINGERPRINT')" >&2
        exit 1
    fi
    KEY_FILE="$ROOT_DIR/depo/dis-anahtarlar/$SRC_NAME.gpg"
    [ -f "$KEY_FILE" ] || { echo "ERROR: key file not found: $KEY_FILE" >&2; exit 1; }
    gpg --batch --with-colons --show-keys "$KEY_FILE" 2>/dev/null | grep -q "^fpr:::::::::$FINGERPRINT:" \
        || { echo "ERROR: $KEY_FILE does not contain expected fingerprint $FINGERPRINT" >&2; exit 1; }

    CACHE="$TMP_DIR/$SRC_NAME-$SUITE-$COMP"
    mkdir -p "$CACHE"
    if [ ! -f "$CACHE/Packages" ]; then
        curl -fsSL "$URL/dists/$SUITE/InRelease" -o "$CACHE/InRelease"
        gpgv --keyring "$KEY_FILE" --status-fd 3 --output "$CACHE/Release" "$CACHE/InRelease" 3>"$CACHE/gpg.status" 2>/dev/null \
            || { echo "ERROR: invalid signature on $SRC_NAME InRelease" >&2; exit 1; }
        awk -v p="$FINGERPRINT" '$1=="[GNUPG:]" && $2=="VALIDSIG" && ($3==p || $12==p){ok=1} END{exit !ok}' "$CACHE/gpg.status" \
            || { echo "ERROR: $SRC_NAME InRelease not signed by expected key ($FINGERPRINT)" >&2; exit 1; }
        awk -v d="$SUITE" '/^(Suite|Codename): /{if($2==d)ok=1} END{exit !ok}' "$CACHE/Release" \
            || { echo "ERROR: $SRC_NAME Release suite ($SUITE) mismatch" >&2; exit 1; }
        VALID_UNTIL=$(awk -F': ' '/^Valid-Until: /{print $2; exit}' "$CACHE/Release")
        if [ -n "$VALID_UNTIL" ] && [ "$(date -u -d "$VALID_UNTIL" +%s 2>/dev/null || echo 0)" -lt "$(date -u +%s)" ]; then
            echo "ERROR: $SRC_NAME Release expired ($VALID_UNTIL)" >&2
            exit 1
        fi
        PKG_REL="$COMP/binary-$ARCH/Packages.gz"
        EXPECTED_SHA=$(awk -v p="$PKG_REL" '/^SHA256:/{s=1;next} /^[^ ]/{s=0} s&&$3==p{print $1}' "$CACHE/Release")
        [ -n "$EXPECTED_SHA" ] || { echo "ERROR: $PKG_REL missing from Release" >&2; exit 1; }
        curl -fsSL "$URL/dists/$SUITE/$PKG_REL" -o "$CACHE/Packages.gz"
        echo "$EXPECTED_SHA  $CACHE/Packages.gz" | sha256sum -c --quiet - || { echo "ERROR: Packages.gz checksum mismatch" >&2; exit 1; }
        zcat "$CACHE/Packages.gz" > "$CACHE/Packages"
    fi

    mapfile -t CANDIDATES < <(awk -v p="$PKG" '
        $0=="Package: "p{f=1;v="";fn="";sh="";sa="";sv="";next}
        f&&/^Version: /{v=$2} f&&/^Filename: /{fn=$2} f&&/^SHA256: /{sh=$2}
        f&&/^Source: /{sa=$2; sv=$3; gsub(/[()]/,"",sv)}
        f&&/^$/{if(sa=="")sa=p; if(sv=="")sv=v; print v, fn, sh, sa, sv; f=0}
        END{if(f){if(sa=="")sa=p; if(sv=="")sv=v; print v, fn, sh, sa, sv}}' "$CACHE/Packages" |
        awk -v pin="${PINNED_VER:-}" 'pin=="" || $1==pin')

    BEST_VER="" DEB_FILE="" DEB_SHA="" SRC_PKG="" SRC_VER=""
    for row in "${CANDIDATES[@]}"; do
        read -r av af ash asa asv <<< "$row"
        if [ -z "$BEST_VER" ] || dpkg --compare-versions "$av" gt "$BEST_VER"; then
            BEST_VER="$av"; DEB_FILE="$af"; DEB_SHA="$ash"; SRC_PKG="$asa"; SRC_VER="$asv"
        fi
    done
    [ -n "${DEB_FILE:-}" ] || { echo "ERROR: $PKG ${PINNED_VER:+$PINNED_VER }not found in $SRC_NAME repo" >&2; exit 1; }

    if "${REPREPRO[@]}" -T deb list "$PM_REPO_BRANCH" "$PKG" | awk -v v="$BEST_VER" '$NF==v{ok=1} END{exit !ok}'; then
        echo "   $PKG $BEST_VER already in repository"
    else
        curl -fsSL "$URL/$DEB_FILE" -o "$TMP_DIR/$(basename "$DEB_FILE")"
        echo "$DEB_SHA  $TMP_DIR/$(basename "$DEB_FILE")" | sha256sum -c --quiet - || { echo "ERROR: checksum mismatch for $PKG" >&2; exit 1; }
        "${REPREPRO[@]}" includedeb "$PM_REPO_BRANCH" "$TMP_DIR/$(basename "$DEB_FILE")"
        echo "   $PKG $BEST_VER imported (signature + SHA256 verified)"
    fi

    FETCH_SRC="${PARDUSM_FETCH_SOURCE:-${PARDUSM_KAYNAK_AL:-1}}"
    FLEX_SRC="${PARDUSM_SOURCE_FLEXIBLE:-${PARDUSM_KAYNAK_ESNEK:-0}}"
    if [ "$FETCH_SRC" = 1 ]; then
        if ! fetch_source_pkg "$CACHE" "$URL" "$SUITE" "$COMP" "$SRC_PKG" "$SRC_VER"; then
            [ "$FLEX_SRC" = 1 ] || exit 1
            echo "$SRC_PKG $SRC_VER ($SRC_NAME)" >> "$PM_DATA_DIR/depo/missing-sources.txt"
            echo "   WARNING: source $SRC_PKG $SRC_VER failed; logged to missing-sources.txt (DO NOT DISTRIBUTE)" >&2
            rm -rf "$CACHE/src_dl"
        fi
    fi
done
