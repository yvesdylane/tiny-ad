extends SceneTree
# Tries the rules of classes, training and growth many times, without a screen.
# Usage: godot --headless --path . --script tests/check_people.gd
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

const LIVES := 100
const FIFTY := { "stats": [150, 50, 50, 50] } # where growth begins to slow

var failed := false


func _initialize() -> void:
	# The averages of the design: points in 100 days, slower above 150 health and 50 of the others.
	compare("cutting wood", stats_after(FIFTY, [["wood", "axe", 100]]), [222, 89, 50, 61], 3)
	compare("bow training", stats_after(FIFTY, [["bow", "archery", 100]]), [260, 87, 107, 55], 3)
	compare("hunting", stats_after(FIFTY, [["hunt", "archery", 100]]), [192, 81, 98, 64], 3)

	# Where people begin: all points given out, enough of them in health, and nobody quite the same.
	for begin: Array in [["Citizen", 150, 50], ["Miner", 200, 75], ["Footman", 300, 100], ["Cavalry", 300, 100]]:
		var right := true
		var seen := {}
		var sum := [0.0, 0.0, 0.0, 0.0]
		for i in LIVES * 10:
			var stats: Array = PersonCheck.live({ "name": begin[0], "points": begin[1] }, [], i).stats
			right = right and stats.reduce(func(a, b): return a + b) == begin[1] and stats[0] >= begin[2] and stats.min() > 0
			seen[stats] = true
			for k in 4:
				sum[k] += stats[k] / (LIVES * 10.0)
		check("a new %s has %d points, %d or more in health. On average %s" % [begin[0], begin[1], begin[2], sum.map(func(s): return roundi(s))], right and seen.size() > LIVES)
	var old: Dictionary = PersonCheck.live({ "name": "Farmer", "stats": [3, 7, 4, 9], "old": true }, [], 1)
	check("people of old stories get the new size", old.stats == [75, 35, 20, 45])

	# A lancer gains more from the lance than from the bow, and an archer loses speed with a shield.
	var lancer := { "name": "Lancer", "stats": [150, 50, 50, 50], "skills": { "lance": [5, 0] } }
	check("a lancer gains more from the lance", stats_after(lancer, [["lance", "lance", 50]])[1] > stats_after(lancer, [["sword", "sword", 50]])[1] + 2.5)
	var archer := { "name": "Archer", "stats": [180, 60, 100, 45], "class_stats": [150, 50, 60, 40], "skills": { "archery": [5, 0] } }
	compare("a shield makes an archer slower", stats_after(archer, [["shield", "shield", 100]]).slice(2, 3), [90], 1.5)
	check("but never slower than when they took the class", PersonCheck.live(archer, [["class", "Archer"], ["shield", "shield", 400]], 1).stats[2] == 100)

	# Personal levels.
	var life: Dictionary = PersonCheck.live(FIFTY, [["wood", "axe", 449]], 1)
	check("level 9 before 450 days", life.level == 9)
	life = PersonCheck.live(FIFTY, [["wood", "axe", 451]], 1)
	check("level 10 after 450 days", life.level == 10)
	check("skills stop at level 10", life.skills["axe"][0] == 10)
	check("own work takes 360 days", PersonCheck.live({ "name": "Woodcutter" }, [["wood", "axe", 361]], 1).level == 10)
	var last := 0
	for step in [["wood", "axe", 1], ["wood", "axe", 3000]]:
		var after: Dictionary = PersonCheck.live({ "stats": [150, 50, 50, 50], "level": 10 }, [step], 2)
		last = after.stats.reduce(func(a, b): return a + b) - 300
	check("only 50 points after level 10", last == 50)
	life = PersonCheck.live({ "skills": { "axe": [3, 50.0] }, "guess": true }, [], 1)
	check("people of old stories get a level", life.level == 2)

	# Skills by chance: 27, 27, 9, 18, 9, 9 percent for a hunter, 1 to 3 the other way round for a footman.
	var hunter: Dictionary = PersonCheck.live({ "name": "Hunter" }, [["hunt", "archery", 5], ["class", "Archer"]], 1)
	compare("the skills of an archer who hunted", hunter.chances.map(func(c): return c * 100), [27.3, 27.3, 9.1, 18.2, 9.1, 9.1], 0.1)
	var learnt := {}
	for i in LIVES:
		for skill: String in PersonCheck.live({ "name": "Hunter", "skills": { "archery": [2, 99.0] } }, [["hunt", "archery", 13]], i).learnt:
			learnt[skill] = learnt.get(skill, 0) + 1
	print("  first skills of %d hunters: %s" % [LIVES, learnt])
	check("a hunter can learn every skill", learnt.size() == 4)
	life = PersonCheck.live({ "name": "Hunter", "skills": { "archery": [4, 0] } }, [["hunt", "archery", 200], ["class", "Archer"], ["bow", "archery", 200]], 3)
	check("two skills in each class", life.learnt.values().count("Hunter") == 2 and life.learnt.values().count("Archer") == 2)

	# What comes next.
	check("mining leads to miner", PersonCheck.live({}, [["mine", "mining", 10]], 1).next == ["Miner"])
	check("a footman has four ways", PersonCheck.live({ "name": "Footman" }, [["lance", "lance", 5]], 1).next[0] == "Lancer" and PersonCheck.live({ "name": "Footman" }, [], 1).next.size() == 4)

	print("Pasts of 200 days, from 150 health and 50 in the others:")
	for past: Array in [["Footman", "shield", "shield"], ["Hunter", "hunt", "archery"], ["Woodcutter", "wood", "axe"], ["Farmer", "farm", "farming"], ["Priest", "pray", "faith"]]:
		print("  %s: %s" % [past[0], stats_after({ "name": past[0], "stats": [150, 50, 50, 50] }, [[past[1], past[2], 200]]).map(func(s): return snappedf(s, 0.1))])
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


## The average over many lives.
func stats_after(person: Dictionary, steps: Array) -> Array:
	var sum := [0.0, 0.0, 0.0, 0.0]
	for i in LIVES:
		var stats: Array = PersonCheck.live(person, steps, i).stats
		for k in 4:
			sum[k] += stats[k] / float(LIVES)
	return sum


func check(what: String, right: bool) -> void:
	print("  %s: %s" % ["right" if right else "WRONG", what])
	failed = failed or not right


func compare(what: String, got: Array, wanted: Array, tolerance: float) -> void:
	var right := got.size() == wanted.size()
	for i in got.size():
		right = right and absf(got[i] - wanted[i]) <= tolerance
	check("%s: %s, wanted %s" % [what, got.map(func(g): return snappedf(g, 0.1)), wanted], right)
