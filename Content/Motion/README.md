# Movement of the invaders

`Invaders.motion` holds their takes, see `Tools/assets/motion/takes.py`.

This branch is the version of the game with MotionBricks. NVIDIA's model makes their movement while they move, and the takes say
what it should come to. The model is too big for the repository. Put it here before the game is packaged:

```
Content/Motion/MotionBricks/mmm_v6_soma_fp16.onnx   380 MB, for the graphics card
Content/Motion/MotionBricks/mmm_v6_soma_fp32.onnx   758 MB, for the processor, only needed for -PeakBricks=cpu
```

Both come from https://github.com/NVlabs/motionbricks (NVIDIA Open Model Agreement, see `Assets/CREDITS.md`). They are stored with
Git LFS there. Packaging copies them beside the game.

The log says `MotionBricks is ready on the graphics card` when it works, and how long each movement takes. Without the files, or
with `-PeakBricks=off`, everybody moves by the takes alone. The switch "Invaders: MotionBricks" in the F2 window does the same while
the game runs. `-PeakBricks=cpu` runs it on the processor.
