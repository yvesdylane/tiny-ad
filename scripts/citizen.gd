@tool
class_name Citizen
extends Node3D
## An unarmed townsperson. Choose the sex, build, hair and colours here or in the
## inspector, or call randomize_look(). Equipment is attached with equip().

const SHADER := preload("res://shaders/citizen.gdshader")
const MODELS: Dictionary[String, PackedScene] = {
	"man": preload("res://assets/fantasy/citizens/citizens_men.glb"),
	"woman": preload("res://assets/fantasy/citizens/citizens_women.glb"),
}
## Each build and its size.
const BUILDS: Dictionary[String, Dictionary] = {
	"man": {"average": 1.0, "tall": 1.09, "stout": 0.97, "strong": 1.05, "small": 0.88},
	"woman": {"average": 0.95, "tall": 1.03, "stout": 0.93, "strong": 0.99, "small": 0.84},
}
const HAIRSTYLES: Dictionary[String, Array] = {
	"man": ["short", "swept", "messy", "tied", "receding", "shoulder"],
	"woman": ["long", "ponytail", "bun", "bob", "braid", "crown"],
}
const HAIR_COLORS: Dictionary[String, Color] = {
	"black": Color(0.13, 0.12, 0.14),
	"brown": Color(0.44, 0.27, 0.16),
	"yellow": Color(0.90, 0.70, 0.36),
	"gray": Color(0.74, 0.74, 0.76),
}
const SKIN_COLORS: Dictionary[String, Color] = {
	"pale": Color(0.93, 0.76, 0.67),
	"light": Color(0.87, 0.67, 0.54),
	"tan": Color(0.76, 0.55, 0.40),
	"brown": Color(0.62, 0.42, 0.29),
	"dark": Color(0.42, 0.27, 0.19),
}
const CLOTHES_COLORS: Array[Color] = [
	Color(0.72, 0.60, 0.42), Color(0.50, 0.55, 0.34), Color(0.62, 0.38, 0.28),
	Color(0.52, 0.50, 0.50), Color(0.70, 0.55, 0.30), Color(0.42, 0.50, 0.52),
]
## Bones that equipment can be attached to.
const SLOTS: Dictionary[String, String] = {
	"right_hand": "grip_r", "left_hand": "grip_l", "back": "back", "belt": "belt", "head": "Head",
}

## Per sex: the meshes by name, and a scene with only the skeleton, the
## animations and one body, so that a citizen never loads all the others.
static var _library: Dictionary[String, Dictionary] = {}

@export_enum("man", "woman") var sex := "man":
	set(value):
		sex = value
		_rebuild()
@export_enum("average", "tall", "stout", "strong", "small") var build := "average":
	set(value):
		build = value
		_show_meshes()
## Men: short, swept, messy, tied, receding, shoulder.
## Women: long, ponytail, bun, bob, braid, crown. Anything else means no hair.
@export var hairstyle := "short":
	set(value):
		hairstyle = value
		_show_meshes()
@export_enum("black", "brown", "yellow", "gray") var hair_color := "brown":
	set(value):
		hair_color = value
		_show_colors()
@export_enum("pale", "light", "tan", "brown", "dark") var skin_color := "light":
	set(value):
		skin_color = value
		_show_colors()
@export var clothes_color := Color(0.72, 0.60, 0.42):
	set(value):
		clothes_color = value
		_show_colors()
@export var team_color := Color(0.1, 0.25, 0.75):
	set(value):
		team_color = value
		_show_colors()
@export_enum("idle", "walk", "run", "work", "death") var animation: String = "idle":
	set(value):
		animation = value
		if _player:
			_player.play(animation, 0.2)
## Beyond this distance from the camera, a citizen shows simplified meshes.
@export var far_distance := 30.0

var _model: Node3D
var _player: AnimationPlayer
var _skeleton: Skeleton3D
var _meshes: Dictionary[String, MeshInstance3D] = {}
var _equipment: Dictionary[String, Node3D] = {}


func _ready() -> void:
	_rebuild()


