extends SceneTree
# Tries the rules of technology, forging and building in real towns, without screens.
# Usage: godot --headless --path . --script tests/check_town.gd
# Needs a debug build of the C++ (tools/build_cpp.sh). Ends with an error when a rule is broken.

const RICH := { "food": 9000, "wood": 9000, "stone": 9000, "iron": 9000 }

var failed := false
var town: TownCheck


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	town = TownCheck.new()
	root.add_child(town)
	check_centre()
	check_more_centres()
	check_levels()
	check_work_and_school()
	check_building()
	check_damage()
	check_forge()
	check_weapons()
	check_small_things()
	check_pen()
	check_market()
	check_books()
	check_orders()
	check_units()
	check_auto_school()
	check_defence()
	check_wall_guards()
	check_machines()
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


## A village with enough of everything, and neither wild animals nor old ruins in the way. stock changes a saved town, since that is how it is read.
func begin(changes := {}) -> void:
	town.begin("village", {})
	var saved: Dictionary = town.save()
	saved.stock = RICH.duplicate()
	saved.ruins = []
	saved.added = []
	remove_animals(saved)
	saved.merge(changes, true)
	town.begin("village", saved)


func raise_centre(level: int) -> void:
	var saved: Dictionary = town.save()
	for place: Dictionary in saved.places:
		if place.kind == "town_centre":
			place.level = level
	town.begin("village", saved)


func remove_animals(saved: Dictionary) -> void:
	for group: Array in saved.animals:
		group[2] = []
		if group[7][0] > 0: # the towns of monsters fell long ago
			group[7] = [-1, 0.0, 0, 0, 0.0, false, true, []]


## Changing the same resources again and again gives less and less, and time heals that.
func check_market() -> void:
	print("Market")
	begin()
	check("no market yet", town.exchange("wood", "stone") == "Needs a market")
	check("it needs a better town centre", town.build("market", Vector3(40, 0, 40), 1, true) == "Needs a town centre of level 2")
	raise_centre(2)
	check("a market stands", raise_somewhere("market"))
	var saved: Dictionary = town.save()
	saved.land = { "wealth": 20000 } # room for everything
	saved.stock = { "food": 5000, "wood": 5000, "stone": 5000, "iron": 5000, "leather": 5000 }
	var restart := func(level := 1, stock := {}) -> void:
		var copy := saved.duplicate(true)
		copy.places[find_place_in(copy, "market")].level = level
		copy.stock.merge(stock, true)
		town.begin("village", copy)
	restart.call()
	check("not for itself", town.exchange("wood", "wood") != "")
	var stone := deal("wood", "stone")
	check("50 wood give %d stone" % stone, stone == 34)
	check("and are gone", town.save().stock.wood == 4950)
	var last := stone
	for i in 6:
		var now := deal("wood", "stone")
		check("again: %d" % now, now <= last)
		last = now
	check("much less in the end", last < stone * 0.75)
	check("other things are still at their price", deal("food", "leather") == 20)
	var tired: Dictionary = town.save()
	town.begin("village", tired)
	check("a saved town has the same prices", town.save().price_shifts == tired.price_shifts and tired.price_shifts.size() == 4)
	town.pass_days(3)
	check("prices go back", deal("wood", "stone") > last)
	town.pass_days(20)
	check("until they are as before", deal("wood", "stone") == stone)

	var falls := {}
	for take: String in ["wood", "iron"]:
		restart.call()
		var first := deal("food", take)
		for i in 5:
			deal("food", take)
		falls[take] = float(deal("food", take)) / first
	check("iron gets dearer faster than wood: %s" % falls, falls.iron < falls.wood)
	restart.call(3)
	check("a better market gives more", deal("wood", "stone") > stone)

	restart.call(1, { "wood": 40 })
	check("only what you have", town.exchange("wood", "stone") == "Needs 10 more wood")
	restart.call(1, { "stone": 30000 })
	check("only what the stores can hold", town.exchange("wood", "stone").begins_with("The stores") and town.save().stock.wood == 5000)

	var worth := { "food": 1.0, "wood": 1.0, "stone": 1.2, "iron": 1.6, "leather": 2.0 }
	var profit := 0
	seed(1)
	for turn in 12: # nobody gets rich by going around in circles, whatever the order and the level
		restart.call(3)
		var names: Array = worth.keys()
		for i in 60:
			names.shuffle()
			for k in 1 + randi() % 6:
				town.exchange(names[0], names[1])
		var stock: Dictionary = town.save().stock
		var sum := 0.0
		for name: String in worth:
			sum += stock[name] * worth[name]
		profit += 1 if sum > 5000 * 6.8 else 0
	check("no profit from changing alone", profit == 0)


func deal(give: String, take: String) -> int:
	var before: int = town.save().stock[take]
	town.exchange(give, take)
	return town.save().stock[take] - before


func find_place_in(saved: Dictionary, kind: String) -> int:
	for i in saved.places.size():
		if saved.places[i].kind == kind:
			return i
	return -1


## People in a unit take the classes of its line by themselves, whatever they work at.
func check_units() -> void:
	print("Units")
	begin()
	raise_centre(2)
	var swords := town.form_unit("Swords", [0, 1])
	var saved: Dictionary = town.save()
	check("idle people begin to train: %s" % saved.people[0].task, saved.people[0].task == "patrol" and saved.people[0].trains)
	town.set_task([0, 1], "wood")
	town.set_person(0, { "skills": { "axe": [2, 0.0] } })
	town.set_person(3, { "skills": { "axe": [2, 0.0] } })
	town.set_task([3], "wood")
	town.pass_days(0.1)
	check("who cuts wood in a sword unit doesn't become a woodcutter", town.save().people[0].name == "Citizen")
	check("nor does someone without a unit", town.save().people[3].name == "Citizen")
	town.set_person(0, { "skills": { "guarding": [2, 0.0] } })
	town.pass_days(0.1)
	saved = town.save()
	check("with guarding 2 they become a footman, and go on cutting wood", saved.people[0].name == "Footman" and saved.people[0].task == "wood")
	check("a barracks stands", raise_somewhere("barracks"))
	saved = town.save()
	saved.items.sword = [2, 2, 2, 2, 2, 2]
	town.begin("village", saved)
	town.set_person(0, { "stats": [100, 100, 100, 100] })
	town.train([0, 1])
	saved = town.save()
	check("train: the footman the sword, the citizen patrols: %s, %s" % [saved.people[0].task, saved.people[1].task], saved.people[0].task == "train_sword" and saved.people[1].task == "patrol")
	town.set_person(1, { "skills": { "guarding": [2, 0.0] }, "stats": [100, 100, 100, 100] })
	town.pass_days(0.1)
	saved = town.save()
	check("after patrol comes the sword", saved.people[1].name == "Footman" and saved.people[1].task == "train_sword")
	town.set_person(1, { "skills": { "sword": [5, 0.0] } })
	town.pass_days(0.1)
	check("and then the class of swordsman", town.save().people[1].name == "Swordsman")

	town.join([3], swords)
	check("a person is in one unit, which is saved", town.save().people[3].unit == swords and town.save().units[swords][0] == "Swords")
	var axes := town.form_unit("Woodcutters", [3])
	town.pass_days(0.1)
	check("in a woodcutter unit they become a woodcutter", town.save().people[3].name == "Woodcutter")
	town.set_person(3, { "skills": { "axe": [5, 0.0] } })
	town.pass_days(0.1)
	check("and stay one", town.save().people[3].name == "Woodcutter")
	town.set_path(axes, 1)
	check("until the unit should go on", town.save().people[3].name == "Heavy axe soldier")
	town.set_field("building", 2, 0)
	town.set_field("hunting", 2, 0)
	check("an archery range stands", raise_somewhere("archery_range"))
	town.set_person(0, { "skills": { "archery": [5, 0.0] } })
	town.form_unit("Hunters", [0])
	check("a footman among the hunters becomes an archer: %s" % town.save().people[0].name, town.save().people[0].name == "Archer")
	saved = town.save()
	town.begin("village", saved)
	check("a saved town has the same units", town.save().units == saved.units and town.save().people[0].unit == saved.people[0].unit)
	town.leave_units([3])
	check("an empty unit is gone", town.save().units.size() == saved.units.size() - 1)
	town.kill(0)
	check("also when the last one died", town.save().units.size() == saved.units.size() - 2)


