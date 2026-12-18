# SunSet

CS2 External cheat + Loader — **free, open source and fully local**.
No accounts, no servers, no telemetry.

- Discord: https://discord.gg/cFv8GGywkw
- YouTube: https://www.youtube.com/@TagliaficoHvH123

---

## For users

You only need two things in the same folder:

Download from Releases

```
SunSetLoader.exe
payload/
├── SunSetCS2.exe
├── cs2-dumper.exe
├── maps/
├── meshes/
└── meshes2/
```

1. Run **`SunSetLoader.exe` as administrator**.
2. Click **Start** → select **Counter-Strike 2 External** → **Launch**.
   - If CS2 isn't running, the loader opens it through Steam and waits.
   - The cheat generates fresh offsets automatically during launch.
3. In game, press **INSERT** to open/close the menu.

> If you see **"OFFSET DUMP FAILED"**, make sure CS2 is fully loaded at the main menu and restart the cheat.

---

## For developers

Requirements: Visual Studio 2022 (Desktop C++), Windows 10/11 x64, CS2 via Steam.

Everything needed is in the repo, including the ready-to-use `payload/` folder at `Loaders/Loader/payload/`.

1. **Cheat**: open `Games/CS2/CS2 External/Infernium CS2.sln` → config `Local` / `x64` → output `x64/Local/SunSetCS2.exe`.
   - Post-build copies the exe automatically into `Loaders/Loader/payload/`.
2. **Loader**: open `Loaders/Loader/Infernium Loader.sln` → config `No Protection` / `x64` → output `Loaders/Loader/Build/SunSetLoader.exe`.
   - Post-build copies `Loaders/Loader/payload/` automatically next to the exe (`Build/payload/`).
3. Run `Build/SunSetLoader.exe` as administrator → Start → Launch.

To release: zip `SunSetLoader.exe` + `payload/` and upload as a GitHub Release.
