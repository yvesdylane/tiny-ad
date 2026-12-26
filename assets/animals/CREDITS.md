# Animals

The hare, the deer and the sheep come from 0 A.D. by [Wildfire Games](http://www.wildfiregames.com/), under the licence [CC BY-SA 3.0](http://creativecommons.org/licenses/by-sa/3.0/): models, movements and coats. tools/build_animals.py converts them; its table ANIMALS names the files used, from art/meshes, art/animation/quadraped and art/textures/skins/skeletal. The converted files are under the same licence.

To rebuild them (needs Python with Pillow and the art folder of 0 A.D.):

```bash
python3 tools/build_animals.py PATH/TO/public/art assets/animals
```
