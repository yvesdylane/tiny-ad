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
	check_levels()
	check_work_and_school()
	check_building()
	check_forge()
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


## A village with enough of everything. stock changes a saved town, since that is how it is read.
func begin(changes := {}) -> void:
	town.begin("village", {})
	var saved: Dictionary = town.save()
	saved.stock = RICH.duplicate()
	saved.merge(changes, true)
	town.begin("village", saved)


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
	check("5 beginners on patrol bring at most 1.25 points a day: %.1f percent in 20 days" % field("military")[1], field("military")[1] > 15 and field("military")[1] < 38)
	begin({ "fields": { "farming": [1, 0], "woodcutting": [1, 0], "mining": [1, 0], "smithing": [1, 0], "building": [1, 0], "hunting": [1, 0], "faith": [1, 0], "military": [1, 0] } })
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


## Free ones, and those that people have.
func count_items(kind: String, level: int) -> int:
	var free: Array = town.save().items.get(kind, [0, 0, 0, 0, 0, 0])
	return free[level - 1] + town.look().people.filter(func(p: Dictionary) -> bool: return p.held == [kind, level]).size()


func field(name: String) -> Array:
	return town.save().fields[name]


func check(what: String, right: bool) -> void:
	print("  %s: %s" % ["right" if right else "WRONG", what])
	failed = failed or not right
