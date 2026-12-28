extends "res://tools/check_screens.gd"
## Lets people and creatures fight in a new village, and checks how it ends. Prints "right" or "WRONG" for each.
## It writes over the saved story, so give it a folder of its own:
## XDG_DATA_HOME=/tmp/fights godot --headless --path . --fixed-fps 30 --script tests/check_fights.gd -- [NAME ...]

const CENTRE := Vector3(0, 0, -62)
const ALL := ["hare", "deer", "sheep", "horse", "boar", "aurochs", "bear", "wolf", "rat", "spider", "griffin", "goblin", "orc", "centaur", "lizardfolk", "minotaur", "forest_guardian", "stone_giant", "hydra", "dragon"]
const PEOPLE := {
	"citizen": ["Citizen", [72, 26, 26, 27], [], "idle"],
	"footman": ["Footman", [147, 51, 51, 52], ["sword", 2], "patrol"],
	"swordsman": ["Swordsman", [230, 100, 70, 90], ["sword", 3], "patrol"],
	"knight": ["Swordsman", [230, 130, 70, 90], ["sword", 3], "patrol", ["armour", 5]],
	"champion": ["Swordsman", [450, 220, 110, 160], ["sword", 5], "patrol"],
	"master": ["Archer", [320, 200, 130, 100], ["bow", 5], "patrol"],
}
# people, creatures, how far they are, seconds, what must be true at the end
const FIGHTS := {
	"wolves": [{ "footman": 3 }, "wolf", 5, 14, 60, "people >= 1 and creatures <= 2"],
	"pack": [{ "citizen": 1 }, "wolf", 5, 9, 40, "people == 0"],
	"rats": [{ "footman": 4 }, "rat", 8, 14, 40, "people == 4 and creatures <= 6"],
	"spiders": [{ "footman": 3 }, "spider", 2, 8, 45, "people >= 2 and creatures == 0"],
	"griffin": [{ "footman": 5 }, "griffin", 1, 9, 70, "people >= 3 and creatures == 0"],
	"goblins": [{ "footman": 6 }, "goblin", 7, 20, 40, "people >= 5 and creatures <= 4"],
	"knights": [{ "knight": 4 }, "orc", 5, 20, 60, "people >= 3 and creatures == 0"],
	"few_against_orcs": [{ "footman": 4 }, "orc", 5, 20, 60, "people <= 1"],
	"orcs": [{ "swordsman": 9 }, "orc", 6, 20, 60, "people >= 6 and creatures == 0"],
	"lizards": [{ "swordsman": 6 }, "lizardfolk", 6, 16, 60, "people >= 4 and creatures == 0"],
	"centaurs": [{ "swordsman": 6 }, "centaur", 4, 22, 80, "people >= 4 and creatures <= 2"],
	"thief": [{ "swordsman": 3 }, "goblin", 1, 6, 20, "creatures == 0 and wood == 28 and food > 80"], # what it stole comes back
	"minotaur": [{ "champion": 10 }, "minotaur", 1, 18, 60, "people >= 6 and creatures == 0"],
	"few_against_minotaur": [{ "footman": 6 }, "minotaur", 1, 18, 60, "people <= 3 and creatures == 1"],
	"hydra": [{ "champion": 16 }, "hydra", 1, 20, 90, "people >= 9 and left < 1300"],
	"dragon": [{ "champion": 14, "master": 12 }, "dragon", 1, 24, 110, "people >= 8 and left < 2200"],
	"few_against_dragon": [{ "swordsman": 12 }, "dragon", 1, 24, 80, "people <= 3 and creatures == 1"],
	"asleep": [{ "champion": 6 }, "stone_giant", 1, 14, 20, "people == 6 and creatures == 1"],
	"raid": [{ "citizen": 1 }, "rat", 8, 40, 70, "people == 1 and food < 485 and food > 440"],
}


