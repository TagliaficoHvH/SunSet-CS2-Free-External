axum — external player chams (source)
======================================

What this is
------------
External overlay chams for CS2. Reads game memory, draws GLB player meshes
with visible / hidden colors.

Package layout
----------------------------------------
axum.exe                   Prebuilt (Release x64)
source/axum/project/       C++ source + vendor (imgui, zdraw, cgltf)
source/axum/axum.vcxproj   Visual Studio 2022 project (Release | x64)
meshes/                    GLB player models (required at runtime)
meshes2/                   Extra player GLB variants

Quick start
-----------
1. Extract BOTH zip files to one folder (same directory).
2. Open Counter-Strike 2.
3. Run axum.exe as administrator.
4. INSERT — menu, END — quit

Build (optional)
----------------
1. Open source/axum/axum.vcxproj in Visual Studio 2022.
2. Configuration: Release, Platform: x64.
3. Build. Output: axum.exe next to meshes/.

Copy meshes/ and meshes2/ beside axum.exe before running.

Controls
--------
INSERT — menu
END    — quit

Offsets
-------
utilities/offsets/axum_offsets.hpp — client.dll offsets from cs2-dumper.
Labeled for game build 14164 (2026-05-22). Update after Valve patches or
chams will not attach / will crash.
