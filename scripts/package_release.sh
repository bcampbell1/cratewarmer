#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:-v0.2.0}"
BUILD_DIR="${2:-builds/release}"
ARTEFACTS="${BUILD_DIR}/CRATEWARMER_artefacts/Release"

OS_NAME="$(uname -s)"
if [[ "${OS_NAME}" == "Darwin" ]]; then
    STAGE_NAME="CRATEWARMER-${VERSION}-macOS-Universal"
    OUT_ZIP="${STAGE_NAME}.zip"
    rm -rf "release_pkg/${STAGE_NAME}" "${OUT_ZIP}"
    mkdir -p "release_pkg/${STAGE_NAME}"
    cp -R "${ARTEFACTS}/VST3/CRATEWARMER.vst3" "release_pkg/${STAGE_NAME}/"
    cp -R "${ARTEFACTS}/AU/CRATEWARMER.component" "release_pkg/${STAGE_NAME}/"
    ditto -c -k --sequesterRsrc --keepParent "release_pkg/${STAGE_NAME}" "${OUT_ZIP}"
    rm -rf release_pkg
    echo "Created ${OUT_ZIP}"
elif [[ "${OS_NAME}" == "Linux" ]]; then
    STAGE_NAME="CRATEWARMER-${VERSION}-Linux-x64"
    OUT_ZIP="${STAGE_NAME}.zip"
    rm -rf "release_pkg/${STAGE_NAME}" "${OUT_ZIP}"
    mkdir -p "release_pkg/${STAGE_NAME}"
    cp -R "${ARTEFACTS}/VST3/CRATEWARMER.vst3" "release_pkg/${STAGE_NAME}/"
    cp -R "${ARTEFACTS}/LV2/CRATEWARMER.lv2" "release_pkg/${STAGE_NAME}/"
    cp "${ARTEFACTS}/Standalone/CRATEWARMER" "release_pkg/${STAGE_NAME}/"
    (cd release_pkg && zip -r "../${OUT_ZIP}" "${STAGE_NAME}")
    rm -rf release_pkg
    echo "Created ${OUT_ZIP}"
else
    echo "Unsupported OS for bash packaging script: ${OS_NAME}. Use GitHub Actions or Compress-Archive on Windows." >&2
    exit 1
fi
