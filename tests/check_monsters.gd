extends SceneTree
# Tries the towns of goblins, orcs, centaurs and lizardfolk in real towns, without screens.
# Usage: godot --headless --path . --script tests/check_monsters.gd
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

const FAR := Vector3(0, 0, -115) # where nothing else of a village is

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	check_starts()
	check_saving()
	check_raid()
	check_morale()
	check_towers()
	check_growing()
	check_breaking()
	check_siege()
	check_fire()
	check_falling()
	check_joining()
	check_trade()
	check_minotaur()
	check_rock()
	check_convergence()
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


## A village without animals or other monsters around it, and then one town of them.
func begin(kind := "", stage := 1, changes := {}) -> void:
	town.begin("village", {})
	var saved: Dictionary = town.save()
	saved.ruins = []
	saved.added = []
	saved.stock.merge({ "food": 400, "wood": 400 }, true)
	for group: Array in saved.animals:
		group[2] = []
		if group.size() > 7 and group[7][0] != 0:
			group[7][0] = -1 # as if it had fallen long ago
			group[7][7] = []
	saved.merge(changes, true)
	town.begin("village", saved)
	if kind:
		town.add_monster_town(kind, stage, FAR)


## The town that begin() made. Those that fell come before it.
func last() -> int:
	return town.look().monster_towns.size() - 1


func see() -> Dictionary:
	return town.look().monster_towns[last()]


func check(what: String, right: bool) -> void:
	print("  ", "right" if right else "WRONG", "  ", what)
	failed = failed or not right


func check_starts() -> void:
	print("Starts")
	for start: String in ["village", "town"]:
		town.begin(start, {})
		var kinds := []
		for one: Dictionary in town.look().monster_towns:
			kinds.append("%s %d" % [one.kind, one.stage])
		check("%s: %s" % [start, kinds], kinds.size() == (2 if start == "village" else 4))


func check_saving() -> void:
	print("Saving")
	begin("orc", 3)
	town.strike(last(), "home", "axe", 9000)
	town.strike(last(), "tower", "axe", 200)
	town.thin_out(last(), 30)
	town.raid(last())
	var before := see()
	town.begin("village", town.save())
	var after := see()
	check("buildings stay as they were: %s" % after.standing, after.standing == before.standing and is_equal_approx(after.health, before.health) and not after.standing.has("home"))
	check("who is on a raid is at home again", after.alive == before.alive + before.away and before.away > 0)
	begin("orc", 3)
	town.begin("village", town.save())
	check("the chief is still there", see().chief)


func check_raid() -> void:
	print("Raids")
	begin("goblin", 2)
	town.raid(last())
	check("six goblins of a village go", see().away == 6)
	var food: int = town.save().stock.food
	town.pass_days(3)
	check("they are back, with food %s" % see().hoard, see().away == 0 and see().hoard.get("food", 0) > 0 and town.save().stock.food < food)


