juce_add_gui_app(SamplerLite PRODUCT_NAME "Crawfish Sampler Lite"
    BUNDLE_ID com.crawfish.sampler.lite VERSION 0.1.0 BUILD_VERSION 73
    MICROPHONE_PERMISSION_ENABLED TRUE MICROPHONE_PERMISSION_TEXT "Measure MIDI latency from key impact to speaker sound. No audio is saved.")
target_sources(SamplerLite PRIVATE Main.cpp Microphone.mm)
target_compile_definitions(SamplerLite PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_include_directories(SamplerLite PRIVATE "${DUSK_SOURCE}/src")
target_link_libraries(SamplerLite PRIVATE "-framework AVFoundation" juce::juce_audio_utils "${DUSK_LIBRARY}")
set_target_properties(SamplerLite PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "@executable_path/../Frameworks")
set(bundle "$<TARGET_BUNDLE_DIR:SamplerLite>/Contents")
add_custom_command(TARGET SamplerLite POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${bundle}/Frameworks"
    COMMAND ${CMAKE_COMMAND} -E copy "${DUSK_LIBRARY}" "${bundle}/Frameworks/libsfizz.1.dylib"
    COMMAND ${CMAKE_COMMAND} -E copy "${DUSK_SOURCE}/LICENSE" "${bundle}/Resources/dusk-fizz-LICENSE.txt"
    COMMAND ${CMAKE_COMMAND} -E copy "${DUSK_SOURCE}/AUTHORS.md" "${bundle}/Resources/dusk-fizz-AUTHORS.md")
