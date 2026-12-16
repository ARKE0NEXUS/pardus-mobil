#!/usr/bin/env python3
"""Pardus Mobil device manifest (cihaz.yaml) validator and generator.

Uses Python standard library only (zero external YAML/jsonschema packages) so it
works offline inside Pardus 25 chroots, CI, and developer hosts.

Usage:
  ./scripts/device_gen.py --validate <cihaz.yaml ...>
  ./scripts/device_gen.py --validate-all
  ./scripts/device_gen.py --gen-conf <cihaz.yaml>
  ./scripts/device_gen.py --gen-boot-table <cihaz.yaml>
  ./scripts/device_gen.py --gen-phoc <cihaz.yaml>
  ./scripts/device_gen.py --gen-udev <cihaz.yaml>
  ./scripts/device_gen.py --gen-ucm2 <cihaz.yaml>
  ./scripts/device_gen.py --gen-thermal <cihaz.yaml>
  ./scripts/device_gen.py --gen-capabilities <cihaz.yaml>
  ./scripts/device_gen.py --gen-summary [cihaz.yaml ...]
"""

import glob
import json
import os
import re
import sys

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_SCHEMA = os.path.join(ROOT_DIR, "docs", "sema", "cihaz.schema.json")


def _strip_comment(line):
    quote = None
    escaped = False
    for idx, ch in enumerate(line):
        if escaped:
            escaped = False
            continue
        if ch == "\\" and quote == '"':
            escaped = True
            continue
        if ch in ('"', "'"):
            if quote is None:
                quote = ch
            elif quote == ch:
                quote = None
        elif ch == "#" and quote is None:
            if idx == 0 or line[idx - 1].isspace():
                return line[:idx].rstrip()
    return line.rstrip()


def _split_top_level(text, sep=","):
    parts = []
    start = 0
    depth = 0
    quote = None
    escaped = False
    for idx, ch in enumerate(text):
        if escaped:
            escaped = False
            continue
        if ch == "\\" and quote == '"':
            escaped = True
            continue
        if ch in ('"', "'"):
            if quote is None:
                quote = ch
            elif quote == ch:
                quote = None
        elif quote is None:
            if ch in "[{":
                depth += 1
            elif ch in "]}":
                depth -= 1
            elif ch == sep and depth == 0:
                parts.append(text[start:idx].strip())
                start = idx + 1
    tail = text[start:].strip()
    if tail:
        parts.append(tail)
    return parts


def _split_key_value(text):
    quote = None
    depth = 0
    for idx, ch in enumerate(text):
        if ch in ('"', "'"):
            if quote is None:
                quote = ch
            elif quote == ch:
                quote = None
        elif quote is None:
            if ch in "[{":
                depth += 1
            elif ch in "]}":
                depth -= 1
            elif ch == ":" and depth == 0:
                if idx + 1 == len(text) or text[idx + 1].isspace():
                    return text[:idx].strip(), text[idx + 1:].strip()
    raise ValueError(f"Expected 'key: value' mapping entry, got: {text!r}")


def _parse_scalar(text):
    token = text.strip()
    if token == "":
        return ""
    if token.startswith("[") and token.endswith("]"):
        inner = token[1:-1].strip()
        return [] if not inner else [_parse_scalar(part) for part in _split_top_level(inner)]
    if token.startswith("{") and token.endswith("}"):
        inner = token[1:-1].strip()
        mapping = {}
        if not inner:
            return mapping
        for item in _split_top_level(inner):
            key, val = _split_key_value(item)
            mapping[_parse_scalar(key)] = _parse_scalar(val)
        return mapping
    if (token.startswith('"') and token.endswith('"')) or (token.startswith("'") and token.endswith("'")):
        if token[0] == '"':
            return json.loads(token)
        return token[1:-1].replace("''", "'")
    if token in ("null", "Null", "NULL", "~"):
        return None
    if token in ("true", "True", "TRUE"):
        return True
    if token in ("false", "False", "FALSE"):
        return False
    if re.fullmatch(r"0x[0-9a-fA-F]+", token):
        return int(token, 16)
    if re.fullmatch(r"-?[0-9]+", token):
        return int(token)
    if re.fullmatch(r"-?[0-9]+\.[0-9]+", token):
        return float(token)
    return token


