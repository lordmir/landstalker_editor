include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

if (${LANDSTALKER_BUILD_SHARED})
    set(LANDSTALKER_BUILD_STATIC OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
    message(STATUS "Configuring dependencies for shared library build")
else()
    set(LANDSTALKER_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    message(STATUS "Configuring dependencies for static library build")
endif()

function(UpdateSubmodules)
    find_package(Git QUIET)
    if(GIT_FOUND)
        message(STATUS "Git found: initializing/updating submodules...")
        execute_process(
            COMMAND ${GIT_EXECUTABLE} submodule update --init --recursive
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            RESULT_VARIABLE _git_submodule_result
            OUTPUT_QUIET ERROR_QUIET
        )
        if(NOT _git_submodule_result EQUAL 0)
            message(WARNING "git submodule update --init --recursive failed with exit code ${_git_submodule_result}")
        endif()
    else()
        message(STATUS "Git not found; skipping automatic git submodule initialization")
    endif()
endfunction()

function(InstallZlib)
    message("Fetching ZLIB sources...")
    FetchContent_Declare(
        zlib
        GIT_REPOSITORY https://github.com/madler/zlib.git
        GIT_TAG "v1.3.2" # "v1.3.2"
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_SHARED ${LANDSTALKER_BUILD_SHARED} CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_STATIC ${LANDSTALKER_BUILD_STATIC} CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_MINIZIP OFF CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(ZLIB_ OFF CACHE BOOL "" FORCE)
    message("Configuring ZLIB...")
    FetchContent_MakeAvailable(zlib)
    if(${LANDSTALKER_BUILD_STATIC})
        add_library(ZLIB::ZLIB ALIAS zlibstatic)
    endif()
    set(ZLIB_ROOT "${zlib_SOURCE_DIR}" CACHE INTERNAL "Root for the zlib library, used by libpng")
    set(ZLIB_LIBRARY ZLIB::ZLIB PARENT_SCOPE)
    set(ZLIB_LIBRARIES ZLIB::ZLIB PARENT_SCOPE)
    set(ZLIB_INCLUDE_DIR ${zlib_SOURCE_DIR} ${zlib_BINARY_DIR} PARENT_SCOPE)
    set(ZLIB_INCLUDE_DIRS ${zlib_SOURCE_DIR} ${zlib_BINARY_DIR} PARENT_SCOPE)
endfunction()

function(InstallLibpng)
    message("Fetching LIBPNG sources...")
    FetchContent_Declare(
        png
        GIT_REPOSITORY https://github.com/pnggroup/libpng.git
        GIT_TAG "v1.6.50" # "v1.6.50"
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    set(PNG_SHARED ${LANDSTALKER_BUILD_SHARED} CACHE BOOL "" FORCE)
    set(PNG_STATIC ${LANDSTALKER_BUILD_STATIC} CACHE BOOL "" FORCE)
    set(PNG_TOOLS OFF CACHE BOOL "" FORCE)
    set(PNG_BUILD_ZLIB OFF CACHE BOOL "" FORCE)
    set(PNG_TESTS OFF CACHE BOOL "" FORCE)
    set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
    message("Configuring LIBPNG...")
    FetchContent_MakeAvailable(png)
endfunction()

function(InstallPugixml)
    message("Fetching Pugixml sources...")
    FetchContent_Declare(
        pugixml
        GIT_REPOSITORY https://github.com/zeux/pugixml
        GIT_TAG "v1.15" # "v1.15"
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    message("Configuring Pugixml...")
    FetchContent_MakeAvailable(pugixml)
endfunction()

function(InstallYamlcpp)
    message("Fetching YAML-CPP sources...")
    FetchContent_Declare(
        yaml-cpp
        GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
        GIT_TAG "yaml-cpp-0.9.0" # "yaml-cpp-0.9.0"
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    set(YAML_CPP_BUILD_CONTRIB ON CACHE BOOL "" FORCE)
    set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(YAML_BUILD_SHARED_LIBS ${LANDSTALKER_BUILD_SHARED} CACHE BOOL "" FORCE)
    set(YAML_CPP_INSTALL OFF CACHE BOOL "" FORCE)
    set(YAML_CPP_FORMAT_SOURCE OFF CACHE BOOL "" FORCE)
    set(YAML_CPP_DISABLE_UNINSTALL ON CACHE BOOL "" FORCE)
    set(YAML_USE_SYSTEM_GTEST OFF CACHE BOOL "" FORCE)
    set(YAML_ENABLE_PIC ${LANDSTALKER_BUILD_SHARED} CACHE BOOL "" FORCE)
    message("Configuring YAML-CPP...")
    FetchContent_MakeAvailable(yaml-cpp)
endfunction()

function(InstallBoost)
    message("Fetching Boost sources...")
    FetchContent_Declare(
        boost
        GIT_REPOSITORY https://github.com/boostorg/boost.git
        GIT_TAG "boost-1.89.0" # "boost-1.89.0"
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    message("Configuring Boost...")
    FetchContent_MakeAvailable(boost)
endfunction()

function(InstallWxwidgets)
    message("Fetching wxWidgets sources...")
    FetchContent_Declare(
        wx
        GIT_REPOSITORY https://github.com/wxWidgets/wxWidgets.git
        GIT_TAG "v3.4.0" # "wxWidgets-3.3.3"
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    set(wxBUILD_SHARED ${LANDSTALKER_BUILD_SHARED} CACHE BOOL "" FORCE)
    set(wxBUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(wxBUILD_DEMOS OFF CACHE BOOL "" FORCE)
    set(wxBUILD_SAMPLES OFF CACHE BOOL "" FORCE)
    set(wxUSE_GL ON CACHE BOOL "" FORCE)
    set(wxUSE_GLCANVAS_EGL OFF CACHE BOOL "" FORCE)
    set(wxUSE_LIBWEBP OFF CACHE STRING "" FORCE)
    set(wxUSE_STC ON CACHE BOOL "" FORCE) # wxStyledTextCtrl - the Cutscenes asm code editor
    set(wxUSE_WEBVIEW OFF CACHE BOOL "" FORCE)
    set(wxUSE_RICHTEXT OFF CACHE BOOL "" FORCE)
    set(wxUSE_RIBBON OFF CACHE BOOL "" FORCE)
    set(wxUSE_MEDIACTRL OFF CACHE BOOL "" FORCE)
    set(wxUSE_DEBUGREPORT OFF CACHE BOOL "" FORCE)
    set(wxUSE_WAYLAND OFF CACHE BOOL "" FORCE)
    message("Configuring wxWidgets...")
    FetchContent_MakeAvailable(wx)

    # With the EGL backend disabled, GLX is wxGLCanvas's only backend under GTK3, and wx only
    # enables it if its GDK_WINDOWING_X11 check passes. If that check fails, wx 3.4 still builds,
    # but with no GL backend: wxGLBackend::Init() falls off its end and the editor crashes
    # creating the room viewer's GL canvas when a ROM is opened. A failed check is cached, so
    # it also survives later reconfigures - stop here instead.
    if(UNIX AND NOT APPLE AND wxBUILD_TOOLKIT STREQUAL "gtk3" AND NOT wxHAVE_GDK_X11)
        message(FATAL_ERROR
            "wxWidgets did not detect GDK X11 support, so wxGLCanvas would have no OpenGL "
            "backend (GLX) and the editor would crash when opening a ROM.\n"
            "Make sure the GTK 3 development files are installed (gdk/gdk.h must be found), then "
            "clear the cached check and reconfigure:\n"
            "    cmake -U 'wxHAVE_GDK_*' ${CMAKE_BINARY_DIR}")
    endif()
endfunction()

function(InstallGlew)
    message("Fetching GLEW sources...")
    FetchContent_Declare(
        glew-cmake
        GIT_REPOSITORY https://github.com/Perlmint/glew-cmake.git
        GIT_TAG "glew-cmake-2.2.0"
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
    )
    set(glew-cmake_BUILD_SHARED ${LANDSTALKER_BUILD_SHARED} CACHE BOOL "" FORCE)
    set(glew-cmake_BUILD_STATIC ${LANDSTALKER_BUILD_STATIC} CACHE BOOL "" FORCE)
    set(ONLY_LIBS ON CACHE BOOL "" FORCE)
    set(USE_GLU OFF CACHE BOOL "" FORCE)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    message("Configuring GLEW...")
    FetchContent_MakeAvailable(glew-cmake)

    if(${LANDSTALKER_BUILD_STATIC})
        add_library(GLEW::GLEW ALIAS libglew_static)
    else()
        add_library(GLEW::GLEW ALIAS libglew_shared)
    endif()
endfunction()

function(InstallGTest)
    message("Fetching GoogleTest sources...")
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.14.0
    )
    message("Configuring GoogleTest...")
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endfunction()

function(InstallDependencies)
    IF(${INSTALL_DEPS})
        InstallZlib()
        InstallLibpng()
        InstallPugixml()
        InstallYamlcpp()
        InstallGlew()
        # InstallBoost()
        InstallWxwidgets()
        if(${LANDSTALKER_BUILD_TESTING})
            InstallGTest()
        endif()
    else()
        message(STATUS "Skipping dependency installation as per user request")
        find_package(wxWidgets REQUIRED core base adv xrc propgrid aui xml gl stc)
        find_package(ZLIB CONFIG REQUIRED)
        find_package(PNG CONFIG REQUIRED)
        find_package(yaml-cpp CONFIG REQUIRED)
        find_package(PUGI CONFIG REQUIRED)
        find_package(GLEW REQUIRED)
        find_package(Boost CONFIG REQUIRED)
        if(${LANDSTALKER_BUILD_TESTING})
            find_package(googletest CONFIG REQUIRED)
        endif()
        include(${wxWidgets_USE_FILE})
    endif()
endfunction()

# Only the audio backend is needed for live Cube previews.
function(InstallEditorAudio)
    if(NOT INSTALL_DEPS)
        find_package(SDL3 3.2 CONFIG REQUIRED)
        return()
    endif()
    FetchContent_Declare(sdl3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG b31c4b70b3031dc4eb873612d65595a31b439a30
        EXCLUDE_FROM_ALL
    )
    set(SDL_SHARED OFF)
    set(SDL_STATIC ON)
    set(SDL_TEST_LIBRARY OFF)
    set(SDL_UNIX_CONSOLE_BUILD ON)
    set(SDL_VIDEO OFF)
    set(SDL_RENDER OFF)
    set(SDL_GPU OFF)
    set(SDL_CAMERA OFF)
    set(SDL_DIALOG OFF)
    FetchContent_MakeAvailable(sdl3)
endfunction()
