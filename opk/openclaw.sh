#!/bin/sh
# OpenClaw+ — RetroFW 2.4+ (RS-97 Plus), Native SDL 2.30.11 + Vivante GC200

export HOME="${HOME:-/home/retrofw}"
export SDL_NOMOUSE=1
export MALLOC_ARENA_MAX=1
if [ -d "/media/RETROFW/lib" ]; then
  export LD_LIBRARY_PATH="/media/RETROFW/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
ulimit -s unlimited 2>/dev/null || ulimit -s 8192 2>/dev/null || true

SCRIPT="$0"
case "$SCRIPT" in
  /*) ;;
  *) SCRIPT="$PWD/$SCRIPT" ;;
esac
HERE="$(cd "$(dirname "$SCRIPT")" 2>/dev/null && pwd)"

# Pick first writable persistent data directory (FAT32-safe: no symlinks!)
DATA=""
for d in "${OPENCLAW_DATA:-}" "/media/RETROFW/.openclaw" "$HOME/.config/openclaw" "/tmp/openclaw"; do
  [ -z "$d" ] && continue
  if mkdir -p "$d" 2>/dev/null && touch "$d/.rw_test" 2>/dev/null; then
    rm -f "$d/.rw_test" 2>/dev/null || true
    DATA="$d"
    break
  fi
done
[ -z "$DATA" ] && DATA="/tmp"

# Find folder containing CLAW.REZ
ASSETS_DIR=""
for d in "$HERE" "$DATA" "/media/RETROFW/roms/claw"; do
  if [ -e "$d/CLAW.REZ" ]; then
    ASSETS_DIR="$d/"
    break
  fi
done

LOG="$DATA/launch.log"
{
  echo "==== $(date) ===="
  echo "HERE=$HERE DATA=$DATA ASSETS_DIR=$ASSETS_DIR"
} > "$LOG"

if [ -z "$ASSETS_DIR" ]; then
  echo "FATAL: CLAW.REZ not found in $HERE or $DATA" >> "$LOG"
  cp "$LOG" /tmp/openclaw-launch.log 2>/dev/null || true
  exit 1
fi

# Copy tiny assets into writable $DATA (FAT32 does not support symlinks)
[ -f "$DATA/clacon.ttf" ] || cp -f "$HERE/clacon.ttf" "$DATA/clacon.ttf" 2>/dev/null || true
[ -f "$DATA/console02.tga" ] || cp -f "$HERE/console02.tga" "$DATA/console02.tga" 2>/dev/null || true
[ -f "$DATA/SAVES.XML" ] || cp -f "$HERE/SAVES.XML" "$DATA/SAVES.XML" 2>/dev/null || true
# Ensure OpenClaw's open-source ASSETS.ZIP sits alongside user-supplied CLAW.REZ
if [ "$ASSETS_DIR" != "$HERE/" ] && [ ! -f "${ASSETS_DIR}ASSETS.ZIP" ]; then
  cp -f "$HERE/ASSETS.ZIP" "${ASSETS_DIR}ASSETS.ZIP" 2>/dev/null || true
fi

if [ ! -s "$DATA/config.xml" ]; then
  cp -f "$HERE/config.xml" "$DATA/config.xml" 2>/dev/null || true
else
  # Keep 22050/1024 so AUX FM MIDI stays well under realtime (~40% AUX load) and matches Claw's 22.05 kHz WAV SFX
  sed 's|<Frequency>44100</Frequency>|<Frequency>22050</Frequency>|; s|<ChunkSize>2048</ChunkSize>|<ChunkSize>1024</ChunkSize>|' "$DATA/config.xml" > "$DATA/config.xml.tmp" 2>/dev/null \
    && mv -f "$DATA/config.xml.tmp" "$DATA/config.xml" 2>/dev/null || true
fi

# Point AssetsFolder to current OPK mount so CLAW.REZ & ASSETS.ZIP stream directly from SquashFS
sed "s|<AssetsFolder>.*</AssetsFolder>|<AssetsFolder>${ASSETS_DIR}</AssetsFolder>|" "$DATA/config.xml" > "$DATA/config.xml.tmp" 2>/dev/null \
  && mv -f "$DATA/config.xml.tmp" "$DATA/config.xml" 2>/dev/null || true

cd "$DATA" || cd "$HERE" || true

"$HERE/openclaw" "$@" >> "$LOG" 2>&1
rc=$?
echo "EXIT:$rc" >> "$LOG"
cp "$LOG" /tmp/openclaw-launch.log 2>/dev/null || true
exit $rc
