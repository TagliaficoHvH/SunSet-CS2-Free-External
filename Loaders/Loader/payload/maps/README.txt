==============================================================================
Infernium CS2 - Map Collision Setup Guide (For Any Map)
==============================================================================

How to add any map (Dust 2, Inferno, Nuke, Anubis, Ancient, Vertigo, etc.):

STEP 1: Open the Map in Source 2 Viewer (VRF)
---------------------------------------------
1. In Source 2 Viewer, click 'File' -> 'Open'.
2. Navigate to your CS2 game directory:
   Steam\steamapps\common\Counter-Strike Global Offensive\game\csgo\maps\
3. Select the map's VPK file:
   - de_dust2.vpk
   - de_inferno.vpk
   - de_nuke.vpk
   - de_anubis.vpk
   - de_ancient.vpk
   - de_vertigo.vpk

STEP 2: Locate the Collision Model
----------------------------------
Inside the VPK tree on the left, navigate to:
   maps/<map_name>/
Locate:
   world_physics.vmdl_c

STEP 3: Decompile & Export as Text
----------------------------------
1. Right-click on 'world_physics.vmdl_c'.
2. Select: "Decompile & Export" (or double click to open the text view and click Export).
3. Save the exported text file into this 'maps/' folder as:
   maps/<map_name>.vphys
   (e.g., maps/de_dust2.vphys, maps/de_inferno.vphys, etc.)

STEP 4: Conversion to .opt
--------------------------
You have two options:
Option A (Automatic):
   Just run Infernium CS2! Whenever you play on that map, Infernium will 
   automatically convert <map_name>.vphys into <map_name>.opt on the fly.

Option B (Instant CLI / Pre-bake):
   Open a terminal in the 'maps/' folder and run:
      python convert_map.py
   or:
      python convert_map.py de_dust2.vphys de_dust2
   This generates both de_dust2.opt and dust2.opt with 100% collision coverage
   (all terrain meshes + all convex hull boxes and crates).
==============================================================================
