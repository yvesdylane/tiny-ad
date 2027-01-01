extends SceneTree
# Tries groups that fight together: formations, behaviours, plans, roles and the alarm, without screens.
# Usage: godot --headless --path . --script tests/check_battle.gd
# With names of plans after --, it plays battles and counts who wins: -- count orc 16 20
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

enum { ALONE, LINE, WALL, LOOSE, MARCH }
enum { VIOLENT, AGGRESSIVE, DEFENSIVE, STAND_GROUND, PASSIVE }
enum { HOLD, TOGETHER, DRAW_IN, GO_ROUND }
const FIELD := Vector3(0, 0, -118) # where nothing of a village is
const KINDS := { "shield": ["Shield bearer", "shield"], "sword": ["Swordsman", "sword"], "bow": ["Archer", "bow"] }
const SECOND := 1.0 / 30 # in days

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	var words := OS.get_cmdline_user_args()
	if words.size() >= 4 and words[0] == "count":
		count(words[1], int(words[2]), int(words[3]), words.slice(4))
		quit()
		return
	for name: String in ["formations", "marching", "orders", "saving", "behind", "behaviours", "plans", "weapons", "alarm"]:
		if words.is_empty() or words.has(name):
			print(name.capitalize())
			call("check_" + name)
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


func check(what: String, right: bool) -> void:
	print(("  ok     " if right else "  WRONG  ") + what)
	failed = failed or not right


## A village with soldiers on the field, 6 of each kind unless something else is asked, and as many citizens as it had.
func begin(soldiers := { "shield": 6, "sword": 6, "bow": 6 }, workers := 0) -> Array:
	town.begin("village", {})
	var saved: Dictionary = town.save()
	saved.ruins = []
	saved.added = []
	saved.stock.merge({ "food": 400 }, true)
	for group: Array in saved.animals:
		group[2] = []
		if group.size() > 7 and group[7][0] != 0:
			group[7][0] = -1
			group[7][7] = []
	var pattern: Dictionary = saved.people[0].duplicate(true)
	var people: Array = saved.people.slice(0, workers)
	var group := []
	var i := 0
	for kind: String in soldiers:
		for k in soldiers[kind]:
			var person := pattern.duplicate(true)
			person.name = KINDS[kind][0]
			person.stats = [147, 51, 51, 52]
			person.class_stats = person.stats.duplicate()
			person.health = 147.0
			person.held = [KINDS[kind][1], 3]
			person.armour = []
			person.keeps_item = true
			person.skills = { "sword": [3, 0], "shield": [3, 0], "archery": [3, 0] }
			person.task = "idle"
			person.position = FIELD + Vector3(-8 + 3 * (i % 6), 0, 3 * (i / 6))
			person.home = person.position
			group.append(people.size())
			people.append(person)
			i += 1
	saved.people = people
	town.begin("village", saved)
	return group


func wait(seconds: float) -> void:
	town.pass_days(seconds * SECOND)


func look(number: int) -> Dictionary:
	return town.look().people[number]


func count_enemies() -> int:
	return town.look().creatures.size()


## How far on average they are from their spots.
func get_lag(group: Array) -> float:
	var sum := 0.0
	var people: Array = town.look().people
	for number: int in group:
		sum += Vector2(people[number].position.x - people[number].spot.x, people[number].position.z - people[number].spot.z).length()
	return sum / group.size()


func get_middle(group: Array) -> Vector3:
	var sum := Vector3()
	var people: Array = town.look().people
	for number: int in group:
		sum += people[number].position / group.size()
	return sum


func check_formations() -> void:
	for formation: int in [LINE, WALL, LOOSE, MARCH]:
		var group := begin()
		town.fight_together(group, { "formation": formation })
		wait(9)
		check("everyone finds their place in formation %d" % formation, get_lag(group) < 0.6)
		var people: Array = town.look().people
		var nearest := 1e9
		for a: int in group:
			for b: int in group:
				if a < b:
					nearest = minf(nearest, people[a].position.distance_to(people[b].position))
		check("nobody stands in another", nearest > (4.5 if formation == LOOSE else 1.8))
		var front := get_middle(group.slice(0, 6))
		var back := get_middle(group.slice(12, 18))
		var ahead := Vector3(0, 0, -1).rotated(Vector3.UP, people[group[0]].turn)
		check("the archers are behind the shields", (front - back).dot(ahead) > 2)
		check("only a shield wall protects", people[group[0]].walled == (formation == WALL))


