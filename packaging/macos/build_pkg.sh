#!/usr/bin/env bash
# SubForge macOS Universal .pkg installer builder (bash 3.2 compatible)
set -euo pipefail

VERSION="${1:-0.1.0}"
PKG_VERSION="${VERSION%%-*}"
BUILD_DIR="${2:-build}"
OUT_DIR="${3:-dist}"
PRODUCT_NAME="SubForge"
BUNDLE_ID="com.subforgeaudio.subforge"

ARTEFACTS="${BUILD_DIR}/${PRODUCT_NAME}_artefacts/Release"
WORK_DIR="$(mktemp -d)"
trap 'rm -rf "${WORK_DIR}"' EXIT
mkdir -p "${OUT_DIR}"

sign_binary() {
  local target="$1"
  if [[ -n "${APPLE_APP_CERT:-}" ]]; then
    echo "Signing ${target}..."
    if [[ -n "${APPLE_KEYCHAIN:-}" ]]; then
      codesign --force --deep --options runtime --timestamp --keychain "${APPLE_KEYCHAIN}" --sign "${APPLE_APP_CERT}" "${target}"
    else
      codesign --force --deep --options runtime --timestamp --sign "${APPLE_APP_CERT}" "${target}"
    fi
  fi
}

AU_ROOT="${WORK_DIR}/au_root"
VST3_ROOT="${WORK_DIR}/vst3_root"
APP_ROOT="${WORK_DIR}/app_root"
PRESETS_ROOT="${WORK_DIR}/presets_root"

mkdir -p "${AU_ROOT}/Library/Audio/Plug-Ins/Components"
mkdir -p "${VST3_ROOT}/Library/Audio/Plug-Ins/VST3"
mkdir -p "${APP_ROOT}/Applications"
mkdir -p "${PRESETS_ROOT}/Library/Application Support/SubForgeAudio/${PRODUCT_NAME}/Presets"

cp -R "${ARTEFACTS}/AU/${PRODUCT_NAME}.component" "${AU_ROOT}/Library/Audio/Plug-Ins/Components/"
cp -R "${ARTEFACTS}/VST3/${PRODUCT_NAME}.vst3" "${VST3_ROOT}/Library/Audio/Plug-Ins/VST3/"
cp -R "${ARTEFACTS}/Standalone/${PRODUCT_NAME}.app" "${APP_ROOT}/Applications/"
if [[ -d "presets" ]]; then
  cp -R presets/. "${PRESETS_ROOT}/Library/Application Support/SubForgeAudio/${PRODUCT_NAME}/Presets/"
fi

mkdir -p "${APP_ROOT}/Applications/${PRODUCT_NAME}.app/Contents/Resources"
for doc in THIRD_PARTY_NOTICES.md CHANGELOG.md; do
  if [[ -f "${doc}" ]]; then
    cp "${doc}" "${APP_ROOT}/Applications/${PRODUCT_NAME}.app/Contents/Resources/"
  fi
done

sign_binary "${AU_ROOT}/Library/Audio/Plug-Ins/Components/${PRODUCT_NAME}.component"
sign_binary "${VST3_ROOT}/Library/Audio/Plug-Ins/VST3/${PRODUCT_NAME}.vst3"
sign_binary "${APP_ROOT}/Applications/${PRODUCT_NAME}.app"

pkgbuild --root "${AU_ROOT}" --identifier "${BUNDLE_ID}.au" --version "${PKG_VERSION}" --install-location "/" "${WORK_DIR}/au.pkg"
pkgbuild --root "${VST3_ROOT}" --identifier "${BUNDLE_ID}.vst3" --version "${PKG_VERSION}" --install-location "/" "${WORK_DIR}/vst3.pkg"
pkgbuild --root "${APP_ROOT}" --identifier "${BUNDLE_ID}.standalone" --version "${PKG_VERSION}" --install-location "/" "${WORK_DIR}/standalone.pkg"
pkgbuild --root "${PRESETS_ROOT}" --identifier "${BUNDLE_ID}.presets" --version "${PKG_VERSION}" --install-location "/" "${WORK_DIR}/presets.pkg"

cat > "${WORK_DIR}/Distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>${PRODUCT_NAME} ${VERSION}</title>
  <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <choices-outline>
    <line choice="au"/>
    <line choice="vst3"/>
    <line choice="standalone"/>
    <line choice="presets"/>
  </choices-outline>
  <choice id="au" title="Audio Unit (AU v2 — Logic Pro)" selected="true"><pkg-ref id="${BUNDLE_ID}.au"/></choice>
  <choice id="vst3" title="VST3 Plug-in" selected="true"><pkg-ref id="${BUNDLE_ID}.vst3"/></choice>
  <choice id="standalone" title="Standalone Application" selected="true"><pkg-ref id="${BUNDLE_ID}.standalone"/></choice>
  <choice id="presets" title="Genre Preset Library (.sfpreset)" selected="true"><pkg-ref id="${BUNDLE_ID}.presets"/></choice>
  <pkg-ref id="${BUNDLE_ID}.au" version="${PKG_VERSION}">au.pkg</pkg-ref>
  <pkg-ref id="${BUNDLE_ID}.vst3" version="${PKG_VERSION}">vst3.pkg</pkg-ref>
  <pkg-ref id="${BUNDLE_ID}.standalone" version="${PKG_VERSION}">standalone.pkg</pkg-ref>
  <pkg-ref id="${BUNDLE_ID}.presets" version="${PKG_VERSION}">presets.pkg</pkg-ref>
</installer-gui-script>
EOF

UNSIGNED_PKG="${WORK_DIR}/${PRODUCT_NAME}-${VERSION}-macOS-unsigned.pkg"
FINAL_PKG="${OUT_DIR}/${PRODUCT_NAME}-${VERSION}-macOS.pkg"

productbuild --distribution "${WORK_DIR}/Distribution.xml" --package-path "${WORK_DIR}" "${UNSIGNED_PKG}"

if [[ -n "${APPLE_INSTALLER_CERT:-}" ]]; then
  if [[ -n "${APPLE_KEYCHAIN:-}" ]]; then
    productsign --timestamp --keychain "${APPLE_KEYCHAIN}" --sign "${APPLE_INSTALLER_CERT}" "${UNSIGNED_PKG}" "${FINAL_PKG}"
  else
    productsign --timestamp --sign "${APPLE_INSTALLER_CERT}" "${UNSIGNED_PKG}" "${FINAL_PKG}"
  fi
else
  cp "${UNSIGNED_PKG}" "${FINAL_PKG}"
fi

if [[ -n "${APPLE_NOTARY_KEY:-}" && -n "${APPLE_NOTARY_KEY_ID:-}" && -n "${APPLE_NOTARY_ISSUER:-}" ]]; then
  xcrun notarytool submit "${FINAL_PKG}" --key "${APPLE_NOTARY_KEY}" --key-id "${APPLE_NOTARY_KEY_ID}" --issuer "${APPLE_NOTARY_ISSUER}" --wait
  xcrun stapler staple "${FINAL_PKG}"
fi

echo "Built ${FINAL_PKG}"
