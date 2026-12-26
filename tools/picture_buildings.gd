extends SceneTree
# Takes a picture of each building and level, with nothing behind it, for assets/ui/buildings.jpg.
# Usage: godot --path . --rendering-method gl_compatibility --script tools/picture_buildings.gd -- FOLDER KIND ...
# tools/add_building_pictures.py then puts them on their dark ground.

const CELL := 240
const CLOSER := { "fence": 0.45, "fence_gate": 0.6 } # long and thin things, of which only the middle is shown


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	var arguments := OS.get_cmdline_user_args()
	var view := SubViewport.new()
	view.size = Vector2i(CELL * 2, CELL * 2)
	view.transparent_bg = true
	view.own_world_3d = true
	view.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	root.add_child(view)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-42, 185, 0)
	sun.light_energy = 1.7
	sun.light_color = Color(1, 0.95, 0.85)
	view.add_child(sun)
	var surroundings := WorldEnvironment.new()
	surroundings.environment = Environment.new()
	surroundings.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	surroundings.environment.ambient_light_color = Color(0.8, 0.85, 1)
	surroundings.environment.ambient_light_energy = 0.9
	view.add_child(surroundings)
	var camera := Camera3D.new()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.rotation_degrees = Vector3(-32, 210, 0)
	view.add_child(camera)
	for kind: String in arguments.slice(1):
		var building := Building.new()
		building.kind = kind
		view.add_child(building)
		for level in range(1, building.get_level_count() + 1):
			building.level = level
			var box: AABB = (building.get_child(0, true) as MeshInstance3D).mesh.get_aabb()
			var low := Vector2.INF
			var high := -Vector2.INF
			for i in 8:
				var corner := camera.basis.inverse() * box.get_endpoint(i)
				low = low.min(Vector2(corner.x, corner.y))
				high = high.max(Vector2(corner.x, corner.y))
			camera.size = maxf(high.x - low.x, high.y - low.y) * CLOSER.get(kind, 1.08)
			camera.position = camera.basis * Vector3((low.x + high.x) / 2, (low.y + high.y) / 2, 60)
			for i in 3:
				await process_frame
			await RenderingServer.frame_post_draw
			var picture := view.get_texture().get_image()
			picture.resize(CELL, CELL, Image.INTERPOLATE_LANCZOS)
			picture.save_png(arguments[0].path_join("%s_%d.png" % [kind, level]))
		building.queue_free()
	quit()
