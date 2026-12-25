#!/bin/sh
# Run from a checkout with a release build of machine, furyos and fm16.
set -eu
cd "$(dirname "$0")/../.."
python3 demos/hostile_system/build.py
python3 sdk/furydisk.py check build/HostileSystem.f32
python3 sdk/furydisk.py check build/FurySpeak.f32
cd build
c++ -O2 -std=c++20 -I../core -I. ../sdk/furyspeak/check.cpp libmachine.a -o furyspeak/check
furyspeak/check
python3 ../sdk/furyspeak/check.py
c++ -O2 -std=c++20 -I../core -I. ../demos/hostile_system/pilot.cpp libmachine.a -o hostile/pilot
# The full campaign traverses all five sectors while the short tests run.
hostile/pilot campaign >hostile/campaign.log &
campaign=$!
for scenario in music controls gate clear seed1 seed2 loss timeout; do
    echo "Hostile System / $scenario"
    hostile/pilot "$scenario" >"hostile/$scenario.log" || { tail "hostile/$scenario.log"; exit 1; }
    tail -5 "hostile/$scenario.log"
done
cmp ../demos/hostile_system/blackout.events hostile/clear.events
./fm16 furyos.bin 778800000 --disk HostileSystem.f32 \
    --replay ../demos/hostile_system/blackout.events --frame hostile/replay.ppm
cmp hostile/replay.ppm hostile/result.ppm
echo "Input trace and extraction frame matched."
wait "$campaign" || { tail hostile/campaign.log; exit 1; }
cmp ../demos/hostile_system/campaign.events hostile/campaign.events
tail -5 hostile/campaign.log
echo "Campaign cleared."
