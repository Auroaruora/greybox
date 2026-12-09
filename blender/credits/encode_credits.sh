#!/bin/sh
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
OUT="$REPO/captures/credits"
AUDIO="$REPO/assets/audio"
MUSIC_LENGTH=134.9
LAMP_MS=400
CHIME_MS=8000
CHIME_LENGTH=7

if [ "$1" = "preview" ]; then
    FRAMES="$OUT/frames_preview"
    NAME="credits_preview.mp4"
else
    FRAMES="$OUT/frames"
    NAME="credits.mp4"
fi

BACK_COUNT=$(ls "$FRAMES" | grep -c png)
TEXT_COUNT=$(ls "$OUT/text" | grep -c png)
if [ "$BACK_COUNT" != "$TEXT_COUNT" ]; then
    echo "frame count mismatch: $BACK_COUNT background, $TEXT_COUNT text" >&2
    exit 1
fi

read_config() {
    python3 -c "import json; print(json.load(open('$HERE/credits.json'))['$1'])"
}
END=$(read_config end)
FADE_IN=$(read_config fadeIn)
FADE_OUT=$(read_config fadeOut)

MUSIC_START=$(echo "$MUSIC_LENGTH - $END" | bc)
MUSIC_FADE=$(echo "$END - 2.5" | bc)
FADE_OUT_LENGTH=$(echo "0$END - $FADE_OUT" | bc | sed "s|^\.|0.|")
CHIME_FADE=$(echo "$CHIME_LENGTH - 3" | bc)

ffmpeg -y -framerate 24 -i "$FRAMES/%04d.png" \
    -framerate 24 -i "$OUT/text/%04d.png" \
    -ss "$MUSIC_START" -t "$END" -i "$AUDIO/music/hillTheme.mp3" \
    -i "$AUDIO/room/lampOn.wav" \
    -i "$AUDIO/hill/windChime.wav" \
    -filter_complex "\
[0:v]scale=1920:1080:flags=bicubic[back];\
[back][1:v]overlay=format=auto,fade=t=in:d=$FADE_IN,fade=t=out:st=$FADE_OUT:d=$FADE_OUT_LENGTH,format=yuv420p[video];\
[2:a]afade=t=in:d=1.5,afade=t=out:st=$MUSIC_FADE:d=2.5,volume=0.9[music];\
[3:a]adelay=$LAMP_MS|$LAMP_MS,volume=0.8[lamp];\
[4:a]atrim=0:$CHIME_LENGTH,afade=t=in:d=2,afade=t=out:st=$CHIME_FADE:d=3,adelay=$CHIME_MS|$CHIME_MS,volume=0.35[chime];\
[music][lamp][chime]amix=inputs=3:normalize=0:duration=first[mix]" \
    -map "[video]" -map "[mix]" -c:v libx264 -crf 16 -c:a aac -b:a 192k -t "$END" \
    "$OUT/$NAME"
