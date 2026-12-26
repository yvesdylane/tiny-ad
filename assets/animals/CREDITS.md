# Animals

The hare, the deer, the sheep, the horse, the boar, the aurochs, the bear, the wolf, the goat, the pig and the cow come from 0 A.D. by [Wildfire Games](http://www.wildfiregames.com/), under the licence [CC BY-SA 3.0](http://creativecommons.org/licenses/by-sa/3.0/): models, movements and coats, and the mane and tail of the horse. tools/build_animals.py converts them; its table ANIMALS names the files used, from art/meshes, art/animation/quadraped, art/textures/skins/skeletal and art/textures/skins/props/horse. The converted files are under the same licence.

To rebuild them (needs Python with Pillow and the art folder of 0 A.D.):

```bash
python3 tools/build_animals.py PATH/TO/public/art assets/animals
```

The rat, the spider, the griffin, the goblin, the orc, the centaur, the lizardfolk, the minotaur, the forest guardian, the stone giant, the hydra and the dragon are our own, and so are the places where they live, the buildings of their towns, their treasures, and what their skills leave behind. tools/build_monsters.py makes them, from the shapes and movements in tools/monsters/, and tools/draw_monster_portraits.gd draws their pictures for the panels:

```bash
python3 tools/build_monsters.py assets/animals
godot --path . --script tools/draw_monster_portraits.gd
```
