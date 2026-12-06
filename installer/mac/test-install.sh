#!/usr/bin/env bash
# Installs the pkg on the CI Mac (flagged as a browser download, like a real one) and checks everything landed,
# universal and without the quarantine flag.
set -euo pipefail
cd "$(dirname "$0")/../.."
PKG=$(cat build-installer/pkg-name.txt)
xattr -w com.apple.quarantine "0081;00000000;Safari;" "$PKG"
sudo installer -pkg "$PKG" -target / -verboseR
A="/Applications/Castle Danger Music Company"
fail=0
for b in /Library/Audio/Plug-Ins/VST3/Possessed.vst3 /Library/Audio/Plug-Ins/Components/Possessed.component; do
  [ -d "$b" ] || { echo "::error::$b missing"; fail=1; continue; }
  echo "$(basename "$b"): $(lipo -archs "$b/Contents/MacOS/Possessed")"
  if xattr -lr "$b" | grep -q quarantine; then echo "::error::$b still quarantined"; fail=1; fi
done
for g in "Possessed - controls.txt" "Possessed - third-party notices.txt"; do
  [ -f "$A/Guides/$g" ] || { echo "::error::$g missing"; fail=1; }
done
[ ! -e "$A/Possessed.app" ] || { echo "::error::the installer should not install Possessed.app"; fail=1; }
ls -la "$A/Guides"
exit $fail
