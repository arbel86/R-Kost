#!/bin/bash
# R-Kost — builds the macOS installer (.pkg) and a .zip from the built plug-ins.
# usage: installer/mac/make_pkg.sh <artefacts dir (…/RKost_artefacts/Release)> <version> <output dir>
# The .pkg installs:
#   R-Kost.vst3       -> /Library/Audio/Plug-Ins/VST3
#   R-Kost.component  -> /Library/Audio/Plug-Ins/Components   (Audio Unit: Logic, GarageBand, Ableton…)
#   R-Kost.app        -> /Applications                         (standalone)
set -euo pipefail
ART="$1"; VER="$2"
mkdir -p "$3"
OUT="$(cd "$3" && pwd)"          # absolute: the zip step below runs in another folder
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
mkdir -p "$WORK/vst3/Library/Audio/Plug-Ins/VST3" "$WORK/au/Library/Audio/Plug-Ins/Components" "$WORK/app/Applications" "$WORK/pkgs" "$WORK/res"
cp -R "$ART/VST3/R-Kost.vst3" "$WORK/vst3/Library/Audio/Plug-Ins/VST3/"
cp -R "$ART/AU/R-Kost.component" "$WORK/au/Library/Audio/Plug-Ins/Components/"
cp -R "$ART/Standalone/R-Kost.app" "$WORK/app/Applications/"

for part in vst3 au app; do
  # always install to the fixed location (don't "relocate" to an older copy somewhere else)
  pkgbuild --analyze --root "$WORK/$part" "$WORK/$part.plist"
  n=$(/usr/libexec/PlistBuddy -c "Print" "$WORK/$part.plist" | grep -c "RootRelativeBundlePath" || true)
  for ((i=0; i<n; i++)); do
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/$part.plist" 2>/dev/null \
      || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/$part.plist"
  done
  pkgbuild --root "$WORK/$part" --component-plist "$WORK/$part.plist" \
           --identifier "com.rbell.rkost.$part" --version "$VER" --install-location / "$WORK/pkgs/rkost-$part.pkg"
done

cp "$HERE/welcome.html" "$WORK/res/welcome.html"
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>R-Kost $VER by R-Bell</title>
  <welcome file="welcome.html" mime-type="text/html"/>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_localSystem="true"/>
  <choices-outline>
    <line choice="vst3"/>
    <line choice="au"/>
    <line choice="app"/>
  </choices-outline>
  <choice id="vst3" title="VST3 plug-in" description="For Cubase, Ableton Live, Bitwig, FL Studio, Reaper…"><pkg-ref id="com.rbell.rkost.vst3"/></choice>
  <choice id="au" title="Audio Unit plug-in" description="For Logic Pro, GarageBand, Ableton Live…"><pkg-ref id="com.rbell.rkost.au"/></choice>
  <choice id="app" title="Standalone app" description="R-Kost.app in Applications"><pkg-ref id="com.rbell.rkost.app"/></choice>
  <pkg-ref id="com.rbell.rkost.vst3" version="$VER">rkost-vst3.pkg</pkg-ref>
  <pkg-ref id="com.rbell.rkost.au" version="$VER">rkost-au.pkg</pkg-ref>
  <pkg-ref id="com.rbell.rkost.app" version="$VER">rkost-app.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" --resources "$WORK/res" \
             "$OUT/R-Kost-$VER-Mac.pkg"

# plain zip too (for people who prefer to copy the plug-ins by hand)
ZIPDIR="$WORK/zip/R-Kost-$VER-Mac"
mkdir -p "$ZIPDIR"
cp -R "$ART/VST3/R-Kost.vst3" "$ART/AU/R-Kost.component" "$ART/Standalone/R-Kost.app" "$ZIPDIR/"
cp "$HERE/README_MAC.txt" "$ZIPDIR/"
(cd "$WORK/zip" && ditto -c -k --keepParent "R-Kost-$VER-Mac" "$OUT/R-Kost-$VER-Mac.zip")
ls -la "$OUT"
