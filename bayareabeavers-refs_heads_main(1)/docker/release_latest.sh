#!/usr/bin/env bash
# release_latest.sh
# Marks the latest tested image with the release tag

# Bash safety
# -e : Stop the script if any command fails
# -u : Stop if you use a variable that hasn't been set
# -o pipefail : Fail the whole pipeline if any command in it fails
# IFS=$'\n\t' : Prevents issues when filenames or text contain spaces
set -euo pipefail
IFS=$'\n\t'

trap 'echo "[ERROR] Script failed at line $LINENO"; exit 1' ERR

echo "Pulling the latest image from Artifact Registry..."
docker pull gcr.io/bayareabeavers/bayareabeavers:latest

echo "Tagging image as :release..."
docker tag gcr.io/bayareabeavers/bayareabeavers:latest gcr.io/bayareabeavers/bayareabeavers:release

echo "Pushing the :release image..."
docker push gcr.io/bayareabeavers/bayareabeavers:release

echo "The release tag has been updated successfully."
