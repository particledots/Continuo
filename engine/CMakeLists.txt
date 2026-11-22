# The Continuo engine. Plain C++17, no JUCE, no plugin code.
# Music theory (modes, chords, voicings, spelling) and the note handling (what was sent, shared notes, all-off).
# Later plugins can reuse this folder.

add_library(continuo_engine STATIC
    src/Theory.cpp
    src/Engine.cpp
)

target_include_directories(continuo_engine PUBLIC include)
target_compile_features(continuo_engine PUBLIC cxx_std_17)

if(CONTINUO_BUILD_TESTS)
    add_executable(continuo_engine_test tests/engine_test.cpp)
    target_link_libraries(continuo_engine_test PRIVATE continuo_engine)
    add_test(NAME engine COMMAND continuo_engine_test)
endif()
