# Citizens

## citizens_men.glb and citizens_women.glb

The models, their textures and the skeleton are original, made by tools/build_citizens.py and tools/paint_citizens.py.

The movements come from 0 A.D. by [Wildfire Games](http://www.wildfiregames.com/), under the licence [CC BY-SA 3.0](http://creativecommons.org/licenses/by-sa/3.0/). tools/borrow_movements.py fits them to our skeleton; its table MOVEMENTS names the files used, from art/animation. The fitted movements are under the same licence.

To rebuild them (needs Python with NumPy and Pillow, Blender, and the art folder of 0 A.D.):

```bash
for who in men women; do
  blender -b --factory-startup --python-exit-code 1 -P tools/build_citizens.py -- $who assets/citizens/citizens_$who.glb
  python3 tools/borrow_movements.py PATH/TO/public/art $who assets/citizens/citizens_$who.glb
done
```

## armour.png

The leather, rings and plates of the armour, one row for each level. The pictures come from 0 A.D. by Wildfire Games, under the licence CC BY-SA 3.0; tools/build_armour.py names the files used and puts them together. The armour itself is shaped in cpp/src/models/citizen.cpp from our own bodies.