func raise_somewhere(kind: String) -> bool:
	for i in 60: # farther and farther from the middle, until nothing is in the way
		if town.build(kind, Vector3(30 + 1.5 * i, 0, 0).rotated(Vector3.UP, i * 2.4), 1, true).is_empty():
			return true
	return false


## When a field waits for someone to study, one of at least three goes, and comes back.
func check_auto_school() -> void:
	print("School by themselves")
	begin()
	raise_centre(2)
	town.build("school", Vector3(40, 0, 40), 1, true)
	for i in 3:
		town.set_person(i, { "name": "Woodcutter", "skills": { "axe": [7 - i, 0.0] } })
	town.set_person(2, { "skills": { "axe": [4, 0.0] } })
	town.set_task([2, 3, 4], "idle")
	town.set_task([0, 1], "wood")
	town.set_field("woodcutting", 2, 100)
	town.pass_days(0.1)
	check("nobody of two goes", at_school().is_empty())
	town.set_task([2], "wood")
	town.set_auto_school("woodcutting", false)
	town.pass_days(0.1)
	check("nor when the player doesn't want it", at_school().is_empty())
	town.set_auto_school("woodcutting", true)
	town.pass_days(0.1)
	check("of three, the least skilled who is good enough: %s" % [at_school()], at_school() == [1])
	town.call_back(1)
	town.pass_days(1)
	check("nobody goes just after the player called them back", at_school().is_empty())
	town.pass_days(3)
	check("but some days later", at_school() == [1])
	town.pass_days(14)
	var saved: Dictionary = town.save()
	check("then the level opens, and they cut wood again: level %d" % saved.fields.woodcutting[0], saved.fields.woodcutting[0] == 3 and at_school().is_empty() and saved.people[1].task == "wood")


func at_school() -> Array:
	var people: Array = town.save().people
	return range(people.size()).filter(func(i: int) -> bool: return people[i].school_days > 0)


## Whoever gets an order leaves everything for it, also with a load in their arms.
func check_orders() -> void:
	print("Orders")
	begin()
	var saved: Dictionary = town.save()
	var trees: Array = saved.nature.keys().filter(func(n: String) -> bool: return n.begins_with("Oak") and saved.nature[n][0] > 20)
	var stone: String = saved.nature.keys().filter(func(n: String) -> bool: return n.begins_with("StoneDeposit"))[0]
	for person: Dictionary in saved.people:
		person.load = "wood"
		person.load_amount = 7
		person.task = "wood"
	saved.stock.wood = 0
	saved.stock.stone = 0
	town.begin("village", saved.duplicate(true))
	var delivers := false
	for i in 60: # they rest a little first
		town.pass_days(0.005)
		delivers = delivers or town.look().people.any(func(p: Dictionary) -> bool: return p.delivers)
	check("without an order they bring in their load", delivers)
	town.begin("village", saved)
	for tree: String in [trees[0], trees[-1]]:
		town.send_to_source([0], tree)
		var one: Dictionary = town.look().people[0]
		check("told to cut %s they go there at once" % tree, one.source == tree and not one.delivers and one.load == 7)
	town.send_to_source([1], stone)
	check("they leave wood for stone at once", town.look().people[1].source == stone)
	town.gather([2], Vector3(20, 0, -40))
	check("they walk to a place at once", not town.look().people[2].delivers)
	town.patrol([3], Vector3(20, 0, -40))
	check("they patrol at once", not town.look().people[3].delivers and town.look().people[3].does == "Patrols")
	town.set_task([4], "idle")
	check("they stop at once", town.look().people[4].stage == 0)
	town.send_to_school(2, 3)
	town.gather([2], Vector3(20, 0, -40))
	check("they leave the school at once", town.save().people[2].school_days == 0)
	var most := 0
	for i in 60:
		town.pass_days(0.1)
		most = maxi(most, town.look().people[0].load)
	check("what they carried goes to the store with the new wood: %d" % most, most > 7 and town.save().stock.wood >= most)
	begin({ "stock": { "food": 100, "wood": 0, "stone": 0, "iron": 0 } })
	town.bring_enemy("wolf", Vector3(4, 0, -18), 0)
	town.pass_days(0.1)
	town.send_to_source([0], trees[0])
	check("they leave a fight at once", town.look().people[0].source == trees[0] and town.look().people[0].stage == 1)


func check_centre() -> void:
	print("Town centre")
	begin()
	var homes: int = town.look().room - 15
	check("two houses and a town centre for 15 people", homes == 6)
	check("no school yet", town.build("school", Vector3(40, 0, 40), 1, true) == "Needs a town centre of level 2")
	raise_centre(2)
	check("15 more at level 2", town.look().room == homes + 30)
	check("and a school", town.build("school", Vector3(40, 0, 40), 1, true) == "")
	raise_centre(3)
	check("30 more at level 3", town.look().room == homes + 60)


## As in 0 A.D., a second town centre begins a town of its own, and everything they have counts together.
func check_more_centres() -> void:
	print("More town centres")
	begin()
	var clear: Dictionary = town.save()
	for name: String in clear.nature: # nothing in the way
		clear.nature[name] = [0, 0, 0]
	clear.land = { "wealth": 20000, "map": "green_valley", "size": 640, "seed": 1, "begin": Vector3() }
	clear.explored = {}
	town.begin("village", clear)
	var far := Vector3(200, 0, 0)
	var room: int = town.look().room
	var stock: Dictionary = town.save().stock
	check("not near the first one", town.build("town_centre", Vector3(95, 0, 0), 1, true) == "In the way")
	check("farther away it stands", town.build("town_centre", far, 1, true) == "")
	var now: Dictionary = town.save().stock
	check("for more than the first: %s" % now, stock.wood - now.wood == 150 and stock.stone - now.stone == 150 and stock.iron - now.iron == 125)
	check("with room for 15 more", town.look().room == room + 15)
	check("with its own ground", town.is_mine(far + Vector3(50, 0, 0)) and not town.is_mine(far / 2) and town.is_mine(Vector3(0, 0, 50)))
	check("where other buildings bring more", not town.is_mine(far + Vector3(0, 0, 65)) and town.build("barracks", far + Vector3(0, 0, 50), 1, true) == "" and town.is_mine(far + Vector3(0, 0, 65)))
	var second := -1
	var saved: Dictionary = town.save()
	for i in saved.places.size():
		if saved.places[i].kind == "town_centre" and saved.places[i].position.x > 100:
			second = i
	check("no school yet", town.build("school", Vector3(40, 0, 40), 1, true) != "")
	var better := saved.duplicate(true)
	better.places[second].level = 2
	town.begin("village", better)
	check("a better second one opens it", town.build("school", Vector3(40, 0, 40), 1, true) == "")

	town.begin("village", saved)
	check("a saved town has both", town.is_mine(far) and town.is_mine(Vector3()) and town.look().room == room + 15)
	for i in saved.people.size():
		town.set_task([i], "idle")
	town.place_person(0, Vector3(0, 0, 40))
	town.place_person(1, Vector3(0, 0, -40))
	town.set_task([0, 1], "patrol")
	town.pass_days(2)
	var sides: Array = [0, 0]
	for i in 12: # each goes around one of the towns
		town.pass_days(0.25)
		for k in 2:
			sides[k] += signf(town.look().people[k].position.x - 100)
	check("two guards share the two borders: %s" % [sides], absi(sides[0]) == 12 and sides[0] == -sides[1])
	town.remove(second, true)
	check("without it that ground is lost", not town.is_mine(far) and town.is_mine(Vector3()))
	town.pass_days(3)
	check("and its guard comes back", town.look().people.slice(0, 2).all(func(one: Dictionary) -> bool: return one.position.x < 100))


