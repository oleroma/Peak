# Recordings

The recordings are [CC0-1.0](https://creativecommons.org/publicdomain/zero/1.0/), the measured rooms [CC-BY-4.0](https://creativecommons.org/licenses/by/4.0/), and the voices were made by a program. For what was made out of them here no licence is granted, except that Room_* stays CC-BY-4.0.

## Guns

From [The Free Firearm Sound Library](https://opengameart.org/content/the-free-firearm-sound-library) by Ben Jaszczak, Brian Nelson, Kevin Heras and Matthew Nanney, [CC0-1.0](https://creativecommons.org/publicdomain/zero/1.0/). Cut by `Tools/sound/bake.py`.

| Files | Recorded gun |
| --- | --- |
| M4A1 | AR-15 / M4 |
| AKM | AK-47 |
| MP5A3 | Carl Gustav M45, 9 mm submachine gun |
| Glock17 | Walther PPQ, 9 mm |
| M870 | Benelli Nova and Charles Daly, 12 gauge pump guns |

`Synth::Dress` adds the push in the chest and the bolt when the game starts. Without these files the shots are computed.

## Voices

Nobody spoke these lines. `Tools/sound/speak.py` had them said by [VoxCPM2](https://huggingface.co/openbmb/VoxCPM2) by OpenBMB, text to speech under Apache-2.0. The six voices were made from written descriptions, none from a recording of a person. Men 1 and 4 speak Russian, 2 and 5 Chinese, 3 and 6 Arabic. Files are named Voice_(kind of call)_(man)_(take). Cry_1 and Cry_2 are real cries from the recording 166943 below.

## Rooms

Room_*_L and Room_*_R hold how a real room answers, one room for each ear, from the [survey of impulse responses](https://mcdermottlab.mit.edu/Reverb/IR_Survey.html) by James Traer and Josh McDermott, MIT ("Statistics of natural reverberation enable perceptual separation of sound and space", PNAS 2016), [CC-BY-4.0](https://creativecommons.org/licenses/by/4.0/), by way of [benjamin-paine/mit-impulse-response-survey](https://huggingface.co/datasets/benjamin-paine/mit-impulse-response-survey). Changed: the direct sound taken out, the end shortened to where the survey's own noise begins, brought to 48000 Hz, scaled against the direct sound.

About the licence, looked up on 2026-12-26: the survey's own page names none. [The copy used here](https://huggingface.co/datasets/benjamin-paine/mit-impulse-response-survey/blob/main/README.md) (version d695dd5) says "These files are licensed under an MIT Creative Commons license, CC-BY 4.0", and [Silicon Labs' description](https://siliconlabs.github.io/mltk/docs/python_api/datasets/audio/mit_ir_survey.html) of the same data says "CC-BY 4.0 (see MIT Creative Commons License for details)". [Another copy](https://huggingface.co/datasets/davidscripka/MIT_environmental_impulse_responses) says "unknown". If this ever proves wrong, delete Room_*: the game then computes its rooms.

| Files | Numbers in the survey, left and right |
| --- | --- |
| Room_Closet | 2, 31 |
| Room_Room | 176, 45 |
| Room_Corridor | 47, 239 |
| Room_Hall | 251, 232 |
| Room_Stairwell | 256, 211 |

## Footsteps, air, hits, concrete, lift doors

Cut and layered by `Tools/sound/recordings.py`, which fetches the originals. Without these files the game computes its own.

| Files | From |
| --- | --- |
| Step_* (floor, gait, take), Slip_* | the freesound.org recordings below; the straps are from [Footsteps Leather, Cloth, Armor](https://opengameart.org/content/footsteps-leather-cloth-armor) by HaelDB |
| Wind_*, City_*, Hit_Stone_*, Debris_*, Case_*, BodyFall_*, Cry_* | the freesound.org recordings below |
| Strain_*, Crack_* | the freesound.org recordings below |
| LiftPull_*, LiftStop_* | the freesound.org recordings below and [Elevator_Door](https://opengameart.org/content/elevatordoor) by PagDev |

HaelDB offers the pack under OGA-BY 3.0 or CC0; CC0 was taken.

From freesound.org, each marked CC0 there, by way of [FSD50K](https://zenodo.org/records/4060432):

- [carbine debris.wav](https://freesound.org/s/46654/) by cognito perceptu
- [ruin wind.wav](https://freesound.org/s/69509/) by Zixem
- [Squeaking Metal Closet Door in Basement 1.aif](https://freesound.org/s/104367/) by RutgerMuller
- [wind_howling_01.wav](https://freesound.org/s/113173/) by Fasolt
- [Moans and screams of agony of military soldiers.flac](https://freesound.org/s/166943/) by qubodup
- [crackle4.wav](https://freesound.org/s/190073/) by tran5ient
- [crackle3.wav](https://freesound.org/s/190074/) by tran5ient
- [crackle2.wav](https://freesound.org/s/190075/) by tran5ient
- [footsteps staircase carpet](https://freesound.org/s/205749/) by Yuval
- [Glass smash under boot (+ footsteps)](https://freesound.org/s/208696/) by peridactyloptrix
- [running on metal.wav](https://freesound.org/s/219303/) by laurenmartin236
- [elevator door close 3](https://freesound.org/s/257902/) by Yoyodaman234
- [Bullet hit](https://freesound.org/s/267341/) by coolguy244e
- [paving_17c_boots_run.wav](https://freesound.org/s/273116/) by sturmankin
- [paving_18c_trekkingboots_run.wav](https://freesound.org/s/273117/) by sturmankin
- [wood_17c_boots_run.wav](https://freesound.org/s/273399/) by sturmankin
- [wood_18c_trekkingboots_run.wav](https://freesound.org/s/273409/) by sturmankin
- [Big door creak.wav](https://freesound.org/s/273466/) by jemburyturner
- [rusty creak 1.wav](https://freesound.org/s/274085/) by sforsman (no longer on freesound.org; FSD50K's list, `dev_clips_info_FSD50K.json`, has it as CC0)
- [Ice break](https://freesound.org/s/329744/) by humanoide7000
- [bullet shells - single - consolidated.wav](https://freesound.org/s/337233/) by Anthousai
- [Steel_Disk_Scraping_Concrete_Fast_2.wav](https://freesound.org/s/340510/) by mickyman5000
- [Steel_Disk_Scraping_Concrete_2.wav](https://freesound.org/s/340608/) by mickyman5000
- [Body fall_04.wav](https://freesound.org/s/346692/) by Adam_N
- [splitting an old tree trunk, close up, one single crack, H6.wav](https://freesound.org/s/354104/) by Bini_trns
- [Walk Gravel](https://freesound.org/s/364702/) by alegemaate
- [Stone dropping to ground_northern87](https://freesound.org/s/369981/) by northern87
- [footsteps - gravel 01.wav](https://freesound.org/s/398778/) by Anthousai
- [cemeterygate3.aif](https://freesound.org/s/399453/) by celadon_noise
- [Firefight](https://freesound.org/s/404334/) by TheBuilder15
- [metal clips and climbing gear handling ext rattling strap dummy victim to gurney for air lift rescue.flac](https://freesound.org/s/405043/) by kyles
- [creaky hinge on the USS North Carolina](https://freesound.org/s/433749/) by ChrisReierson
