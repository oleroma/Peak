# Plain shapes

Pictures of the city as a model of clay: one even colour for each kind of thing, daylight, no surfaces. They are for judging shape, layout and proportion, before anybody spends time on materials. They are not pictures from the game.

    pip install bpy numpy
    python3 -I Tools/massing/around.py plan.json city.json
    python Tools/massing/clay.py city.json street.jpg --rooms rooms.json --eye -1500 8300 151 --at -1800 -1200 3000 --fov 82

- `around.py` lays the streets, houses, pavements, lamps and stopped cars around any towers, with the same code as the game (`Core/StreetPlan.h` and `Core/StreetLayout.h`). The plan names the bases of the towers and the streets, or just `{"layout": "corner", "towers": []}` for the layout the game uses. The top of the file has the whole format.
- `clay.py` draws a city. `--rooms` takes towers room by room, standing or fallen, as `Tools/collapse` writes them.

Centimetres, x east, y south, z up, as in the game. A new layout takes about ten seconds, a picture of 1280 x 720 half a minute.