func check_levels() -> void:
	print("Levels")
	begin()
	town.raise_field("farming", 99)
	check("99 points are not enough", field("farming")[0] == 1)
	town.raise_field("farming", 51)
	check("100 points make level 2, and the rest counts on", field("farming")[0] == 2 and is_equal_approx(field("farming")[1], 25))
	check("one field at level 2 leaves the general level at 1", town.look().general == 1)
	town.raise_field("mining", 100)
	check("two make it 2", town.look().general == 2)
	town.raise_field("farming", 200)
	check("without study a full field stays at 2", field("farming")[0] == 2 and field("farming")[1] > 100)

	raise_centre(2)
	town.build("school", Vector3(40, 0, 40), 1, true)
	town.set_task([0], "farm")
	town.send_to_school(0, 20)
	town.pass_days(13)
	check("a citizen can't open level 3", field("farming")[0] == 2)
	town.set_person(0, { "name": "Farmer", "skills": { "farming": [5, 0] } })
	town.set_task([0], "farm")
	town.send_to_school(0, 20)
	town.pass_days(8)
	check("nor can a skilled farmer in 8 days", field("farming")[0] == 2)
	var saved: Dictionary = town.save()
	town.begin("village", saved)
	check("the days of study are saved", town.save().studied == saved.studied and saved.studied.farming > 7)
	town.pass_days(4)
	check("but in 10", field("farming")[0] == 3)
	check("and the points from before count", field("farming")[1] > 20)
	town.set_field("farming", 4, 0)
	town.raise_field("farming", 3000)
	check("level 5 waits for skill 8", field("farming")[0] == 4)
	town.set_field("farming", 5, 0)
	town.raise_field("farming", 3000)
	check("5 is the highest", field("farming") == [5, 0.0])


func check_work_and_school() -> void:
	print("Work and school")
	begin()
	town.set_task([0, 1, 2, 3, 4], "patrol")
	town.pass_days(20)
	check("5 beginners on patrol bring at most 1.25 points a day: %.1f percent in 20 days" % field("military")[1], field("military")[1] > 5 and field("military")[1] < 38)
	begin({ "fields": { "farming": [1, 0], "woodcutting": [1, 0], "mining": [1, 0], "smithing": [1, 0], "building": [1, 0], "hunting": [1, 0], "faith": [1, 0], "military": [1, 0] } })
	raise_centre(2)
	town.build("school", Vector3(40, 0, 40), 1, true)
	town.set_task([0], "build")
	town.send_to_school(0, 10)
	town.pass_days(14)
	# 15 for the first school, 4 a day at school, and none while there is nothing to build
	check("10 days at school bring building 40 points: %.1f" % field("building")[1], absf(field("building")[1] - 55) < 2)


func check_building() -> void:
	print("Buildings")
	begin()
	check("no temple without building 2", town.build("temple", Vector3(50, 0, 40), 1, true) == "Needs building technology 2")
	check("a gate from the start", town.build("gate", Vector3(60, 0, -50), 1, true) == "")
	check("no house at level 2 yet", town.build("house", Vector3(50, 0, 40), 2, true) != "")
	town.set_field("building", 2, 0)
	town.set_field("mining", 2, 0)
	check("a house at level 2 with general 2 and building 2", town.build("house", Vector3(50, 0, 40), 2, true) == "")
	check("it costs both levels", town.save().stock.wood == 9000 - 50 - 90 and town.save().stock.stone == 9000 - 30)
	check("not a storehouse", town.build("storehouse", Vector3(-50, 0, 40), 2, true) == "Needs general technology 3 and building technology 3")
	check("the first gate and house of level 2 brought points", town.save().made == { "building gate 1": 1, "building house 2": 1 })

	var last: int = town.save().places.size() - 1
	town.remove(last, false)
	check("nothing comes back at building 2", town.save().stock.wood == 9000 - 50 - 90)
	town.set_field("building", 3, 0)
	town.build("house", Vector3(50, 0, 40), 2, true)
	town.remove(last, false)
	check("half comes back at building 3", town.save().stock.wood == 9000 - 50 - 90 - 45 and town.save().stock.stone == 9000 - 30 - 15)
	town.build("house", Vector3(50, 0, 40), 1, true)
	town.remove(last, true)
	check("but not when enemies destroyed it", town.save().stock.wood == 9000 - 50 - 90 - 45 - 30)
	town.build("house", Vector3(50, 0, 40), 1, false)
	town.remove(last, false)
	check("all of it for a site", town.save().stock.wood == 9000 - 50 - 90 - 45 - 30)

	town.build("storehouse", Vector3(50, 0, 40), 1, true)
	check("no moving yet", town.move(last, Vector3(-50, 0, 40), true) != "")
	town.set_field("building", 4, 0)
	town.set_field("farming", 3, 0)
	town.set_field("faith", 2, 0)
	var wood: int = town.save().stock.wood
	check("moving with general 3 and building 4", town.move(last, Vector3(-50, 0, 40), false) == "" and wood - town.save().stock.wood == 15)
	var place: Dictionary = town.save().places[last]
	check("it is closed until it stands", not place.built and place.moving and place.position == Vector3(-50, 0, 40))
	town.begin("village", town.save())
	town.set_task([0, 1, 2], "build")
	town.pass_days(3)
	place = town.save().places[last]
	check("builders set it up again", place.built and not place.moving and place.level == 1)
	town.set_field("woodcutting", 5, 0)
	wood = town.save().stock.wood
	town.build("storehouse", Vector3(50, 0, 40), 1, true)
	check("woodcutting 5 saves a tenth of the wood", wood - town.save().stock.wood == 54)


