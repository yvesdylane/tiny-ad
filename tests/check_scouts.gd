extends SceneTree
# Tries that monsters have to find the town before they can come to it.
# Usage: godot --headless --path . --script tests/check_scouts.gd
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

const FAR := Vector3(95, 0, -95)
const SCOUTING := 6

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	check_finding()
	check_killing()
	check_beside()
	check_older()
	check_rats()
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


## A village with much food and nothing alive around it, long after the day on which raids can begin.
func begin(day := 20) -> void:
	town.begin("village", {})
	var saved: Dictionary = town.save()
	saved.day = day
	saved.stock.food = 100
	saved.ruins = []
	for group: Array in saved.animals:
		group[2] = []
		if group[7][0] > 0: # the towns of monsters fell long ago
			group[7] = [-1, 0.0, 0, 0, 0.0, false, true, []]
	town.begin("village", saved)


func check(what: String, right: bool) -> void:
	print("  ", "right" if right else "WRONG", "  ", what)
	failed = failed or not right


func see() -> Dictionary:
	return town.look().monster_towns[-1]


func get_scouts() -> Array:
	return town.look().creatures.filter(func(one: Array) -> bool: return one[3] == SCOUTING)


func has_news(text: String) -> bool:
	return town.look().news.any(func(news: String) -> bool: return text in news)


func check_finding() -> void:
	print("Finding the town")
	begin()
	town.add_monster_town("goblin", 1, FAR)
	var sent := -1.0
	var saw := -1.0
	var knew := -1.0
	var raided := -1.0
	var most := 0
	for i in 400:
		town.pass_days(0.1)
		most = maxi(most, get_scouts().size())
		sent = i * 0.1 if sent < 0 and most > 0 else sent
		saw = i * 0.1 if saw < 0 and has_news("scout has seen your town") else saw
		knew = i * 0.1 if knew < 0 and see().found else knew
		raided = i * 0.1 if raided < 0 and see().away > 0 else raided
		if raided >= 0:
			break
	check("a scout leaves, sees the town, is home, and then they come: days %.1f, %.1f, %.1f, %.1f" % [sent, saw, knew, raided], sent >= 0 and saw > sent and knew > saw and raided > knew + 1)
	check("a camp sends one: %d" % most, most == 1)
	town.begin("village", town.save())
	check("a saved story keeps that they know", see().found)


func check_killing() -> void:
	print("Killing the scouts")
	begin()
	town.add_monster_town("orc", 1, FAR)
	var killed := 0
	var came := false
	for i in 300:
		town.pass_days(0.1)
		if not get_scouts().is_empty() and has_news("scout has seen"):
			town.kill_scouts()
			killed += 1
		came = came or see().away > 0
	check("%d scouts died, and nobody ever came" % killed, killed > 1 and not came and not see().found)


func check_beside() -> void:
	print("Beside the town")
	begin()
	town.add_monster_town("orc", 1, Vector3(0, 0, -80))
	town.pass_days(0.2)
	check("who lives beside it needs no scout", see().found and get_scouts().is_empty())


func check_older() -> void:
	print("Older stories")
	begin()
	town.add_monster_town("orc", 1, FAR)
	town.pass_days(1.5)
	var saved: Dictionary = town.save()
	saved.animals[-1][7].resize(8)
	town.begin("village", saved)
	check("there they know the town already", see().found)


func check_rats() -> void:
	print("Rats")
	begin()
	var saved: Dictionary = town.save()
	saved.stock.food = 200
	town.begin("village", saved)
	town.add_herd("rat", 8, FAR)
	var scouts := 0
	var before := -1
	var after := -1
	for i in 400:
		town.pass_days(0.1)
		scouts = maxi(scouts, get_scouts().size())
		if has_news("rat scout got home") and before < 0:
			before = i
		if has_news("rats are coming"):
			after = i
			break
	check("one rat looks for the food first, then all come: days %.1f, %.1f" % [before * 0.1, after * 0.1], scouts == 1 and before >= 0 and after > before)
