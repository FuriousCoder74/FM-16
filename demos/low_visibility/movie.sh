#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../../build"
c++ -std=c++20 -O2 -I../core -I. ../demos/low_visibility/movie.cpp libmachine.a -o lowvis/movie
name=LOWVIS
if [[ ${1:-} == combat ]]; then name=Combat; fi
mkdir -p lowvis/captures
lowvis/movie "$@" | ffmpeg -loglevel error -y -f rawvideo -pixel_format rgb565le -video_size 640x400 -framerate 30 -i - -pix_fmt yuv420p -c:v libx264 -preset fast -crf 12 lowvis/scanout.mp4
ffmpeg -loglevel error -y -i lowvis/scanout.mp4 -f s16le -ar 22050 -ac 2 -i lowvis/movie.s16 -c:v copy -c:a aac -b:a 128k -movflags +faststart "lowvis/captures/$name.mp4"
