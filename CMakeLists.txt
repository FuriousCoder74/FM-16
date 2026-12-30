cmake_minimum_required(VERSION 3.20)
if(CMAKE_HOST_APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
 set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS target")
endif()
project(FM16 LANGUAGES CXX)
if(MSVC)
 add_compile_options(/utf-8)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
enable_testing()
set(out ${CMAKE_CURRENT_BINARY_DIR})
add_custom_command(OUTPUT contract.hpp Reference.md
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/spec/contract.py contract.hpp Reference.md
 DEPENDS spec/contract.py VERBATIM)
add_custom_target(contract ALL DEPENDS contract.hpp Reference.md)
add_test(NAME registry COMMAND ${CMAKE_COMMAND} -E compare_files Reference.md ${CMAKE_CURRENT_SOURCE_DIR}/docs/Reference.md)
function(guest name source)
 add_custom_command(OUTPUT ${name}.bin COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/furyasm.py ${CMAKE_CURRENT_SOURCE_DIR}/${source} ${name}.bin
 DEPENDS ${source} sdk/furyasm.py sdk/outputs.py spec/contract.py ${ARGN} VERBATIM)
 add_custom_target(${name} ALL DEPENDS ${name}.bin)
endfunction()
add_test(NAME encoding COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/encoding.py)
add_library(machine core/setup.cpp core/replay.cpp core/drive.cpp core/cards.cpp core/snapshot.cpp core/layers.cpp core/clover.cpp core/disk.cpp core/video.cpp core/input.cpp core/dma.cpp core/cpu.cpp core/machine.cpp contract.hpp)
add_dependencies(machine contract)
target_include_directories(machine PUBLIC core ${out})
add_library(debug_session sdk/debug.cpp sdk/debug_map.cpp)
target_link_libraries(debug_session PUBLIC machine)
target_include_directories(debug_session PUBLIC sdk)
add_executable(fm16 core/main.cpp)
target_link_libraries(fm16 PRIVATE machine)
if(WIN32)
 add_executable(FM-16 WIN32 frontend/Windows.cpp)
 target_link_libraries(FM-16 PRIVATE machine comdlg32 winmm)
 add_dependencies(FM-16 furyos diagnostic orbit empty_disk_header)
 add_test(NAME windows_boot COMMAND FM-16 --smoke)
 set_tests_properties(windows_boot PROPERTIES TIMEOUT 30)
endif()
guest(basic tests/basic.asm)
add_executable(checks tests/check.cpp)
target_link_libraries(checks PRIVATE machine)
add_dependencies(checks basic)
add_test(NAME guest COMMAND checks)
guest(dual tests/dual.asm)
guest(transfer tests/transfer.asm)
add_dependencies(checks dual transfer)
guest(display tests/display.asm demos/orbit.asm)
add_dependencies(checks display)
add_custom_command(OUTPUT Orbit.f32 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/demos/disk.asm Orbit.f32
 SKY.BIN=${CMAKE_CURRENT_SOURCE_DIR}/demos/sky.asm DUSK.BIN=${CMAKE_CURRENT_SOURCE_DIR}/demos/dusk.asm
 SCORE.DAT=${CMAKE_CURRENT_SOURCE_DIR}/demos/score.asm
 DEPENDS sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/outputs.py spec/contract.py demos/orbit.asm demos/disk.asm demos/sky.asm demos/dusk.asm demos/score.asm VERBATIM)
add_custom_target(orbit ALL DEPENDS Orbit.f32)
guest(furyos firmware/boot.asm firmware/handoff.inc firmware/management.inc firmware/startup.inc firmware/autoboot.inc firmware/drive.inc firmware/storage.inc firmware/volumes.inc firmware/ramcheck.inc firmware/loader.inc firmware/exit.inc firmware/files.inc firmware/services.inc firmware/irq.inc firmware/vectors.inc firmware/chime.inc firmware/buzz.inc firmware/assets.inc)
add_dependencies(checks furyos orbit)
add_subdirectory(demos/clovertracker)
add_subdirectory(demos/cloversampler)
set(splash ${CMAKE_CURRENT_SOURCE_DIR}/demos/splashdown)
add_custom_command(OUTPUT Splashdown.f32 splashdown/game.map
 COMMAND Python3::Interpreter ${splash}/build.py ${out}/splashdown
 DEPENDS ${splash}/build.py ${splash}/main.asm ${splash}/vm.inc ${splash}/objects.inc ${splash}/text.inc
 ${splash}/input.inc ${splash}/save.inc ${splash}/pages.zlib ${splash}/Splashdown.z5 ${splash}/Splashdown.pdf
 sdk/furyasm.py sdk/boot.py sdk/disk.py sdk/outputs.py spec/contract.py VERBATIM)
add_custom_target(splashdown ALL DEPENDS Splashdown.f32 splashdown/game.map)
add_executable(splashdown_checks tests/splashdown.cpp)
target_link_libraries(splashdown_checks PRIVATE machine)
add_dependencies(splashdown_checks furyos splashdown)
add_test(NAME splashdown_native COMMAND splashdown_checks)
add_custom_command(OUTPUT empty_disk.hpp
   COMMAND Python3::Interpreter -c "from disk import EMPTY_PREFIX, SECTOR, SECTORS; from furyfs2 import HEADER; from pathlib import Path; import sys; Path(sys.argv[1]).write_text('constexpr unsigned char hdHeader[] = {' + ','.join(map(str,HEADER)) + '}; constexpr unsigned char emptyDiskPrefix[] = {' + ','.join(map(str,EMPTY_PREFIX)) + '}; constexpr size_t diskBytes = ' + str(SECTOR*SECTORS) + ';')" ${out}/empty_disk.hpp
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/sdk DEPENDS sdk/disk.py sdk/furyfs2.py VERBATIM)
add_custom_target(empty_disk_header DEPENDS empty_disk.hpp)
if(APPLE)
 enable_language(OBJCXX)
 add_executable(FM-16 MACOSX_BUNDLE frontend/Mac.mm ${out}/furyos.bin frontend/FM-16.icns)
 add_dependencies(FM-16 empty_disk_header)
 set_source_files_properties(${out}/furyos.bin frontend/FM-16.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
 set_target_properties(FM-16 PROPERTIES OBJCXX_STANDARD 20 MACOSX_BUNDLE_GUI_IDENTIFIER com.furiosystems.fm16
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/frontend/Info.plist.in")
 target_compile_options(FM-16 PRIVATE -fobjc-arc)
 target_link_libraries(FM-16 PRIVATE debug_session "-framework CoreVideo" "-framework ImageIO" "-framework PDFKit" "-framework CoreMedia" "-framework AppKit" "-framework GameController" "-framework AVFoundation" "-framework UniformTypeIdentifiers")
 add_dependencies(FM-16 furyos)
endif()
guest(interrupt tests/interrupt.asm)
guest(media tests/media.asm)
guest(loopback tests/loopback.asm)
add_executable(device_checks tests/devices.cpp)
target_link_libraries(device_checks PRIVATE machine)
add_dependencies(device_checks interrupt media loopback furyos orbit)
add_test(NAME devices COMMAND device_checks)
guest(lut tests/lut.asm)
add_dependencies(device_checks lut)
guest(shapes tests/shapes.asm)
add_dependencies(device_checks shapes)
add_test(NAME replay COMMAND fm16 furyos.bin 54400000 --disk Orbit.f32 --replay ${CMAKE_CURRENT_SOURCE_DIR}/demos/orbit.events --frame orbit.ppm)
set_tests_properties(replay PROPERTIES PASS_REGULAR_EXPRESSION "14a d2")
if(APPLE)
 add_custom_target(mac-smoke
   COMMAND ${CMAKE_COMMAND} -E make_directory assembly-debug
   COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py
     ${CMAKE_CURRENT_SOURCE_DIR}/docs/system/examples/square.asm assembly-debug/square.f32
     --debug-map assembly-debug/square.fmdebug.json --rom furyos.bin
   COMMAND $<TARGET_FILE:FM-16> --smoke --debug-square
   WORKING_DIRECTORY ${out} DEPENDS FM-16 orbit clover_native clover_sampler FuryEdit VERBATIM)
endif()
add_custom_command(OUTPUT Diagnostics.f32 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/demos/diagnostic.asm Diagnostics.f32
 DEPENDS sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/outputs.py spec/contract.py demos/diagnostic.asm VERBATIM)
add_custom_target(diagnostic ALL DEPENDS Diagnostics.f32)
add_test(NAME diagnostic COMMAND fm16 furyos.bin 48000000 --disk Diagnostics.f32)
set_tests_properties(diagnostic PROPERTIES PASS_REGULAR_EXPRESSION "600d")
guest(overlay tests/overlay.asm firmware/assets.inc)
add_dependencies(device_checks overlay)
add_custom_command(OUTPUT Indicators.f32 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/tests/indicators.asm Indicators.f32
 DEPENDS sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/outputs.py spec/contract.py tests/indicators.asm VERBATIM)
add_custom_target(indicators ALL DEPENDS Indicators.f32)
add_dependencies(device_checks indicators)
add_test(NAME indicator_rom COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/indicator_rom.py furyos.bin)
if(APPLE)
 add_test(NAME bundled_rom COMMAND ${CMAKE_COMMAND} -E compare_files furyos.bin
   $<TARGET_BUNDLE_CONTENT_DIR:FM-16>/Resources/furyos.bin)
endif()
add_test(NAME packaging COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/packaging.py $<TARGET_FILE:fm16>)
add_test(NAME roundtrip COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/roundtrip.py)
add_test(NAME diagnostic_links COMMAND fm16 furyos.bin 48000000 --disk Diagnostics.f32
 --replay ${CMAKE_CURRENT_SOURCE_DIR}/tests/links.events)
set_tests_properties(diagnostic_links PROPERTIES PASS_REGULAR_EXPRESSION "fault 0 regs .* f 600d ")
add_test(NAME linker COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/linker.py $<TARGET_FILE:fm16>)
add_test(NAME storage COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/storage.py $<TARGET_FILE:fm16>)
add_test(NAME graphics COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/graphics.py)
add_test(NAME audio COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/audio.py)
add_subdirectory(demos/tidepool)
set(apex_dir ${CMAKE_CURRENT_SOURCE_DIR}/demos/apex)
set(apex_sources main.asm vars.inc game.inc road.inc sprites.inc hud.inc sound.inc strings.inc
 assets.py build.py)
list(TRANSFORM apex_sources PREPEND ${apex_dir}/)
add_custom_command(OUTPUT Apex.f32
 COMMAND Python3::Interpreter ${apex_dir}/build.py --out apex --disk Apex.f32
 DEPENDS ${apex_sources} sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/furypack.py sdk/furydisk.py
 sdk/outputs.py spec/contract.py VERBATIM)
add_custom_target(apex ALL DEPENDS Apex.f32)
add_test(NAME apex COMMAND Python3::Interpreter ${apex_dir}/checks.py ${CMAKE_CURRENT_BINARY_DIR})
set(sunstone_dir ${CMAKE_CURRENT_SOURCE_DIR}/demos/sunstone)
set(sunstone_sources main.asm vars.inc area.inc hero.inc ents.inc ai.inc hud.inc sound.inc save.inc
 text.inc art.py world.py music.py assets.py build.py)
list(TRANSFORM sunstone_sources PREPEND ${sunstone_dir}/)
add_custom_command(OUTPUT Sunstone.f32
 COMMAND Python3::Interpreter ${sunstone_dir}/build.py --out sunstone --disk Sunstone.f32
 DEPENDS ${sunstone_sources} sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/furypack.py sdk/furydisk.py
 sdk/outputs.py spec/contract.py VERBATIM)
add_custom_target(sunstone ALL DEPENDS Sunstone.f32)
add_test(NAME sunstone COMMAND Python3::Interpreter ${sunstone_dir}/checks.py ${CMAKE_CURRENT_BINARY_DIR})
set(paint_dir ${CMAKE_CURRENT_SOURCE_DIR}/demos/prismpaint)
set(paint_assets frames.art scene.map mix.lut paint.pal canvas.inf large.img paint.asm tools.rgb tools.spr sets.pal mixer.bin brushes.bin)
add_custom_command(OUTPUT ${paint_assets}
 COMMAND Python3::Interpreter ${paint_dir}/assets.py . demos/tidepool/sea.pal
 DEPENDS tidepool demos/tidepool/sea.pal ${paint_dir}/assets.py ${paint_dir}/toolbar.py firmware/assets.inc VERBATIM)
foreach(program studio system)
 add_custom_command(OUTPUT ${program}.exe
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sdk/furypack.py pack ${paint_dir}/${program}.asm ${program}.exe
 DEPENDS ${paint_dir}/${program}.asm ${paint_dir}/screen.inc ${paint_dir}/io.inc
 sdk/furypack.py sdk/furyasm.py sdk/boot.py sdk/outputs.py spec/contract.py VERBATIM)
endforeach()
add_custom_command(OUTPUT PrismPaint.f32 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py paint.asm PrismPaint.f32 --exe-version 2
 --raw CANVAS.IMG=demos/tidepool/sunset.img --raw ART.PAL=paint.pal
 --raw SYSTEM.EXE=system.exe --raw STUDIO.EXE=studio.exe --raw FRAMES.ART=frames.art --raw SCENE.MAP=scene.map --raw MIX.LUT=mix.lut
 --raw CANVAS.INF=canvas.inf --raw LARGE.IMG=large.img
 DEPENDS ${paint_assets} studio.exe system.exe ${paint_dir}/screen.inc ${paint_dir}/io.inc
 tidepool demos/tidepool/sunset.img demos/tidepool/sea.pal
 demos/prismpaint/main.asm ${paint_dir}/view.inc ${paint_dir}/mixer.inc ${paint_dir}/tools.inc ${paint_dir}/files.inc demos/prismpaint/panel.inc demos/prismpaint/peripherals.inc demos/furylink/probe.inc
 sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/outputs.py spec/contract.py VERBATIM)
add_custom_target(prism_paint ALL DEPENDS PrismPaint.f32)

set(desk_common
 sdk/furydesk/__init__.py sdk/furydesk/art.py sdk/furydesk/font.txt
 sdk/furydesk/canvas.inc sdk/furydesk/widgets.inc
 demos/deskcalc/calculator.inc demos/deskcalc/keypad.py
 sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/outputs.py spec/contract.py)
set(desk_standalone ${desk_common} sdk/furydesk/standalone.inc demos/deskcalc/build.py)
set(desk_package ${desk_standalone} sdk/furydesk/README.md LICENSE THIRD_PARTY_NOTICES.md)
add_custom_command(OUTPUT FuryDeskSDK.zip
 COMMAND ${CMAKE_COMMAND} -E tar cf ${out}/FuryDeskSDK.zip --format=zip ${desk_package}
 WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} DEPENDS ${desk_package} VERBATIM)
add_custom_target(furydesk_sdk ALL DEPENDS FuryDeskSDK.zip)
add_custom_command(OUTPUT DeskCalc.f32 DeskCalc.exe
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/demos/deskcalc/build.py ${out}
 DEPENDS ${desk_standalone} VERBATIM)
add_custom_target(deskcalc ALL DEPENDS DeskCalc.f32 DeskCalc.exe)

set(furydesk_dir ${CMAKE_CURRENT_SOURCE_DIR}/demos/furydesk)
add_custom_command(OUTPUT FuryDesk.f32 FuryDesk.exe
 COMMAND Python3::Interpreter ${furydesk_dir}/build.py ${out}
 DEPENDS ${furydesk_dir}/build.py ${furydesk_dir}/main.asm ${furydesk_dir}/drives.inc
 ${furydesk_dir}/directory.inc ${furydesk_dir}/browser.inc ${furydesk_dir}/folder_draw.inc
 ${furydesk_dir}/terminal.inc ${furydesk_dir}/editor.inc ${furydesk_dir}/shell.inc
 ${furydesk_dir}/term_io.inc ${furydesk_dir}/damage.inc ${furydesk_dir}/occlusion.inc ${furydesk_dir}/term_draw.inc ${furydesk_dir}/GUIDE.TXT
 ${furydesk_dir}/launch.inc ${furydesk_dir}/prefs.inc ${furydesk_dir}/file_paths.inc ${furydesk_dir}/file_service.inc ${furydesk_dir}/file_input.inc ${furydesk_dir}/file_draw.inc
 ${furydesk_dir}/render.inc ${furydesk_dir}/windows.inc ${furydesk_dir}/frames.inc ${furydesk_dir}/calculator.inc ${furydesk_dir}/help.inc ${furydesk_dir}/coast.img
 ${furydesk_dir}/coast.pal ${desk_common}
 VERBATIM)
add_custom_target(furydesk ALL DEPENDS FuryDesk.f32 FuryDesk.exe)
add_custom_command(OUTPUT FuryDeskSystem.zip
 COMMAND Python3::Interpreter ${furydesk_dir}/system.py ${out}
 DEPENDS furydesk deskcalc FuryDesk.exe FuryDesk.f32 DeskCalc.exe
 ${furydesk_dir}/system.py ${furydesk_dir}/RECOVERY.TXT sdk/furyfs2.py
 docs/FuryDesk_Install.md docs/system/examples/hello.asm docs/system/examples/square.asm
 LICENSE THIRD_PARTY_NOTICES.md VERBATIM)
add_custom_target(furydesk_system ALL DEPENDS FuryDeskSystem.zip)
add_executable(furydesk_checks tests/furydesk.cpp)
target_link_libraries(furydesk_checks PRIVATE machine)
add_dependencies(furydesk_checks fm16 furyos furydesk_system furydesk furydesk_sdk deskcalc prism_paint clover_native orbit)
add_test(NAME furydesk_system COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/furydesk_system.py $<TARGET_FILE:furydesk_checks> $<TARGET_FILE:fm16>)
add_test(NAME furydesk_sdk COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/furydesk_sdk.py $<TARGET_FILE:furydesk_checks>)
add_test(NAME furydesk_launch COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/furydesk_launch.py $<TARGET_FILE:furydesk_checks>)
add_test(NAME furydesk_native COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/furydesk.py $<TARGET_FILE:furydesk_checks>)

add_executable(furydesk_bench EXCLUDE_FROM_ALL tests/furydesk_bench.cpp)
target_link_libraries(furydesk_bench PRIVATE machine)
add_dependencies(furydesk_bench furyos furydesk)
add_custom_target(furydesk_benchmark COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/furydesk_bench.py $<TARGET_FILE:furydesk_bench>
 DEPENDS furydesk_bench VERBATIM)

add_executable(tidepool_checks tests/tidepool.cpp)
target_link_libraries(tidepool_checks PRIVATE machine)
add_dependencies(tidepool_checks tidepool furyos)
add_test(NAME tidepool_native COMMAND tidepool_checks)
add_executable(debug_session_checks tests/debug_session.cpp)
target_link_libraries(debug_session_checks PRIVATE debug_session)
add_test(NAME debug_session COMMAND debug_session_checks)
add_executable(furydbg sdk/furydbg.cpp)
target_link_libraries(furydbg PRIVATE debug_session)
add_test(NAME assembly_debug COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/assembly_debug.py $<TARGET_FILE:furydbg>)
add_test(NAME debugger COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/debugger.py $<TARGET_FILE:furydbg>)
add_test(NAME preview COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/preview.py $<TARGET_FILE:fm16>)
add_test(NAME project COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/project.py $<TARGET_FILE:fm16>)
add_executable(diagnostic_checks tests/diagnostics.cpp)
target_link_libraries(diagnostic_checks PRIVATE machine)
add_dependencies(diagnostic_checks diagnostic furyos)
add_test(NAME diagnostic_media COMMAND diagnostic_checks)
set(bench_dir ${out}/benchmark)
add_custom_command(OUTPUT ${bench_dir}/disk.f32 ${bench_dir}/BOOT.EXE ${bench_dir}/BOOT.map ${bench_dir}/report.json
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/sdk/furybuild.py build
 ${CMAKE_CURRENT_SOURCE_DIR}/demos/benchmark/project.json -o ${bench_dir}
 DEPENDS demos/benchmark/main.asm demos/benchmark/worker.asm demos/benchmark/project.json
 sdk/furybuild.py sdk/furyasm.py sdk/furyld.py sdk/objects.py sdk/validation.py sdk/outputs.py
 sdk/disk.py sdk/boot.py spec/contract.py VERBATIM)
add_custom_target(benchmark ALL DEPENDS ${bench_dir}/disk.f32 ${bench_dir}/BOOT.EXE
 ${bench_dir}/BOOT.map ${bench_dir}/report.json)
add_test(NAME benchmark_native COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/benchmark.py $<TARGET_FILE:furydbg>)
if(APPLE)
 add_subdirectory(studio)
endif()
add_test(NAME clovertracker COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/tracker.py $<TARGET_FILE:fm16>)
add_executable(clover_native_checks tests/clover_native.cpp)
target_link_libraries(clover_native_checks PRIVATE machine)
add_dependencies(clover_native_checks clover_native furyos)
add_test(NAME clovertracker_native COMMAND clover_native_checks)
add_executable(clover_fx_checks tests/clover_fx.cpp)
target_link_libraries(clover_fx_checks PRIVATE machine)
add_test(NAME clover_effects COMMAND clover_fx_checks)
add_custom_command(OUTPUT CloverScore.f32 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/tests/clover_score.asm CloverScore.f32
 DEPENDS tests/clover_score.asm sdk/disk.py sdk/boot.py sdk/furyasm.py spec/contract.py VERBATIM)
add_custom_target(clover_score DEPENDS CloverScore.f32)
add_executable(clover_extended_checks tests/clover_extended.cpp)
target_link_libraries(clover_extended_checks PRIVATE machine)
add_dependencies(clover_extended_checks furyos clover_score)
add_test(NAME clover_extended COMMAND clover_extended_checks)
add_executable(sampler_checks tests/sampler.cpp)
target_link_libraries(sampler_checks PRIVATE machine)
add_dependencies(sampler_checks clover_sampler furyos empty_disk_header)
add_test(NAME clover_sampler COMMAND sampler_checks)

add_custom_command(OUTPUT Prism.f32 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/tests/prism.asm Prism.f32
 DEPENDS sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/outputs.py spec/contract.py tests/prism.asm VERBATIM)
add_custom_target(prism_disk ALL DEPENDS Prism.f32)
add_executable(prism_checks tests/prism.cpp)
target_link_libraries(prism_checks PRIVATE machine)
add_dependencies(prism_checks prism_disk furyos)
add_test(NAME prism COMMAND prism_checks)

add_custom_command(OUTPUT Services.f32 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/sdk/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/tests/services.asm Services.f32
 DEPENDS sdk/disk.py sdk/boot.py sdk/furyasm.py sdk/outputs.py spec/contract.py tests/services.asm VERBATIM)
add_custom_target(services_disk ALL DEPENDS Services.f32)
add_executable(hardware_checks tests/hardware.cpp)
target_link_libraries(hardware_checks PRIVATE machine)
add_dependencies(hardware_checks services_disk furyos)
add_test(NAME hardware COMMAND hardware_checks)
add_executable(file_checks tests/files.cpp)
target_link_libraries(file_checks PRIVATE machine)
add_dependencies(file_checks services_disk diagnostic furyos)
add_test(NAME native_files COMMAND file_checks)
add_executable(setup_checks tests/setup.cpp)
target_link_libraries(setup_checks PRIVATE machine)
add_test(NAME machine_setup COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/setup.py $<TARGET_FILE:setup_checks>)
add_executable(boot_order_checks tests/boot_order.cpp)
target_link_libraries(boot_order_checks PRIVATE machine)
add_dependencies(boot_order_checks furyos diagnostic fm16)
add_test(NAME boot_order COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/boot_order.py $<TARGET_FILE:boot_order_checks> $<TARGET_FILE:fm16>)
add_executable(loader_checks tests/loader.cpp)
target_link_libraries(loader_checks PRIVATE machine)
add_dependencies(loader_checks furyos)
add_test(NAME executable_v2 COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/loader.py $<TARGET_FILE:loader_checks>)

add_executable(paint_checks tests/paint.cpp)
target_link_libraries(paint_checks PRIVATE machine)
add_dependencies(paint_checks prism_paint furyos)
add_test(NAME prism_paint_native COMMAND paint_checks)

# Clang is optional. Assembly-only builds remain self-contained.
find_program(FURY_CLANG NAMES clang)
if(FURY_CLANG)
 execute_process(COMMAND ${FURY_CLANG} -target msp430-none-elf -ffreestanding -S -emit-llvm
     -x c ${CMAKE_CURRENT_SOURCE_DIR}/sdk/compiler/probe.c -o -
     RESULT_VARIABLE clang_status OUTPUT_VARIABLE probe_ir ERROR_QUIET)
 if(clang_status EQUAL 0 AND probe_ir MATCHES "p:16:16")
  add_test(NAME cross_compilers COMMAND Python3::Interpreter
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler.py $<TARGET_FILE:fm16> ${FURY_CLANG})
 endif()
endif()
add_subdirectory(demos/furylink)
add_executable(card_checks tests/cards.cpp)
target_link_libraries(card_checks PRIVATE machine)
add_dependencies(card_checks furyos FuryTerminal FuryEdit FuryNet)
add_test(NAME furylink_cards COMMAND card_checks)
add_executable(imaging_checks tests/imaging.cpp)
target_link_libraries(imaging_checks PRIVATE machine)
add_dependencies(imaging_checks furyos FuryCamera FuryScan)
add_test(NAME furylink_imaging COMMAND imaging_checks)
add_test(NAME capture_export COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/capture.py)

# FM-16 OS (pi/): disk persistence under simulated SD card failures.
find_package(Threads REQUIRED)
add_executable(pi_saver_checks pi/tests/saver.cpp)
target_include_directories(pi_saver_checks PRIVATE pi/src)
target_link_libraries(pi_saver_checks PRIVATE Threads::Threads)
add_test(NAME pi_saver COMMAND pi_saver_checks)
# FM-16 OS: keys and buttons are released when an input device disappears.
add_executable(pi_input_checks pi/tests/held.cpp)
target_include_directories(pi_input_checks PRIVATE pi/src)
add_test(NAME pi_input COMMAND pi_input_checks)

add_executable(pi_bluetooth_checks pi/tests/bluetooth.cpp)
target_include_directories(pi_bluetooth_checks PRIVATE pi/src)
add_test(NAME pi_bluetooth COMMAND pi_bluetooth_checks)

# Standalone FuryASM demo and native acceptance pilot.
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/Prism3D.f32
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/demos/prism3d/build.py --output ${CMAKE_CURRENT_BINARY_DIR}
 DEPENDS demos/prism3d/build.py demos/prism3d/assets.py demos/prism3d/main.asm
 demos/prism3d/scenes.asm sdk/prism3d/generate.py sdk/prism3d/math.asm
 sdk/prism3d/geometry.asm sdk/prism3d/raster.asm sdk/prism3d/layout.asm
 sdk/prism3d/floor.asm sdk/disk.py sdk/boot.py sdk/furyasm.py spec/contract.py
 VERBATIM)
add_custom_target(prism3d DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/Prism3D.f32)
add_executable(prism3d_checks tests/prism3d.cpp)
target_link_libraries(prism3d_checks PRIVATE machine)
add_dependencies(prism3d_checks prism3d furyos)
add_test(NAME prism3d_native COMMAND prism3d_checks)
add_executable(prism3d_library_checks tests/prism3d_library.cpp)
target_link_libraries(prism3d_library_checks PRIVATE machine)
add_dependencies(prism3d_library_checks prism3d)
add_test(NAME prism3d_library COMMAND prism3d_library_checks)

add_executable(drive_checks tests/drive.cpp)
target_link_libraries(drive_checks PRIVATE machine)
add_dependencies(drive_checks furyos diagnostic)
add_test(NAME furydrive_controller COMMAND drive_checks)
add_test(NAME furydrive_files COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/furydrive.py $<TARGET_FILE:fm16>)
add_executable(management_checks tests/management.cpp)
target_link_libraries(management_checks PRIVATE machine)
add_dependencies(management_checks furyos fm16)
add_test(NAME file_management COMMAND Python3::Interpreter
 ${CMAKE_CURRENT_SOURCE_DIR}/tests/management.py $<TARGET_FILE:fm16> $<TARGET_FILE:management_checks>)