def parse_yaml(text):
    """Parses the deterministic YAML subset used by cihaz.yaml manifests."""
    lines = []
    for line_no, raw in enumerate(text.splitlines(), 1):
        if "\t" in raw:
            raise ValueError(f"Line {line_no}: tab indentation is not allowed in YAML")
        cleaned = _strip_comment(raw)
        if not cleaned.strip():
            continue
        indent = len(cleaned) - len(cleaned.lstrip(" "))
        lines.append((line_no, indent, cleaned.lstrip(" ")))

    def parse_block(idx, base_indent):
        if idx >= len(lines):
            return None, idx
        _, indent0, content0 = lines[idx]
        if indent0 < base_indent:
            return None, idx
        if content0.startswith("- ") or content0 == "-":
            items = []
            while idx < len(lines):
                line_no, indent, content = lines[idx]
                if indent < indent0:
                    break
                if indent > indent0:
                    raise ValueError(f"Line {line_no}: unexpected indentation")
                if not (content.startswith("- ") or content == "-"):
                    break
                rest = content[2:].strip() if content.startswith("- ") else ""
                idx += 1
                if not rest:
                    val, idx = parse_block(idx, indent + 1)
                    items.append(val)
                elif ":" in rest and not rest.startswith(("{", "[", '"', "'")):
                    key, val = _split_key_value(rest)
                    entry = {}
                    if val == "":
                        nested, idx = parse_block(idx, indent + 3)
                        entry[key] = nested
                    else:
                        entry[key] = _parse_scalar(val)
                    while idx < len(lines) and lines[idx][1] > indent:
                        _, indent2, content2 = lines[idx]
                        key2, val2 = _split_key_value(content2)
                        idx += 1
                        if val2 == "":
                            nested2, idx = parse_block(idx, indent2 + 1)
                            entry[key2] = nested2
                        else:
                            entry[key2] = _parse_scalar(val2)
                    items.append(entry)
                else:
                    items.append(_parse_scalar(rest))
            return items, idx

        mapping = {}
        while idx < len(lines):
            line_no, indent, content = lines[idx]
            if indent < indent0:
                break
            if indent > indent0:
                raise ValueError(f"Line {line_no}: unexpected indentation")
            if content.startswith("- "):
                break
            key, val = _split_key_value(content)
            idx += 1
            if val == "":
                if idx < len(lines) and lines[idx][1] > indent:
                    nested, idx = parse_block(idx, indent + 1)
                    mapping[key] = nested
                else:
                    mapping[key] = None
            else:
                mapping[key] = _parse_scalar(val)
        return mapping, idx

    result, end_idx = parse_block(0, 0)
    if end_idx != len(lines):
        raise ValueError(f"Line {lines[end_idx][0]}: unparsed trailing content")
    if not isinstance(result, dict):
        raise ValueError("Root YAML document must be a mapping (object)")
    return result


def _matches_type(value, schema_type):
    if isinstance(schema_type, list):
        return any(_matches_type(value, t) for t in schema_type)
    if schema_type == "null":
        return value is None
    if schema_type == "boolean":
        return isinstance(value, bool)
    if schema_type == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if schema_type == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if schema_type == "string":
        return isinstance(value, str)
    if schema_type == "array":
        return isinstance(value, list)
    if schema_type == "object":
        return isinstance(value, dict)
    return True


def validate_against_schema(data, schema, path="$"):
    errors = []
    if "type" in schema and not _matches_type(data, schema["type"]):
        errors.append(f"{path}: expected {schema['type']}, got {type(data).__name__}")
        return errors
    if "const" in schema and data != schema["const"]:
        errors.append(f"{path}: must equal {schema['const']!r} (got {data!r})")
    if "enum" in schema and data not in schema["enum"]:
        errors.append(f"{path}: must be one of {schema['enum']} (got {data!r})")
    if isinstance(data, str):
        if "minLength" in schema and len(data) < schema["minLength"]:
            errors.append(f"{path}: must not be empty")
        if "pattern" in schema and not re.search(schema["pattern"], data):
            errors.append(f"{path}: does not match pattern {schema['pattern']}: {data!r}")
    if isinstance(data, (int, float)) and not isinstance(data, bool):
        if "minimum" in schema and data < schema["minimum"]:
            errors.append(f"{path}: must be >= {schema['minimum']} (got {data})")
        if "maximum" in schema and data > schema["maximum"]:
            errors.append(f"{path}: must be <= {schema['maximum']} (got {data})")
    if isinstance(data, list):
        if "minItems" in schema and len(data) < schema["minItems"]:
            errors.append(f"{path}: must have at least {schema['minItems']} items")
        if "maxItems" in schema and len(data) > schema["maxItems"]:
            errors.append(f"{path}: must have at most {schema['maxItems']} items")
        if "items" in schema:
            for idx, item in enumerate(data):
                errors.extend(validate_against_schema(item, schema["items"], f"{path}[{idx}]"))
    if isinstance(data, dict):
        for req in schema.get("required", []):
            if req not in data:
                errors.append(f"{path}: missing required field '{req}'")
        props = schema.get("properties", {})
        for key, val in data.items():
            if key in props:
                errors.extend(validate_against_schema(val, props[key], f"{path}.{key}"))
    return errors