## What an attack, a fallen camp, a boss and deaths do to the morale.
func check_morale() -> void:
	print("Morale")
	begin("orc", 3)
	town.raid(last())
	town.pass_days(0.02)
	town.hit_raiders(1e6)
	town.pass_days(0.1)
	check("a town that kills all who attack it is proud: %s" % town.look().mood, town.look().mood.defences == 2)
	town.begin("village", town.save())
	check("a saved story knows it", town.look().mood.defences == 2)
	begin("orc", 3, { "defended": 19.0 })
	town.raid(last())
	town.pass_days(0.02)
	town.hit_raiders(1e6)
	town.pass_days(0.1)
	check("many attacks make no more than 20: %d" % town.look().mood.defences, town.look().mood.defences == 20)
	begin("goblin", 2)
	town.raid(last())
	town.pass_days(3)
	check("nobody is proud when goblins get home with the food", town.look().mood.defences == 0 and see().hoard.get("food", 0) > 0)
	begin("goblin", 1)
	town.thin_out(last(), 2)
	town.pass_days(0.1)
	check("a fallen camp gives 3", town.look().mood.battles == 3)
	begin()
	town.add_herd("minotaur", 1, FAR)
	town.hit("axe", 1e6)
	town.pass_days(0.1)
	check("a dead minotaur gives 12: %d" % town.look().mood.battles, town.look().mood.battles == 12)
	begin()
	var sad: int = town.save().morale
	town.kill(0)
	var hurt: int = town.look().mood.losses
	town.pass_days(2.5)
	town.begin("village", town.save())
	check("a death costs %d, and nobody forgets it for three days" % hurt, hurt == -5 and town.look().mood.losses == -5 and town.save().morale < sad)
	town.pass_days(2.6)
	check("then a little each day: %d" % town.look().mood.losses, town.look().mood.losses in [-3, -2])
	town.pass_days(3.5)
	check("in the end it is forgotten", town.look().mood.losses == 0)
	var power: Array = town.look().power
	town.build("barracks", Vector3(50, 0, 40), 1, true)
	town.build("house", Vector3(50, 0, -40), 1, true)
	var more: Array = town.look().power
	check("buildings add to the power: %s, %s" % [power, more], more[0] == power[0] + 1 and more[1] == power[1] + 1)
	town.set_field("military", 5, 0)
	check("military power raises morale: %s" % town.look().mood, town.look().mood.army == 1)
	town.begin("town", {})
	check("the full town: %s, %s, morale %d" % [town.look().power, town.look().mood, town.save().morale], town.look().mood.army > 0 and town.look().mood.economy > 0)


func check_towers() -> void:
	print("Towers")
	begin("orc", 2)
	town.thin_out(last(), 6)
	var health: float = town.save().people[0].health
	town.place_person(0, FAR + Vector3(0, 0, 45))
	town.pass_days(0.1)
	check("a tower wounds who comes close", town.save().people.size() < 1 or town.save().people[0].health < health)


func check_growing() -> void:
	print("Growing")
	begin("goblin", 1)
	var saved: Dictionary = town.save()
	saved.animals[-1][7][2] = 1
	saved.day = 1
	town.begin("village", saved)
	var alive: int = see().alive
	town.pass_days(5)
	check("%d goblins are %d after 5 days" % [alive, see().alive], see().alive > alive)
	town.pass_days(18)
	check("the camp is a village with a wall: %s" % see().standing, see().stage == 2 and see().standing.get("wall", 0) > 0)


func check_breaking() -> void:
	print("Breaking")
	begin("goblin", 2)
	var whole: float = see().health
	town.strike(last(), "gate", "bow", 100)
	var arrows: float = whole - see().health
	town.strike(last(), "gate", "ram", 100)
	var ram: float = whole - see().health - arrows
	check("a ram does more than arrows: %.0f and %.0f" % [ram, arrows], ram > arrows * 15)
	town.thin_out(last(), 12)
	var saved: Dictionary = town.save()
	for i in saved.people.size():
		saved.people[i].merge({ "stats": [4000, 20000, 40, 200], "class_stats": [4000, 20000, 40, 200], "health": 4000.0, "position": FAR + Vector3(2 * i - 5, 0, 42) }, true)
	town.begin("village", saved)
	town.attack(range(saved.people.size()), last(), "gate")
	var broken := false
	for i in 40:
		town.pass_days(0.1)
		broken = broken or town.look().news.any(func(line: String) -> bool: return line.begins_with("A gate of the goblins"))
	check("strong people break the gate", broken)


## A town of monsters with a machine and its crew in front. Returns the number of the machine.
func begin_siege(kind: String, machine: String, stage: int, left: int, away: float) -> int:
	begin(kind, stage)
	town.thin_out(last(), left)
	var saved: Dictionary = town.save()
	saved.places.append({ "kind": machine, "level": 1, "position": FAR + Vector3(0, 0, away), "turn": 0.0, "built": true, "work": 0, "work_left": 0 })
	for i in saved.people.size():
		saved.people[i].position = FAR + Vector3(2 * i - 5, 0, away + 9)
	town.begin("village", saved)
	var number: int = saved.places.size() - 1
	town.send(range(4), number)
	town.pass_days(0.4)
	return number


