#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
# Portable local Arduino-Pico / Pico SDK cross-compile; no root or IDE.
set -euo pipefail
cd "$(dirname "$0")"
ROOT="$(pwd -P)"
CLI_VERSION=1.2.2
CORE_VERSION=6.5.0
BOARD='rp2040:rp2040:rpipico2w:flash=4194304_0,ipbtstack=ipv4btcble'
TOOLS="$ROOT/.toolchain"
OUT="$ROOT/firmware"
mkdir -p "$TOOLS"/{bin,data,downloads,user,tmp} "$OUT" "$ROOT/build"
export TMPDIR="$TOOLS/tmp"
for cmd in curl tar python3 sha256sum; do
  command -v "$cmd" >/dev/null || { echo "Fehlendes Programm: $cmd" >&2; exit 1; }
done
case "$(uname -m)" in
  x86_64) PLATFORM=Linux_64bit; EXPECTED_SHA=a5ad085d1b02fd4010df18b1bbf20453276efe6c6e2ac323baa0cac4e96a85b4 ;;
  aarch64|arm64) PLATFORM=Linux_ARM64; EXPECTED_SHA='' ;;
  *) echo "Dieses Skript unterstützt Linux x86_64 und AArch64. Andere Architekturen: Arduino CLI manuell bereitstellen." >&2; exit 1;;
esac
CLI="$TOOLS/bin/arduino-cli"
if [[ ! -x "$CLI" ]]; then
  archive="$TOOLS/downloads/arduino-cli-${CLI_VERSION}.tar.gz"
  echo "Lade Arduino CLI $CLI_VERSION ..."
  curl --fail --location --retry 2 "https://downloads.arduino.cc/arduino-cli/arduino-cli_${CLI_VERSION}_${PLATFORM}.tar.gz" --output "$archive"
  if [[ -n "$EXPECTED_SHA" ]]; then
    printf '%s  %s\n' "$EXPECTED_SHA" "$archive" | sha256sum --check -
  else
    # ARM64 checksum from the same official release, if available.
    curl --fail --location --retry 2 "https://github.com/arduino/arduino-cli/releases/download/v${CLI_VERSION}/arduino-cli_${CLI_VERSION}_checksums.txt" --output "$TOOLS/downloads/cli-checksums.txt"
    EXPECTED_SHA="$(awk -v name="arduino-cli_${CLI_VERSION}_${PLATFORM}.tar.gz" '$2==name || $2=="*"name {print $1;exit}' "$TOOLS/downloads/cli-checksums.txt")"
    [[ "$EXPECTED_SHA" =~ ^[0-9a-f]{64}$ ]] || { echo "Keine passende Prüfsumme gefunden" >&2; exit 1; }
    printf '%s  %s\n' "$EXPECTED_SHA" "$archive" | sha256sum --check -
  fi
  tar -xzf "$archive" -C "$TOOLS/bin" arduino-cli
fi
python3 - "$TOOLS" <<'PY'
import os,sys,json
from pathlib import Path
p=Path(sys.argv[1])
cfg={"board_manager":{"additional_urls":["https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json"]},"directories":{"data":str(p/"data"),"downloads":str(p/"downloads"),"user":str(p/"user")}}
proxy=os.environ.get("HTTPS_PROXY") or os.environ.get("https_proxy")
if proxy: cfg["network"]={"proxy":proxy}
(p/"config.yaml").write_text(json.dumps(cfg,indent=2))
PY
ARGS=(--config-file "$TOOLS/config.yaml")
if [[ ! -d "$TOOLS/data/packages/rp2040/hardware/rp2040/$CORE_VERSION" ]]; then
  "$CLI" "${ARGS[@]}" core update-index
  "$CLI" "${ARGS[@]}" core install "rp2040:rp2040@$CORE_VERSION"
fi
CORE="$TOOLS/data/packages/rp2040/hardware/rp2040/$CORE_VERSION"
python3 "$ROOT/patch_core.py" "$CORE" ab
python3 "$ROOT/generate_web.py"
"$CLI" "${ARGS[@]}" compile --fqbn "$BOARD" --build-property build.flash_length=2084864 --build-property upload.maximum_size=2084864 --build-property 'compiler.c.elf.extra_flags=-Wl,--wrap=btstack_tlv_flash_bank_init_instance,--wrap=pico_flash_bank_instance' --build-path "$ROOT/build" --output-dir "$ROOT/build/out" --jobs "${JOBS:-4}" "$ROOT/OpenAlphaReader"
NM="$(find "$TOOLS/data/packages/rp2040/tools/pqt-gcc" -name arm-none-eabi-nm -type f -print -quit)"
[[ -x "$NM" ]] || { echo "arm-none-eabi-nm fehlt" >&2; exit 1; }
"$NM" --defined-only "$ROOT/build/OpenAlphaReader.ino.elf" > "$ROOT/build/symbols.txt"
for sym in __wrap_btstack_tlv_flash_bank_init_instance __wrap_pico_flash_bank_instance btstack_tlv_none_init_instance oar_sntp_set_time dhcp_set_ntp_servers __wrap_dhcp_set_ntp_servers; do
  grep -Eq "[[:space:]]$sym$" "$ROOT/build/symbols.txt" || { echo "Missing required symbol: $sym" >&2; exit 1; }
done
if grep -Eq '[[:space:]](btstack_tlv_flash_bank_init_instance|pico_flash_bank_instance|.*pico_flash_bank_(write|erase|read).*)$' "$ROOT/build/symbols.txt"; then
  echo "Unexpected persistent Bluetooth flash backend" >&2; exit 1
fi
echo "Verified: Bluetooth TLV-none, no persistent flash backend; DHCP/SNTP hooks linked."
OBJDUMP="${NM%/*}/arm-none-eabi-objdump"
python3 "$ROOT/verify_stability.py" "$NM" "$OBJDUMP" "$ROOT/build/OpenAlphaReader.ino.elf"
PICOTOOL="$(find "$TOOLS/data/packages/rp2040/tools/pqt-picotool" -name picotool -type f -print -quit)"
[[ -x "$PICOTOOL" ]] || { echo "picotool fehlt" >&2; exit 1; }
python3 "$ROOT/seal_firmware.py" "$PICOTOOL" "$ROOT/build/out/OpenAlphaReader.ino.bin" "$OUT" | tee "$OUT/ImageVerification.txt" > "$ROOT/build/image-verification.txt"
cp "$ROOT/build/OpenAlphaReader.ino.elf" "$OUT/OpenAlphaReader.elf"
cp "$ROOT/build/OpenAlphaReader.ino.map" "$OUT/OpenAlphaReader.map"
(cd "$OUT"; sha256sum OpenAlphaReader.uf2 OpenAlphaReader.bin PartitionTable.uf2 OpenAlphaReader.elf OpenAlphaReader.map > SHA256SUMS)
echo
echo "Fertig: $OUT/PartitionTable.uf2 (nur Erstinstallation), $OUT/OpenAlphaReader.uf2 (USB oder Webupdate), $OUT/OpenAlphaReader.bin (alternativ Webupdate)"
