# How the towers stand, and how one falls

A separate, simple physics test. It is not part of the game and changes nothing in it.

`plans.py` holds the shapes: bays of 8 x 8 m per storey of 3.6 m. `variants.json` holds the four layouts Olex can choose from, with place (metres, x east, y south) and angle of each tower: A and B stand, F falls. The falling tower and the facing rooms of the others are rigid rooms held together by joints that break. Bullet, through Blender's Python module, does the rest.

    pip install bpy pillow
    python sim.py f/gate.npz '<one entry of variants.json>'   # one fall, about two minutes
    python way.py f/*.npz                                     # does it hold, which storeys it joins, can one walk across
    python export.py gate                                     # f/gate.npz to site/gate.json for the 3D page in site/
    python wreck.py gate                                      # where every room lies, for the city pictures

`run.py` runs several falls at once, `look.py` draws quick pictures, `shot.js` takes pictures of the page. An earlier round with three equal towers in a row is in the history; Olex rejected it.
