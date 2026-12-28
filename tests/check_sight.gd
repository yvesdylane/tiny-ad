extends SceneTree
# Checks what the player knows of the map: only the own ground at first, more where people go, and never less.
# Usage: godot --headless --path . --script tests/check_sight.gd
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

const SMALL := { "map": "valley", "wealth": 300 }

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	for start: String in ["people", "hall", "hall_farm"]:
		check_start(start)
	check_walk()
	var maps: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/maps.json")).maps
	for map: String in maps:
		town.begin("hall", {}, { "map": map, "wealth": 300 })
		var known: float = town.look().known
		check("%s: %.0f%% is known at first" % [maps[map].name, known * 100], known > 0.01 and known < 0.25)
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


func check(what: String, right: bool) -> void:
	print("  ", "right" if right else "WRONG", "  ", what)
	failed = failed or not right


func check_start(start: String) -> void:
	print("Start: ", start)
	town.begin(start, {}, SMALL)
	var saved: Dictionary = town.save()
	check("every person and building stands where it is bright", (saved.people + saved.places).all(func(one: Dictionary) -> bool: return town.is_known(one.position)))
	var seen: Array = town.look().in_view
	check("%d of %d creatures are seen" % seen, seen[0] < seen[1] / 3.0)
	for task: String in ["wood", "mine", "hunt"]:
		town.set_task(range(saved.people.size()), task)
		town.pass_days(0.3)
		var troubles: Array = town.look().people.map(func(one: Dictionary) -> String: return one.trouble).filter(func(text: String) -> bool: return "Explore" in text)
		check("they know a place for %s %s" % [task, troubles], troubles.is_empty())


func check_walk() -> void:
	print("Exploring")
	town.begin("hall", {}, SMALL)
	var home: Vector3 = town.save().people[0].position
	var far := Vector3.ZERO
	for i in 40: # somewhere that is still dark
		var place := home + Vector3(150, 0, 0).rotated(Vector3.UP, i * 0.7)
		if not town.is_known(place) and place.length() < 260:
			far = place
			break
	check("%s is dark" % far, far != Vector3.ZERO and not town.is_known(far))
	var before: float = town.look().known
	town.set_person(0, { "stats": [2000, 60, 60, 300] })
	town.gather([0], far)
	town.pass_days(2.5)
	var after: float = town.look().known
	check("someone who goes there sees it: %.1f%% known, then %.1f%%" % [before * 100, after * 100], town.is_known(far) and after > before)
	town.gather([0], home)
	town.pass_days(3)
	check("it stays known after they left", town.is_known(far))
	var saved: Dictionary = town.save()
	var known: float = town.look().known
	town.begin("hall", saved)
	check("also in a saved town", town.is_known(far) and is_equal_approx(town.look().known, known))
	saved.erase("explored")
	town.begin("hall", saved)
	check("an older story knows its own ground", not town.is_known(far) and town.is_known(saved.places[0].position))