func check_forge() -> void:
	print("Forge")
	begin()
	check("the town centre forges", town.look().forge == "town_centre")
	town.set_person(0, { "stats": [300, 200, 100, 100], "skills": { "smithing": [2, 0] } })
	check("an axe can be ordered", town.order("axe", 1) == "")
	town.build("blacksmith", Vector3(50, 0, 40), 1, true)
	check("the blacksmith takes over", town.look().forge == "blacksmith")
	var smithy: int = town.save().places.size() - 1
	town.send([0], smithy)
	town.pass_days(2)
	check("they forge what waited", count_items("axe", 1) == 1)
	var smith: Dictionary = town.look().people[0]
	check("and stay inside without work: %s" % smith.does, smith.inside and smith.at == "blacksmith" and smith.does == "Waits for an order")
	var skill: Array = town.save().people[0].skills.smithing
	town.pass_days(3)
	check("without learning anything", town.save().people[0].skills.smithing == skill)
	town.order("hammer", 2)
	town.pass_days(1)
	check("a new order finds them there", count_items("hammer", 2) == 1)

	town.set_field("smithing", 2, 0)
	check("items work 10% better at level 2", is_equal_approx(town.look().item_bonus, 1.1))
	check("upgrades wait for level 3", town.upgrade_item(0) == "Needs forge technology 3")
	town.set_field("smithing", 3, 0)
	var stock: Dictionary = town.save().stock
	var held: Array = town.look().people[0].held
	check("the smith holds the hammer: %s" % [held], held == ["hammer", 2])
	check("an iron hammer from it", town.upgrade_item(0) == "")
	check("for the difference: 4 iron, no wood", stock.iron - town.save().stock.iron == 4 and stock.wood == town.save().stock.wood)
	town.begin("village", town.save())
	town.pass_days(3)
	check("they get it back better: %s" % [town.look().people[0].held], town.look().people[0].held == ["hammer", 3])
	town.remove(smithy, true)
	check("without a blacksmith the town centre forges again", town.look().forge == "town_centre")


func check_weapons() -> void:
	print("Weapons and armour")
	begin({ "items": { "sword": [0, 1, 0, 0, 0, 0] } })
	var saved: Dictionary = town.save()
	for person: Dictionary in saved.people:
		person.task = "idle"
	var one: Dictionary = saved.people[0]
	one.name = "Footman"
	one.stats = [400, 200, 100, 100]
	one.held = ["sword", 2]
	one.skills = { "sword": [0, 0], "archery": [0, 0] }
	var hits := func(level: int, skill: int, kind: String = "sword") -> Dictionary:
		one.held = [kind, level]
		one.skills = { "sword": [skill, 0], "archery": [skill, 0] }
		one.keeps_item = true
		town.begin("village", saved)
		return town.look().people[0]
	var plain: float = hits.call(2, 0).damage
	check("a wooden sword does 7 x 200/50 x 0.7: %.1f" % plain, is_equal_approx(plain, 19.6))
	check("a master's sword more than twice as much", hits.call(6, 0).damage > plain * 2)
	check("skill 10 makes it 1.3 / 0.7", is_equal_approx(hits.call(2, 10).damage, plain * 1.3 / 0.7))
	for level in range(2, 7):
		check("level %d: an axe hits harder than a sword, a sword harder than a lance" % level, hits.call(level, 0, "axe").damage > hits.call(level, 0).damage and hits.call(level, 0).damage > hits.call(level, 0, "lance").damage)
	var near: float = hits.call(2, 0, "bow").reach
	check("a simple bow shoots 15 far", is_equal_approx(near, 15))
	check("a master's bow 25", is_equal_approx(hits.call(6, 0, "bow").reach, 25))
	check("archery 10 shoots 30%% farther: %.1f" % hits.call(2, 10, "bow").reach, is_equal_approx(hits.call(2, 10, "bow").reach, near * 1.3))

	saved.stock.leather = 4
	saved.people[1].task = "farm"
	saved.people[1].stats = [400, 200, 100, 100]
	town.begin("village", saved)
	check("armour needs leather", town.order("armour", 2) == "Needs 1 more leather")
	saved.stock.leather = 5
	town.begin("village", saved)
	check("then it can be made", town.order("armour", 2) == "" and town.save().stock.leather == 0)
	saved.items.armour = [0, 1, 0, 0, 1, 0]
	town.begin("village", saved)
	check("an archer takes the light one", town.look().people[0].armour == ["armour", 2] and is_equal_approx(town.look().people[0].stops, 0.1))
	check("a farmer takes none", town.look().people[1].armour == [])
	var quick: float = town.look().people[0].speed
	hits.call(2, 0)
	var seen: Dictionary = town.look().people[0]
	check("a swordsman the best, which stops 25%% and slows 12%%: %.2f" % (seen.speed / quick), seen.armour == ["armour", 5] and is_equal_approx(seen.stops, 0.25) and absf(seen.speed / quick - 0.88) < 0.01)
	saved = town.save()
	check("it is saved", saved.people[0].armour == ["armour", 5])
	town.kill(0)
	check("and stays when its owner dies", town.save().items.armour == [0, 1, 0, 0, 1, 0])

	begin()
	saved = town.save()
	saved.people[0].name = "Swordsman"
	saved.people[0].stats = [900, 400, 100, 300]
	saved.people[0].held = ["sword", 5]
	town.begin("village", saved)
	town.bring_enemy("wolf", saved.people[0].position + Vector3(4, 0, 0), 0)
	town.pass_days(0.5)
	check("a wolf leaves 3 leather: %s" % [town.save().stock.get("leather", 0)], town.save().stock.leather == 3)


func check_small_things() -> void:
	print("Fences, pavement, decorations and planting")
	begin()
	var before: Dictionary = town.save().stock
	var z := 40.0
	while z < 90 and town.draw("fence", Vector3(-70, 0, z), Vector3(-26, 0, z), true) != "":
		z += 1
	check("a fence is there from the start", z < 90)
	var saved: Dictionary = town.save()
	check("44 of it cost 12 wood", before.wood - saved.stock.wood == 12)
	check("a second one can't lie on it", town.draw("fence", Vector3(-70, 0, z + 0.5), Vector3(-26, 0, z + 0.5), true) == "In the way")
	check("but it can go on from its end", town.draw("fence", Vector3(-26, 0, z), Vector3(-26, 0, z + 10), true) == "")
	check("a gate takes the place of a piece", town.build("fence_gate", saved.places[-1].position, 1, true) == "")
	check("and costs a bit less there", count_places("fence_gate") == 1 and count_places("fence") == 3 and town.save().stock.wood == saved.stock.wood - 2 - 2)

	check("pavement needs building 2", town.draw("pavement", Vector3(-70, 0, z - 8), Vector3(-60, 0, z - 8), true).begins_with("Needs"))
	town.set_field("building", 3, 0)
	town.set_field("farming", 3, 0)
	town.set_field("woodcutting", 3, 0)
	var slow: float = town.look().speed
	for i in 20:
		for x: float in [-48.0, -18.0, 18.0, 48.0]:
			if town.look().paved < 0.1:
				check("before a tenth is paved nobody is faster", is_equal_approx(town.look().speed, slow)) if i == 0 else null
				town.draw("pavement", Vector3(x - 14.7, 0, i * 5 - 50), Vector3(x + 14.7, 0, i * 5 - 50), true)
	check("a tenth of the territory can be paved", town.look().paved >= 0.1)
	check("then people walk 15% faster", is_equal_approx(town.look().speed, slow * 1.15))

	for i in 11:
		check("a flag fits", town.build("flag", Vector3(-70 + i * 4, 0, 80), 1, true) == "")
	check("eleven flags give 2 morale", town.look().mood.decorations == 2)
	town.build("fountain", Vector3(-60, 0, 70), 1, true)
	town.build("fountain", Vector3(-45, 0, 70), 1, true)
	check("all decorations give at most 5", town.look().mood.decorations == 5)

	var known := {}
	for name: String in town.save().nature:
		known[name] = true
	check("a fruit bush is planted", town.build("fruit_bush", Vector3(-60, 0, 90), 1, true) == "")
	check("and so is a tree", town.build("planted_tree", Vector3(-50, 0, 90), 1, true) == "")
	check("nothing of it is a building", count_places("fruit_bush") + count_places("planted_tree") == 0)
	saved = town.save()
	check("both are saved", saved.added.size() == 2)
	town.begin("village", saved)
	town.pass_days(12.5)
	saved = town.save()
	check("after 12 days they carry fruit and wood", saved.nature[saved.added[0][0]][0] > 0 and saved.nature[saved.added[1][0]][0] > 0)

	town.set_field("mining", 5, 0)
	var nature: Dictionary = saved.nature.duplicate(true)
	for name: String in nature:
		if "eposit" in name or nature[name][2] >= 500:
			nature[name] = [0.0, 0.0, nature[name][2]]
	begin({ "nature": nature, "fields": { "mining": [5, 0] } })
	town.set_task([0, 1], "mine")
	town.pass_days(30)
	saved = town.save()
	var small := 0
	for name: String in saved.nature:
		small += 1 if saved.nature[name][2] == 60 else 0
	check("empty deposits give a little again", small > 0)
	check("miners find small deposits", saved.added.any(func(one: Array) -> bool: return one[1].ends_with("deposit")))


