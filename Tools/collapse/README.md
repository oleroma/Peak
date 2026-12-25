# How Cedar falls

A separate, simple physics test. It is not part of the game and changes nothing in it.

Cedar and the facing sides of Alder and Birch are rigid rooms (8 x 8 m, one storey) held together by joints that break. Bullet, through Blender's Python module, does the rest. Charges take out some rooms at the start, and the tower comes down.

    pip install bpy pillow
    python sim.py f/zigzag.npz '<one entry of variants.json>'   # one fall
    python judge.py f/*.npz                                     # does it hold, which storeys it touches, can one walk across
    python export.py zigzag=zigzag                              # f/zigzag.npz to site/zigzag.json for the 3D page in site/

`variants.json` holds the four falls Olex can choose from. `a` and `b` are the metres between Cedar's base and Alder and Birch (4.3 and 8.9 in the game today). `sweep.py` runs several falls at once, `look.py` draws quick pictures, `shot.js` takes pictures of the page.
