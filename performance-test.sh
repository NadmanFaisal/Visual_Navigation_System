#!/bin/bash
set -e

echo "🚀 Starting full performance test pipeline..."

ROOT=$(pwd)
RECORDINGS_DIR="$ROOT/recordings"
ODVD_PATH="rec2csv-png/src/opendlv-message-standard-1.0.odvd"

PNG_ROOT="$ROOT/offline-evaluation/input/png"
CSV_ROOT="$ROOT/offline-evaluation/input/csv"
STEERING_OUT="$ROOT/offline-evaluation/output/steering"
PLOTS_DIR="$ROOT/offline-evaluation/output/plots"
PREVIOUS_RESULTS_DIR="$ROOT/offline-evaluation/previous-results/steering"

mkdir -p "$PNG_ROOT" "$CSV_ROOT" "$STEERING_OUT" "$PLOTS_DIR" "$PREVIOUS_RESULTS_DIR"

# --- Fetch previous steering outputs from latest job artifacts via GitLab API ---
echo "📦 Fetching previous job artifacts..."
curl --silent --header "PRIVATE-TOKEN: $ACCESS_TOKEN" \
  "$CI_API_V4_URL/projects/$CI_PROJECT_ID/jobs?scope[]=success&per_page=50" > jobs.json

PREV_JOB_ID=$(jq \
  --arg curr_id "$CI_JOB_ID" \
  '.[] | select(.name == "performance-test" and (.id | tostring) != $curr_id) | .id' jobs.json | head -n1)

if [ -n "$PREV_JOB_ID" ]; then
  echo "✅ Found previous job ID: $PREV_JOB_ID"
  curl --silent --header "JOB-TOKEN: $CI_JOB_TOKEN" \
    "$CI_API_V4_URL/projects/$CI_PROJECT_ID/jobs/$PREV_JOB_ID/artifacts" \
    --output prev_artifacts.zip

  unzip -q prev_artifacts.zip -d prev_artifacts || true
  cp prev_artifacts/offline-evaluation/output/steering/*.csv "$PREVIOUS_RESULTS_DIR/" || echo "⚠️ No previous steering files found."
else
  echo "⚠️ No previous successful performance-test job artifacts found."
fi

rm -f jobs.json || true

# --- Compile C++ evaluator ---
echo "🛠️ Compiling offline-evaluation..."
g++ -std=c++17 -o offline-evaluation/offline-evaluation offline-evaluation/offline-evaluation.cpp $(pkg-config --cflags --libs opencv4)
chmod +x offline-evaluation/offline-evaluation

# --- Convert recordings to PNG + CSV ---
# LOOP_LIMIT=1
for REC_FILE in "$RECORDINGS_DIR"/*.rec; do
  # if [ $LOOP_LIMIT -le 0 ]; then break; fi
  BASENAME=$(basename "$REC_FILE" .rec)
  echo "🎞️ Processing $BASENAME"

  DEST_PNG="$PNG_ROOT/$BASENAME"
  DEST_CSV="$CSV_ROOT/$BASENAME"
  mkdir -p "$DEST_PNG" "$DEST_CSV"

  rm -f "$ROOT"/rec2csv-png/*.csv
  rec2csv-png --rec="recordings/$BASENAME.rec" --odvd="$ODVD_PATH"

  if [ -d "$ROOT/rec2csv-png/opendlv.proxy.ImageReading-0" ]; then
    mv "$ROOT"/rec2csv-png/opendlv.proxy.ImageReading-0/*.png "$DEST_PNG/" || true
    rmdir "$ROOT/rec2csv-png/opendlv.proxy.ImageReading-0" || true
  fi

  mv "$ROOT"/offline-evaluation/input/csv/*.csv "$DEST_CSV/" || true
  # LOOP_LIMIT=$((LOOP_LIMIT - 1))
done

# --- Offline Evaluation ---
echo "🧠 Running offline evaluation..."
for rec_folder in "$PNG_ROOT"/*/; do
  BASENAME=$(basename "$rec_folder")
  DEST_CSV_FOLDER="$CSV_ROOT/$BASENAME"
  RAW_GT_CSV="$DEST_CSV_FOLDER/opendlv.proxy.GroundSteeringRequest-0.csv"
  EXPANDED_CSV="$DEST_CSV_FOLDER/_expanded.csv"
  FILTERED_CSV="$DEST_CSV_FOLDER/ground_filtered.csv"

  if [ ! -f "$RAW_GT_CSV" ]; then
    echo "⚠️ No ground truth for $BASENAME, skipping..."
    continue
  fi

  echo "📊 Filtering ground truth for $BASENAME"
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

  echo "📈 Plotting comparison for $BASENAME"
  PREV_CSV="$PREVIOUS_RESULTS_DIR/${BASENAME}_steering.csv"

  if [ -f "$PREV_CSV" ]; then
    python3 offline-evaluation/compare_and_plot.py "$OUTPUT_CSV" "$FILTERED_CSV" "$PLOTS_DIR/${BASENAME}_plot.png" "$PREV_CSV"
  else
    echo "📉 No previous CSV, plotting only current."
    python3 offline-evaluation/compare_and_plot.py "$OUTPUT_CSV" "$FILTERED_CSV" "$PLOTS_DIR/${BASENAME}_plot.png"
  fi
done

# --- Save tested file names ---
ls recordings/*.rec | xargs -n1 basename > offline-evaluation/output/rec_files_tested.txt

echo -e "\n✅ All done. Results saved in:"
echo "  PNGs     => $PNG_ROOT/<recording>"
echo "  CSVs     => $CSV_ROOT/<recording>"
echo "  Steering => $STEERING_OUT"
echo "  Plots    => $PLOTS_DIR"