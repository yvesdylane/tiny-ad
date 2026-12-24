extends SceneTree
# Goes through the game by touching it, and saves a picture of every screen.
# Usage: godot --path . --script tools/check_screens.gd -- FOLDER [STEPS]
# STEPS are "x,y" to touch, "x,y>x,y" to drag, "name" to save a picture, "wait:SECONDS",
# "speed:TIMES" to make time go faster, "story" to print the saved story.
# Positions are those of the design, 844 by 390.

const TOUR := "wait:1.5 home 400,333 adventure 630,167 adventure_new 630,343 wait:1.5 map 218,353 idle 716,265 gather 420,250 708,350 wait:1 762,336 build 688,170 build_army 475,170 639,325 194,347 place 251,350 251,350 420,330>470,340 place_turned 92,350"


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	var arguments := OS.get_cmdline_user_args()
	var folder := arguments[0]
	var steps := " ".join(arguments.slice(1)) if arguments.size() > 1 else TOUR
	if DisplayServer.get_name() == "headless": # quick, for "story" only: there are no pictures
		root.size = Vector2i(1688, 780)
	change_scene_to_file("res://scenes/game.tscn")
	await create_timer(0.5).timeout
	for step: String in steps.split(" ", false):
		if step.begins_with("wait:"):
			await create_timer(step.trim_prefix("wait:").to_float(), true, false, true).timeout
		elif step.begins_with("speed:"):
			Engine.time_scale = step.trim_prefix("speed:").to_float()
		elif step == "story":
			print_story()
		elif "," in step:
			var points := step.split(">")
			var from := to_point(points[0])
			touch(from, true)
			await process_frame
			if points.size() > 1:
				for i in 10:
					var motion := InputEventMouseMotion.new()
					motion.position = from.lerp(to_point(points[1]), (i + 1) / 10.0)
					motion.relative = (to_point(points[1]) - from) / 10
					motion.button_mask = MOUSE_BUTTON_MASK_LEFT
					Input.parse_input_event(motion)
					await process_frame
			touch(to_point(points[-1]), false)
			await create_timer(0.25, true, false, true).timeout
			await process_frame
			await process_frame
		else:
			await process_frame
			await RenderingServer.frame_post_draw
			root.get_texture().get_image().save_png(folder.path_join(step + ".png"))
	quit()


## From the design to the window.
func to_point(text: String) -> Vector2:
	var numbers := text.split_floats(",")
	return root.get_screen_transform() * Vector2(numbers[0], numbers[1])


func touch(point: Vector2, pressed: bool) -> void:
	var event := InputEventMouseButton.new()
	event.button_index = MOUSE_BUTTON_LEFT
	event.position = point
	event.pressed = pressed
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
	for person: Dictionary in story.people:
		print("  %s level %d, %s with %s %s, stats %s, %s, learnt %s, carries %d %s, at %s" % [person.name, person.level, person.task, person.held, person.worn, person.stats, person.skills, person.learnt.keys(), person.load_amount, person.load, person.position.round()])
	for place: Dictionary in story.places:
		if not place.built or place.work_left > 0 or place.level > 1:
			print("  %s level %d, built %s, %.0f of %.0f seconds left" % [place.kind, place.level, place.built, place.work_left, place.work])
