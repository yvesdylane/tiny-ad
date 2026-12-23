extends Node3D
## Fills the scene with random citizens, to see how varied a town looks.

@export var count := 80
@export var random_seed := 7
@export var team_color := Color(0.1, 0.25, 0.75)


func _ready() -> void:
	var random := RandomNumberGenerator.new()
	random.seed = random_seed
	var columns := ceili(sqrt(count * 1.6))
	for i in count:
		var citizen := Citizen.new()
		citizen.randomize_look(random)
		citizen.team_color = team_color
		citizen.animation = ["idle", "walk", "work", "idle", "run"][random.randi() % 5]
		citizen.position = Vector3((i % columns - columns / 2.0) * 2.4, 0, (i / columns - count / columns / 2.0) * 2.8)
		citizen.rotation.y = random.randf_range(-0.7, 0.7)
		add_child(citizen)
