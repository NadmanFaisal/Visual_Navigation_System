#!/bin/bash
set -e

echo "Starting full performance test pipeline..."

ROOT=$(pwd)
RECORDINGS_DIR="$ROOT/recordings"
ODVD_PATH="rec2csv-png/src/opendlv-message-standard-1.0.odvd"
DOCKER_IMAGE="rec2csv-png:local"

PNG_ROOT="$ROOT/offline-evaluation/input/png"
CSV_ROOT="$ROOT/offline-evaluation/input/csv"
STEERING_OUT="$ROOT/offline-evaluation/output/steering"
PLOTS_DIR="$ROOT/offline-evaluation/output/plots"

mkdir -p "$PNG_ROOT" "$CSV_ROOT" "$STEERING_OUT" "$PLOTS_DIR"

echo "Compiling offline-evaluation from source..."
g++ -std=c++17 -o offline-evaluation/offline-evaluation offline-evaluation/offline-evaluation.cpp $(pkg-config --cflags --libs opencv4)
chmod +x offline-evaluation/offline-evaluation

LOOP_LIMIT=1

# --- Step 1: Convert recordings to PNG + CSV ---
# for testing purposes, we limit the loop to 1 iteration
for REC_FILE in "$RECORDINGS_DIR"/*.rec; do
  # if [ $LOOP_LIMIT -le 0 ]; then
  #   echo "Loop limit reached, stopping further processing."
  #   break
  # fi
  BASENAME=$(basename "$REC_FILE" .rec)
  echo "Processing $BASENAME"

  DEST_PNG_FOLDER="$PNG_ROOT/$BASENAME"
  DEST_CSV_FOLDER="$CSV_ROOT/$BASENAME"
  mkdir -p "$DEST_PNG_FOLDER" "$DEST_CSV_FOLDER"

  # Clean previous CSVs to avoid cross-contamination
  rm -f "$ROOT"/rec2csv-png/*.csv

  rec2csv-png --rec="recordings/$BASENAME.rec" --odvd="$ODVD_PATH"

  # Move PNGs (if any)
  if [ -d "$ROOT/rec2csv-png/opendlv.proxy.ImageReading-0" ]; then
    mv "$ROOT"/rec2csv-png/opendlv.proxy.ImageReading-0/*.png "$DEST_PNG_FOLDER/" || true
    rmdir "$ROOT/rec2csv-png/opendlv.proxy.ImageReading-0" || true
  fi

  # Move all CSVs
  mv "$ROOT"/offline-evaluation/input/csv/*.csv "$DEST_CSV_FOLDER/" || true
  # LOOP_LIMIT=$((LOOP_LIMIT - 1))
done

# --- Step 2: Run offline evaluation ---
echo "Running offline evaluation..."

for rec_folder in "$PNG_ROOT"/*/; do
  BASENAME=$(basename "$rec_folder")
  DEST_CSV_FOLDER="$CSV_ROOT/$BASENAME"
  RAW_GT_CSV="$DEST_CSV_FOLDER/opendlv.proxy.GroundSteeringRequest-0.csv"
  EXPANDED_CSV="$DEST_CSV_FOLDER/_expanded.csv"
  FILTERED_CSV="$DEST_CSV_FOLDER/ground_filtered.csv"

  if [ ! -f "$RAW_GT_CSV" ]; then
    echo "GroundSteeringRequest not found for $BASENAME, skipping..."
    continue
  fi

  echo "Filtering ground truth for $BASENAME"

  MIN_TS=$(ls "$rec_folder" | sed 's/.png//' | sort | head -n1)
  MAX_TS=$(ls "$rec_folder" | sed 's/.png//' | sort | tail -n1)

  tail -n +2 "$RAW_GT_CSV" | while read -r line; do
    ts_sec=$(echo "$line" | cut -d ';' -f5)
    ts_usec=$(echo "$line" | cut -d ';' -f6)
    full_ts=$((ts_sec * 1000000 + ts_usec))
    echo "$full_ts;$line"
  done > "$EXPANDED_CSV"

  echo "sent.seconds;sent.microseconds;received.seconds;received.microseconds;sampleTimeStamp.seconds;sampleTimeStamp.microseconds;groundSteering;" > "$FILTERED_CSV"
  awk -F';' -v min="$MIN_TS" -v max="$MAX_TS" '{
    if ($1 >= min && $1 <= max) {
      sub("^[0-9]+;","", $0); print $0
    }
  }' "$EXPANDED_CSV" >> "$FILTERED_CSV"

  rm "$EXPANDED_CSV"

  OUTPUT_CSV="$STEERING_OUT/${BASENAME}_steering.csv"

  "$ROOT"/offline-evaluation/offline-evaluation "$rec_folder" "$FILTERED_CSV" "$OUTPUT_CSV"

  echo "Plotting comparison for $BASENAME"
  PREV_CSV="$ROOT/offline-evaluation/previous-results/steering/${BASENAME}_steering.csv"

  if [ -f "$PREV_CSV" ]; then
    python3 offline-evaluation/compare_and_plot.py "$OUTPUT_CSV" "$FILTERED_CSV" "$PLOTS_DIR/${BASENAME}_plot.png" "$PREV_CSV"
  else
    echo "No previous steering file found, plotting current only."
    python3 offline-evaluation/compare_and_plot.py "$OUTPUT_CSV" "$FILTERED_CSV" "$PLOTS_DIR/${BASENAME}_plot.png"
  fi
    
done

echo "Backing up current results as previous for next run..."
rm -rf "$ROOT/offline-evaluation/previous-results/steering"
mkdir -p "$ROOT/offline-evaluation/previous-results/steering"
cp "$STEERING_OUT"/*.csv "$ROOT/offline-evaluation/previous-results/steering/"
ls recordings/*.rec | xargs -n1 basename > offline-evaluation/output/rec_files_tested.txt

echo -e "\nAll done. Results saved in:"
echo "  PNGs     => $PNG_ROOT/<recording>"
echo "  CSVs     => $CSV_ROOT/<recording>"
echo "  Steering => $STEERING_OUT"