func check_pen() -> void:
	print("Animals in a pen")
	begin()
	var spot := Vector3(-70, 0, 60)
	check("a pen needs farming 2", town.build("animal_pen", spot, 1, true).begins_with("Needs"))
	town.set_field("farming", 2, 0)
	while town.build("animal_pen", spot, 1, true) != "" and spot.x < 80:
		spot.x += 4
	check("then it can be built", spot.x < 80)
	var pen: int = town.save().places.size() - 1
	for i in 6:
		check("room for a goat", town.raise(pen, "goat") == "")
	check("six are all", town.raise(pen, "goat").begins_with("The pen is full"))
	check("cows need a better pen", town.raise(pen, "cow") == "Needs an animal pen of level 3")

	# a fence from the two corners in front
	town.draw("fence", spot + Vector3(-11.3, 0, -10), spot + Vector3(-11.3, 0, -26), true)
	town.draw("fence", spot + Vector3(-11.3, 0, -26), spot + Vector3(11.3, 0, -26), true)
	town.raise(pen, "goat")
	check("an open fence makes no pasture", town.look().pens[0][3] == 0)
	town.draw("fence", spot + Vector3(11.3, 0, -26), spot + Vector3(11.3, 0, -10), true)
	check("a closed one does", town.raise(pen, "goat") == "")
	var seen: Array = town.look().pens[0]
	check("of about 330 squares, for 11 more, but at most double: %s" % [seen], absi(seen[3] - 330) < 40 and seen[1] == 12)

	town.pass_days(3)
	var saved: Dictionary = town.save()
	check("they don't grow by themselves", saved.places[pen].herd.all(func(goat: Array) -> bool: return goat[1] == 0))
	saved.stock.food = 200
	town.begin("village", saved)
	check("animals are saved", town.look().pens[0][0] == 7)
	town.set_task([0, 1], "idle")
	town.send([0], pen)
	town.pass_days(2)
	check("without a gate nobody gets in: " + town.look().people[0].trouble, "gate" in town.look().people[0].trouble)
	for place: Dictionary in town.save().places:
		if place.kind == "fence" and place.length > 11 and absf(place.position.z - spot.z + 26) < 1:
			check("a gate fits: %s" % town.build("fence_gate", place.position, 1, true), true)
			break
	town.pass_days(2)
	seen = town.look().pens[0]
	check("a gate leaves the pasture closed", seen[3] > 290)
	var goats: Array = town.save().places[pen].herd
	check("someone looks after all seven, and they grow: %.2f, %s" % [goats[0][1], town.look().people[0]], seen[2] > 0.5 and goats[0][1] > 0.1)
	var carried := false
	for i in 80:
		if not carried:
			town.pass_days(0.25)
			saved = town.save()
			carried = saved.people[0].load == "food" and saved.people[0].load_amount > 0
	check("the grown ones become food: %d left" % saved.places[pen].herd.size(), saved.places[pen].herd.size() < 7)
	check("which is carried to a store", carried)
	check("and herding is learnt: %s" % [saved.people[0].skills], saved.people[0].skills.has("herding"))


func check_books() -> void:
	print("Books")
	town.begin("village", {})
	var bosses: int = town.look().lying_books.size() - 5 # they guard one each
	check("three bosses have an ancient one", bosses == 3)
	var lying: Array = town.look().lying_books.filter(func(book: Array) -> bool: return not book[0].ends_with("3"))
	check("old ruins with a book each: %s" % [lying], lying.size() == 5 and town.save().ruins.size() == 5)
	check("all outside the border", lying.all(func(book: Array) -> bool: return not book[2]))
	check("three of them secret", lying.filter(func(book: Array) -> bool: return book[0] in ["herbs", "books", "bolts"]).size() == 3)
	town.set_task([0, 1, 2], "idle")
	town.set_task([0], "wood")
	town.fetch([0], lying[0][1])
	town.pass_days(0.1)
	check("someone goes for it: " + town.look().people[0].does, town.save().people[0].task == "fetch")
	var saved: Dictionary = town.save()
	remove_animals(saved)
	town.begin("village", saved)
	check("a saved book is still there", town.look().lying_books.size() == 5 + bosses and town.save().ruins.size() == 5)
	town.pass_days(6)
	check("they bring it home", town.save().books == [lying[0][0]] and town.look().lying_books.size() == 4 + bosses)
	check("and go back to their work", town.save().people[0].task == "wood")

	town.add_book("farming 1", Vector3(12, 0, -30))
	town.fetch([0, 1, 2], Vector3(12, 0, -30))
	check("one person is enough", town.save().people.filter(func(person: Dictionary) -> bool: return person.task == "fetch").size() == 1)
	saved = town.save()
	saved.people[3].book = "mining 2"
	saved.books = ["farming 1", "herbs"]
	saved.stock = RICH.duplicate()
	town.begin("village", saved)
	town.kill(3)
	check("the book of a dead person lies there", town.look().lying_books.any(func(book: Array) -> bool: return book[0] == "mining 2"))

	raise_centre(2)
	check("a school stands", raise_somewhere("school")) # a ruin or a deposit can be at any one place
	check("a secret one needs a better school", town.read("herbs") == "Needs a school of level 2")
	town.set_task([0], "idle")
	check("a simple one can be read", town.read("farming 1") == "" and town.save().books == ["herbs"])
	town.pass_days(5)
	check("not in a few days", field("farming")[0] == 1)
	town.pass_days(8)
	check("it brings 100 points: %s" % [field("farming")], field("farming")[0] == 2)

	check("nobody knows how to build a house of healing", town.build("house_of_healing", Vector3(-40, 0, 40), 1, true) == "Unknown")
	saved = town.save()
	for name: String in saved.fields:
		saved.fields[name] = [3, 0]
	for place: Dictionary in saved.places:
		if place.kind == "school":
			place.level = 3
	saved.stock = RICH.duplicate()
	saved.books = ["herbs", "books"]
	town.begin("village", saved)
	town.set_task([1, 2], "idle")
	check("the secret books can be read now", town.read("herbs") == "" and town.read("books") == "")
	town.pass_days(1)
	for number in town.save().people.size():
		if town.save().people[number].reads == "herbs":
			town.kill(number)
			break
	check("the book of a reader who dies is not lost: %s" % [town.save().books], town.save().books == ["herbs"])
	town.set_task(range(town.save().people.size()).filter(func(number: int) -> bool: return town.save().people[number].reads == ""), "idle")
	town.read("herbs")
	town.pass_days(13)
	check("both are known: %s" % [town.save().known], town.save().known.size() == 2)
	for kind: String in ["house_of_healing", "library"]:
		var missing := "In the way"
		for i in 200:
			if missing == "In the way":
				missing = town.build(kind, Vector3(i % 20 * 8 - 76, 0, i / 20 * 14 - 70), 1, true)
		check("a %s can be built: %s" % [kind, missing], count_places(kind) == 1)


