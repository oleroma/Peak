# Review 12: build 7c2e1a8, judged from its own pictures

25 December 2026, 07:25 UTC. Seen: the n7 pictures, one or more pictures of every floor, and the sheet with all five guns.
Not seen: frame rates, a whole walk, motion, sound.

## Passed

- **Guard's hold.** Butt in the shoulder with M4, AKM, MP5 and 870, aimed and ready; elbow low, wrists straight. The M4 is seen in
  7c2e1a8 itself. The sheet of all five still shows the elbow gap that 0a5b4be closed, so it is from a slightly older build.
- **L1, L3.** Guards no longer shine, puddles are few and dark. **L2** closed: the bright house fronts came from the photo lamps.
- **Birch 22.** The room without a way out has its door (CityLayout.h, second wall of the flat).
- **M4 sights far to the side in the frame of a shot.** Not recoil: the gun is raised because the wall is too close for it.

## Nothing in the pictures stops Olex from playing

## Later, in this order

1. **Bullet leaves a raised gun sideways.** Near a wall the M4 points up and right, the hole is in the middle of the view.
   `Fire` aims the bore at the sight line without looking at the raise. Pass: beyond 10 degrees of raise the shot is held
   until the gun is level, or it goes where the barrel points.
2. **A car stands 1.7 m deep in the back of the bus.** Car (-3110, -2110) reaches to x -2890, the bus starts at -3060.
   Move the car to x -3300. Pass: no overlap. The layout fingerprint in PropTests changes.
3. **Fresh blood under a street lamp is too bright and pure a red.** Pool colour 0.04 / 0.0012 / 0.0008; try about
   0.018 / 0.002 / 0.0015. Pass: dark red under the lamp, still readable in the flat.

## Still open: only the PC can answer

Five clean starts, control back within 3 s after death, five-man fight on both chips (780M at least 60 in the worst 1 %).
