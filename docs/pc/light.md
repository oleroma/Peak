# Light and rendering: what to do on the PC

Bring-up of the new light in Unreal. Not compiled yet when this was written.

## Order

1. Stay on Unreal 5.7.1.
2. Close Unreal. Fetch the branch, `git lfs pull`, `python Tools/assets/fetch.py` (0 problems expected).
3. Build (step 1 of `Tour Peak.bat` does the same). Likely errors are listed below, each with its remedy.
4. Start the editor once by hand and wait until no shaders and no assets are being prepared any more (lower right). This start makes the new master materials, bakes the block and all generated furniture as real meshes, and imports the fires. It takes long once.
5. Import, with the editor closed, in this order:
   - `peak_assets.py --only People Weapons --again` 
   - `peak_assets.py` without `--only`: everything that is new or changed. That covers Street, Surfaces (with the new road map), Props, the pictures for furniture, Fire, Sky and at the end glass, lacquer, lamps and screens. A second run right after it must say that nothing was imported and `0 failed`.
6. (Nothing.)
7. Before the tour, one line in `Tools/tour/switches.txt`: `spots: s01_office, s04_restaurant, s05_fallen_tower, s13_quiet_crossing, s16_street`. The tour then also measures in the restaurant and on the way across, with and without bounced light ("No Lumen" in the table), on High and on Low. Send that table first.
   Then double-click `Tour Peak.bat`. It builds, imports what is missing, photographs 51 places and measures two fights by itself, first on High, then on Low, and opens one page with pictures, frame times, the worst 1 %, video memory and what every feature costs. Half an hour, up to two hours the first time. Nobody has to play, but nothing else should run. Logs: `build\logs\tour_*`.
8. Send `Saved\Tour\<date>\` (tour.html and its pictures) back, or at least High's s01, s03, s04, s06, s15, s16, c01 to c04 and the tables.

Low on the 780M: start with `-PeakTour -PeakTourLevel=Low` on that chip, or let the game choose by itself.

## What the log must say

- `Peak: graphics High. Lumen on, rays on, ...` when the game starts on the RTX 5060
- `N kinds are generated, M of them have an asset`
- after an import `Peak: ... imported ... 0 failed of ...`

Bad signs: `this engine has no` (a setting with another name), `stays at` (a setting that something else holds), `No /Game/Peak/SM_Block` (step 4 did not finish: start the editor again).

## If the build fails

These lines use names that the cloud could only check in documents for other versions of Unreal:

| Where | What | Remedy |
| --- | --- | --- |
| PeakBake.cpp:108 | `bAutoComputeLODScreenSize` | delete the line |
| PeakTour.cpp:52, 882 | `GGameThreadTime` and its neighbours | include `RenderTimer.h` or `RenderCore.h`, or drop these columns |
| PeakTour.cpp:72, 792 | `FRHIGPUFrameTimeHistory` | include `RHIGPUReadback.h` or `DynamicRHI.h`; otherwise leave the graphics card's own time out |
| PeakTour.cpp:99, 102 | `GetNumRemainingAssets`, `GetNumRemainingJobs` | `IsCompiling()` of the same object |
| PeakTour.cpp:890 | `RequestScreenshot(Path, false, false)` | check its arguments |
| PeakTour.cpp:1016 | `GRHIGlobals.RayTracing.Supported` | `GRHISupportsRayTracing` or `IsRayTracingEnabled()` |
| PeakTour.cpp:1069 | `RequestExitWithStatus(true, code, text)` | without the text |
| PeakQuality.cpp:126 | `IsRayTracingEnabled()` | include `RenderUtils.h` |
| PeakSky.cpp | local exposure and film shoulder in `FPostProcessSettings` | names as in the engine's Scene.h |
| PeakBake.cpp | `FMeshSectionInfoMap::Set`, `FKBoxElem`, `FMeshBuildSettings` | see StaticMesh.h and BoxElem.h |

Unreal treats a variable that hides another as an error (C4458, C4459): rename the inner one.

## What to look at

- Ceiling lamps shine down in pools with a soft edge on the walls, corners are dark, nothing but the lamps themselves is white. If there are no edges, MegaLights ignores the barn doors.
- Every lamp throws shadows: under chairs and tables, from guards and from the gun in the hands.
- Furniture and panelling show wood grain that follows the boards. If it is one flat colour, the import has not run after the build.
- A guard in a dark corner at 10 m can still be told from the wall behind him.
- Smoke and fire: no smear behind moving flames, the asphalt keeps its texture right beside them.
- The sky and the far city: no blue line under the horizon, streets go on between lit houses. `peak.Hour 0`, `0.5` and `1` in the console go from deep night to the blue hour: please take one picture of the street at each.
- No light of the moon in the haze indoors.

## If it looks wrong

Console, one at a time, 0 switches off: `peak.Lumen`, `peak.Rays`, `peak.MegaLights`, `peak.Nanite`, `peak.VirtualShadows`, `peak.RealLamps`.

- grey or checkered walls: `peak.Nanite 0`, then restart the editor so that the materials get their Nanite versions
- coloured lines or dots in the light: `r.MegaLights.LightingDataFormat 1` or `r.MegaLights.DownsampleMode 1`
- "GPU crashed" or a page fault: `r.RayTracing.UseReferenceBasedResidency 0`, then `peak.Rays 0`
- a crash right at the start: `r.RayTracing=False` in Config/DefaultEngine.ini
- everything too bright or too dark by the same amount: `Bias` in `LensFor` (Core/Quality.h), now -0.8

## If High runs below 60 in the worst 1 % on the RTX 5060

In this order, and note what each brings: `r.Lumen.TranslucencyReflections.FrontLayer.Allow 0`, `r.Lumen.ScreenProbeGather.DownsampleFactor 32`, `r.MegaLights.NumSamplesPerPixel 2`, `r.VolumetricFog.GridPixelSize 16`, `peak.VirtualShadows 0`, `r.ScreenPercentage 67`. The tour's table shows what each feature costs, so begin with the dearest.

New costs to watch: 9,900 models outdoors, 12,300 boxes of the far city, up to 12 headlights with shadows, about 43 MB of furniture pictures that stay loaded, and 36 new lights on the towers.
