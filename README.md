# gorilla-engine

The Gorilla component runtime, viewer and game entry points. The other Gorilla repositories are sibling checkouts by default. Set `GORILLA_WORKSPACE` in CMake to use another directory.

## Linux viewer

Install a C++20 compiler, CMake 3.23 or newer, Vulkan 1.3 loader and headers, XCB development headers and DXC. The window backend uses XCB directly. The offscreen tests use the same Vulkan renderer without a display.

```sh
./build.sh generate Release
./build.sh test Release
./build.sh Release
./build/Release/gorilla-viewer
./build/Release/gorilla-viewer --live resources/asset
```

Each split repository has `build.sh` and `build.bat`. Use `generate` to create the CMake project files, `test` to build and run the named CTest cases, and `build` to build the library or application. The shell script selects Ninja for a new build directory when available. CMake selects the Windows generator. Both scripts honor `CMAKE_GENERATOR` and reuse the generator in an existing build directory.

If `dxc` is outside PATH, set `-DGORILLA_DXC=/path/to/dxc` when generating the project. The viewer uses Alt + left drag to orbit and Alt + right drag to zoom. Use `--camera free` to select the `free` object in the viewer world, with WASD and Q/E for movement. The C++ camera components live under `src/engine/component/script/camera` and are linked into the viewer and game.

## Packaging

```sh
cmake --build build/Release --target package-game
./build/Release/package/gorilla-game
```

`resources/asset` holds the engine's authored viewer assets. Test fixtures live in the repository that reads them. To customize the demo, keep the viewer layout under a project asset root and pass that root to the viewer via `--live` or to `gorilla-pack`.

The `cook-assets` target writes `resources/cooked` into the build tree. The live viewer checks source assets and their dependencies for edits and keeps the last working scene if cooking fails. The game reads `resources/cooked` beside the executable. `-DGORILLA_ENGINE_TOOLS=OFF` builds the cooked-only executable without DXC or the source asset importers. Supply the cooked directory from a tools-enabled build.

In GorillaEngine, Viewer and Editor defined `GORILLA_EDITOR` for source cooking and asset reload, while Game loaded staged assets. Editor's Build command loaded project worlds to cook their dependencies, copied user and intrinsic assets, wrote `Component.bin` and `Core.bin`, and staged the game executable. `package-game` provides the equivalent staging flow for the viewer scene. [Legacy build targets](https://github.com/YoannLaala/GorillaEngine/blob/2745b65/Premake/Solution/Engine.lua) · [Legacy Build command](https://github.com/YoannLaala/GorillaEngine/blob/release/Sources/Engine/Editor/Component/Controller/EditorController.cpp)

The intrinsic sphere was converted from `GorillaEngine@2745b65:Resources/Asset/Mesh/Sphere.fbx`. Its GLB has 4,900 triangles after triangulation and retains the source positions, normals and legacy UV convention. The environment fixture is a six-face cubemap under `resources/asset/texture/environment/`.

## Cookers

Both live cooking and `gorilla-pack` use the same recipes. `gorilla-asset` owns `AssetManager`, GLB and image import, and cubemap assembly. `gorilla-graphics` owns HLSL-to-SPIR-V compilation. `gorilla-engine` owns the world format. The `.world` source is JSON containing named objects, their component types, and per-object properties. The cook resolves those types against the linked C++ components and writes a binary world.

Add a native component by compiling its C++ source into the application and registering its `ComponentType`. A world selects that type by name. For example, the `orbital` object attaches `Node`, `Camera`, and `CameraOrbital` and passes speed and distance limits to `CameraOrbital` in its `properties` object. Vector properties use `x`, `y`, and `z` fields.

| Legacy `AssetDescriptor.json` entry | Split implementation |
| --- | --- |
| Mesh (`fbx`) | Static mesh import from `glb` |
| Texture and CubeMap (`dds` on `release`) | Common image formats and a `cmb` list of six faces in Vulkan face order |
| Shader (`hlsl`) | DXC compilation of vertex and fragment HLSL |
| Effect (`fx`), Material (`mat`) | The viewer uses explicit shader stages and metallic and roughness values |
| World (`world` via Json2Binary) | Versioned viewer scene built from JSON |
| Module (`module`) | Intrinsic components are compiled and linked into the viewer and game |

The legacy `.fx`, `.mat`, `.module`, and DDS formats, legacy project world compatibility, and `ComponentDescriptor.json` reflection still need ports. FBX, HTML, and editor assets are outside this migration. [Release asset descriptors](https://github.com/YoannLaala/GorillaEngine/blob/release/Resources/Database/AssetDescriptor.json)

## Runtime libraries

Configure with `-DGORILLA_ENGINE_RUNTIME=ON` to include the ozz, Jolt, miniaudio and FFmpeg tests and the `gorilla-player` target. FFmpeg development libraries must be visible to pkg-config. The player accepts a local media file and `--silent` for playback without an audio device. `gorilla-media` demuxes the container and decodes the streams. The player presents video through `gorilla-graphics` and feeds PCM into `gorilla-audio` for device output. Game audio can use the mixer directly.

The split repositories are GPL-3.0. Ozz and Jolt are MIT, miniaudio offers a public-domain or MIT-0 choice, and Dear ImGui is MIT. FFmpeg is open source under LGPL-2.1-or-later in its default configuration. Its effective license depends on build options and enabled libraries. Check the FFmpeg configuration used in a distribution. The Linux distribution build used for testing enables GPL. [Ozz](https://github.com/guillaumeblanc/ozz-animation/blob/master/LICENSE.md) · [Jolt](https://github.com/jrouwe/JoltPhysics/blob/master/LICENSE) · [miniaudio](https://github.com/mackron/miniaudio/blob/master/LICENSE) · [Dear ImGui](https://github.com/ocornut/imgui/blob/master/LICENSE.txt) · [FFmpeg](https://ffmpeg.org/legal.html)

The existing repositories cover the viewer. A future `gorilla-editor` can own project editing and plug into `gorilla-ui`, the optional ImGui wrapper.
