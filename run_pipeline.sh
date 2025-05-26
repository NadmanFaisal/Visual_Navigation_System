#!/bin/bash
set -e

WIDTH=640
HEIGHT=480
CID=253
SHM_NAME=img

mkdir -p /results

for RECFILE in /recordings/*.rec; do
  [ -e "$RECFILE" ] || continue
  BASE=$(basename "${RECFILE%.rec}")
  OUTCSV="/results/${BASE}.csv"

  echo "Processing $RECFILE ..."
  echo "  Output CSV: $OUTCSV"

  rm -f /tmp/img

  timeout 15s cluon-replay --cid=$CID "$RECFILE" &
  REPLAY_PID=$!

  /usr/local/bin/opendlv-video-h264-decoder --cid=$CID --name=$SHM_NAME --width=$WIDTH --height=$HEIGHT --file="$RECFILE" &
  DECODER_PID=$!

  # Wait up to 20s for shared memory file to appear and be non-empty
  for i in $(seq 1 10); do
    if [ -s /tmp/img ]; then break; fi
    echo "Waiting for shared memory... ($i)"
    sleep 2
  done

  if [ ! -s /tmp/img ]; then
    echo "ERROR: Shared memory segment /tmp/img not created!" >&2
    kill $REPLAY_PID || true
    kill $DECODER_PID || true
    exit 1
  fi

  /usr/bin/template-opencv --cid=$CID --name=$SHM_NAME --width=$WIDTH --height=$HEIGHT --verbose --csv-out="$OUTCSV"

  kill $REPLAY_PID || true
  kill $DECODER_PID || true

  echo "Done processing $RECFILE!"
  sleep 1  # (optional: helps with resource cleanup)
done

echo "All done!"