def load_and_validate(path, schema):
    with open(path, encoding="utf-8") as fh:
        data = parse_yaml(fh.read())
    errors = validate_against_schema(data, schema)
    if data.get("acilis", {}).get("bicim") == "android-bootimg":
        boot = data["acilis"]
        for key in ("sayfa", "taban", "cekirdek_ofset", "ramdisk_ofset", "ikincil_ofset", "etiket_ofset"):
            if key not in boot:
                errors.append(f"$.acilis: '{key}' is required for android-bootimg")
        if not data.get("modeller"):
            errors.append("$.modeller: at least 1 model is required for android-bootimg")
    return data, errors


def gen_conf(data):
    lines = [
        f"# Generated from {data['kimlik']}/cihaz.yaml",
        f'CIHAZ_ADI="{data["ad"]}"',
    ]
    if data["mimari"] != "arm64":
        lines.append(f'MIMARI="{data["mimari"]}"')
    lines.append(f'CIKTI_TURU="{data["cikti_turu"]}"')
    lines.append(f'CIHAZ_PAKETLERI="{data["cihaz_paketi"]}"')
    if data["cikti_turu"] == "android":
        lines.append('ANDROID_MODELLER=""')
    else:
        lines.append(f'CEKIRDEK_KOMUT="{data["acilis"]["cmdline"]}"')
    return "\n".join(lines) + "\n"


def gen_boot_table(data):
    boot = data["acilis"]
    if boot.get("bicim") != "android-bootimg":
        raise ValueError(f"{data['kimlik']}: not android-bootimg ({boot.get('bicim')})")
    lines = [
        f"# Pardus Mobil - {data['ad']} model table (generated from cihaz.yaml)",
        "# short-name         device-tree compatible     DTB (under linux-image-<ver>)             extra kernel cmdline",
    ]
    for model in data["modeller"]:
        lines.append(f"{model['kisa_ad']:<20} {model['uyumlu']:<26} {model['dtb']:<41} {model['ek_cmdline']}")
    lines.append("")
    lines.append(
        f"#@ --base {hex(boot['taban'])} --kernel_offset {hex(boot['cekirdek_ofset'])} "
        f"--ramdisk_offset {hex(boot['ramdisk_ofset'])} --second_offset {hex(boot['ikincil_ofset'])} "
        f"--tags_offset {hex(boot['etiket_ofset'])} --pagesize {boot['sayfa']}"
    )
    return "\n".join(lines) + "\n"


def gen_phoc(data):
    disp = data["ekran"]
    width, height = disp["cozunurluk"]
    scale = disp["olcek"]
    scale_str = str(int(scale)) if float(scale).is_integer() else str(scale)
    return (
        f"# Generated from {data['kimlik']}/cihaz.yaml\n"
        "[core]\n"
        "xwayland = false\n\n"
        "[output:*]\n"
        f"mode = {width}x{height}\n"
        f"scale = {scale_str}\n"
    )


