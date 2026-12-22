add_executable(editor_script_tree_tests
    test_script_tree.cpp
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
