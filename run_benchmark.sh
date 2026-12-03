
set -euo pipefail
cd "$(dirname "$0")"

REPEATS="${1:-5}"
if [[ $# -gt 1 || ! "$REPEATS" =~ ^[1-9][0-9]*$ ]]; then
    echo "usage: $0 [positive repeat count]" >&2
    exit 1
fi
make

mkdir -p images
[ -f images/img_1mp.pgm ]  || ./gen_image 1024 1024 images/img_1mp.pgm  42
[ -f images/img_4mp.pgm ]  || ./gen_image 2048 2048 images/img_4mp.pgm  42
[ -f images/img_16mp.pgm ] || ./gen_image 4096 4096 images/img_16mp.pgm 42


rm -f results.csv

for img in images/img_1mp.pgm images/img_4mp.pgm images/img_16mp.pgm; do
    ./benchmark "$img" "$REPEATS"
done

echo "============================================================"
echo " All measurements finished."
echo "   results.csv          -> all numbers (open in Excel too)"
echo "   out_<filter>_<size>.pgm -> sample filtered images"
if command -v column >/dev/null 2>&1; then
    echo "------------------------------------------------------------"
    column -s, -t results.csv
fi