func run() -> void:
	if OS.get_environment("XDG_DATA_HOME").is_empty(): # never over the player's own story
		print("WRONG: set XDG_DATA_HOME to a folder of its own first")
		quit(1)
		return
	root.size = Vector2i(1920, 1080)
	var names: Array = OS.get_cmdline_user_args()
	for fight: String in names if not names.is_empty() else FIGHTS.keys():
		var ending := await try_fight(fight, FIGHTS[fight])
		var check := Expression.new()
		check.parse(FIGHTS[fight][5], ending.keys())
		print("%s %s: %s" % ["right" if check.execute(ending.values()) else "WRONG", fight, ending])
	quit()


func try_fight(name: String, fight: Array) -> Dictionary:
	seed(name.hash())
	DirAccess.remove_absolute("user://story.save")
	await open()
	await click("296,256") # Quiet Meadows, where the town is in the middle
	await click("800,254") # a town centre
	await wait(0.5)
	while not root.get_camera_3d():
		await click("800,481")
		await wait(0.5)
	var story := read_story()
	var pattern: Dictionary = story.people[0].duplicate(true)
	story.people = []
	for kind: String in fight[0]:
		for i in fight[0][kind]:
			var person := pattern.duplicate(true)
			person.name = PEOPLE[kind][0]
			person.stats = PEOPLE[kind][1].duplicate()
			person.class_stats = person.stats.duplicate()
			person.health = float(person.stats[0])
			person.held = PEOPLE[kind][2].duplicate()
			person.task = PEOPLE[kind][3]
			person.armour = PEOPLE[kind][4].duplicate() if PEOPLE[kind].size() > 4 else []
			person.position = CENTRE + Vector3(-6 + 3 * (i % 5), 0, 2 + 3 * (i / 5))
			person.home = person.position
			if person.task == "patrol":
				person.patrol_stops = [person.position, person.position + Vector3(5, 0, 0)]
			story.people.append(person)
	var home := CENTRE - Vector3(0, 0, fight[3])
	var health: int = JSON.parse_string(FileAccess.get_file_as_string("res://data/creatures.json")).creatures[fight[1]].stats[0]
	var members := []
	for i in fight[2]:
		members.append([1, false, home + Vector3(-4 + 3 * (i % 4), 0, -3 * (i / 4)), 0.0, float(health), "", 0])
	var hoard := {}
	if name == "thief":
		members[0][5] = "wood"
		members[0][6] = 8
		hoard = { "food": 30 }
		story.stock.wood = 20
		story.stock.food = 60
	elif name == "raid":
		story.stock.food = 500
		story.day = 30
	story.animals = [[fight[1], home, members, hoard, story.day if name == "raid" else 0]]
	for kind: String in ALL: # nobody else comes
		if kind != fight[1]:
			story.animals.append([kind, Vector3(90, 0, 90), [], {}, 0])
	for kind: String in ["goblin", "orc", "centaur", "lizardfolk"]: # their towns fell long ago
		story.animals.append([kind, Vector3(90, 0, 90), [], {}, 0, 0, 0, [-1, 0.0, 0, 0, 0.0, false, true, []]])
	FileAccess.open("user://story.save", FileAccess.WRITE).store_var(story)
	await open()
	await click("755,398") # go on
	while not root.get_camera_3d():
		await wait(0.5)
		await click("755,398")
	await create_timer(fight[4]).timeout
	var began: float = story.day + story.day_time
	story = read_story()
	if story.is_empty() or story.day + story.day_time == began: # nobody is left, so it is not saved any more
		return { "people": 0, "creatures": fight[2], "left": health, "food": 0, "wood": 0 }
	var alive: int = story.animals[0][2].filter(func(member: Array) -> bool: return member[4] > 0).size()
	return { "people": story.people.size(), "creatures": alive, "left": story.animals[0][2][0][4], "food": story.stock.food, "wood": story.stock.wood }


func open() -> void:
	change_scene_to_file("res://scenes/game.tscn")
	await create_timer(1).timeout
	root.propagate_notification(Node.NOTIFICATION_WM_MOUSE_ENTER)
	await click("180,197")
	await wait(0.5)


func read_story() -> Dictionary:
	root.propagate_notification(Node.NOTIFICATION_APPLICATION_PAUSED) # the game saves
	var file := FileAccess.open("user://story.save", FileAccess.READ)
	return file.get_var() if file else {}
