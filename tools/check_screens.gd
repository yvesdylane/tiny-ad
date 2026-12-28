extends SceneTree
# Goes through the game with the mouse and the keys, and saves pictures.
# Usage: godot --path . --script tools/check_screens.gd -- FOLDER [STEPS]
# STEPS are
#   POINT             a click. "POINT*2" clicks twice, "r:POINT" is the right button
#   POINT>POINT       a drag
#   m:POINT           moves the mouse there
#   k:KEY             presses a key, such as k:Escape or k:Ctrl+1
#   hold:KEY, release:KEY
#   wait:SECONDS, speed:TIMES
#   town              waits until the town is there
#   see:KIND          moves the view to the nearest thing of that kind to the middle of the town, see:KIND:-1 to the farthest
#   wheel:TIMES       turns the wheel over the middle: closer, or farther when it is below 0
#   story             prints the saved story
#   anything else     saves a picture under this name
# A POINT is "x,y" in the units of the interface, from the right or lower edge when it is below 0,
# or "@KIND" for the nearest thing of that kind to the middle: @town_centre, @oak, @citizen, @deer.
# "@citizen:3" is the fourth nearest.

const TOUR := "wait:1.5 home 180,197 adventure k:Escape 180,317 controls k:Escape 180,197"

var held: Array[Key] = []


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	var arguments := OS.get_cmdline_user_args()
	var folder := arguments[0]
	var steps := " ".join(arguments.slice(1)) if arguments.size() > 1 else TOUR
	if DisplayServer.get_name() == "headless": # quick, for "story" only: there are no pictures
		root.size = Vector2i(1920, 1080)
	change_scene_to_file("res://scenes/game.tscn")
	await create_timer(0.5).timeout
	root.propagate_notification(Node.NOTIFICATION_WM_MOUSE_ENTER)
	for step: String in steps.split(" ", false):
		if step.begins_with("wait:"):
			await wait(step.trim_prefix("wait:").to_float())
		elif step.begins_with("speed:"):
			Engine.time_scale = step.trim_prefix("speed:").to_float()
		elif step.begins_with("m:"):
			move(to_point(step.trim_prefix("m:")), 0)
			await wait(0.3)
		elif step.begins_with("hold:"):
			press(OS.find_keycode_from_string(step.trim_prefix("hold:")), true)
		elif step.begins_with("release:"):
			press(OS.find_keycode_from_string(step.trim_prefix("release:")), false)
		elif step.begins_with("k:"):
			var parts := step.trim_prefix("k:").split("+")
			for i in parts.size():
				press(OS.find_keycode_from_string(parts[i]), true)
			for i in parts.size():
				press(OS.find_keycode_from_string(parts[-1 - i]), false)
			await wait(0.2)
		elif step == "town":
			while not root.get_camera_3d():
				await process_frame
			await wait(1)
		elif step.begins_with("see:"):
			await see(step.trim_prefix("see:"))
		elif step.begins_with("wheel:"):
			var times := step.trim_prefix("wheel:").to_int()
			move(root.size / 2, 0)
			for i in absi(times):
				touch(root.size / 2, MOUSE_BUTTON_WHEEL_UP if times > 0 else MOUSE_BUTTON_WHEEL_DOWN, true)
			await wait(1)
		elif step == "story":
			print_story()
		elif "," in step or step.begins_with("@") or step.begins_with("r:"):
			await click(step)
		else:
			await process_frame
			await RenderingServer.frame_post_draw
			root.get_texture().get_image().save_png(folder.path_join(step + ".png"))
	quit()


## Nothing is drawn meanwhile, so with --fixed-fps 60 a long wait is over much sooner.
func wait(seconds: float) -> void:
	RenderingServer.render_loop_enabled = false
	await create_timer(seconds, true, false, true).timeout
	RenderingServer.render_loop_enabled = true
	await process_frame
	await process_frame


func click(step: String) -> void:
	var button := MOUSE_BUTTON_RIGHT if step.begins_with("r:") else MOUSE_BUTTON_LEFT
	var times := step.get_slice("*", 1).to_int() if "*" in step else 1
	var points := step.trim_prefix("r:").get_slice("*", 0).split(">")
	var from := to_point(points[0])
	for i in times:
		move(from, 0)
		touch(from, button, true)
		await process_frame
		if points.size() > 1:
			for k in 10:
				move(from.lerp(to_point(points[1]), (k + 1) / 10.0), MOUSE_BUTTON_MASK_LEFT)
				await process_frame
		touch(to_point(points[-1]) if points.size() > 1 else from, button, false)
		await process_frame
		await process_frame
	await wait(0.25)


## From the interface to the window.
func to_point(text: String) -> Vector2:
	var size := root.get_visible_rect().size
	var point: Vector2
	if text.begins_with("@"):
		var found := find(text.trim_prefix("@").get_slice(":", 0))
		var number := text.get_slice(":", 1).to_int() if ":" in text else 0
		if number >= found.size():
			printerr("There is no ", text)
			return Vector2.ZERO
		point = found[number]
	else:
		var numbers := text.split_floats(",")
		point = Vector2(numbers[0], numbers[1])
		point.x += size.x if point.x < 0 else 0.0
		point.y += size.y if point.y < 0 else 0.0
	return root.get_screen_transform() * point