## Gives this citizen a look picked by random, so the same seed gives the same person.
func randomize_look(random: RandomNumberGenerator) -> void:
	sex = ["man", "woman"][random.randi() % 2]
	build = BUILDS[sex].keys()[random.randi() % BUILDS[sex].size()]
	hairstyle = HAIRSTYLES[sex][random.randi() % HAIRSTYLES[sex].size()]
	hair_color = HAIR_COLORS.keys()[random.randi() % HAIR_COLORS.size()]
	skin_color = SKIN_COLORS.keys()[random.randi() % SKIN_COLORS.size()]
	clothes_color = CLOTHES_COLORS[random.randi() % CLOTHES_COLORS.size()]


## Attaches an item to one of SLOTS, replacing what was there. The item's origin
## goes in the slot, and it faces the way the citizen does. null empties the slot.
func equip(slot: String, item: Node3D) -> void:
	if _equipment.has(slot):
		var old := _equipment[slot]
		if old.get_parent():
			old.get_parent().get_parent().queue_free()  # the holder, and the item with it
		else:
			old.free()
		_equipment.erase(slot)
	if item:
		_equipment[slot] = item
		_attach(slot)


func _attach(slot: String) -> void:
	if not _skeleton:
		return  # not in the scene yet; _rebuild() will do it
	var holder := BoneAttachment3D.new()
	holder.bone_name = SLOTS[slot]
	# The model faces +Z, but Godot's forward is -Z.
	var turned := Node3D.new()
	turned.rotation.y = PI
	_skeleton.add_child(holder)
	holder.add_child(turned)
	turned.add_child(_equipment[slot])


func _rebuild() -> void:
	if not is_node_ready():
		return
	if _model:
		for item: Node3D in _equipment.values():
			item.get_parent().remove_child(item)
		_model.free()
	_model = _get_library(sex).scene.instantiate()
	_model.rotation.y = PI
	add_child(_model)
	_skeleton = _model.find_children("*", "Skeleton3D", true, false).front()
	_player = _model.find_children("*", "AnimationPlayer", true, false).front()
	for part: String in ["body", "body_far", "hair", "hair_far"]:
		var mesh: MeshInstance3D = _skeleton.get_node(part)
		if part.ends_with("_far"):
			mesh.visibility_range_begin = far_distance
		else:
			mesh.visibility_range_end = far_distance
		_meshes[part] = mesh
	_show_meshes()
	_show_colors()
	for slot in _equipment:
		_attach(slot)
	_player.play(animation)


func _show_meshes() -> void:
	if not _model:
		return
	var meshes: Dictionary = _get_library(sex).meshes
	_meshes.body.mesh = meshes[build]
	_meshes.body_far.mesh = meshes[build + "_far"]
	_meshes.hair.mesh = meshes.get("hair_" + hairstyle)
	_meshes.hair_far.mesh = meshes.get("hair_" + hairstyle + "_far")
	_model.scale = Vector3.ONE * BUILDS[sex][build]


func _show_colors() -> void:
	if not _model:
		return
	for part in _meshes:
		var mesh := _meshes[part]
		mesh.set_instance_shader_parameter(&"hair_color", HAIR_COLORS[hair_color])
		if part.begins_with("body"):
			mesh.set_instance_shader_parameter(&"skin_color", SKIN_COLORS[skin_color])
			mesh.set_instance_shader_parameter(&"clothes_color", clothes_color)
			mesh.set_instance_shader_parameter(&"team_color", team_color)


static func _get_library(for_sex: String) -> Dictionary:
	if _library.has(for_sex):
		return _library[for_sex]
	var model: Node3D = MODELS[for_sex].instantiate()
	var meshes := {}
	var material := ShaderMaterial.new()
	material.shader = SHADER
	var parts: Array[String] = ["body", "body_far", "hair", "hair_far"]
	for node: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		meshes[String(node.name)] = node.mesh
		material.set_shader_parameter("albedo_texture", (node.mesh.surface_get_material(0) as BaseMaterial3D).albedo_texture)
		if parts.is_empty():
			node.free()
		else:  # every mesh uses the same skin, so any node can show any of them
			node.name = parts.pop_front()
			node.mesh = null
			node.material_override = material
	model.scene_file_path = ""
	var scene := PackedScene.new()
	scene.pack(model)
	model.free()
	_library[for_sex] = {"meshes": meshes, "scene": scene}
	return _library[for_sex]
