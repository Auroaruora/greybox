#!/bin/sh
set -e
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$REPO/captures/credits"
AUDIO="$REPO/assets/audio"
MUSIC_LENGTH=134.9

if [ "$1" = "short" ]; then
    FRAMES="$OUT/frames_short"
    NAME="credits_short.mp4"
    END=15
    LAMP_MS=400
    CHIME_MS=1800
    CHIME_LENGTH=6
else
    FRAMES="$OUT/frames"
    NAME="credits.mp4"
    END=27.5
    LAMP_MS=1200
    CHIME_MS=6000
    CHIME_LENGTH=10
fi

[ -n "$2" ] && FRAMES="$OUT/$2"
[ -n "$3" ] && NAME="$3"

MUSIC_START=$(echo "$MUSIC_LENGTH - $END" | bc)
MUSIC_FADE=$(echo "$END - 2.5" | bc)
CHIME_FADE=$(echo "$CHIME_LENGTH - 3" | bc)

ffmpeg -y -framerate 24 -i "$FRAMES/%04d.png" \
    -ss "$MUSIC_START" -t "$END" -i "$AUDIO/music/hillTheme.mp3" \
    -i "$AUDIO/room/lampOn.wav" \
    -i "$AUDIO/hill/windChime.wav" \
    -filter_complex "\
[1:a]afade=t=in:d=1.5,afade=t=out:st=$MUSIC_FADE:d=2.5,volume=0.9[music];\
[2:a]adelay=$LAMP_MS|$LAMP_MS,volume=0.8[lamp];\
[3:a]atrim=0:$CHIME_LENGTH,afade=t=in:d=2,afade=t=out:st=$CHIME_FADE:d=3,adelay=$CHIME_MS|$CHIME_MS,volume=0.35[chime];\
[music][lamp][chime]amix=inputs=3:normalize=0:duration=first[mix]" \
    -map 0:v -map "[mix]" -c:v libx264 -pix_fmt yuv420p -crf 16 -c:a aac -b:a 192k -t "$END" \
    "$OUT/$NAME"
