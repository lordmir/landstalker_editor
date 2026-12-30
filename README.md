# Landstalker Editor

A tool for extracting, viewing, editing and re-inserting the various data structures and code found in the Landstalker disassembly amd ROMs.

This tool can work with assembly files from the Landstalker Disassembly project: [Landstalker Disassembly](https://github.com/lordmir/landstalker_disasm) - It can open one of the top-level ASM files for the desired region (e.g. `landstalker_us_expanded.asm`). This is the best way to edit the game, and this way offers the most flexibility and features (for example, full script editing). Each region's top-level ASM file comes with an `expanded` variant - this expands the available ROM space to 4MB, double the original 2MB, which offers a lot more room for expansion. The editor will run the build process to create the ROM file automatically on save, however it can be built directly by running `build.bat` or `build.sh` in the `landstalker_disasm` folder with the appropriate arguments. See [here](https://github.com/lordmir/landstalker_disasm/blob/master/README.md) for more details.

For disassembly 1.0, open the top-level ASM file for your region. On open, save and build, the editor follows the selected source’s `include` directives. It offers to recover missing `assets_packed/` files only for active `incbin` references listed in the regional ROM manifest. Commented lines, inactive branches and unrelated source files are ignored. For recovery, select the matching original, unmodified 2 MiB ROM. You can select a Steam `.SGD` file directly. The editor verifies the ROM and extracts only missing files, preserving existing edits. Standard and expanded projects share the same assets. Keep the original ROM outside the build output directory to avoid overwriting it when assembling.

When you save as assembly into an empty directory, the editor clones the disassembly (default tag `v1`). It fills in missing assets from the open project or original ROM, reads the regional file paths from the cloned assembly, then writes your edits. When converting a ROM, the editor opens the saved ASM project automatically so you can edit script tables immediately. Subsequent saves update the assembly directory. If the project cannot be reopened, the ROM session stays open.

This tool can also work with the six unedited retail ROM versions. However, the editor is far more restricted in this mode, and editing ROM files directly can be risky as there is less space available for modifications. ROM files built elsewhere (e.g. from the assembly) will not work with the editor - the editor relies on fixed addresses to find the relevant data sections, and the assembly process may reorganize sections internally - meaning the fixed ROM locations won't map to the expected data. It is always recommended to work with Assembly files instead of directly with ROMs if you are planning more complex editing.

Use **File → Save Assets ZIP…** to export the current ROM or assembly project as a Landstalker engine archive. The ZIP contains a root `manifest.yaml` and editable assets such as indexed PNGs, YAML, CSV and text files. Export includes pending edits and leaves the regular Save destination and unsaved changes intact. It requires no assembler or external extraction tool.

To edit an engine archive, use **File → Open** and select the ZIP. Choose the matching original ROM or top-level assembly file when prompted. Use the same revision and region that produced the archive. The base supplies data missing from the ZIP. The editor checks region and language, but cannot verify every difference between revisions.

**Save** updates the ZIP. **Save Assets ZIP…** switches to a new copy. Neither saves edits to the base. Only changes represented by engine assets can be saved in this mode. Open the base directly for native-only edits or ROM builds. The editor lists archive-only changes it cannot display, preserves their contents and blocks conflicting overwrites.

# Documentation / User Manual

Work-in-progress documentation [here](https://github.com/lordmir/landstalker_editor/wiki).

## Screenshot

![edit](landstalker_edit.png)

# Video Demonstrations

| [![Version 0.3.4 Demo](https://img.youtube.com/vi/KPmFZTG75sg/0.jpg)](https://www.youtube.com/watch?v=KPmFZTG75sg) | [![Version 0.2 Demo](https://img.youtube.com/vi/ozUC3DsCItQ/0.jpg)](https://www.youtube.com/watch?v=ozUC3DsCItQ) |
|--|--|
| Map and Sprite Editing Demo, version 0.3.4 | Text, Graphics, Room and Entity Editing Demo, version 0.2 |

## Current State of progress

| Asset                       | Viewable           | Editable           | Notes                                                      |
|-----------------------------|--------------------|--------------------|------------------------------------------------------------|
| Strings                     | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Character Script            | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Shop Script                 | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Tiles                       | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| 2D Maps                     | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Misc Graphics (Fonts, etc.) | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Palettes                    | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Blocksets                   | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| 3D Maps                     | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Heightmaps                  | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Room Entity Placement       | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Room Warp Placement         | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Chest Contents              | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Room Character Scripts      | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Room Flags                  | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Room Graphic Transitions    | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Entity Properties           | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Entity Behaviours           | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Room Triggers               | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Cutscenes                   | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Sprite Frames               | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Sprite Animations           | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Audio Samples               | :heavy_check_mark: | :heavy_check_mark: |                                                            |
| Music                       | :heavy_check_mark: | :heavy_check_mark: |                                                            |

## Importing indexed PNG images

Choose the command that matches what you want to replace. Both require an indexed PNG. RGB, RGBA and greyscale images are rejected even if they contain very few colours.

**2D map editor → File → Import 2D Image from Indexed PNG** replaces the map layout and its active tileset. Other maps using the same tileset will also see the new artwork. The importer pads the right and bottom edges with palette index 0 to fit the current tile dimensions. Identical tiles and their horizontal, vertical and combined flips share one tileset entry. The preview shows the padded dimensions, unique tile count and encoded map size.

The importer preserves the map base, offsets and compression format. For compressed maps it compares first-use, frequency and column-first tile orders, keeping the smallest encoding and favouring first use on ties. The tileset can hold up to 1,024 unique tiles, subject to the remaining tile indices above the map base. Compressed maps can be up to 255 cells per side. Raw maps have no size header, so their in-game dimensions must match the imported layout.

**Tileset editor → File → Import Tileset from Indexed PNG** replaces only the active tileset. It reads whole tiles from left to right, then top to bottom, using the current tile dimensions and bit depth. Check the preview and tile count before confirming. Animated tilesets retain their frame size and tile count.

Both commands offer the following palette options.

- **Use existing colours** leaves palette entries unchanged. This is the default.
- **Replace editable colours from PNG** updates the selected palette wherever it is used. Locked slots and entries missing from the PNG stay unchanged.
- **Add a new room palette from PNG** creates a separate palette and selects it for preview. Assign it to rooms separately in the room editor.

The preview shows the colours after conversion to Mega Drive precision. Room palettes accept entries 2 through 14. Tilesets with a custom colour mapping use the corresponding destination slots.

## Audio previews

Select a music track or sound effect in the Audio tree and press **Play**. **Pause** and **Resume** keep your position. **Restart** picks up your latest edits, including changes to instruments and PCM samples. **Stop** ends playback. Changing the selected entry or leaving the editor also stops playback.

In **Audio → Samples**, press **Play** on a row to preview it through Cube’s DAC using the current bank, offset, length and delay. Selecting another row’s Play button stops the previous preview.

Previews use the project's in-memory sound data. No export or ROM rebuild is needed.

## Bulk audio import and export

Select a music track and choose **File → Export All Music as YAML**. For sound effects, select an effect and choose **File → Export All SFX as YAML**. Each command writes one file per distinct entry, including unassigned entries. Music and effects can share a folder.

Use the corresponding **Import All** command to replace the current entries. Keep the exported filenames, even when renaming a track inside the YAML. The editor expects the complete set for the current bank layout and ignores unrelated files. Missing or invalid files cancel the import. Bank mappings, samples and instrument tables are managed separately.

## Credits

Thank you to [odrevet](https://github.com/odrevet) and [Wiz](https://github.com/wizardwhosaysni) for their support and encouragement with this project. Also, thank you to [Gufino2](https://www.romhacking.net/community/820/) for his work on the original hacking/translation tools for Landstalker, and the team behind [SF2DISASM](https://github.com/ShiningForceCentral/SF2DISASM) and the [SF2 Caravan](https://github.com/ShiningForceCentral/Caravan), which was the inspiration for this project.

Also, full credit given to the developers of the third-party libraries used for this project:
- [Cube Audio Driver](https://github.com/lordmir/cube_audio_driver)
- [SDL3](https://github.com/libsdl-org/SDL)
- [wxWidgets](https://wxwidgets.org/)
- [GLEW](https://github.com/nigels-com/glew)
- [pugixml](https://pugixml.org/)
- [yaml-cpp](https://github.com/jbeder/yaml-cpp)
- [libpng](https://www.libpng.org/pub/png/libpng.html)
- [zlib](https://www.zlib.net/)

And, of course, a big thank you to [Kan Naito](https://x.com/Kan_Naito_J) and the team at Climax for making the original game!

# Build

## Initialise Git submodules

```
git submodule update --init --recursive
```

## CMake

[CMake](https://cmake.org/) is a cross-platform build tool, allowing for (in theory) a more straightforward build process, regardless of the platform. All that is required is [CMake Version 3.28 or later](https://cmake.org/download/) and a C++ compiler / build environment (GCC and `build-essential` on Linux, or [Visual Studio Community Edition 2022](https://visualstudio.microsoft.com/vs/community/) on Windows).

To build, run the following commands from the top level directory of the source. For Linux:
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j32
cmake --install build --prefix ./install
```
Or for Windows:
```
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j32
cmake --install build --prefix ./install
```
(Replace `Release` with `Debug` for a debug build.)

The build executable will be put in the `install/bin` directory.

Note: this will automatically attempt to download and build all of the required dependencies. If you don't want this to happen, pass in the `-DINSTALL_DEPS=OFF` parameter to CMake - CMake will then attempt to locate the same dependencies from the system.

## GitHub Actions test data

The Linux and Windows workflows check out the v1 disassembly alongside the editor. Pull requests and builds without ROM secrets run the source-only tests. The script-tree integration tests also need extracted US assets.

To enable those tests on pushes and releases, configure the following Actions secrets in the **editor repository** using the [disassembly CI archive setup](https://github.com/lordmir/landstalker_disasm/blob/v1/README.md).

- `CI_ROMS_REPO` is the private repository name in `OWNER/REPOSITORY` format. Its `v1` release should contain `landstalker_roms.zip` with all six original ROMs.
- `CI_ROMS_TOKEN` is a fine-grained token with read-only Contents access to that repository.

For local tests, set `LANDSTALKER_DISASM_PATH` to a disassembly checkout with the US assets extracted.

## Docker

### Build the image

``` 
docker build -t landstalker_editor .
```

### Run a container 

Open bash inside the container

```
docker run --rm -it -v "$PWD":/workspace landstalker_editor bash
```

When inside the container the application can be build using `cmake . && make` (see `Linux build`)
or in one step:  

```
docker run --rm -it -v "$PWD":/workspace landstalker_editor sh -c "cmake . && make"
```

## Linux

### Packages

In addition to build-essential (compiler and make), the following libraries are required:
- [Cube Audio Driver](https://github.com/lordmir/cube_audio_driver)
- [SDL3](https://github.com/libsdl-org/SDL)
- [wxWidgets](https://www.wxwidgets.org/downloads/) (at least v3.2.2)
- [yaml-cpp](https://github.com/jbeder/yaml-cpp) (`libyaml-cpp-dev` via `apt get` on Ubuntu) (at least v0.7.0)
- libpng (`libpng-dev` via `apt get` on Ubuntu)
- zlib (`libz1g-dev` via `apt get` on Ubuntu)
- pugixml (`libpugixml-dev` via `apt get` on Ubuntu)
- GLEW (`libglew-dev` via `apt get` on Ubuntu)
- For SDL’s optional ALSA backend on Linux, install `libasound2-dev` before configuring SDL.
- cmake

It is recommended to have the following installed in addition to the above, in order to build assemblies:
- git
- wine
- kega-fusion

#### Build and Install wxWidgets (all distributions)

 1. Download the wxWidgets v3.2+ source from the [official website](https://www.wxwidgets.org/downloads/). Extract the contents of the tar file to a suitable location.
 2. Install the prerequisites (see the README.md file in the wxWidgets source). For Debian/Ubuntu, you will need to run this command:
    `# apt install libgtk-3-dev libgl1-mesa-dev libglu1-mesa-dev libgstreamer-plugins-base1.0-dev libcurl4-openssl-dev libwebkit2gtk-4.0-dev libpng-dev`
 3. Create a build directory:
    ```sh
    $ cd wxWidgets-3.2.2.1
    $ mkdir gtkbuild
    $ cd gtkbuild
    ```
 4. Run the configure script as follows:
    ```sh
    $ ../configure --with-gtk --disable-shared
    ```
    Add the `--enable-debug` option for a debug build.
 5. Build the source: (this can take some time)
    ```sh
    $ make -j8
    ```
 6. Install the built libraries:
    ```
    sudo make install
    sudo ldconfig
    ```
	
#### Build and Install yaml-cpp (all distributions)

 1. Download the yaml-cpp source from [GitHub](https://github.com/jbeder/yaml-cpp/releases). Extract the contents of the tar file to a suitable location.
 2. Make sure cmake is installed. For Debian/Ubuntu, you will need to run this command:
    `# apt install cmake`
 3. Create a build directory:
    ```sh
    $ cd yaml-cpp
    $ mkdir build
    $ cd build
    ```
 4. Run cmake as follows:
    ```sh
    $ cmake ..
    ```
    Add the `-D CMAKE_CXX_FLAGS_DEBUG='-g -D_GLIBCXX_DEBUG'` option for a debug build.
 5. Build the source:
    ```sh
    $ make
    ```
 6. Install the built libraries:
    ```
    sudo make install
    sudo ldconfig
    ```

### Build

 build using the Makefile by calling make

```sh
$ make
```

To build with debug symbols, use pass the DEBUG=yes parameter to make

```sh
$ make DEBUG=yes
```

## Windows

### Visual Studio 2019 (Community)

#### Prerequisites

##### Visual Studio Community 2022

Download and install [Visual Studio Community 2022](https://visualstudio.microsoft.com/vs/community/).

##### CMake

Download and install [CMake for Windows](https://cmake.org/download/).

##### WxWidgets

You will need to download and build the WxWidgets 3.2.2+ library (https://www.wxwidgets.org/). Download the Windows ZIP version and extract somewhere convenient (e.g. `C:\libraries\wxwidgets-3.3.3`). Note that the final extracted path cannot contain spaces.

Navigate to the extracted library directory (e.g. `C:\libraries\wxwidgets-3.3.3`) in a command prompt window. Run the following commands to build WxWidgets for x64:
```
cmake -A x64 -S . -B build_msw -DwxBUILD_SHARED=OFF -DwxUSE_LIBWEBP=OFF -DwxUSE_WEBVIEW=OFF -DwxUSE_RICHTEXT=OFF -DwxUSE_RIBBON=OFF -DwxUSE_MEDIACTRL=OFF -DwxUSE_DEBUGREPORT=OFF
cmake --build build_msw --target ALL_BUILD --config Release
cmake --install build_msw --config Release --prefix .
cmake --build build_msw --target ALL_BUILD --config Debug
cmake --install build_msw --config Debug --prefix .
```

Finally, we need to add an environment variable to tell Visual Studio where to find WxWidgets. Open the Start menu and type `environ`. Click on *Edit the System Environment Variables*, and click the *Environment Variables* button. Add a new **System** Environment Variable named `WX_WIN`, and set its value equal to the full path to WxWidgets (e.g. `"C:\libraries\wxwidgets-3.3.3"`). Click *OK* and exit out of the system properties windows.

Make sure that Visual Studio has been restarted so that it picks up the new environment variable.

##### LibPng and ZLib

You will need to obtain the LibPng 1.6.37 library - this can be found at https://download.sourceforge.net/libpng/lpng1637.zip. You will also need the ZLib source, download this from https://www.zlib.net/zlib-1.2.11.tar.gz.

Navigate to the ZLib library directory (e.g. `C:\libraries\zlib`) in a command prompt window. Run the following commands to build ZLib:
```
cmake -A x64 -S . -B build -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX=.
cmake --build build --target ALL_BUILD --config Release
cmake --install build --config Release
cmake --build build --target ALL_BUILD --config Debug
cmake --install build --config Debug
```

Once the ZLib build has completed, navigate to the LibPNG library directory (e.g. `C:\libraries\lpng1637`) in a command prompt window. Run the following commands to build LibPNG:
```
cmake -A x64 -S . -B build -DPNG_SHARED=OFF -DPNG_STATIC=ON -DZLIB_INCLUDE_DIR="C:/libraries/zlib/include" -DZLIB_LIBRARY="debug;C:/libraries/zlib/lib/zlibstaticd.lib;optimized;C:/libraries/zlib/lib/zlibstatic.lib" -DCMAKE_INSTALL_PREFIX=.
cmake --build build --target ALL_BUILD --config Release
cmake --install build --config Release
cmake --build build --target ALL_BUILD --config Debug
cmake --install build --config Debug
```
**Note:** Change the `C:/libraries/zlib` paths to wherever ZLib was installed to.

Finally, we need to add two environment variables to tell Visual Studio where to find libpng and zlib. Open the Start menu and type `environ`. Click on *Edit the System Environment Variables*, and click the *Environment Variables* button. Add a new **System** Environment Variable named `LIBPNG_PATH`, and set its value equal to the full path to libpng (e.g. `"C:\libraries\libpng1637"`). Also add a new **System** Environment Variable named `ZLIB_PATH`, and set its value equal to the full path to zlib (e.g. `"C:\libraries\zlib"`). Click *OK* and exit out of the system properties windows.

Make sure that Visual Studio has been restarted so that it picks up the new environment variable.
	
#### Yaml-cpp

1. Download the yaml-cpp 0.9.0+ source as a zip file from [GitHub](https://github.com/jbeder/yaml-cpp/releases).
2. Extract the contents of the zip file to a suitable location (e.g. C:\libraries).
3. Open a command prompt window and navigate to the extracted files:
   ```
   cd \libraries\yaml-cpp
   ```
4. Run cmake as follows:
    ```
   cmake -A x64 -S . -B build -DYAML_BUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX=.
   cmake --build build --target ALL_BUILD --config Release
   cmake --install build --config Release
   cmake --build build --target ALL_BUILD --config Debug
   cmake --install build --config Debug
   ```
 5. Finally, we need to add an environment variable to tell Visual Studio where to find yaml-cpp. Open the Start menu and type `environ`. Click on *Edit the System Environment Variables*, and click the *Environment Variables* button. Add a new **System** Environment Variable named `YAMLCPP_PATH`, and set its value equal to the full path to yaml-cpp (e.g. `"C:\libraries\yamlcpp-0.9.0"`). Click *OK* and exit out of the system properties windows.
 
#### PugiXML

 1. Download the pugixml 1.16+ source as a zip file from the [PugiXML website](https://pugixml.org/).
 2. Extract the contents of the zip file to a suitable location (e.g. C:\libraries).
 3. Open a command prompt window and navigate to the extracted files:
    ```
    cd \libraries\pugixml-1.6
    ```
 4. Run cmake as follows:
    ```
   cmake -A x64 -S . -B build -DBUILD_SHARED_LIBS=OFF -DPUGIXML_USE_POSTFIX=ON -DCMAKE_INSTALL_PREFIX=.
   cmake --build build --target ALL_BUILD --config Release
   cmake --install build --config Release
   cmake --build build --target ALL_BUILD --config Debug
   cmake --install build --config Debug
	```
 5. Finally, we need to add an environment variable to tell Visual Studio where to find pugixml. Open the Start menu and type `environ`. Click on *Edit the System Environment Variables*, and click the *Environment Variables* button. Add a new **System** Environment Variable named `PUGIXML_PATH`, and set its value equal to the full path to pugixml (e.g. `"C:\libraries\pugixml-1.6"`). Click *OK* and exit out of the system properties windows.

#### GLEW
 1. Download the glew-cmake 2.2.0+ source as a zip file from [GitHub](https://github.com/Perlmint/glew-cmake/releases) (or `git clone` it).
 2. Extract the contents of the zip file to a suitable location (e.g. C:\libraries).
 3. Open a command prompt window and navigate to the extracted files:
    ```
    cd \libraries\glew-cmake-2.2.0
    ```
 4. Run cmake as follows:
    ```
    cmake -A x64 -S . -B build -Dglew-cmake_BUILD_SHARED=OFF -Dglew-cmake_BUILD_STATIC=ON -DONLY_LIBS=ON -DUSE_GLU=OFF -DCMAKE_INSTALL_PREFIX=.
    cmake --build build --target ALL_BUILD --config Release
    cmake --install build --config Release
    cmake --build build --target ALL_BUILD --config Debug
    cmake --install build --config Debug
    ```
    `ONLY_LIBS=ON` skips the utility executables, and `glew-cmake_BUILD_SHARED=OFF` skips the DLL, leaving only the static library (`glew.lib`/`glewd.lib`) built.
 5. Finally, we need to add an environment variable to tell Visual Studio where to find GLEW. Open the Start menu and type `environ`. Click on *Edit the System Environment Variables*, and click the *Environment Variables* button. Add a new **System** Environment Variable named `GLEW_PATH`, and set its value equal to the full path to GLEW (e.g. `"C:\libraries\glew-cmake-2.2.0"`). Click *OK* and exit out of the system properties windows.

### Build

Open the VS2019 solution file in landstalker_gfx\VC2019. Make sure that the appropriate configuration has been set (e.g. "Debug x64") and hit Ctrl+Shift+B to build.

## Disclaimer

AI tooling was used to assist in the development of this project. The overall design and most of the logic was created by hand. AI tool use has enabled this project to be developed and debugged much quicker, allowing for more frequent updates and new features - especially as I am only able to commit a small amount of time to this project amongst my other commitments.
