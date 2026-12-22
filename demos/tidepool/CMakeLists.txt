set(sdk ${PROJECT_SOURCE_DIR}/sdk)
set(image ${PROJECT_BINARY_DIR}/Tidepool.f32)
set(common ${sdk}/furyasm.py ${sdk}/outputs.py ${PROJECT_SOURCE_DIR}/spec/contract.py)
set(sources sunset.bmp boat.bmp foam.bmp glow.bmp sea.pal pluck.wav tide.mid)
configure_file(main.asm main.asm COPYONLY)
add_custom_command(OUTPUT ${sources}
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sources.py ${CMAKE_CURRENT_BINARY_DIR}
 DEPENDS sources.py VERBATIM)
foreach(name sunset boat foam glow)
 add_custom_command(OUTPUT ${name}.img
  COMMAND Python3::Interpreter ${sdk}/furyimg.py ${name}.bmp --palette sea.pal -o ${name}.img
  DEPENDS ${name}.bmp sea.pal ${sdk}/furyimg.py ${sdk}/prism.py ${common} VERBATIM)
endforeach()
# VRAM at offset zero holds the descriptors, then 24 bytes of commands and a 2048-byte mask.
math(EXPR sprite_offset "32 + 24 + 64 * 32")
add_custom_command(OUTPUT boat.art boat.sprite
 COMMAND Python3::Interpreter ${sdk}/furysprite.py boat.img --width 32 --size 32 32
 --offset ${sprite_offset} --priority 1 --position 88 116 --art boat.art --descriptors boat.sprite
 DEPENDS boat.img ${sdk}/furysprite.py ${sdk}/prism.py ${common} VERBATIM)
add_custom_command(OUTPUT foam.tiles waves.map
 COMMAND Python3::Interpreter ${sdk}/furytile.py foam.img --width 336 --dedup-flips --atlas foam.tiles --map waves.map
 DEPENDS foam.img ${sdk}/furytile.py ${sdk}/prism.py ${common} VERBATIM)
add_custom_command(OUTPUT glow.lut
 COMMAND Python3::Interpreter ${sdk}/furylut.py --operation alpha --palette sea.pal --key 0 -o glow.lut
 DEPENDS sea.pal ${sdk}/furylut.py ${sdk}/prism.py ${common} VERBATIM)
add_custom_command(OUTPUT pluck.pcm
 COMMAND Python3::Interpreter ${sdk}/furyaudio.py pluck.wav -o pluck.pcm
 DEPENDS pluck.wav ${sdk}/furyaudio.py ${common} VERBATIM)
add_custom_command(OUTPUT lead.patch
 COMMAND Python3::Interpreter ${sdk}/cloverpatch.py ${CMAKE_CURRENT_SOURCE_DIR}/lead.json -o lead.patch
 DEPENDS lead.json ${sdk}/cloverpatch.py ${sdk}/validation.py ${common} VERBATIM)
add_custom_command(OUTPUT tide.seq
 COMMAND Python3::Interpreter ${sdk}/furymidi.py tide.mid -o tide.seq
 DEPENDS ${sdk}/cloverseq.py tide.mid ${sdk}/furymidi.py ${sdk}/furyaudio.py ${common} VERBATIM)
add_custom_command(OUTPUT tide.exe tide.map
 COMMAND Python3::Interpreter ${sdk}/furypack.py pack main.asm tide.exe --map tide.map
 DEPENDS main.asm sea.pal pluck.pcm lead.patch tide.seq glow.img boat.art boat.sprite waves.map foam.tiles
 ${sdk}/furypack.py ${sdk}/boot.py ${sdk}/disk.py ${common} VERBATIM)
add_custom_command(OUTPUT ${image}
 COMMAND Python3::Interpreter ${sdk}/disk.py --exe tide.exe ${image} --raw GLOW.LUT=glow.lut --raw SUNSET.IMG=sunset.img
 DEPENDS tide.exe tide.map glow.lut sunset.img ${sdk}/boot.py ${sdk}/disk.py ${common} VERBATIM)
add_custom_target(tidepool ALL DEPENDS ${image})
add_custom_target(tidepool_sources DEPENDS ${sources})
add_dependencies(tidepool tidepool_sources)
