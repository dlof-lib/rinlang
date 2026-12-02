#!/usr/bin/env bash
# يبني bin/rinBBR (يحتاج g++ فقط، بلا مكتبات خارجية). الاستخدام: bash scripts/build_rinbbr.sh [CXX]
set -euo pipefail
cd "$(dirname "$0")/.."
CXX="${1:-${CXX:-g++}}"
mkdir -p bin
"$CXX" -std=c++17 -O2 -Wall -Wextra -pthread tools/rinbbr/rinbbr.cpp -o bin/rinBBR
echo "built bin/rinBBR"