func check_siege() -> void:
	print("Siege machines")
	var ram := begin_siege("goblin", "battering_ram", 2, 6, 60)
	check("four people move a ram: %s" % [town.look().towers], town.look().towers.any(func(one: Array) -> bool: return one[0] == "battering_ram" and one[1] == 4))
	var health: float = see().health
	town.besiege(ram, last(), "gate")
	var broken := 0.0
	var harmed := false
	for i in 30:
		town.pass_days(0.1)
		if not broken and see().standing.get("gate", 0) == 0:
			broken = (i + 1) * 0.1
		harmed = harmed or town.save().places.size() <= ram or town.save().places[ram].get("harm", 0) > 0
	check("it breaks the gate after %.1f days" % broken, broken > 0)
	check("and goes on with the next: %s" % see().standing, health - see().health > 1500)
	check("they come out and hit it", harmed)

	var thrower := begin_siege("orc", "stone_thrower", 2, 6, 75)
	var whole: float = see().health
	town.besiege(thrower, last(), "wall")
	town.pass_days(1.5)
	check("stones fly from far away: %.0f" % (whole - see().health), whole - see().health > 150)
	var lost: float = 0
	if town.save().places.size() > thrower:
		lost = town.save().places[thrower].position.distance_to(FAR)
	check("it stays far from the town: %.0f" % lost, lost == 0 or lost > 45)

	var tower := begin_siege("orc", "stone_tower", 1, 3, 45)
	whole = see().health
	town.pass_days(1)
	check("a tower throws stones at a camp near it: %.0f" % (whole - see().health), whole - see().health > 100)
	check("it stands", town.save().places[tower].built)


func check_fire() -> void:
	print("Fire arrows")
	var lost := []
	for known: Dictionary in [{}, { "fire": true }]:
		begin("goblin", 1, { "known": known, "items": { "bow": [0, 9, 0, 0, 0, 0] } })
		town.thin_out(last(), 3)
		var saved: Dictionary = town.save()
		for i in saved.people.size():
			saved.people[i].merge({ "stats": [4000, 60, 40, 200], "class_stats": [4000, 60, 40, 200], "health": 4000.0, "held": ["bow", 2], "name": "Archer", "task": "patrol", "patrol_stops": [FAR + Vector3(2 * i - 5, 0, 30), FAR + Vector3(2 * i - 3, 0, 30)], "position": FAR + Vector3(2 * i - 5, 0, 30) }, true)
		town.begin("village", saved)
		var whole: float = see().health
		town.attack(range(saved.people.size()), last(), "home")
		town.pass_days(0.5)
		lost.append(whole - see().health)
	check("arrows do %.0f, and with fire %.0f" % lost, lost[1] > lost[0] * 2 and lost[1] > 60)
	town.begin("village", { })
	check("the books of war lie in no ruin", town.look().lying_books.all(func(book: Array) -> bool: return book[0] != "fire" and book[0] != "stones"))


func check_falling() -> void:
	print("Falling")
	begin("goblin", 1)
	var before: Dictionary = town.save().stock
	town.thin_out(last(), 3)
	town.pass_days(0.1)
	check("a camp stands while three are left", see().stage == 1)
	town.thin_out(last(), 2)
	town.pass_days(0.1)
	check("it falls with two", see().stage == -1 and see().standing.is_empty())
	check("what they had is the player's", town.save().stock.wood > before.wood)
	check("two books lie there: %s" % [town.look().lying_books], town.look().lying_books.size() == 2 and town.look().lying_books.any(func(book: Array) -> bool: return book[0] == "fire"))
	town.pass_days(4)
	check("the last of them are gone", see().alive == 0)
	town.begin("village", town.save())
	check("it stays gone in a saved story", see().stage == -1 and see().standing.is_empty())
	begin("orc", 3)
	check("a stronghold has a chief", see().chief)
	town.thin_out(last(), 49)
	town.pass_days(0.1)
	check("without him it still stands with 49", see().stage == 3)


