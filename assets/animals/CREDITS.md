# Animals

The hare, the deer, the sheep, the horse, the boar, the aurochs, the bear, the wolf, the goat, the pig and the cow come from 0 A.D. by [Wildfire Games](http://www.wildfiregames.com/), under the licence [CC BY-SA 3.0](http://creativecommons.org/licenses/by-sa/3.0/): models, movements and coats, and the mane and tail of the horse. tools/build_animals.py converts them; its table ANIMALS names the files used, from art/meshes, art/animation/quadraped, art/textures/skins/skeletal and art/textures/skins/props/horse. The converted files are under the same licence.

To rebuild them (needs Python with Pillow and the art folder of 0 A.D.):

```bash
python3 tools/build_animals.py PATH/TO/public/art assets/animals
```