func check_marching() -> void:
	var group := begin()
	town.fight_together(group, { "formation": LINE })
	wait(8)
	var from := get_middle(group)
	town.march(group, FIELD + Vector3(40, 0, 0))
	wait(4)
	var moved := get_middle(group).distance_to(from)
	check("they walk together", moved > 8 and get_lag(group) < 3)
	wait(14)
	check("they arrive in formation", get_middle(group).distance_to(FIELD + Vector3(40, 0, 0)) < 6 and get_lag(group) < 0.6)
	town.march(group, FIELD, true, PI / 2, 30)
	wait(20)
	var turned: float = look(group[0]).turn
	check("they look where the player drew it", absf(angle_difference(turned, PI / 2)) < 0.1)
	var sides := []
	for number: int in group.slice(0, 12):
		sides.append(look(number).position.z)
	check("and stand as wide", absf(sides.max() - sides.min() - 30) < 6)
	town.fight_together(group, { "formation": WALL })
	wait(5)
	town.march(group, FIELD + Vector3(-60, 0, 0))
	from = get_middle(group)
	wait(5)
	var slow := get_middle(group).distance_to(from)
	town.fight_together(group, { "formation": MARCH })
	wait(1.5)
	from = get_middle(group)
	wait(2)
	var fast := get_middle(group).distance_to(from)
	check("a shield wall is slow, and a march is fast: %.1f and %.1f a second" % [slow / 5, fast / 2], slow / 5 < 0.6 * fast / 2)
	wait(20)
	town.march(group, Vector3(0, 0, 60)) # through or around the village
	wait(60)
	check("they find the way around buildings", get_middle(group).distance_to(Vector3(0, 0, 60)) < 12)


func check_orders() -> void:
	var group := begin({ "shield": 3, "sword": 3 }, 3)
	var workers := [0, 1, 2]
	town.set_task(workers, "wood")
	wait(3)
	town.fight_together(workers, { "formation": LINE })
	wait(4)
	check("workers can stand in formation", look(0).formed and look(0).does.contains("group"))
	town.back_to_work(workers)
	wait(1)
	check("and go back to work", not look(0).formed and town.save().people[0].task == "wood")
	town.fight_together(group, { "formation": LINE, "plan": DRAW_IN, "on_call": false })
	town.set_task(group, "patrol")
	wait(1)
	check("another task breaks the formation up", not look(group[0]).formed)
	var saved: Dictionary = town.save()
	check("but the group remembers its choices", saved.squads.any(func(squad: Array) -> bool: return squad[1] == LINE and squad[3] == DRAW_IN and squad[4] == false))
	town.fight_together(group.slice(0, 2), { "formation": WALL })
	saved = town.save()
	check("a part of a group becomes one of its own", saved.people[group[0]].squad != saved.people[group[3]].squad and saved.people[group[0]].squad == saved.people[group[1]].squad)
	town.fight_together(group, { "formation": LINE })
	wait(2)
	town.fall_back(group)
	wait(30)
	check("they fall back to the town centre", get_middle(group).length() < 45)


func check_saving() -> void:
	var group := begin()
	town.fight_together(group, { "formation": WALL, "behaviour": AGGRESSIVE, "plan": GO_ROUND })
	town.fight_together([group[17]], { "role": 3 })
	wait(8)
	var saved: Dictionary = town.save()
	var before := get_middle(group)
	town.begin("village", saved)
	wait(3)
	check("a saved group stands where it was", get_middle(group).distance_to(before) < 1 and look(group[0]).formed)
	check("roles are saved", look(group[17]).role == 3)
	for person: Dictionary in saved.people:
		person.erase("squad")
		person.erase("role")
		person.erase("formed")
	saved.erase("squads")
	town.begin("village", saved)
	check("older stories still open", town.look().people.size() == saved.people.size())


func check_behind() -> void:
	var group := begin({ "shield": 1, "sword": 1 })
	for number: int in group:
		var lost := []
		for from: float in [-3.0, 3.0]:
			town.turn_person(number, 0)
			var before: float = look(number).health
			town.strike_person(number, look(number).position + Vector3(0, 0, from), "", 20)
			lost.append(before - look(number).health)
		var defence := 52.0 * (1.4 if number == group[0] else 1.0)
		check("from the front all of the defence counts", is_equal_approx(lost[0], 20 * 100 / (100 + defence)))
		check("from behind half of it, and no shield", is_equal_approx(lost[1], 20 * 100 / 126.0))


func check_behaviours() -> void:
	var group := begin({ "sword": 4 })
	town.fight_together(group, { "formation": LINE, "behaviour": STAND_GROUND })
	wait(5)
	town.bring_enemy("boar", get_middle(group) + Vector3(0, 0, -20), group[0])
	var ground := get_middle(group)
	var far := 0.0
	for i in 20:
		wait(1)
		for number: int in group: # the line may turn around its middle
			far = maxf(far, look(number).position.distance_to(ground))
	check("who stands their ground does not leave it: %.1f" % far, far < 6)
	wait(40)
	check("and wins", count_enemies() == 0)
	for behaviour: int in [AGGRESSIVE, DEFENSIVE, PASSIVE]:
		group = begin({ "sword": 4 })
		town.fight_together(group, { "formation": LINE, "behaviour": behaviour })
		wait(5)
		var place := get_middle(group)
		town.add_herd("bear", 1, place + Vector3(0, 0, -20))
		wait(3)
		var went := get_middle(group).distance_to(place)
		check("behaviour %d goes for who leaves them alone: %s" % [behaviour, went > 5], (went > 5) == (behaviour == AGGRESSIVE))


