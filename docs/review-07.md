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

## Retest at 1c52ad4 (models branch, 22:53 UTC)

22 of 22 test programs pass here. The drawn eye still sits on the player's eye at every lean I ran. All looks below are Blender pictures, not the game.

| # | Now |
|---|---|
| L2 Glock | **Pass**: worn steel and rough grip fit the other guns. Trigger guard and frame still have hard corners at 30 cm; low priority |
| L2 walls and floors | Waits for Olex's yes to the download |
| L3 stock | **Better, not passed.** The stock is lower and the head stands over it, but in `guard_side` and `guard_close` it still runs into the scarf at the throat. The shoulder is about a hand's width further out |
| L5 carpets | Changed in the code; I have seen no picture yet |
| L6 credits | **Pass in the rules**: the list is read from `CREDITS.md`, and a test checks that every work has a name, a licence and a link. The page itself is judged in the game |
| Hit shapes at 32 degrees | **Pass**: the arms lie on the drawn arms |

New:

| # | Finding | Change | Pass when |
|---|---|---|---|
| L7 | **Peeking left got worse, by the new shooting stance (L3).** The chest now moves 5 cm to the left on the sights and gives that up only by 20 degrees of left lean. Measured with `Tests/bar/Sides.cpp`, guard straight ahead at 5 m, share of the body seen at 8 degrees: edge at 8 cm, left 42.9 to 45.7 %, right 40.8 to 37.8 %; edge at 15 cm, left 18.2 to 20.7 %, right 20.2 to 18.3 %. The gap between the sides at the 8 cm edge went from 2 to 8 points | Take the sideways part away as soon as he rests at a left corner, not by lean angle | Left is no worse than at 7c679d8 at any lean, right keeps its gain, and it still grows with every degree |
| L8 | A fallen guard (`fallen_4`) looks as if his left arm were cut off at the shoulder, and the shirt comes through the vest in patches | Keep the upper arm out from behind the back, or let the shoulder turn with it; the shirt under the vest must not show | No stump and no patches in ten falls |
| L9 | On fallen guards the shoes are twisted against the boot shafts, and one lace is torn (`fallen_2`) | Shaft and shoe turn as one | `fallen_2` and `fallen_3`, close |
