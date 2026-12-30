#!/bin/sh
# From a release build, run the stock emulator on private, in-memory media.
set -eu
cd "$(dirname "$0")/../.."
python3 demos/low_visibility/build.py
python3 sdk/furydisk.py check build/LOWVIS.f32
python3 demos/low_visibility/checks.py
cd build
c++ -std=c++20 -O2 -I../core -I. ../demos/low_visibility/pilot.cpp libmachine.a -o lowvis/pilot
if [ "$#" -gt 0 ]; then
    exec lowvis/pilot "$@"
fi
for scenario in bench walls dense audio printer instruments combat services campaign; do
    set --
    if [ "$scenario" != campaign ]; then
        set -- "$scenario"
    fi
    echo "Booting LOWVIS for $scenario"
    lowvis/pilot "$@" >"lowvis/$scenario.txt" || { tail -10 "lowvis/$scenario.txt"; exit 1; }
    tail -9 "lowvis/$scenario.txt"
done
python3 ../demos/low_visibility/checks.py --export