## Returns how many of each side are left.
func fight(enemy: String, number: int, formation: int, plan: int, seed_number: int, seconds := 150) -> Array:
	seed(seed_number)
	var group := begin()
	var choice := { "formation": formation, "plan": plan }
	town.fight_together(group, choice)
	wait(6)
	town.add_herd(enemy, number, get_middle(group) + Vector3(-number, 0, -34))
	town.attack_kind(group, enemy)
	for i in seconds:
		wait(1)
		if count_enemies() == 0 or town.look().people.is_empty():
			break
	return [town.look().people.size(), count_enemies()]


func count(enemy: String, number: int, battles: int, only: Array) -> void:
	var names := { "each alone": [ALONE, HOLD], "line, hold": [LINE, HOLD], "line, together": [LINE, TOGETHER], "wall, hold": [WALL, HOLD], "wall, together": [WALL, TOGETHER], "wall, draw in": [WALL, DRAW_IN], "wall, go round": [WALL, GO_ROUND], "scattered, together": [LOOSE, TOGETHER] }
	for name: String in names:
		if not only.is_empty() and not only.has(name):
			continue
		var won := 0
		var left := 0
		var theirs := 0
		for i in battles:
			var end := fight(enemy, number, names[name][0], names[name][1], i + 1)
			won += int(end[1] == 0)
			left += end[0]
			theirs += end[1]
		print("%-20s won %d of %d, %.1f of 18 people and %.1f of %d enemies left" % [name, won, battles, float(left) / battles, float(theirs) / battles, number])


func check_plans() -> void:
	for plan: int in [HOLD, TOGETHER, DRAW_IN, GO_ROUND]:
		var end := fight("goblin", 8, WALL, plan, 5)
		check("plan %d beats some goblins: %s left" % [plan, end], end[1] <= 5 and end[0] >= 14) # the last ones run away


func check_weapons() -> void:
	var group := begin()
	var saved: Dictionary = town.save()
	for number: int in group:
		saved.people[number].keeps_item = false
		saved.people[number].held[1] = 2 # which they are strong enough for
	saved.items = { "axe": [18] }
	town.begin("village", saved)
	town.set_task(group, "wood")
	check("soldiers who cut wood take an axe", group.all(func(number: int) -> bool: return not look(number).held.is_empty() and look(number).held[0] == "axe"))
	town.fight_together(group, { "formation": WALL })
	check("and their own weapon to fight", group.all(func(number: int) -> bool: return not look(number).held.is_empty() and look(number).held[0] == KINDS.values()[number / 6][1]))
	town.back_to_work(group)
	check("and the axe for their work", group.all(func(number: int) -> bool: return not look(number).held.is_empty() and look(number).held[0] == "axe"))


func check_alarm() -> void:
	var group := begin({ "sword": 8 }, 6)
	var workers := [0, 1, 2, 3, 4, 5]
	town.set_task(workers, "wood")
	var home := group.slice(0, 6)
	var away := group.slice(6, 8)
	for number: int in home:
		town.place_person(number, Vector3(-20 + 3 * (number - home[0]), 0, -30))
	town.fight_together(home, { "formation": LINE })
	wait(3)
	var before := get_middle(home)
	town.place_person(away[0], Vector3(20, 0, 30))
	town.place_person(away[1], Vector3(23, 0, 30))
	town.set_task(away, "patrol")
	check("no alarm yet", town.look().alarm == 0)
	for i in 3:
		town.bring_enemy("wolf", Vector3(24 + i * 2, 0, 42), away[0])
	wait(4)
	check("those on call come to help: level %d" % town.look().alarm, town.look().alarm == 2 and get_middle(home).distance_to(before) > 8)
	wait(50)
	check("it is over when the enemy is dead", town.look().alarm == 0 and count_enemies() == 0)
	home = range(6, town.look().people.size()).filter(func(number: int) -> bool: return look(number).formed)
	check("and they go back: %.1f" % get_middle(home).distance_to(before), get_middle(home).distance_to(before) < 3)
	town.set_alarm(3)
	wait(25)
	var centre: Dictionary = town.save().places.filter(func(place: Dictionary) -> bool: return place.kind == "town_centre")[0]
	var near := 0
	for number: int in workers:
		near += int(look(number).position.distance_to(centre.position) < 30)
	check("at level 3 the workers come to the town centre: %d of 6" % near, near == 6)
	town.set_alarm(0)
	wait(8)
	check("and go back to work after it", town.look().people[0].does != "Has to wait" and town.save().people[0].task == "wood")
	town.fight_together(home, { "on_call": false })
	before = get_middle(home)
	town.set_alarm(2)
	wait(5)
	check("who is not on call stays", get_middle(home).distance_to(before) < 2)
