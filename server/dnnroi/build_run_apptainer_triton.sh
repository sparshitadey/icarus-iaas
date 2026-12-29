#!/bin/bash
# Build the Triton image from triton.def and start a local server.
# Run from the project directory (the one holding triton.def and models/),
# in a plain host shell, not inside the SL7 container.

set -e

PROJECT_DIR=$(pwd)
echo "Running in: $PROJECT_DIR"

# Keep the Apptainer cache and tmp in the project directory (home quota is small).
export APPTAINER_CACHEDIR=$PROJECT_DIR/.apptainer_cache
export APPTAINER_TMPDIR=$PROJECT_DIR/.apptainer_tmp
mkdir -p $APPTAINER_CACHEDIR
mkdir -p $APPTAINER_TMPDIR

echo "Building Triton image..."
APPTAINER_BIND="" \
SINGULARITY_BIND="" \
apptainer build triton.sif triton.def
echo "Build complete."

echo "Starting Triton..."
apptainer run --nv \
    -B $(pwd)/models:/models \
    triton.sif
