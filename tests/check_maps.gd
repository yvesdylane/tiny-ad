extends SceneTree
# Begins new games on every map, without screens, and checks the land and who lives there.
# Usage: godot --headless --path . --script tests/check_maps.gd -- [MAP ...]
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

const RESOURCES := ["food", "wood", "stone", "iron", "leather"]

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	var maps: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/maps.json")).maps
	var starts: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/starts.json"))
	var chosen: Array = OS.get_cmdline_user_args()
	for map: String in chosen if not chosen.is_empty() else maps.keys():
		for start: String in starts.start_order:
			check_map(map, start, maps[map], starts)
	print("Older stories")
	town.begin("village", {})
	var old: Dictionary = town.save()
	check("one without a map keeps its small one", old.land.is_empty() and old.stock.food == 120)
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


func check(what: String, right: bool) -> void:
	print("  ", "right" if right else "WRONG", "  ", what)
	failed = failed or not right


func check_map(map: String, start: String, rules: Dictionary, starts: Dictionary) -> void:
	rules = rules.duplicate()
	rules.merge(rules.get("with", {}).get(start, {}), true)
	print(rules.name, ", ", start)
	var wealth: int = starts.wealths[randi() % 4][1]
	var began := Time.get_ticks_msec()
	town.begin(start, {}, { "map": map, "wealth": wealth })
	began = Time.get_ticks_msec() - began
	var saved: Dictionary = town.save()
	var size: float = saved.land.size
	check("%d wide, made in %d ms, %d things to take from" % [size, began, saved.nature.size()], size >= rules.size and began < 6000)
	check("%d of each resource" % wealth, RESOURCES.all(func(name: String) -> bool: return saved.stock[name] == wealth))

	var begin: Array = rules.get("begin", [0, 0])
	var away: float = saved.land.begin.length() / size
	check("the town begins %.2f of the map from its middle" % away, away >= minf(begin[0], 0.46 - 80 / size) - 0.01 and away <= begin[1] + 0.01 and saved.places[0].position.distance_to(saved.land.begin) < 10)

	var groups := {}
	var towns := {}
	var outside := 0
	var too_near := []
	var near_ones := {}
	for group: Array in saved.animals:
		var list: Dictionary = towns if group[7][0] > 0 else groups
		list[group[0]] = list.get(group[0], 0) + 1
		outside += int(Vector2(group[1].x, group[1].z).length() > size * 0.475)
		var least := 1e9
		for place: Dictionary in saved.places:
			least = minf(least, place.position.distance_to(group[1]))
		var name: String = group[0] + (" town" if group[7][0] > 0 else "")
		near_ones[name] = roundi(minf(near_ones.get(name, 1e9), least))
		if group[7][0] > 0 and least < 60 or group[0] in ["wolf", "bear", "orc", "rat", "spider", "griffin", "goblin", "centaur", "lizardfolk"] and group[7][0] == 0 and least < 145:
			too_near.append("%s %.0f" % [group[0], least])
	for thing: Array in saved.added:
		outside += int(Vector2(thing[3].x, thing[3].z).length() > size * 0.475)
	var wanted := {}
	var wanted_towns: Dictionary = rules.get("towns", {}) # a calm map has none
	for kind: String in wanted_towns:
		wanted[kind] = wanted_towns[kind].size()
	check("herds and monsters: %s" % groups, rules.creatures.keys().all(func(kind: String) -> bool: return groups.get(kind, 0) == rules.creatures[kind]))
	check("towns: %s" % towns, towns == wanted)
	check("nothing lies beyond the edge: %d" % outside, outside == 0)
	print("  nearest: ", near_ones)
	check("nobody dangerous lives beside the town: %s" % [too_near], too_near.is_empty())

	var walls: Array = saved.places.filter(func(place: Dictionary) -> bool: return place.kind in ["wall", "gate"])
	var gates := walls.filter(func(place: Dictionary) -> bool: return place.kind == "gate").size()
	check("%d pieces of wall, %d gates" % [walls.size(), gates], gates == (4 if rules.has("wall") else 0) and walls.is_empty() != rules.has("wall"))
	if walls:
		check("the wall is closed, and its gates let people through", town.is_enclosed() and town.can_walk(saved.land.begin + Vector3(0, 0, -20), saved.land.begin + (Vector3(0, 0, -100) if saved.land.begin == Vector3.ZERO else saved.land.begin.normalized() * -100)))

	began = Time.get_ticks_usec()
	town.pass_days(1)
	print("  one step of the town takes %.2f ms" % ((Time.get_ticks_usec() - began) / 300000.0))
	saved = town.save()
	town.begin(start, saved)
	var after: Dictionary = town.save()
	check("a saved one is the same", after.land == saved.land and after.stock == saved.stock and after.added == saved.added and after.animals.size() == saved.animals.size())
