#!/bin/bash

# Exit immediately if a command exits with a non-zero status
set -e

IMAGE_URI="gcr.io/bayareabeavers/bayareabeavers"

echo "1. Pulling current :latest image..."
docker pull "$IMAGE_URI:latest"

echo "2. Tagging image as :release..."
docker tag "$IMAGE_URI:latest" "$IMAGE_URI:release"

echo "3. Pushing :release image to Artifact Registry..."
docker push "$IMAGE_URI:release"

echo "Done! The :latest image has been promoted to :release."
