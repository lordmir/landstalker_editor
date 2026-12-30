add_executable(editor_script_tree_tests
    test_script_tree.cpp
    test_behaviour_editor.cpp
    test_room_panels.cpp
    test_assembly_editor.cpp
    test_charset_editor.cpp
    test_progress_flags.cpp
    ${CMAKE_SOURCE_DIR}/src/script/ProgressFlagsDataViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/script/CutsceneAsmSugar.cpp
    ${CMAKE_SOURCE_DIR}/src/script/AsmSymbolHarvester.cpp
    ${CMAKE_SOURCE_DIR}/src/rooms/TileSwapDataViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/rooms/FlagDataViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/rooms/DoorDataViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/behaviours/BehaviourScriptDataViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/behaviours/BehaviourCommandDataViewRenderer.cpp
    ${CMAKE_SOURCE_DIR}/src/behaviours/BehaviourCommandEditor.cpp
    ${CMAKE_SOURCE_DIR}/src/misc/LookupChoiceControl.cpp
    ${CMAKE_SOURCE_DIR}/src/script/ScriptDataViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/script/ScriptDataViewRenderer.cpp
    ${CMAKE_SOURCE_DIR}/src/script/ScriptEntryEditors.cpp
    ${CMAKE_SOURCE_DIR}/src/misc/LookupDataViewRenderer.cpp
    ${CMAKE_SOURCE_DIR}/src/script/ScriptTreeBuilder.cpp
    ${CMAKE_SOURCE_DIR}/src/script/ScriptTreeDataViewModel.cpp
)
target_include_directories(editor_script_tree_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/modules/liblandstalker/landstalker/include
)
target_link_libraries(editor_script_tree_tests PRIVATE
    landstalker
    yaml-cpp::yaml-cpp
    wx::base
    wx::core
    wx::adv
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(editor_script_tree_tests)

add_executable(assembly_reference_tests
    test_assembly_references.cpp
    ${CMAKE_SOURCE_DIR}/src/main/AssemblyReferences.cpp
)
target_include_directories(assembly_reference_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/modules/liblandstalker/landstalker/include
)
target_link_libraries(assembly_reference_tests PRIVATE GTest::gtest_main)
gtest_discover_tests(assembly_reference_tests)

add_executable(editor_audio_tests
    test_audio.cpp
    ${CMAKE_SOURCE_DIR}/src/audio/MidiWriter.cpp
    ${CMAKE_SOURCE_DIR}/src/audio/SoundEventMidi.cpp
    ${CMAKE_SOURCE_DIR}/src/audio/AudioPoolYaml.cpp
    ${CMAKE_SOURCE_DIR}/src/audio/CubePreview.cpp
)
target_include_directories(editor_audio_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/modules/liblandstalker/landstalker/include
)
target_link_libraries(editor_audio_tests PRIVATE
    landstalker cube_audio_driver yaml-cpp::yaml-cpp GTest::gtest_main
)
gtest_discover_tests(editor_audio_tests)

add_executable(indexed_tileset_tests
    test_indexed_tileset.cpp
    ${CMAKE_SOURCE_DIR}/src/2d_maps/IndexedMapImport.cpp
)
target_include_directories(indexed_tileset_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(indexed_tileset_tests PRIVATE landstalker GTest::gtest_main)
if(LANDSTALKER_BUILD_SHARED)
    target_link_libraries(indexed_tileset_tests PRIVATE png_shared)
else()
    target_link_libraries(indexed_tileset_tests PRIVATE png_static)
endif()
gtest_discover_tests(indexed_tileset_tests)

# Retain source locations for the MSVC release tests that open the full project.
if(MSVC)
    target_compile_options(landstalker PRIVATE $<$<CONFIG:Release>:/Zi>)
    foreach(test_target IN ITEMS editor_script_tree_tests editor_audio_tests)
        target_sources(${test_target} PRIVATE WindowsTestDiagnostics.cpp)
        target_compile_options(${test_target} PRIVATE $<$<CONFIG:Release>:/Zi>)
        target_link_options(${test_target} PRIVATE $<$<CONFIG:Release>:/DEBUG:FULL> /INCREMENTAL:NO)
        target_link_libraries(${test_target} PRIVATE dbghelp)
    endforeach()
endif()

add_executable(string_editor_tests
    test_string_editor.cpp
    ${CMAKE_SOURCE_DIR}/src/text/StringDataViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/text/StringTableIO.cpp
)
target_include_directories(string_editor_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(string_editor_tests PRIVATE landstalker wx::base wx::core GTest::gtest_main)
gtest_discover_tests(string_editor_tests)

add_executable(sprite_frame_import_tests
    test_sprite_frame_import.cpp
    ${CMAKE_SOURCE_DIR}/src/sprites/SpriteFrameImport.cpp
)
target_include_directories(sprite_frame_import_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sprite_frame_import_tests PRIVATE landstalker yaml-cpp::yaml-cpp GTest::gtest_main)
gtest_discover_tests(sprite_frame_import_tests)
