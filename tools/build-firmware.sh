#!/usr/bin/env bash
# Build the LilyGO T-Display-S3 firmware and export an offset-0 flash image.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
sketch="$root/firmware/JcorpNomadProject"
image=LilygoT-Display-S3.bin
storage_flags=
if [[ ${1:-} == --spi ]]; then
  image=LilygoT-Display-S3-SPI.bin
  storage_flags=-DNOMAD_STORAGE_SPI=1
  shift
fi
if [[ $# -gt 1 || ${1:-} == -* ]]; then
  echo "Usage: $0 [--spi] [output-directory]" >&2
  exit 2
fi
output=${1:-"$root/build"}
cli=${ARDUINO_CLI:-arduino-cli}
board=esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB

mkdir -p "$output"
"$cli" compile --fqbn "$board" --output-dir "$output" \
  --build-property "compiler.cpp.extra_flags=-DLV_CONF_INCLUDE_SIMPLE -I\"$sketch\" $storage_flags" \
  --build-property "compiler.c.extra_flags=-DLV_CONF_INCLUDE_SIMPLE -I\"$sketch\"" \
  "$sketch"

# The Arduino core pads its merged image to 16 MB. Keep only through the actual app.
app_size=$(wc -c < "$output/JcorpNomadProject.ino.bin")
head -c "$((0x10000 + app_size))" "$output/JcorpNomadProject.ino.merged.bin" > "$output/$image"
