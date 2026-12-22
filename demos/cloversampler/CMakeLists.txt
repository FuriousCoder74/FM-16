set(sdk ${PROJECT_SOURCE_DIR}/sdk)
set(image ${PROJECT_BINARY_DIR}/CloverSampler.f32)
add_custom_command(OUTPUT ${image} capture.pcm panel.img take.len
 COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/assets.py
 COMMAND Python3::Interpreter ${sdk}/disk.py ${CMAKE_CURRENT_SOURCE_DIR}/main.asm ${image}
    --raw CAPTURE.PCM=capture.pcm --raw PANEL.IMG=panel.img --raw TAKE.LEN=take.len
 DEPENDS main.asm assets.py ${PROJECT_SOURCE_DIR}/firmware/assets.inc ${sdk}/disk.py ${sdk}/boot.py
    ${sdk}/outputs.py ${sdk}/furyasm.py ${PROJECT_SOURCE_DIR}/spec/contract.py VERBATIM)
add_custom_target(clover_sampler ALL DEPENDS ${image})
