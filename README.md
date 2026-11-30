# VanaView

VanaView is an Ashita v4 graphics plugin for Final Fantasy XI. Extend the view of terrain and scenery, adjust fog and shadows, and reduce shimmer on grass, leaves and distant ground textures.

## Install or update

1. Download the ZIP from the [latest release](https://github.com/By-T0r/VanaView/releases/latest).
2. If VanaView is running, enter `/unload vanaview`. Extract the ZIP into your Ashita folder so the DLL lands in `plugins/VanaView.dll`.
3. Enter `/load vanaview`, then `/vv` to open the panel. Start with the zone preset and click **Apply** to save any changes.

## Compatibility

Tested on **retail FFXI**, **HorizonXI**, **PhoenixXI** with **Phoenix Lighting disabled**, and **LandSandBoat servers** using the standard renderer. VanaView is approved for use on PhoenixXI. The **ZenithXI renderer (ZenithGfx)** is incompatible.

Unload the **drawdistance** addon with `/addon unload drawdistance` and remove it from your startup script. If it already changed distances this session, restart the game before using VanaView. The separate **distance** addon for target distance is compatible.

VanaView verifies the graphics routines it needs at startup. If a required routine is missing or has more than one match, the plugin stops before applying effects.

## Choose what to draw

| Setting | What it changes |
| --- | --- |
| **Draw distance** (1–40) | How far you can see terrain such as hills and ridges. |
| **Object range** (1×–10×) | How far away trees, rocks and other map objects can appear. The slider moves in 0.1× steps. |
| **Map LoD** and **Fog** | **Full** keeps visible objects at their highest available detail. **Game** fog preserves the weather’s usual visibility. **Distance** fog follows draw distance. |
| **Enable terrain extension** | Keeps more distant terrain visible as you turn. **Supplemental fill** can add scenery on maps with an eligible terrain pass. |
| **Include small scenery** and **Include far copies** | With fill active, these include small details or extra copies flagged by the map. Far copies can restore background branches in Yuhtunga at a cost to FPS. Some nearby foliage also uses that flag. |
| **Ground mipmaps** and **Foliage mipmaps** | Reduce texture shimmer as you move. With dgVoodoo, set **DirectX → Mipmapping** to **App driven**. |

Use **Disable effects** and **Enable effects** to compare. The in-game **Quick guide** covers the remaining controls, including shadows and **Reuse draw queries**.

## Zone profiles

**Use zone profiles** starts on for new installs. Each zone starts with its expansion preset. Click **Apply** to save an override or **Restore zone defaults** and **Apply** to return to the preset. To edit global defaults, turn profiles off, edit and apply, then turn profiles back on and apply again.

<details>
<summary>Expansion presets</summary>

| Zone group | Draw distance | Object range | Supplemental fill | Include small scenery | Include far copies |
| --- | ---: | ---: | --- | --- | --- |
| Original | 16 | 2× | On | On | On |
| Rise of the Zilart | 5 | 2× | On | Off | On |
| Chains of Promathia | 12 | 3× | On | On | On |
| Treasures of Aht Urhgan | 1 | 2× | On | On | Global |
| Wings of the Goddess | 5 | 2× | On | On | Off |
| Abyssea | 17 | 1.5× | On | On | Global |
| Adoulin and other areas | 1 | 3× | Global | Global | Global |

**Global** uses your global setting. Original and Rise of the Zilart zones enable terrain extension by default. Other groups inherit the global extension setting. Shadows and draw query reuse apply across all zones.

</details>

<details>
<summary>In-game screenshots</summary>

### East Ronfaure

Look along the bend in the path to see the difference in tree detail and the amount of undergrowth drawn. Both screenshots use **Game** fog.

| 1× Object range · Game LoD | 2× Object range · Full LoD |
| --- | --- |
| [![Forest path with fewer trees around the bend](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/4724ec66858db776447a3146e3b7adc154ea3829/forest-game-preview.png)](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/25697a93ea4f09fb67d6dd86b4ef254f74ec77f2/forest-game.png) | [![Additional trunks and undergrowth along the same path](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/38cc28e8c711c63ed645bbf5ea8d1b732cb4086f/forest-full-preview.png)](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/f00d4e9693fd01dd13814ff4f270861ac9f495ef/forest-full.png) |
| Ground and foliage mipmaps off | Ground and foliage mipmaps on |

### La Theine Plateau

Look at the orange trees on the left and the ridge beyond the fence. With **Game** fog, the trees fade into the mist. **Draw distance** is 20 in both screenshots. The presets also differ in object range, model detail and mipmaps.

| Distance fog | Game fog |
| --- | --- |
| [![Orange trees and a distant ridge visible through the rain](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/41dc9b9823621ce0a5f66515b8164b0402d21212/plateau-distance-preview.png)](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/995e5054569452c03f96c9d6b2aaa1ee87ccb076/plateau-distance.png) | [![The same tree line fading into the mist](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/22d23628b467d413c715fcf7a6a92cdc4244ffd1/plateau-game-preview.png)](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/0937c2c989d11ec3468352ca369987f38e195481/plateau-game.png) |
| 1× Object range, Game LoD, mipmaps off | 2× Object range, Full LoD, mipmaps on |

### Terrain Extension

| Valkurm Dunes |
| --- |
| [![Distant ridgeline visible across the horizon in Valkurm Dunes](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/a12f513e4bf6edfa8991aa6f77de9e452f093a66/valkurm-dunes-terrain-extension-preview.png)](https://gist.githubusercontent.com/By-T0r/eec3906fc83c1fe9d019cf0ec0b0d1e4/raw/e45f6163d313b620684a9bca0c4158770a6447cc/valkurm-dunes-terrain-extension.png) |
| Terrain extension enabled. The distant ridgeline stays visible across the horizon. |

</details>

## Troubleshooting

- **Check your settings.** Enter `/vv status` for visibility settings, `/vv mip status` for mipmap counters, or `/vv help` for commands.
- **Report a stutter.** Soon after it happens, open `/vv` and click **Diagnostic report** (**Save report** with friendly descriptions). Chat shows the file under `logs/VanaView`. Review it and attach it to a [GitHub issue](https://github.com/By-T0r/VanaView/issues) with the zone and what you were doing.

<details>
<summary>Build from source</summary>

Install the Visual Studio 2022 x86 C++ build tools and set `ASHITA_SDK` to the directory containing `Ashita.h` for interface 4.30. Run `./build.ps1` to build `dist/VanaView.dll`, or `./build.ps1 -Test` to run regressions. Optional fixtures and arguments are listed in [build.ps1](build.ps1). Use [Verify-Release.ps1](tools/Verify-Release.ps1) to rebuild a committed candidate in a fresh checkout and compare its DLL.

</details>

**Credits.** rockerudon created VanaView. By-T0r maintains this fork. [MIT License](LICENSE)
