# LiquidGlass Live

A draggable glass lens for **Windows 11 on ARM64 and x64**. Slide the rim across a desktop shortcut or the boundary between two windows. The icon and dividing line bend at the edge while the center stays at its original scale.

[简体中文](README.md) · [How it works, in Chinese](Live/README.md) · [Test notes, in Chinese](Live/DEBUG.md) · [MIT](LICENSE)

![A rounded glass panel refracts the grid across two windows](media/Panel-rest.png)

| Pill | Circle |
| --- | --- |
| ![Pill-shaped lens](media/Pill-rest.png) | ![Circular lens](media/Circle-rest.png) |

## Build and run

Install Visual Studio 2022 with Desktop development with C++, MSVC v143 and a Windows 11 SDK with C++/WinRT headers. ARM64 builds need the ARM64 toolset. Open the developer command prompt for your target architecture and run these commands from the repository root.

~~~bat
Live\Compile.cmd
Start.cmd
~~~

Alternatively, open [GlassLive.vcxproj](Live/GlassLive.vcxproj), select ARM64 or x64 and press F5. The repository contains source code only. The native executable runs without administrator privileges or a separate Windows App SDK installation.

## Try it

Press **G** to open a moving grid. Drag the lens over a grid line and press **Space** to compare with the original. Press **G** again to return to the desktop. Place the rim over an icon, then press **I** to toggle desktop refraction.

| Input | Action |
| --- | --- |
| Left drag, scroll wheel | Move the lens, adjust refraction strength |
| **1**, **2**, **3** | Panel, pill, circle |
| **B**, **M** | Cycle focus, toggle animated transitions |
| **D**, **G** | Toggle the color demo or moving grid |
| **Space**, **0** | Compare the original, keep only the surface and shadow |
| **T**, **R** | Toggle always-on-top, restore defaults |
| **F2**, **Esc** | Inspect source status, exit |

## Rendering

C++20, Win32, DWM thumbnails and Windows composition handle live content. Each window contributes its visible parts. The lens combines neighboring regions during a drag, then restores detail at rest. Compare the [moving](media/Panel-drag.png) and [stationary](media/Panel-rest.png) views.

The application does not record the desktop, capture screenshots, enumerate icon names or create a Direct3D device. Windows may use the GPU for composition. Protected areas and the taskbar stay at native scale. Desktop refraction depends on a visible Explorer icon host. Remote sessions and third-party shells may limit it. Fine lines can show steps during motion.

## Tests

Close any running lens. After building, run `Check.cmd`. Success returns `21` and reports desktop source availability separately. For the full suite, run `Live\tests\Run.cmd` in a Visual Studio developer prompt on an interactive Windows desktop. Version 1.7 was tested on Windows 11 ARM64, with the x64 build running under emulation.

## License

[MIT](LICENSE). See [third-party notices](THIRD_PARTY_NOTICES.md).