func check_joining() -> void:
	print("Joining")
	begin("centaur", 1)
	town.thin_out(last(), 2)
	town.pass_days(0.1)
	check("centaurs join: loyalty %s" % see().loyalty, see().loyalty > 0 and see().stage == 1)
	check("they keep their homes", see().standing.has("home"))
	town.begin("village", town.save())
	check("a saved story knows it", see().loyalty > 0)
	var saved: Dictionary = town.save()
	saved.animals[-1][7][4] = 1.0
	saved.losses = -60.0
	town.begin("village", saved)
	town.pass_days(1.1)
	check("they rise when people are unhappy: %d of them" % see().alive, see().loyalty == 0 and see().alive >= 4)


func check_trade() -> void:
	print("Trade")
	begin("centaur", 1)
	var items := str(town.save().items)
	town.trade(last(), 0)
	check("nobody is there, so no trade", str(town.save().items) == items)
	town.place_person(0, FAR + Vector3(0, 0, 55))
	var food: int = town.save().stock.food
	town.trade(last(), 0)
	check("two bows for 120 food", town.save().stock.food == food - 120 and str(town.save().items) != items)



func check_minotaur() -> void:
	print("The minotaur")
	for start: float in [300.0, 600.0]:
		begin()
		var saved: Dictionary = town.save()
		for group: Array in saved.animals:
			if group[0] == "minotaur":
				group[2] = [[1, false, group[1], 0.0, start, "", 0]]
		town.begin("village", saved)
		town.pass_days(1.0 / 30)
		var health: float = town.look().creatures[0][2]
		check("a second later %d health are %d" % [start, health], absf(health - start - (60 if start < 375 else 30)) < 5) # 2% as it rests, and 2% more in its fury

	for weapon: String in ["sword", "bow", "bolt", ""]:
		var health: float = town.look().creatures[0][2]
		town.hit(weapon, 100)
		var lost: float = health - town.look().creatures[0][2]
		check("its tough skin takes 10%% of a hit with '%s': %.1f" % [weapon, lost], absf(lost - 100 * 100 / 280.0 * 0.9) < 0.1)


func check_rock() -> void:
	print("The rock of the stone giant")
	var harms := []
	for defence: int in [79, 80, 80, 300]:
		begin()
		var saved: Dictionary = town.save()
		var armour := ["armour", 6] if harms.size() == 2 else []
		saved.people[0].merge({ "stats": [400, 30, 40, defence], "class_stats": [400, 30, 40, defence], "health": 400.0, "armour": armour, "keeps_armour": true }, true)
		var count: int = saved.people.size()
		town.begin("village", saved)
		town.throw_rock(0)
		town.pass_days(0.1)
		if town.save().people.size() < count:
			harms.append("dead")
		else:
			harms.append(roundi(400 - town.save().people[0].health))
			if armour:
				check("the armour is worn", town.save().people[0].armour == armour)
	check("it kills under 80 defence, and takes 132 from all others: %s" % [harms], harms == ["dead", 132, 132, 132])


func check_convergence() -> void:
	print("The convergence of the stone giant")
	begin()
	var saved: Dictionary = town.save()
	saved.people = [saved.people[0]]
	saved.people[0].merge({ "name": "Swordsman", "stats": [90000, 100, 40, 300], "class_stats": [90000, 100, 40, 300], "health": 90000.0, "held": ["sword", 2], "keeps_item": true }, true)
	town.begin("village", saved)
	town.bring_enemy("stone_giant", town.save().people[0].position + Vector3(0, 0, 5), 0)
	var seen := {}
	for i in 500:
		town.pass_days(0.1 / 30)
		var giant: Array = town.look().creatures[0]
		var now := [roundi(giant[4]), roundi(giant[5])]
		seen[now] = seen.get(now, 0) + 1
	check("strength 660 and defence 352 for 10 seconds, else 300 and 448: %s" % seen, seen.size() <= 3 and absi(seen.get([660, 352], 0) - 100) <= 2 and seen.get([300, 448], 0) > 350)
