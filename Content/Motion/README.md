# Movement of the invaders

`Invaders.motion` holds their takes, see `Tools/assets/motion/takes.py`.

This branch is the version of the game with MotionBricks. NVIDIA's model makes their movement while they move, and the takes say
what it should come to. The model is too big for the repository. Put it here before the game is packaged:

```
Content/Motion/MotionBricks/mmm_v6_soma_fp16.onnx   380 MB, for a graphics card, only with -PeakBricks=gpu
Content/Motion/MotionBricks/mmm_v6_soma_int8.onnx   362 MB, for the processor, the one the game takes first; made from the next one by Tools/motionbricks/make_small.py
Content/Motion/MotionBricks/mmm_v6_soma_fp32.onnx   758 MB, for the processor, taken if the first is missing
```

Both come from https://github.com/NVlabs/motionbricks (NVIDIA Open Model Agreement, see `Assets/CREDITS.md`). They are stored with
Git LFS there. Packaging copies them beside the game.

The log says `MotionBricks is ready on the processor` when it works, and how long each movement takes. Without the files, or
with `-PeakBricks=off`, everybody moves by the takes alone. The switch "Invaders: MotionBricks" in the F2 window does the same while
the game runs. `-PeakBricks=gpu` tries the graphics card, which DirectML could not do with this file so far.

## Captured movement

How they set off, run and stop comes from captures of real people (CMU Graphics Lab Motion Capture Database), and how
they walk ready to shoot too (100STYLE, style "Swat"). `Captured.motion`, 2 MB,
belongs here too before the game is packaged, and is not in the repository either: the data may be used in a game, but not be sold by
itself. To make it again: get the files that `Tools/assets/motion/captures.json` names, then `soma.py` and `captures.py` beside it.
Without it NVIDIA's model moves them alone, and the log says `no captured movement`.