## A click on the small map, at the nearest one to the middle of the town.
func see(kind: String) -> void:
	var nodes := get_nodes(kind.get_slice(":", 0))
	if not nodes:
		printerr("There is no ", kind)
		return
	var starts: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/starts.json")).starts
	root.propagate_notification(Node.NOTIFICATION_APPLICATION_PAUSED) # the game saves
	var story: Dictionary = FileAccess.open("user://story.save", FileAccess.READ).get_var()
	var begin: Vector3 = story.get("land", {}).get("begin", Vector3.ZERO)
	nodes.sort_custom(func(a: Node3D, b: Node3D) -> bool: return a.global_position.distance_to(begin) < b.global_position.distance_to(begin))
	var place := nodes[kind.get_slice(":", 1).to_int() if ":" in kind else 0].global_position
	var middle := Vector2.ZERO
	for control: Control in root.find_children("*", "Control", true, false):
		if control.size == Vector2(184, 184) and control.is_visible_in_tree():
			middle = control.global_position + control.size / 2
	var point: Vector2 = middle - Vector2(place.x, place.z) * 184 / story.get("land", {}).get("size", starts[story.start].get("map_size", 0))
	await click("%f,%f" % [point.x, point.y])
	await wait(1)


func get_nodes(kind: String) -> Array[Node3D]:
	var type := "Citizen" if kind == "citizen" else "CreatureModel" if kind in ["hare", "deer", "sheep", "horse", "boar", "aurochs", "bear", "wolf", "rat", "spider", "griffin", "goblin", "orc", "centaur", "lizardfolk", "minotaur", "forest_guardian", "stone_giant", "hydra", "dragon"] else "WorldModel"
	var nodes: Array[Node3D] = []
	if kind.get_slice("_", 1) in ["home", "store", "hall", "wall", "gate", "tower"] and kind.get_slice("_", 0) in ["goblin", "orc", "centaur", "lizardfolk"]:
		for node: Node3D in root.get_camera_3d().get_parent().find_children(kind + "*", "MeshInstance3D", true, false):
			if node.is_visible_in_tree():
				nodes.append(node)
		return nodes
	for node: Node3D in root.get_camera_3d().get_parent().find_children("*", type, true, false):
		if node.is_visible_in_tree() and (kind == "citizen" or node.get("kind") == kind) and node.get_viewport() == root:
			nodes.append(node)
	return nodes


func find(kind: String) -> Array[Vector2]:
	var camera := root.get_camera_3d()
	var middle := root.get_visible_rect().size / 2
	var points: Array[Vector2] = []
	for node in get_nodes(kind):
		var point := camera.unproject_position(node.global_position + Vector3(0, 2, 0))
		if Rect2(0, 40, middle.x * 2, middle.y * 2 - 250).has_point(point):
			points.append(point)
	points.sort_custom(func(a: Vector2, b: Vector2) -> bool: return a.distance_to(middle) < b.distance_to(middle))
	return points


func add_modifiers(event: InputEventWithModifiers) -> void:
	event.shift_pressed = KEY_SHIFT in held
	event.ctrl_pressed = KEY_CTRL in held
	event.alt_pressed = KEY_ALT in held


func press(key: Key, pressed: bool) -> void:
	held.erase(key)
	if pressed:
		held.append(key)
	var event := InputEventKey.new()
	event.keycode = key
	event.physical_keycode = key
	event.pressed = pressed
	add_modifiers(event)
	Input.parse_input_event(event)


func move(point: Vector2, buttons: int) -> void:
	var event := InputEventMouseMotion.new()
	event.position = point
	event.global_position = point
	event.button_mask = buttons
	add_modifiers(event)
	Input.parse_input_event(event)
	Input.warp_mouse(point) # the game also asks where it is
	root.propagate_notification(Node.NOTIFICATION_WM_MOUSE_ENTER) # the hints of buttons need it


func touch(point: Vector2, button: MouseButton, pressed: bool) -> void:
	var event := InputEventMouseButton.new()
	event.button_index = button
	event.button_mask = 1 << (button - 1) if pressed else 0
	event.position = point
	event.global_position = point
	event.pressed = pressed
	add_modifiers(event)
	Input.parse_input_event(event)


func print_story() -> void:
	root.propagate_notification(Node.NOTIFICATION_APPLICATION_PAUSED) # the game saves
	var file := FileAccess.open("user://story.save", FileAccess.READ)
	if not file:
		print("no story")
		return
	var story: Dictionary = file.get_var()
	print("day %.1f, %s, morale %d, items %s, religion %.1f, fields %s" % [story.day + story.day_time, story.stock, story.morale, story.items, story.religion, story.fields])
	for order: Array in story.orders:
		print("  order: %s, %.1f seconds left" % [order[0], order[1]])
	for recruit: Variant in story.get("recruits", []):
		print("  recruit: %s" % [recruit])
	for person: Dictionary in story.people:
		print("  %s level %d, %s with %s %s, stats %s, %s, learnt %s, carries %d %s, at %s" % [person.name, person.level, person.task, person.held, person.worn, person.stats, person.skills, person.learnt.keys(), person.load_amount, person.load, person.position.round()])
		if person.chosen[0]:
			print("    at %s with %d left" % [person.chosen[0], story.nature[person.chosen[0]][0]])
		if person.get("patrol_stops"):
			print("    round %s, now to %d" % [Array(person.patrol_stops).map(func(s): return s.round()), person.patrol_next])
		if person.task == "patrol" and person.get("border") and person.border[2] >= 0:
			print("    border from %.1f over %.1f, now to %d" % person.border)
		for order: Array in person.get("steps", []):
			print("    then %s at %s" % [order[1] if order[1] else "place %d" % order[2], order[0].round()])
	for place: Dictionary in story.places:
		if not place.built or place.work_left > 0 or place.level > 1:
			print("  %s level %d, built %s, %.0f of %.0f seconds left" % [place.kind, place.level, place.built, place.work_left, place.work])
	for herd: Array in story.get("animals", []):
		print("  herd of %s at %s: %s" % [herd[0], herd[1].round(), ", ".join(herd[2].map(func(a): return "%s health %.0f" % [a[2].round(), a[4]]))])
