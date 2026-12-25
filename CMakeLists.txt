cmake_minimum_required(VERSION 3.22)
project(CrawfishInstruments VERSION 0.1.0 LANGUAGES C CXX OBJCXX)
set(CMAKE_CXX_STANDARD 20)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
include(FetchContent)
FetchContent_Declare(juce
    URL https://codeload.github.com/juce-framework/JUCE/tar.gz/f01dd340875e9858201327f703ea0ecea26a1623
    URL_HASH SHA256=7c3df50d0d227775f0dbe9ce3eae1ac75360e878640db2c2ff2b23995934ea82)
FetchContent_MakeAvailable(juce)
add_subdirectory(SynthAU)

# Optional Intel test player. Supply dusk-fizz f18014e source and matching dylib.
if(APPLE AND DUSK_SOURCE AND DUSK_LIBRARY)
    add_subdirectory(SamplerLite)
endif()