def gen_udev(data):
    dev_id = data["kimlik"]
    touch = data.get("dokunmatik", {})
    haptic = data.get("haptik", {})
    power = data.get("guc", {})
    modem = data.get("modem", {})
    usb = data.get("usb", {})
    lines = [
        f"# Pardus Mobile mainline udev rules for {data['ad']} ({dev_id})",
        f"# Generated from cihazlar/{dev_id}/cihaz.yaml (CK1.04 / CK1.10 / MC1.03)",
        "",
    ]
    rot = touch.get("donus", 0)
    palm = "1" if touch.get("avuc_reddi", False) else "0"
    edge = touch.get("kenar_olu_bolge", 0)
    lines.append(
        'ACTION=="add|change", SUBSYSTEM=="input", ENV{ID_INPUT_TOUCHSCREEN}=="1", '
        f'ENV{{PARDUSM_TOUCH_ROTATION}}="{rot}", '
        f'ENV{{PARDUSM_PALM_REJECT}}="{palm}", '
        f'ENV{{PARDUSM_EDGE_DEADZONE}}="{edge}"'
    )
    if haptic:
        htype = haptic.get("tip", "none")
        hprof = haptic.get("profil", "default")
        lines.append(
            f'ACTION=="add|change", SUBSYSTEM=="input", ENV{{ID_INPUT_FF}}=="1", '
            f'ENV{{FEEDBACKD_HAPTIC_TYPE}}="{htype}", ENV{{FEEDBACKD_PROFILE}}="{hprof}"'
        )
    if power.get("sarj_sinir_ma") or power.get("pil_kapasite_mah"):
        lines.append(
            'ACTION=="add|change", SUBSYSTEM=="power_supply", ENV{POWER_SUPPLY_TYPE}=="Battery", '
            'TAG+="systemd", ENV{SYSTEMD_WANTS}+="pardusm-charge-guard.service"'
        )
    if modem.get("ssr", False):
        lines.append(
            'ACTION=="change", SUBSYSTEM=="remoteproc", '
            'ENV{REMOTEPROC_STATE}=="crash|offline", TAG+="systemd", '
            'ENV{SYSTEMD_WANTS}+="pardusm-ssr-recover.service"'
        )
    if usb.get("otg", False):
        lines.append(
            'ACTION=="add|change", SUBSYSTEM=="typec", '
            f'ENV{{PARDUSM_USB_PD}}="{str(bool(usb.get("pd", False))).lower()}", '
            f'ENV{{PARDUSM_USB_DP_ALT}}="{str(bool(usb.get("dp_alt", False))).lower()}"'
        )
    return "\n".join(lines) + "\n"


def gen_ucm2(data):
    dev_id = data["kimlik"]
    ses = data.get("ses", {})
    ucm_name = ses.get("ucm", f"{dev_id}/generic")
    voice_path = ses.get("arama_yolu", "none")
    aec = ses.get("aec_profil", "mobil-varsayilan")
    lines = [
        f"# Pardus Mobile ALSA UCM2 & WirePlumber audio profile ({dev_id})",
        f"# Generated from cihazlar/{dev_id}/cihaz.yaml (CK1.07 / MC1.08)",
        "Syntax 6",
        "",
        f'Comment "{data["ad"]} ({ucm_name})"',
        "",
        'SectionUseCase."HiFi" {',
        '    Comment "Music and standard media playback"',
        f'    # Routing target: ucm={ucm_name} aec={aec}',
        '    Value {',
        '        PlaybackChannels "2"',
        '        CaptureChannels "2"',
        '    }',
        '}',
        "",
        'SectionUseCase."VoiceCall" {',
        f'    Comment "Cellular telephony ({voice_path})"',
        '    Value {',
        f'        VoiceEngine "{voice_path}"',
        f'        AecProfile "{aec}"',
        '        BluetoothHfp "mSBC"',
        '    }',
        '}',
    ]
    return "\n".join(lines) + "\n"


def gen_thermal(data):
    dev_id = data["kimlik"]
    guc = data.get("guc", {})
    modem = data.get("modem", {})
    cap = guc.get("pil_kapasite_mah", 3500)
    limit_ma = guc.get("sarj_sinir_ma", 2000)
    prof = guc.get("termal_profil", f"{dev_id}-varsayilan")
    lines = [
        f"# Pardus Mobile thermal and s2idle power profile ({dev_id})",
        f"# Generated from cihazlar/{dev_id}/cihaz.yaml (CK1.15 / MC1.02)",
        "[power]",
        "sleep_mode=s2idle",
        f"battery_capacity_mah={cap}",
        f"charge_current_limit_ma={limit_ma}",
        "charge_end_threshold_pct=80",
        "",
        "[thermal]",
        f"profile={prof}",
        "soc_passive_c=72",
        "soc_critical_c=95",
        "battery_warn_c=43",
        "battery_cutoff_c=48",
        f"modem_ssr_enabled={'true' if modem.get('ssr', False) else 'false'}",
    ]
    return "\n".join(lines) + "\n"


