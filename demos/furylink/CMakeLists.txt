function(link_disk name source)
 set(image ${PROJECT_BINARY_DIR}/${name}.f32)
 add_custom_command(OUTPUT ${image}
   COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/sdk/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/${source}.asm ${image} ${ARGN}
   DEPENDS ${source}.asm common.inc probe.inc image.inc assets.py ${PROJECT_SOURCE_DIR}/sdk/disk.py ${PROJECT_SOURCE_DIR}/sdk/furyasm.py ${PROJECT_SOURCE_DIR}/spec/contract.py VERBATIM)
 add_custom_target(${name} ALL DEPENDS ${image})
endfunction()
link_disk(FuryTerminal terminal)
link_disk(FuryNet network)
link_disk(FuryEdit editor)
add_custom_command(OUTPUT camera.img scanner.img clip.fcl scan.fim
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/assets.py
 DEPENDS assets.py ${PROJECT_SOURCE_DIR}/firmware/assets.inc VERBATIM)
add_custom_target(imaging_assets DEPENDS camera.img scanner.img clip.fcl scan.fim)
link_disk(FuryCamera camera --raw PANEL.IMG=camera.img --raw CLIP.FCL=clip.fcl)
link_disk(FuryScan scanner --raw PANEL.IMG=scanner.img --raw SCAN.FIM=scan.fim)
add_dependencies(FuryCamera imaging_assets)
add_dependencies(FuryScan imaging_assets)
