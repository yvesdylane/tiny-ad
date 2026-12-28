extends SceneTree
# Tries what creatures do to each other, and how the minotaur roams, in real towns without screens.
# Usage: godot --headless --path . --script tests/check_prey.gd
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

const FAR := Vector3(0, 0, -100) # where nothing else of a village is

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	check_hunt()
	check_monsters()
	check_even()
	check_roaming()
	check_border()
	check_bodies()
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


## A village with nothing alive around it but its people.
func begin(day := 1) -> void:
	town.begin("village", {})
	var saved: Dictionary = town.save()
	saved.day = day
	saved.ruins = []
	for group: Array in saved.animals:
		group[2] = []
		if group[7][0] > 0: # the towns of monsters fell long ago
			group[7] = [-1, 0.0, 0, 0, 0.0, false, true, []]
	town.begin("village", saved)


func check(what: String, right: bool) -> void:
	print("  ", "right" if right else "WRONG", "  ", what)
	failed = failed or not right


func count(kind: String) -> int:
	return town.look().creatures.filter(func(one: Array) -> bool: return one[0] == kind).size()


func get_places(kind: String) -> Array:
	return town.look().creatures.filter(func(one: Array) -> bool: return one[0] == kind).map(func(one: Array) -> Vector3: return one[1])


func check_hunt() -> void:
	print("Hunts")
	begin()
	town.add_herd("wolf", 5, FAR)
	town.add_herd("deer", 5, FAR + Vector3(14, 0, 0))
	var fields: String = str(town.save().fields.military)
	town.pass_days(1)
	check("wolves kill deer, but not all at once: %d of 5 left" % count("deer"), count("deer") < 5 and count("deer") >= 2)
	check("the town learns nothing from that", str(town.save().fields.military) == fields)
	check("nobody closes the gates for it", not town.look().under_attack)
	town.pass_days(18)
	check("others come: %d deer" % count("deer"), count("deer") > 0)


func check_monsters() -> void:
	print("Monsters")
	begin()
	town.add_herd("orc", 6, FAR)
	town.add_herd("goblin", 6, FAR + Vector3(20, 0, 0))
	town.pass_days(1)
	check("orcs go for goblins: %d orcs and %d goblins left" % [count("orc"), count("goblin")], count("goblin") < 6)
	begin()
	town.add_herd("orc", 4, FAR)
	town.add_herd("wolf", 4, FAR + Vector3(14, 0, 0))
	town.pass_days(0.5)
	check("orcs and wolves leave each other alone", count("orc") == 4 and count("wolf") == 4)


func check_even() -> void:
	print("An even fight")
	begin()
	town.add_herd("hydra", 1, FAR)
	town.add_herd("forest_guardian", 1, FAR + Vector3(12, 0, 0))
	town.set_on("hydra", "forest_guardian")
	town.pass_days(1)
	check("they fight", town.look().creatures.any(func(one: Array) -> bool: return one[3] == 4))
	town.pass_days(1.6)
	check("and stop after a while", town.look().creatures.all(func(one: Array) -> bool: return one[3] != 4))
	check("both live", count("hydra") == 1 and count("forest_guardian") == 1)


func check_roaming() -> void:
	print("The minotaur")
	begin()
	town.add_herd("minotaur", 1, FAR)
	var farthest := 0.0
	for i in 40:
		town.pass_days(0.1)
		farthest = maxf(farthest, get_places("minotaur")[0].distance_to(FAR))
	check("it stays at its ruins at first: %.0f away" % farthest, farthest < 22)
	begin(9)
	town.add_herd("minotaur", 1, FAR)
	town.add_herd("boar", 2, FAR + Vector3(45, 0, 20))
	town.add_herd("goblin", 5, FAR + Vector3(-45, 0, 20))
	town.add_herd("wolf", 5, FAR + Vector3(-60, 0, 50))
	farthest = 0
	var inside := 0
	var still := 0
	var last := FAR
	for i in 150:
		town.pass_days(0.1)
		if count("minotaur") == 0:
			break
		var place: Vector3 = get_places("minotaur")[0]
		farthest = maxf(farthest, place.distance_to(FAR))
		inside += int(town.is_mine(place))
		still += int(place.distance_to(last) < 0.1)
		last = place
	check("later it goes far: %.0f away" % farthest, farthest > 55 and farthest < 100)
	check("it rests in between: %d of 150 looks" % still, still > 20 and still < 120)
	check("and never comes into the town: %d looks" % inside, inside == 0)
	check("it lives, and others are dead: %d boars, %d goblins, %d wolves" % [count("boar"), count("goblin"), count("wolf")], count("minotaur") == 1 and count("boar") + count("goblin") + count("wolf") < 12)


func check_border() -> void:
	print("People")
	begin(9)
	var people: int = town.save().people.size()
	for number in people:
		town.set_task([number], "idle")
	town.add_herd("minotaur", 1, FAR)
	town.pass_days(12)
	check("who stays inside the border is safe", town.save().people.size() == people)
	town.place_person(0, get_places("minotaur")[0] + Vector3(8, 0, 0))
	town.pass_days(0.5)
	check("who meets it outside is not", town.save().people.size() == people - 1)


func check_bodies() -> void:
	print("Bodies")
	begin()
	for number in town.save().people.size():
		town.set_task([number], "idle")
	town.add_herd("bear", 1, FAR)
	town.hit("axe", 100000)
	town.kill(0)
	town.pass_days(0.5)
	var seen: Dictionary = town.look()
	check("at first they lie there", seen.bodies == 1 and seen.carcasses == 1)
	town.pass_days(1.5)
	seen = town.look()
	check("a person's is gone after two days, the meat of a bear still lies there", seen.bodies == 0 and seen.carcasses == 1)
	town.pass_days(4)
	check("that is gone too after six days", town.look().carcasses == 0)