def gen_capabilities(data):
    out = {
        "schema_version": data["sema_surumu"],
        "id": data["kimlik"],
        "name": data["ad"],
        "family": data["aile"],
        "arch": data["mimari"],
        "support": data["destek"],
        "kernel": data.get("cekirdek", {}),
        "display": data.get("ekran", {}),
        "gpu": data.get("gpu", {}),
        "audio": data.get("ses", {}),
        "camera": data.get("kamera", {}),
        "video": data.get("video", {}),
        "modem": data.get("modem", {}),
        "power": data.get("guc", {}),
        "usb": data.get("usb", {}),
        "known_issues": data.get("bilinen_sorunlar", []),
    }
    return json.dumps(out, ensure_ascii=False, indent=2) + "\n"


def gen_summary(manifests):
    lines = [
        "| ID | Name | Arch | Output | Support | Kernel | Known Issues |",
        "|---|---|---|---|---|---|---|",
    ]
    for data in manifests:
        issues = "; ".join(data.get("bilinen_sorunlar", [])) or "none"
        lines.append(
            f"| `{data['kimlik']}` | {data['ad']} | `{data['mimari']}` | `{data['cikti_turu']}` | "
            f"{data['destek']} | `{data['cekirdek']['paket']}` | {issues} |"
        )
    return "\n".join(lines) + "\n"


def main(argv):
    if len(argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    with open(DEFAULT_SCHEMA, encoding="utf-8") as fh:
        schema = json.load(fh)

    cmd = argv[1]
    if cmd in ("--validate-all", "--dogrula-hepsi"):
        files = sorted(glob.glob(os.path.join(ROOT_DIR, "cihazlar", "*", "cihaz.yaml")))
        if not files:
            print("ERROR: no cihazlar/*/cihaz.yaml files found", file=sys.stderr)
            return 1
        has_err = False
        for path in files:
            try:
                _, errors = load_and_validate(path, schema)
            except Exception as exc:
                print(f"FAIL {path}: {exc}", file=sys.stderr)
                has_err = True
                continue
            if errors:
                print(f"FAIL {path}:", file=sys.stderr)
                for err in errors:
                    print(f"  - {err}", file=sys.stderr)
                has_err = True
            else:
                print(f"PASS {os.path.relpath(path, ROOT_DIR)}")
        return 1 if has_err else 0

    if cmd in ("--validate", "--dogrula"):
        if len(argv) < 3:
            print("Usage: --validate <cihaz.yaml ...>", file=sys.stderr)
            return 2
        has_err = False
        for path in argv[2:]:
            try:
                _, errors = load_and_validate(path, schema)
            except Exception as exc:
                print(f"FAIL {path}: {exc}", file=sys.stderr)
                has_err = True
                continue
            if errors:
                for err in errors:
                    print(f"FAIL {path}: {err}", file=sys.stderr)
                has_err = True
            else:
                print(f"PASS {path}")
        return 1 if has_err else 0

    gen_cmds = {
        "--gen-conf": gen_conf,
        "--uret-conf": gen_conf,
        "--gen-boot-table": gen_boot_table,
        "--uret-boot-tablo": gen_boot_table,
        "--gen-phoc": gen_phoc,
        "--uret-phoc": gen_phoc,
        "--gen-udev": gen_udev,
        "--uret-udev": gen_udev,
        "--gen-ucm2": gen_ucm2,
        "--uret-ucm2": gen_ucm2,
        "--gen-thermal": gen_thermal,
        "--uret-termal": gen_thermal,
        "--gen-capabilities": gen_capabilities,
        "--uret-yetenek": gen_capabilities,
    }
    if cmd in gen_cmds:
        if len(argv) != 3:
            print(f"Usage: {cmd} <cihaz.yaml>", file=sys.stderr)
            return 2
        data, errors = load_and_validate(argv[2], schema)
        if errors:
            for err in errors:
                print(f"ERROR: {err}", file=sys.stderr)
            return 1
        sys.stdout.write(gen_cmds[cmd](data))
        return 0

    if cmd in ("--gen-summary", "--uret-ozet"):
        files = argv[2:] or sorted(glob.glob(os.path.join(ROOT_DIR, "cihazlar", "*", "cihaz.yaml")))
        manifests = []
        for path in files:
            data, errors = load_and_validate(path, schema)
            if errors:
                for err in errors:
                    print(f"ERROR {path}: {err}", file=sys.stderr)
                return 1
            manifests.append(data)
        sys.stdout.write(gen_summary(manifests))
        return 0

    print(f"Unknown command: {cmd}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
