set(sdk ${PROJECT_SOURCE_DIR}/sdk)
set(native ${PROJECT_BINARY_DIR}/demos/clovertracker)
set(tide ${PROJECT_BINARY_DIR}/demos/tidepool)
set(resources ${PROJECT_BINARY_DIR}/PrismPaint.f32 ${PROJECT_BINARY_DIR}/paint.pal tools.html tools.js ${PROJECT_BINARY_DIR}/Tidepool.f32
    ${tide}/boat.bmp ${tide}/foam.bmp ${tide}/sunset.bmp ${tide}/sea.pal ${tide}/tide.map
    Moonrise.clover Undertow.clover Firefly.clover ${PROJECT_BINARY_DIR}/demos/tidepool/pluck.wav ${native}/BOOT.EXE ${native}/panel.img ${PROJECT_BINARY_DIR}/furyos.bin)
set_source_files_properties(${resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set(scripts studio.py prism.py furysprite.py furylut.py furydisk.py furyfs2.py boot.py disk.py outputs.py validation.py furyasm.py cloverpatch.py cloverseq.py
    furyaudio.py cloverplay.asm cloverplay.py clovertracker.py)
list(TRANSFORM scripts PREPEND "${sdk}/")
set_source_files_properties(${scripts} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/sdk)
set_source_files_properties(${PROJECT_SOURCE_DIR}/spec/contract.py PROPERTIES MACOSX_PACKAGE_LOCATION Resources/spec)
add_executable(FuryStudio MACOSX_BUNDLE Studio.mm ${resources} ${scripts} ${PROJECT_SOURCE_DIR}/spec/contract.py)
set_target_properties(FuryStudio PROPERTIES OBJCXX_STANDARD 20 MACOSX_BUNDLE_GUI_IDENTIFIER com.furiosystems.furystudio
 MACOSX_BUNDLE_BUNDLE_NAME FuryStudio MACOSX_BUNDLE_BUNDLE_VERSION 1 MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1"
 RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
target_compile_options(FuryStudio PRIVATE -fobjc-arc)
target_compile_definitions(FuryStudio PRIVATE STUDIO_PYTHON="${Python3_EXECUTABLE}")
target_link_libraries(FuryStudio PRIVATE machine "-framework WebKit" "-framework AppKit" "-framework AVFoundation" "-framework UniformTypeIdentifiers")
add_dependencies(FuryStudio prism_paint fm16 furydbg tidepool furyos clover_native tidepool_sources)
set_property(TARGET FuryStudio APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:fm16>" "$<TARGET_FILE:furydbg>")
add_custom_command(TARGET FuryStudio POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
 $<TARGET_FILE:fm16> $<TARGET_BUNDLE_CONTENT_DIR:FuryStudio>/MacOS/fm16
 COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:furydbg> $<TARGET_BUNDLE_CONTENT_DIR:FuryStudio>/MacOS/furydbg VERBATIM)
add_custom_target(studio-smoke COMMAND $<TARGET_FILE:FuryStudio> --smoke
 WORKING_DIRECTORY ${PROJECT_BINARY_DIR} DEPENDS FuryStudio VERBATIM)
add_test(NAME studio_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tests/studio_tools.py
 $<TARGET_BUNDLE_DIR:FuryStudio>)
