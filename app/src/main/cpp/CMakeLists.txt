cmake_minimum_required(VERSION 3.22.1)

project("irca")

option(IRCA_RELEASE_OPTIMIZATIONS "Optimize native code for distribution builds" OFF)

# Creates your game shared library. The name must be the same as the
# one used for loading in your Kotlin/Java or AndroidManifest.txt files.
add_library(irca SHARED
        JNIAdapt.cpp
        main.cpp
        Transmitter.cpp
        LocalRoute.cpp
        cJSON.c
)
target_compile_features(irca PRIVATE cxx_std_17)

# Searches for a package provided by the game activity dependency
find_package(game-activity REQUIRED CONFIG)
target_link_options(irca PRIVATE
        "-Wl,-z,max-page-size=16384"
        "-Wl,-z,common-page-size=16384")

if(IRCA_RELEASE_OPTIMIZATIONS)
    target_compile_options(irca PRIVATE
            -O3
            -flto=thin
            -fvisibility=hidden
            "$<$<COMPILE_LANGUAGE:CXX>:-fvisibility-inlines-hidden>")
    target_link_options(irca PRIVATE
            -O3
            -flto=thin
            "-Wl,--gc-sections")
endif()

# Configure libraries CMake uses to link your target library.
target_link_libraries(irca
        # The game activity
        game-activity::game-activity
        android
        log)
