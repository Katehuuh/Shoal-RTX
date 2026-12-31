# Shoal RTX

Real-time physics and ray tracing in one C++ demo for Windows: sand, waves, foam, glass, cloth, fire, falling trees, marbles and thousands of ragdolls.

https://github.com/user-attachments/assets/d6e0acb0-0f20-4c65-b14d-750a1f8a993b

Left: the original engine videos. Right: Shoal RTX. 92 seconds, with sound.

## Download

**[Shoal-RTX.zip](https://github.com/Katehuuh/Shoal-RTX/releases/latest/download/Shoal-RTX.zip)** (551 MB). Unzip it and start `Shoal.exe`. The first start takes up to a minute.

- Windows 10 or 11, 64 bit
- Best on an NVIDIA RTX card. Without ray tracing it uses a simpler picture.

## Controls

| Input | Action |
| --- | --- |
| W A S D, mouse, Shift | walk, look, run |
| G, Q, E | fly, down, up |
| 1 to 9, left click | choose and throw: stone, steel ball, wood block, ring, figure, glass, brittle glass, spring cube, elastic prism |
| Right button | pick up and carry |
| B | burst of 88 objects |
| Z, X | dig or raise sand |
| C, F, Y | chop the palm, camp fire, big wave |
| T, R, V | slow motion, start again, next view |
| Home | chapter menu |
| Ctrl + 1 to 8 | the showcases from the video |
| F1 | all controls |

## Build

Visual Studio 2022, CMake 3.24 and the CUDA toolkit 12.8 are needed. CMake fetches Jolt Physics and the OptiX headers. Put the `palace` folder from the download next to this folder, then run `Build.cmd`.

## Thanks

- The original videos and the idea: Olivier St-Laurent [1](https://youtu.be/xIOm2qzDXF4) [2](https://youtu.be/c2u4i48IZtM) [3](https://youtu.be/ZLHdlUfbmtU) [4](https://youtu.be/TfgfojWqZpM) [5](https://youtu.be/8AB-Yu6yB_w) [6](https://youtu.be/pRxf0iEnzio) [7](https://youtu.be/XVcPt_oaKs4) [8](https://youtu.be/ykfKtcux1r0) [9](https://youtu.be/QNW56yUrcsA)
- Code: gpt-6.3-astra, opus-5.6
- [Jolt Physics](https://github.com/jrouwe/JoltPhysics), [NVIDIA OptiX](https://developer.nvidia.com/rtx/ray-tracing/optix)
- Scenes: Intel Sponza and Jungle Ruins, scanned rocks. Credits are in the `palace` folder of the download.
