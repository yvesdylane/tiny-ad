extends SceneTree
# Draws each map from straight above, and writes down who lives where.
# Usage: godot --path . --resolution 1200x1200 --script tools/draw_maps.gd -- FOLDER [MAP ...]
# Needs a debug build of the C++ (tools/build_cpp.sh).


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	var arguments := OS.get_cmdline_user_args()
	var maps: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/maps.json")).maps
	RenderingServer.render_loop_enabled = false
	root.size = Vector2i(1200, 1200)
	for map: String in arguments.slice(1) if arguments.size() > 1 else maps.keys():
		var town := TownCheck.new()
		root.add_child(town)
		seed(map.hash())
		town.begin("hall", {}, { "map": map, "wealth": 300 })
		for lair: Node in town.find_children("*", "MeshInstance3D", true, false): # also the towns of monsters that nobody has seen
			if lair.get_parent().get_child_count() > 50:
				lair.visible = true
		var saved: Dictionary = town.save()
		var camera := Camera3D.new()
		camera.projection = Camera3D.PROJECTION_ORTHOGONAL
		camera.size = saved.land.size
		camera.far = 600
		camera.position = Vector3(0, 400, 0)
		camera.rotation = Vector3(-PI / 2, PI, 0) # the same way up as the small map
		town.add_child(camera)
		camera.make_current()
		RenderingServer.render_loop_enabled = true
		for i in 3:
			await process_frame
		await RenderingServer.frame_post_draw
		print(map, " draw calls ", RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME))
		root.get_texture().get_image().save_png(arguments[0].path_join(map + ".png"))
		RenderingServer.render_loop_enabled = false
		var homes := []
		for group: Array in saved.animals: # from 0 to 1, as in the picture
			var middle := Vector2(group[1].x, group[1].z)
			homes.append([group[0], 0.5 - middle.x / saved.land.size, 0.5 - middle.y / saved.land.size, group[7][0], group[2].size()])
		FileAccess.open(arguments[0].path_join(map + ".json"), FileAccess.WRITE).store_string(JSON.stringify({ "size": saved.land.size, "homes": homes }))
		town.queue_free()
		await process_frame
	quit()