func check_damage() -> void:
	print("Damage")
	begin()
	town.build("house", Vector3(50, 0, 40), 1, true)
	var house: int = town.save().places.size() - 1
	town.damage(house, 200)
	check("a house stands after 200 points", count_places("house") > 0 and town.save().places[house].harm == 200)
	town.begin("village", town.save())
	check("the damage is saved", town.save().places[house].harm == 200)
	town.pass_days(1)
	check("nobody repairs it without builders", town.save().places[house].harm == 200)
	town.set_task([0, 1], "build")
	town.pass_days(3)
	check("builders do: %s" % town.save().places[house].harm, town.save().places[house].harm == 0)
	var wood: int = town.save().stock.wood
	var houses := count_places("house")
	town.damage(house, 460)
	check("it falls after 450", count_places("house") == houses - 1)
	check("nothing of it comes back", town.save().stock.wood == wood)
	for number in town.save().places.size():
		if town.save().places[number].kind == "field":
			town.damage(number, 9000)
			break
	check("nothing damages a field", count_places("field") > 0)


func count_places(kind: String) -> int:
	return town.save().places.filter(func(place: Dictionary) -> bool: return place.kind == kind).size()


func count_items(kind: String, level: int) -> int:
	var free: Array = town.save().items.get(kind, [0, 0, 0, 0, 0, 0])
	return free[level - 1] + town.look().people.filter(func(p: Dictionary) -> bool: return p.held == [kind, level]).size()


func field(name: String) -> Array:
	return town.save().fields[name]


func check(what: String, right: bool) -> void:
	print("  %s: %s" % ["right" if right else "WRONG", what])
	failed = failed or not right


func check_defence() -> void:
	print("Gates and towers")
	begin()
	check("without walls there is nothing to hide behind", not town.look().ring)
	var bare: Dictionary = town.save()
	for name: String in bare.nature:
		bare.nature[name] = [0, 0, 0]
	bare.items = { "bow": [0, 9, 0, 0, 0, 0] }
	bare.places = bare.places.filter(func(place: Dictionary) -> bool: return place.position.length() < 48)
	var number := 0
	for person: Dictionary in bare.people:
		person.merge({ "position": Vector3(number * 3 - 6, 0, 30), "home": Vector3(number * 3 - 6, 0, 30), "task": "idle", "name": "Citizen", "chosen": ["", -1] }, true)
		person.stats[1] = 40
		number += 1
	var size := 50.0
	var trouble := "In the way"
	while trouble != "" and size < 90: # rocks can be in the way
		size += 2
		trouble = ""
		town.begin("village", bare)
		var corners := [Vector3(-size, 0, -size), Vector3(size, 0, -size), Vector3(size, 0, size), Vector3(-size, 0, size)]
		for i in 4:
			trouble += town.draw("wall", corners[i], corners[(i + 1) % 4], true)
	check("walls all around %s" % trouble, trouble == "")
	var there: Vector3 # the gate takes a piece near the middle of one side
	for place: Dictionary in town.save().places:
		if place.kind == "wall" and place.position.z < -size + 1 and absf(place.position.x) < absf(there.x if there else 99.0):
			there = place.position
	check("and a gate", town.build("gate", there, 1, true) == "")
	town.pass_days(0.1)
	check("the town is closed in, and the gate is open", town.look().ring and town.look().gates == [false])
	var gate := find_place("gate")
	bare = town.save()

	town.set_gate_order(gate, 2)
	town.pass_days(0.05)
	check("the player can close it", town.look().gates == [true])
	town.begin("village", town.save())
	town.pass_days(0.05)
	check("and it stays closed in a saved story", town.look().gates == [true])
	town.set_gate_order(gate, 0)
	check("and open it", town.look().gates == [false])

	# a wolf outside, and someone who picks flowers there
	bare.people[0].position = there + Vector3(0, 0, -20)
	bare.people[0].home = bare.people[0].position
	town.begin("village", bare)
	town.pass_days(0.05)
	town.bring_enemy("wolf", there + Vector3(-15, 0, -20), 0)
	town.pass_days(0.04)
	check("an attack: %s, %s" % [town.look().under_attack, town.look().people[0].does], town.look().under_attack or town.look().people[0].does == "Fights a wolf")

	begin_at_gate(bare, there, Vector3(0, 0, -4), Vector3(28, 0, -8))
	town.pass_days(0.03)
	check("someone outside runs home: " + town.look().people[0].does, town.look().people[0].does == "Runs home")
	check("and the gate waits for them", town.look().gates == [false] or town.save().people[0].position.z > there.z - 1)
	town.clear_enemies()
	town.pass_days(0.8)
	check("they came inside", town.save().people[0].position.z > there.z)
	begin_at_gate(bare, there, Vector3(0, 0, 25), Vector3(6, 0, -8))
	town.pass_days(0.03)
	check("a gate closes before enemies who come", town.look().gates == [true])
	town.pass_days(0.1)
	check("they can't come in: %s" % [town.look().creatures], town.look().creatures.all(func(creature: Array) -> bool: return creature[1].z < there.z))
	town.clear_enemies()
	town.pass_days(0.2)
	check("it is still closed a moment later", town.look().gates == [true])
	town.pass_days(0.35)
	check("and opens after ten seconds", town.look().gates == [false] and not town.look().under_attack)
	begin_at_gate(bare, there, Vector3(0, 0, 25), Vector3(6, 0, -8))
	town.set_gate_order(gate, 1)
	town.pass_days(0.03)
	check("a gate that is held open stays open", town.look().gates == [false])

	# towers
	town.begin("village", bare)
	check("a tower stands behind the gate", town.build("watchtower", there + Vector3(12, 0, 14), 1, true) == "")
	check("a second one can't stand beside it", town.build("watchtower", there + Vector3(-2, 0, 14), 1, true) == "In the way")
	check("nor where the first one shoots", town.build("watchtower", there + Vector3(12, 0, 48), 1, true) == "In the way")
	check("but farther away it can", town.build("watchtower", there + Vector3(12, 0, 54), 1, true) == "")
	town.begin("village", bare)
	town.build("watchtower", there + Vector3(12, 0, 14), 1, true)
	town.bring_enemy("orc", there + Vector3(12, 0, -4), 0)
	var orc: float = town.look().creatures.back()[2]
	town.pass_days(0.1)
	var alone: float = orc - town.look().creatures.back()[2]
	check("an empty tower shoots too: %.1f" % alone, alone > 0)
	town.begin("village", bare)
	town.build("watchtower", there + Vector3(12, 0, 14), 1, true)
	var tower := find_place("watchtower")
	town.send([0, 1, 2, 3], tower)
	town.pass_days(1)
	var seen: Array = town.look().towers[0]
	check("three archers inside: %s" % [seen], seen[1] == 3 and seen[2] == 3)
	check("a tower shoots twice as far as before: %.1f" % seen[3], is_equal_approx(seen[3], 17 * 2.2) and seen[4] == 400)
	var skills := func() -> Array: return town.save().people.map(func(person: Dictionary) -> Dictionary: return person.skills)
	var skilled: Array = skills.call()
	town.pass_days(1)
	check("they learn nothing while they wait", skills.call() == skilled)
	town.begin("village", town.save())
	town.pass_days(1)
	check("they stay there in a saved story", town.look().towers[0][1] == 3)
	for i in 4:
		if not town.look().people[i].inside: # there was no room for them
			town.bring_enemy("orc", there + Vector3(12, 0, 5), i)
	var before: float = town.look().creatures.back()[2]
	town.pass_days(0.2)
	var left: Array = town.look().creatures.filter(func(creature: Array) -> bool: return creature[0] == "orc")
	check("they shoot an orc: %.0f, %s" % [before, left], left.is_empty() or left[0][2] < before)
	check("and learn archery by it", skills.call() != skilled)
	town.damage(tower, 370)
	town.pass_days(0.05)
	check("everyone leaves a tower that falls", town.look().towers[0][1] == 0)
	check("a bolt tower is unknown", town.build("bolt_tower", Vector3(24, 0, -34), 1, true) == "Unknown")
	bare.known = { "bolts": true }
	for name: String in bare.fields:
		bare.fields[name] = [4, 0]
	bare.stock = RICH.duplicate()
	town.begin("village", bare)
	check("until its book is read", town.build("bolt_tower", Vector3(24, 0, -34), 1, true) == "")
	town.send([0, 1], find_place("bolt_tower"))
	town.pass_days(1)
	town.bring_enemy("orc", Vector3(24, 0, -53), 2)
	before = town.look().creatures.back()[2]
	town.pass_days(0.1)
	left = town.look().creatures.filter(func(creature: Array) -> bool: return creature[0] == "orc")
	check("one bolt wounds an orc badly: %.0f, %s, %s" % [before, left, town.look().towers], left.is_empty() or left[0][2] < before - 50)
	var fortress := "In the way"
	for i in 200:
		if fortress == "In the way":
			fortress = town.build("fortress", Vector3(i % 20 * 8 - 76, 0, i / 20 * 14 - 70), 1, true)
	check("a fortress: %s" % fortress, fortress == "")


