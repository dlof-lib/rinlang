#!/bin/sh
# يبني dist/panda-rin_<ver>_<arch>.deb بواسطة Panda نفسه (panda selfpack)
set -e
cd "$(dirname "$0")/.."
[ -x build/panda ] || { echo "شغّل make أولاً"; exit 1; }
SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-$(date +%s)}" ./build/panda selfpack --out dist
