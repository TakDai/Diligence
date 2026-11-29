#!/bin/sh
# Test du plugin OBS sans OBS (Linux). Usage : run-test.sh <dossier libobs des sources d'OBS>
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
g++ -std=c++17 -O1 -pthread -I"$1" -I"$HERE/../compat" "$HERE/../diligence-obs.cpp" "$HERE/fake-obs-test.cpp" -o /tmp/diligence-obs-test -lrt
/tmp/diligence-obs-test