## Two walls that are not linked: a long one with a corner, a gate and a tower at its end, and one alone.
func check_wall_guards() -> void:
	print("Guards on walls")
	begin()
	var bare: Dictionary = town.save()
	for name: String in bare.nature:
		bare.nature[name] = [0, 0, 0]
	bare.items = {}
	bare.stock = RICH.duplicate()
	bare.fields.building = [2, 0]
	bare.places = bare.places.filter(func(place: Dictionary) -> bool: return place.position.length() < 48)
	while bare.people.size() < 8:
		bare.people.append(bare.people[0].duplicate(true))
	var number := 0
	for person: Dictionary in bare.people:
		person.merge({ "position": Vector3(number * 3 - 6, 0, 30), "home": Vector3(number * 3 - 6, 0, 30), "task": "idle", "name": "Citizen", "chosen": ["", -1] }, true)
		person.stats[1] = 40
		number += 1
	var z := 52.0 # rocks can be in the way
	var trouble := "In the way"
	while trouble != "" and z < 90:
		z += 2
		town.begin("village", bare)
		trouble = town.draw("wall", Vector3(-22, 0, z), Vector3(22, 0, z), true) + town.draw("wall", Vector3(22, 0, z), Vector3(34, 0, z - 9), true) + town.draw("wall", Vector3(-52, 0, z), Vector3(-37.4, 0, z), true)
		if trouble == "":
			trouble = town.build("gate", Vector3(0, 0, z), 1, true) + town.build("wall_tower", Vector3(-22, 0, z), 1, true)
	check("two walls, one with a gate and a tower %s" % trouble, trouble == "")
	town.pass_days(0.02)
	var places: Array = town.save().places
	var long := -1
	var other := -1
	for i in places.size():
		if places[i].kind == "wall":
			if places[i].position.x < -30:
				other = i
			elif places[i].position.x < 0:
				long = i
	check("each has room for its length: %s, %s" % [town.look_at_wall(long), town.look_at_wall(other)], town.look_at_wall(long) == [0, 16] and town.look_at_wall(other) == [0, 4])
	var everyone := PackedInt32Array(range(8))
	town.patrol_wall(everyone, other, false)
	check("no more go up than have room: %s" % [town.look_at_wall(other)], town.look_at_wall(other) == [4, 4])
	town.patrol_wall([4, 5, 6, 7, 0, 1, 2, 3], other, false)
	check("the wall stays full", town.look_at_wall(other) == [4, 4])
	town.begin("village", town.save())
	check("also in a saved story", town.look_at_wall(other) == [4, 4])

	town.set_task(everyone, "idle")
	town.patrol_wall([0, 1, 2], long, false)
	town.pass_days(1.5)
	var low := 99.0
	var high := -99.0
	var up := true
	var beside := 0.0
	for i in 160:
		town.pass_days(0.05)
		for k in 3:
			var person: Dictionary = town.look().people[k]
			low = minf(low, person.position.x)
			high = maxf(high, person.position.x)
			up = up and person.on_wall and person.position.y > 3
			var corner := 22.0
			var middle: float = z if person.position.x < corner else z - (person.position.x - corner) * 0.75
			beside = maxf(beside, absf(person.position.z - middle))
	check("they stay on top", up)
	check("they walk from one end to the other, over the gate and round the corner: %.1f to %.1f" % [low, high], low < -17 and low > -23 and high > 28 and high < 35)
	check("and never beside the wall: %.1f" % beside, beside < 3.5)
	var watching: Dictionary = town.save()
	town.begin("village", watching)
	town.pass_days(0.2)
	check("they are still up there in a saved story: %s" % town.look().people[0].does, town.look().people[0].on_wall and town.look().people[0].does == "Patrols on the wall")

	town.bring_enemy("orc", Vector3(-10, 0, z + 9), 0)
	var most := 0 # the orc gives up now and then, as it can't get to them, and then they come out again
	var outside := 3
	for i in 24:
		town.pass_days(0.05)
		most = maxi(most, town.look().people.slice(0, 3).filter(func(person: Dictionary) -> bool: return person.inside).size())
		outside = mini(outside, town.look().people.slice(0, 3).filter(func(person: Dictionary) -> bool: return person.on_wall).size())
	check("in an attack they fill the tower, and the third stays on the wall: %d, %d" % [most, outside], most == 2 and outside == 1)
	check("the enemy can't hurt them", town.look().people.slice(0, 3).all(func(person: Dictionary) -> bool: return person.inside or person.position.y > 3))
	town.hit("axe", 100000)
	town.pass_days(0.8)
	var after: Array = town.look().people.slice(0, 3)
	check("afterwards they walk on the wall again: %s" % [after.map(func(person: Dictionary) -> String: return person.does)], after.all(func(person: Dictionary) -> bool: return person.on_wall))

	watching = town.save()
	watching.items = { "bow": [0, 9, 0, 0, 0, 0] }
	watching.places = watching.places.filter(func(place: Dictionary) -> bool: return place.kind != "wall_tower")
	for i in 3:
		watching.people[i].chosen = ["", watching.places.find_custom(func(place: Dictionary) -> bool: return place.position.is_equal_approx(places[long].position))]
		watching.people[i].task = "patrol"
		watching.people[i].held = ["bow", 2]
		watching.people[i].keeps_item = true
	town.begin("village", watching)
	town.pass_days(0.1)
	town.bring_enemy("orc", Vector3(-6, 0, z + 9), 0)
	var health: float = town.look().creatures.back()[2]
	town.pass_days(0.4)
	var orcs: Array = town.look().creatures.filter(func(creature: Array) -> bool: return creature[0] == "orc")
	check("without a tower those with a bow shoot from the wall: %s" % [orcs], orcs.is_empty() or orcs[0][2] < health)
	check("and stay up: %s" % [town.look().people.slice(0, 3).map(func(person: Dictionary) -> String: return person.does)], town.look().people.slice(0, 3).all(func(person: Dictionary) -> bool: return person.on_wall))

	town.begin("village", watching)
	town.pass_days(0.1)
	town.gather([0], Vector3(0, 0, 30))
	town.pass_days(0.6)
	check("someone who is called comes down: %s" % [town.look().people[0].position], absf(town.look().people[0].position.y) < 0.1 and town.look().people[0].position.z < 40)
	for i in range(watching.places.size() - 1, -1, -1):
		if watching.places[i].kind in ["wall", "gate"] and watching.places[i].position.x > -30:
			town.remove(i, true)
	town.pass_days(0.3)
	check("nobody hangs in the air when the wall falls: %s" % [town.look().people.map(func(person: Dictionary) -> Array: return [person.does, person.position])], town.look().people.all(func(person: Dictionary) -> bool: return absf(person.position.y) < 0.1))


