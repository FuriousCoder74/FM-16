set(sdk ${PROJECT_SOURCE_DIR}/sdk)
set(image ${PROJECT_BINARY_DIR}/CloverTracker.f32)
set(tables song.dat panel.img colors.pal pitches.bin rates.bin labels.bin steps.bin notes.bin limits.bin keys.bin numbers.bin)
foreach(source project.json main.asm)
 configure_file(${source} ${source} COPYONLY)
endforeach()
add_custom_command(OUTPUT ${tables}
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/assets.py
 DEPENDS assets.py ${PROJECT_SOURCE_DIR}/studio/Moonrise.clover ${PROJECT_SOURCE_DIR}/firmware/assets.inc
 ${sdk}/clovertracker.py ${sdk}/cloverseq.py ${sdk}/cloverpatch.py ${sdk}/furyaudio.py
 ${sdk}/furyasm.py ${PROJECT_SOURCE_DIR}/spec/contract.py VERBATIM)
add_custom_command(OUTPUT ${image} BOOT.EXE package/report.json package/BOOT.EXE package/BOOT.map package/disk.f32
 COMMAND Python3::Interpreter ${sdk}/furybuild.py build project.json -o package
 COMMAND ${CMAKE_COMMAND} -E copy_if_different package/BOOT.EXE BOOT.EXE
 COMMAND ${CMAKE_COMMAND} -E copy_if_different package/disk.f32 ${image}
 COMMAND ${CMAKE_COMMAND} -E touch_nocreate ${image}
 DEPENDS ${tables} main.asm project.json ${sdk}/furybuild.py ${sdk}/furyasm.py ${sdk}/boot.py
 ${sdk}/disk.py ${sdk}/validation.py ${sdk}/outputs.py ${PROJECT_SOURCE_DIR}/spec/contract.py VERBATIM)
add_custom_target(clover_native ALL DEPENDS ${image})
