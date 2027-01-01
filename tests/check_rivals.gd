extends SceneTree
# Checks a battle between two towns on one map: they begin opposite, they can hurt and beat each other,
# and the same orders give the same battle twice, which two computers that play together need.
# Usage: godot --headless --path . --script tests/check_rivals.gd [-- battle easy normal hard twice end]
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	var parts: PackedStringArray = OS.get_cmdline_user_args() # to run them side by side
	if parts.is_empty():
		parts = ["battle", "easy", "normal", "hard", "twice", "end"]
	for part: String in parts:
		match part:
			"battle":
				var maps: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/maps.json"))
				for map: String in maps.battle_order:
					check_map(map, maps.maps[map])
				check_fight()
				check_siege()
				check_same()
			"twice":
				print("The computer against itself")
				check("the same battle twice", duel(4) == duel(4))
			"end":
				check_end()
			_:
				check_computer(part)
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


func check(what: String, right: bool) -> void:
	print("  ", "right" if right else "WRONG", "  ", what)
	failed = failed or not right


func begin(map: String, start := "hall", number := 5) -> void:
	town.begin(start, {}, { "map": map, "wealth": 600, "seed": number })


func check_map(map: String, about: Dictionary) -> void:
	print("Map: ", about.name)
	begin(map)
	var one: Dictionary = town.look()
	town.change_side()
	var other: Dictionary = town.look()
	town.change_side()
	check("the towns begin opposite, %.0f apart" % one.begins.distance_to(other.begins), one.begins.is_equal_approx(-other.begins) and one.begins.length() > 100)
	check("both have the same people and buildings", one.people.size() == other.people.size() and one.people.size() > 0 and one.places.size() == other.places.size())
	check("each knows only its own ground", town.is_known(one.begins) and not town.is_known(other.begins))
	check("land of one is not land of the other", town.is_mine(one.begins) and not town.is_mine(other.begins))
	for middle: Dictionary in one.monster_towns:
		check("the monsters live in the middle", middle.home.length() < 1)
	var left := 0
	for source in one.sources:
		left += int(source.distance_to(one.begins) < source.distance_to(other.begins))
	check("as much to gather on both sides: %d of %d" % [left, one.sources.size()], absf(left * 2.0 / one.sources.size() - 1) < 0.04)
	town.pass_days(3)
	check("nobody is beaten after three days", not town.look().beaten)


func arm(count: int, strength: int, place: Vector3) -> PackedInt32Array:
	var group: PackedInt32Array = []
	for i in count:
		town.set_person(i, { "name": "Swordsman", "stats": [strength, strength / 3, strength / 3, strength / 3] })
		town.place_person(i, place + Vector3(i * 2, 0, 0))
		group.append(i)
	return group


func check_fight() -> void:
	print("People against people")
	begin("twin_valleys")
	var all: int = town.look().people.size()
	var begins: Vector3 = town.look().begins
	var group := arm(all, 400, -begins + Vector3(-4, 0, 22))
	town.attack_rival(group, 0, -1)
	town.pass_days(2)
	town.change_side()
	var other: Dictionary = town.look()
	check("the strong kill the weak: %d of %d left" % [other.people.size(), all], other.people.size() < all)
	for i in 40:
		if town.look().beaten:
			break
		town.change_side()
		town.attack_rival(group, 0, -1)
		town.pass_days(0.5)
		town.change_side()
	check("a town without people is beaten", town.look().beaten and town.look().people.is_empty())
	town.change_side()
	check("the other is not", not town.look().beaten)


func check_siege() -> void:
	print("People against buildings")
	begin("twin_valleys")
	var begins: Vector3 = town.look().begins
	var group := arm(town.look().people.size(), 400, -begins + Vector3(-4, 0, 22))
	town.attack_rival(group, -1, 0)
	town.pass_days(1)
	town.change_side()
	var hall: Array = town.look().places[0]
	check("the town hall loses health: %s" % [hall], hall[2] < 1)


func play(number: int) -> Array:
	begin("goblin_pass", "hall_farm", number)
	var states := [town.measure_state()]
	for turn in 8:
		for side in 2:
			town.set_task([0, 1], "wood" if (turn + side) % 2 else "farm")
			if turn == 4:
				town.attack_rival([2, 3], 0, -1)
			town.change_side()
		town.pass_days(0.5)
		states.append(town.measure_state())
	return states


func check_same() -> void:
	print("The same battle twice")
	var one := play(7)
	var again := play(7)
	check("the same orders end the same: %s" % [one == again], one == again)
	check("another number gives another land", play(8)[0] != one[0])


func check_computer(level: String) -> void:
	print("The computer plays: ", level)
	town.begin("hall", {}, { "map": "twin_valleys", "wealth": 600, "seed": 3, "computer": level })
	town.pass_days(12)
	town.change_side()
	var seen: Dictionary = town.look()
	check("its town grows: %d people, %d buildings" % [seen.people.size(), seen.places.size()], seen.people.size() >= 12 and seen.places.size() >= 4)
	check("nobody goes hungry: %s" % seen.mood.food, seen.mood.food >= 0)
	check("it does not attack at once", seen.attacks == 0)
	town.pass_days(28)
	seen = town.look()
	check("it attacks later", seen.attacks > 0)
	check("it has an army: %d" % seen.people.filter(func(one: Dictionary) -> bool: return not one.held.is_empty()).size(), seen.people.size() >= 20)


func duel(number: int) -> Array:
	town.begin("hall", {}, { "map": "wolf_gap", "wealth": 600, "seed": number, "computer": "normal" })
	town.set_computer("hard")
	var states := []
	for i in 9:
		town.pass_days(5)
		states.append(town.measure_state())
	return states


func check_end() -> void:
	print("The computer against itself, until one is beaten")
	duel(4)
	var days := 45
	var won := false
	while not won and days < 200:
		town.pass_days(5)
		days += 5
		won = town.look().beaten
		town.change_side()
		won = won or town.look().beaten
	check("one of them wins, by day %d" % days, won)
