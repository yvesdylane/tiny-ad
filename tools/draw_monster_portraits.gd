extends SceneTree
## Draws the pictures of our own monsters for the panels: assets/ui/session/KIND.png.
## Those of 0 A.D.'s animals come from tools/build_ui_art.py.
## godot --path . --script tools/draw_monster_portraits.gd -- [KIND ...]

# clip, time in it, what the camera looks at, from how far, from which side (0 is from the front)
const VIEWS := {
	"rat": ["idle", 0.2, Vector3(0.1, 0.65, 0.5), 4.4, 35.0],
	"spider": ["idle", 0.1, Vector3(0, 1.5, 0.3), 9.5, 32.0],
	"griffin": ["warn", 0.3, Vector3(0, 3.6, 1.3), 9.0, 38.0],
	"goblin": ["idle", 0.0, Vector3(0, 2.0, 0.2), 4.2, 28.0],
	"orc": ["idle", 0.0, Vector3(0, 3.9, 0.3), 6.0, 28.0],
	"centaur": ["idle", 0.0, Vector3(0, 4.6, 1.0), 7.5, 32.0],
	"lizardfolk": ["idle", 0.0, Vector3(0, 3.4, 0.5), 5.4, 36.0],
	"minotaur": ["idle", 0.0, Vector3(0, 7.2, 0.8), 9.0, 30.0],
	"forest_guardian": ["warn", 0.4, Vector3(0, 11, 0.8), 14.0, 28.0],
	"stone_giant": ["idle", 0.0, Vector3(0, 12.2, 1.0), 17.0, 30.0],
	"hydra": ["idle", 0.0, Vector3(0, 9.5, 4.5), 25.0, 34.0],
	"dragon": ["idle", 0.0, Vector3(0, 11.5, 9.0), 17.0, 38.0],
}
const SIZE := 256


func _initialize() -> void:
	draw_all.call_deferred()


func draw_all() -> void:
	var kinds: Array = OS.get_cmdline_user_args()
	for kind: String in kinds if not kinds.is_empty() else VIEWS.keys():
		var view: Array = VIEWS[kind]
		var room := SubViewport.new()
		room.size = Vector2i(SIZE, SIZE) * 2
		room.own_world_3d = true
		room.msaa_3d = Viewport.MSAA_4X
		room.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		root.add_child(room)
		var world := WorldEnvironment.new()
		var sky := Environment.new()
		sky.background_mode = Environment.BG_COLOR
		sky.background_color = Color("2a241a")
		sky.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		sky.ambient_light_color = Color("b9c3d6")
		sky.ambient_light_energy = 0.55
		world.environment = sky
		room.add_child(world)
		var sun := DirectionalLight3D.new()
		sun.rotation_degrees = Vector3(-38, 62, 0)
		sun.light_color = Color("ffe9c8")
		sun.light_energy = 1.35
		sun.shadow_enabled = true
		room.add_child(sun)
		var wall := MeshInstance3D.new() # lighter behind the head, dark at the corners
		var quad := QuadMesh.new()
		quad.size = Vector2(60, 60)
		wall.mesh = quad
		var shade := GradientTexture2D.new()
		shade.fill = GradientTexture2D.FILL_RADIAL
		shade.fill_from = Vector2(0.5, 0.5)
		shade.fill_to = Vector2(0.72, 0.5)
		shade.gradient = Gradient.new()
		shade.gradient.set_color(0, Color("6b5f45"))
		shade.gradient.set_color(1, Color("1d1812"))
		var paint := StandardMaterial3D.new()
		paint.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		paint.albedo_texture = shade
		wall.material_override = paint
		room.add_child(wall)

		var model: Node3D = load("res://assets/animals/%s.glb" % kind).instantiate()
		room.add_child(model)
		var coat := StandardMaterial3D.new()
		coat.albedo_texture = load("res://assets/animals/%s_1.png" % kind)
		coat.roughness = 1
		for mesh: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
			mesh.material_override = coat
		var player: AnimationPlayer = model.find_children("*", "AnimationPlayer", true, false)[0]
		player.play(view[0])
		player.seek(player.get_animation(view[0]).length * view[1], true)
		player.pause()

		var camera := Camera3D.new()
		camera.fov = 32
		room.add_child(camera)
		var side := deg_to_rad(view[4])
		var way := Vector3(sin(side), 0.16, cos(side)).normalized()
		camera.look_at_from_position(view[2] + way * view[3], view[2])
		wall.look_at_from_position(view[2] - way * 14, view[2] - way * 30)
		for i in 5:
			await process_frame
		await RenderingServer.frame_post_draw
		var picture := room.get_texture().get_image()
		picture.convert(Image.FORMAT_RGBA8)
		picture.resize(SIZE, SIZE, Image.INTERPOLATE_LANCZOS)
		picture.save_png("res://assets/ui/session/%s.png" % kind)
		room.queue_free()
	quit()
