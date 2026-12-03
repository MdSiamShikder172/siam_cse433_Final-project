
set -euo pipefail
cd "$(dirname "$0")"

REPEATS="${1:-5}"
if [[ $# -gt 1 || ! "$REPEATS" =~ ^[1-9][0-9]*$ ]]; then
    echo "usage: $0 [positive repeat count]" >&2
    exit 1
fi

IMG="demo.pgm"
SIZE_TAG="1024x1024"

echo "############################################################"
echo "# CSE433 - build + run OpenMP AND MPI"
echo "# repeats = $REPEATS"
echo "############################################################"


echo
echo ">>> [1/4] BUILD"
make
HAVE_MPI=0
if command -v mpicc >/dev/null 2>&1 && command -v mpirun >/dev/null 2>&1; then
    make mpi
    HAVE_MPI=1
else
    echo "    mpicc/mpirun not found -> MPI part will be SKIPPED."
fi


echo
echo ">>> [2/4] CREATE INPUT IMAGES"
mkdir -p images
[ -f images/img_1mp.pgm ]  || ./gen_image 1024 1024 images/img_1mp.pgm  42
[ -f images/img_4mp.pgm ]  || ./gen_image 2048 2048 images/img_4mp.pgm  42
[ -f images/img_16mp.pgm ] || ./gen_image 4096 4096 images/img_16mp.pgm 42
./gen_image 1024 1024 "$IMG" 42
echo "    INPUT IMAGES = img_1mp (1024x1024), img_4mp (2048x2048), img_16mp (4096x4096)"
echo "    MPI INPUT    = $IMG ($SIZE_TAG)"


rm -f results.csv results_mpi.csv
echo
echo ">>> [3/4] OPENMP RUN (3 image sizes -> 3 speedup panels)"
for img in images/img_1mp.pgm images/img_4mp.pgm images/img_16mp.pgm; do
    ./benchmark "$img" "$REPEATS"
done


echo
if [ "$HAVE_MPI" -eq 1 ]; then
    for np in 1 2 4 8; do
        mpirun -np "$np" ./benchmark_mpi "$IMG" "$REPEATS"
    done
else
    echo ">>> [4/4] MPI RUN SKIPPED (install with: brew install open-mpi)"
fi


echo
echo "============================================================"
echo " FINAL SUMMARY - everything at a glance"
echo "============================================================"
echo " INPUT IMAGES ........... img_1mp (1024x1024), img_4mp (2048x2048), img_16mp (4096x4096)"
echo " MPI INPUT IMAGE ........ $IMG ($SIZE_TAG)"
echo
echo " OUTPUT IMAGES - OpenMP/seq run (3 sizes each):"
for f in point_op box_blur sobel; do
    printf "   %-10s -> out_%s_1024x1024.pgm, out_%s_2048x2048.pgm, out_%s_4096x4096.pgm\n" \
        "$f" "$f" "$f" "$f"
done
echo " OUTPUT IMAGES - MPI run (written by ./benchmark_mpi):"
for f in point_op box_blur sobel; do
    printf "   %-10s .............. mpi_out_%s_%s.pgm\n" "$f" "$f" "$SIZE_TAG"
done
echo
echo " BENCHMARK RESULT FILES:"
echo "   results.csv ............ OPENMP (3 sizes; seq + 1/2/4/8 threads)"
echo "   results_mpi.csv ........ MPI    (1/2/4/8 ranks)"
echo " SPEEDUP GRAPH (3 panels): python3 tools/plot_results.py"
echo

if python3 -c "import PIL" >/dev/null 2>&1; then
    python3 tools/pgm2png.py \
        out_point_op_$SIZE_TAG.pgm out_box_blur_$SIZE_TAG.pgm out_sobel_$SIZE_TAG.pgm \
        >/dev/null
    if [ "$HAVE_MPI" -eq 1 ]; then
        python3 tools/pgm2png.py \
            mpi_out_point_op_$SIZE_TAG.pgm mpi_out_box_blur_$SIZE_TAG.pgm mpi_out_sobel_$SIZE_TAG.pgm \
            >/dev/null
        echo " PNG versions of all 6 outputs are ready to open."
    else
        echo " PNG versions of the 3 OpenMP outputs are ready to open."
    fi
fi
echo
echo " VIEW AN IMAGE (if PNGs were not made: python3 -m pip install pillow):"
for f in point_op box_blur sobel; do
    printf "   open out_%s_%s.png      (or mpi_out_%s_%s.png)\n" \
        "$f" "$SIZE_TAG" "$f" "$SIZE_TAG"
done
echo "============================================================"