## Someone and a wolf at places seen from the gate.
func check_machines() -> void:
	print("Siege machines")
	begin()
	var bare: Dictionary = town.save()
	for name: String in bare.nature:
		bare.nature[name] = [0, 0, 0]
	bare.places = bare.places.filter(func(place: Dictionary) -> bool: return place.position.length() < 40)
	bare.items = { "bow": [0, 9, 0, 0, 0, 0] }
	for person: Dictionary in bare.people:
		person.merge({ "task": "idle", "name": "Citizen", "chosen": ["", -1] }, true)
		person.stats[1] = 60
	town.begin("village", bare)
	check("a workshop needs technology", town.build("siege_workshop", Vector3(0, 0, 70), 1, true) != "")
	for field: Array in [["building", 3], ["military", 3], ["mining", 3], ["farming", 3]]:
		town.set_field(field[0], field[1], 0)
	check("and stands: ", town.build("siege_workshop", Vector3(0, 0, 70), 1, true) == "")
	var workshop := find_place("siege_workshop")
	check("a stone thrower needs its book", town.make_machine(workshop, "stone_thrower", false) == "Needs its book")
	check("a siege tower needs a better workshop", town.make_machine(workshop, "siege_tower", false) == "Needs a siege workshop of level 2")
	var iron: int = town.save().stock.iron
	check("a bolt shooter can be made", town.make_machine(workshop, "bolt_shooter", false) == "")
	check("and is paid", town.save().stock.iron == iron - 125)
	var shooter := find_place("bolt_shooter")
	check("not all at once", not town.save().places[shooter].built)
	town.send([0, 1, 2], shooter)
	town.pass_days(4)
	check("builders make it", town.save().places[shooter].built)
	var start: Vector3 = town.save().places[shooter].position
	town.set_task([0, 1, 2], "idle")
	town.send([0], shooter)
	town.pass_days(1)
	town.drive(shooter, start + Vector3(20, 0, 0), -1)
	town.pass_days(0.3)
	check("one person can't move it", town.save().places[shooter].position.distance_to(start) < 0.1)
	town.send([1, 2], shooter)
	town.pass_days(1)
	check("two are its crew: %s" % [town.look().towers], town.look().towers.any(func(tower: Array) -> bool: return tower[0] == "bolt_shooter" and tower[1] == 2))
	town.drive(shooter, start + Vector3(20, 0, 0), -1)
	town.pass_days(0.4)
	check("who move it: %s" % [town.save().places[shooter].position - start], town.save().places[shooter].position.distance_to(start + Vector3(20, 0, 0)) < 2)
	check("and come along", town.save().people[0].position.distance_to(town.save().places[shooter].position) < 8)
	var saved: Dictionary = town.save()
	town.begin("village", saved)
	town.pass_days(1)
	check("also in a saved story", town.look().towers.any(func(tower: Array) -> bool: return tower[0] == "bolt_shooter" and tower[1] == 2))
	var here: Vector3 = town.save().places[shooter].position
	for i in 3: # one behind the other
		town.bring_enemy("orc", here + Vector3(0, 0, -20 - i * 2.5), 0)
	town.pass_days(0.09)
	var health: Array = town.look().creatures.map(func(creature: Array) -> float: return creature[2])
	check("its bolt goes through several: %s" % [health], health.size() < 3 or health.filter(func(points: float) -> bool: return points < health.max() - 1 or health.max() < 250).size() >= 2)
	town.clear_enemies()

	town.begin("village", saved)
	town.pass_days(1)
	town.bring_enemy("orc", here + Vector3(70, 0, 0), 2)
	town.drive(shooter, Vector3(), 0)
	town.pass_days(0.3)
	check("it goes after an enemy: %.1f" % town.save().places[shooter].position.distance_to(here), town.save().places[shooter].position.distance_to(here) > 3 or town.look().creatures.is_empty() or town.look().creatures[0][2] < 200)
	town.clear_enemies()

	saved.stock = { "food": 1000, "wood": 1000, "stone": 1000, "iron": 1000 }
	saved.places[workshop].level = 2
	town.begin("village", saved)
	var missing: String = town.make_machine(workshop, "siege_tower", true)
	check("now a siege tower too " + missing, missing == "")
	var tower := find_place("siege_tower")
	town.send([0, 1, 2], tower)
	town.pass_days(1.5)
	check("they go inside: %s" % [town.look().towers], town.look().towers.any(func(one: Array) -> bool: return one[0] == "siege_tower" and one[1] == 3))
	var before: Vector3 = town.save().places[tower].position
	town.drive(tower, before + Vector3(0, 0, -15), -1)
	town.pass_days(0.5)
	check("and ride in it", town.save().places[tower].position.distance_to(before) > 10)
	town.damage(tower, 1000)
	check("when it breaks they stand outside", find_place("siege_tower") < 0 and town.save().people.size() == bare.people.size())


func begin_at_gate(saved: Dictionary, gate: Vector3, person: Vector3, wolf: Vector3) -> void:
	saved.people[0].position = gate + person
	saved.people[0].home = gate + person
	town.begin("village", saved)
	town.pass_days(0.03)
	town.bring_enemy("wolf", gate + wolf, 0)


func find_place(kind: String) -> int:
	var places: Array = town.save().places
	for i in places.size():
		if places[i].kind == kind:
			return i
	return -1
