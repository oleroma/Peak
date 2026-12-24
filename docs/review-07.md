# Review 7: the real models and the doorway (1efd33f, fafa290), 2026-12-24

Seen: 16 previews from Blender and the preview tool, none from the game. Read: licences, sizes, code. Measured by me: 21 of 21 test programs pass, eye against head and movement are unchanged. Nothing here has been judged on the PC yet, neither looks nor frame rate.

**Verdict: the biggest step in looks so far. The guard is no longer a doll. It is accepted as a preview; it counts when it stands in the game at the frame rates we have now.**

## Settled

| Item | Now |
|---|---|
| K1 free peeks in the dark | **Fixed**, and it is in the live branch |
| K2 PC shows more than the rules | **Explained and accepted.** The guard stood to the open side in the pictures. A new test counts rays another way and agrees within 4 points. The guard's place in the pictures is still an inference until the build thread logs it. The invisible frame blocks 2.5 cm into the opening were a real fault; fixed |
| K3 flanking, K4 hands, K5 flames, K6 stance | Changed in the code. Judged on the next PC build |
| I8 guard | **Pass as preview**: helmet, goggles, cloth, vest and boots read as real at arm's length |
| Guests | **Pass for the background** |
| Gloves and sleeves | **Pass as preview** |
| M4 magazine | **Pass**, a 30-round one. Sight opening about 78 pixels: pass |
| Wrong pistol | **Settled.** The one that was no Glock is out; the game keeps its own Glock |
| Furniture | **Pass as preview**: sofa, armchair, bed, shelf, office chair, pool table, crate |
| Surfaces | **Pass as preview** at 30 cm. The door frame's bright chips are smaller, still a little sharp |
| Licences | **Pass.** Only CC0 and CC BY 4.0, each with author and source. I checked Amazon's furniture at its source: CC BY 4.0. I did not check each Sketchfab page. Nothing from Epic found in the list |
| Triangle counts | Counted: guard 27 600, arms 13 900, M4 17 200, AKM 32 200, sofa 6 000. Three levels of detail each. Reasonable; the frame rate decides |
| Drawn body against hit body | **Pass in the tests**, which hold the arms on the gun. `capsules_lean_32.png` shows elbows far below the drawn ones because it leaves that step out; it misleads, take it again |

## Findings

| # | Finding | Change | Pass when |
|---|---|---|---|
| L1 | **The cost is unknown.** Five skinned guards with four materials and up to 2048 textures each, on top of a 5060 that was already 2 below the bar | Measure the same furnished five-man fight with all real models in, on both cards, with graphics memory | 780M: 90 / 60. 5060: 144 / 98 or better. No frame over 33 ms |
| L2 | **Real and generated things side by side** will show each other up: a real guard in a room of flat walls, a generated Glock beside a real M4 | Real walls and floors go in together with the guard. The Glock gets the same metal and polymer surfaces as the others | No object in a room picture looks like it is from another game |
| L3 | The guard's stock ends at his jaw, not in his shoulder | Stock into the shoulder, head tilted to it | Seen from the side at 2 m |
| L4 | The same three wall pictures hang everywhere, two alike side by side in one room | At least eight motifs, never the same twice in a room | `preview_walls` |
| L5 | Carpets still have the large soft smears (J1) in the newest preview | The real carpets, without the cloud on top | Weave visible at 1 to 2 m |
| L6 | CC BY asks for the names wherever the game goes, not only in the repository | A credits page in the settings menu, filled from `CREDITS.md` | It opens in the game |

## Wanted from the next PC build

L1 first. Then pictures: the guard at 2, 5, 10 and 20 m in a furnished room and on the dark street, each gun held and aimed, the doorway at 0, 14 and 32 degrees, a reload, a dead guard.

## Retest at 7c679d8 (22:35 UTC)

- **L4 fixed.** Twelve motifs in three sizes; no repeat in the four rooms I looked at. The builder's test reports 515 pictures and no repeats. 21 of 21 test programs pass here. Small: in the corridor preview a tall cabinet stands in front of a hanging picture; keep pictures clear of tall furniture.
- **L6** is promised for the next PC build. **L2 and L5** wait for the photographed surfaces, a download that needs Olex's answer. The carpets in the newest room previews still show the smears.
- **L1 and L3** are judged on the next PC build.
