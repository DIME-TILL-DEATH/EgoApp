#!/usr/bin/env bash
# Portable regression tests for deploy_mac/check_bundle.sh.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CHECK_BUNDLE="$ROOT/deploy_mac/check_bundle.sh"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

cat > "$TMP/PlistBuddy" <<'MOCK'
#!/usr/bin/env bash
set -euo pipefail
plist="${@: -1}"
awk -F= '/^CFBundleIconFile=/{ print $2; found=1 } END { if (!found) exit 1 }' "$plist"
MOCK
chmod +x "$TMP/PlistBuddy"

make_bundle() {
    local app="$1"
    local icon_name="$2"
    local create_icon="$3"
    mkdir -p \
        "$app/Contents/Resources/qml/QtQuick/Controls/Basic" \
        "$app/Contents/Resources/qml/QtQuick/Controls/Fusion" \
        "$app/Contents/Resources/qml/QtQuick/Dialogs" \
        "$app/Contents/Resources/qml/QtQuick/Layouts" \
        "$app/Contents/Resources/qml/Qt/labs/platform" \
        "$app/Contents/MacOS"
    printf 'CFBundleIconFile=%s\n' "$icon_name" > "$app/Contents/Info.plist"
    if [ "$create_icon" = yes ]; then
        printf 'fake icns payload\n' > "$app/Contents/Resources/EgoGig-App.icns"
    fi
}

GOOD="$TMP/Good.app"
make_bundle "$GOOD" "EgoGig-App.icns" yes
PLISTBUDDY="$TMP/PlistBuddy" bash "$CHECK_BUNDLE" "$GOOD" >/dev/null

MISSING="$TMP/Missing.app"
make_bundle "$MISSING" "EgoGig-App.icns" no
if PLISTBUDDY="$TMP/PlistBuddy" bash "$CHECK_BUNDLE" "$MISSING" >/dev/null 2>&1; then
    echo "FAIL: check_bundle accepted an app without its icon resource" >&2
    exit 1
fi

MISMATCH="$TMP/Mismatch.app"
make_bundle "$MISMATCH" "EgoGIG-App.icns" yes
if PLISTBUDDY="$TMP/PlistBuddy" bash "$CHECK_BUNDLE" "$MISMATCH" >/dev/null 2>&1; then
    echo "FAIL: check_bundle accepted a mismatched CFBundleIconFile" >&2
    exit 1
fi

echo "test_check_bundle: OK"
