#!/usr/bin/env bash
# Downloads the ALGLIB source that the Windows build compiles in.
# Run from Git Bash or an MSYS2 shell. The URL and checksum match
# .github/workflows/build.yml; keep both places in sync.
set -euo pipefail

ALGLIB_URL="http://archive.ubuntu.com/ubuntu/pool/universe/a/alglib/alglib_4.0.0.orig.tar.gz"
ALGLIB_SHA512="a17f5be32c219614e7914c7a8d5ab9c59382e5255c80050a0829c5f173097d47fd90380a1c2ce35d16984e87332a8353968c4acc608c6721378a44b116aa1c0e"

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/third_party/alglib"

if [ -d "$DEST/src" ]; then
    echo "ALGLIB already present in $DEST"
    exit 0
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

curl -fsSL -o "$TMP/alglib.tar.gz" "$ALGLIB_URL"
echo "$ALGLIB_SHA512  $TMP/alglib.tar.gz" | sha512sum -c -
mkdir -p "$DEST"
tar xzf "$TMP/alglib.tar.gz" -C "$DEST" --strip-components=1
echo "ALGLIB extracted to $DEST"
