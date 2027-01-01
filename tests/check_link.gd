extends SceneTree
# Checks a battle with a friend: two copies of the game find each other on this computer, play the same
# battle while both give orders, and a third one that sends nonsense is refused.
# Usage: godot --headless --path . --script tests/check_link.gd [-- days]
# It starts the second copy itself. Needs a debug build of the C++ (tools/build_cpp.sh).

const CHOICE := { "map": "twin_valleys", "wealth": 1500 }

var failed := false
var link: LinkCheck
var chance := RandomNumberGenerator.new()
var hosts := true
var days := 6.0


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	link = LinkCheck.new()
	root.add_child(link)
	var words := OS.get_cmdline_user_args()
	hosts = not words.has("guest")
	if words.size() > 0 and words[0].is_valid_float():
		days = float(words[0])
	if hosts:
		await play_host()
	else:
		await play_guest()
	link.leave()
	print("FAILED" if failed else "All rules hold.")
	quit(1 if failed else 0)


func check(what: String, right: bool) -> void:
	print("  ", "host " if hosts else "guest", "  ", "right" if right else "WRONG", "  ", what)
	failed = failed or not right


## Waits for a state of the link. Returns what it says then.
func wait_for(state: String, seconds := 20.0) -> Dictionary:
	var now := link.poll(0.02)
	while now.state != state and seconds > 0:
		await create_timer(0.02).timeout
		seconds -= 0.02
		link.advance(0.02)
		now = link.poll(0.02)
	return now


func play_host() -> void:
	link.host("hall", CHOICE)
	await check_strangers()
	var guest := OS.create_process(OS.get_executable_path(), ["--headless", "--path", ProjectSettings.globalize_path("res://"), "--script", "tests/check_link.gd", "--", str(days), "guest"])
	var now := await wait_for("met", 40.0)
	check("a friend comes", now.state == "met")
	link.start()
	now = link.poll(0.02)
	check("the battle begins", now.state == "playing")
	await play(1)
	now = await wait_for("alone", 20.0)
	check("the friend leaves, and the game says so: " + now.trouble, now.trouble == "Your friend has left")
	for i in 100: # it ends by itself
		if not OS.is_process_running(guest):
			break
		await create_timer(0.1).timeout
	check("the friend's copy found nothing wrong", OS.get_process_exit_code(guest) == 0)


func play_guest() -> void:
	var now: Dictionary
	for i in 400:
		now = link.poll(0.02)
		if not now.found.is_empty():
			break
		await create_timer(0.02).timeout
	check("the open game is found: %s" % [now.found], now.found.size() > 0 and now.found[0][2] == CHOICE.map and now.found[0][3] == CHOICE.wealth and now.found[0][4])
	link.join("not an address")
	check("a wrong address is refused", link.poll(0.02).trouble != "")
	link.join(now.found[0][0])
	now = await wait_for("playing")
	check("joined, and the battle begins", now.state == "playing")
	await play(2)
	link.leave()


## Those who send something else are thrown out, and the game stays open for the friend.
func check_strangers() -> void:
	for nonsense: Variant in [["start", "hall", CHOICE], ["turn", 2, 0, []], "hello", ["hello", 5], [["hello"]], { "a": 1 }, PackedByteArray([1, 2, 3])]:
		var stranger := ENetMultiplayerPeer.new()
		stranger.create_client("127.0.0.1", 20617)
		for i in 40:
			link.poll(0.01)
			if stranger.get_connection_status() != MultiplayerPeer.CONNECTION_DISCONNECTED:
				stranger.poll()
			if stranger.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED and i < 30:
				stranger.put_packet(var_to_bytes(nonsense))
			await create_timer(0.005).timeout
		var now := link.poll(0.01)
		check("nonsense is refused: %s" % [nonsense], now.state == "hosting")
		stranger.close()
		await create_timer(0.1).timeout
		link.poll(0.1)


## Both play the same battle, while the computer gives orders in both towns and this copy many of its own.
func play(number: int) -> void:
	link.play("hard")
	chance.seed = number
	var given := 0
	var until := Time.get_ticks_msec() + 150000
	var now := link.poll(0.0)
	while now.state == "playing" and link.look().day < days + 1 and Time.get_ticks_msec() < until:
		for i in 20:
			link.advance(0.1)
			now = link.poll(0.0)
		if given < 400:
			given += 1
			link.give(make_order(link.look()))
		if now.waiting > 0:
			await process_frame
	var end := link.look()
	check("the same battle until day %.1f, with %d orders of its own: %s" % [end.day, given, now.trouble], now.state == "playing" and end.day >= days + 1)
	for i in 20: # the other one may still need the last orders
		link.poll(0.02)
		link.advance(0.0)
		await create_timer(0.02).timeout


func make_order(town: Dictionary) -> Array:
	var group: PackedInt64Array = []
	for i in chance.randi_range(1, 4):
		if town.people.size() > 0:
			group.append(town.people[chance.randi() % town.people.size()])
	var place: int = town.places[chance.randi() % town.places.size()] if town.places.size() > 0 else -1
	var spot: Vector3 = town.begins + Vector3(chance.randf_range(-60, 60), 0, chance.randf_range(-60, 60))
	match chance.randi() % 16:
		0: return ["set_task", group, ["wood", "stone", "iron", "patrol", "idle", "hunt"][chance.randi() % 6], -1]
		1: return ["send", group, chance.randi() % town.sources, -1]
		2: return ["send", group, -1, place]
		3: return ["march", group, spot, false, 0.0, 0.0]
		4: return ["march", group, spot, true, chance.randf() * 6, 20.0]
		5: return ["patrol", group, spot, chance.randi() % 2 == 0]
		6: return ["build", ["house", "storehouse", "farm", "field", "watchtower"][chance.randi() % 5], spot, chance.randf() * 6, group, 14.7, 1]
		7: return ["build_wall", "wall", spot, spot + Vector3(40, 0, 10), group, 1]
		8: return ["set_formation", group, chance.randi() % 4]
		9: return ["set_plan", group, chance.randi() % 4]
		10: return ["order", ["axe", 1 + chance.randi() % 2], group]
		11: return ["set_ration", chance.randi_range(50, 200)]
		12: return ["recruit", "Citizen", place, 1]
		13: return ["add_step", group, spot, chance.randi() % town.sources, -1]
		14: return ["guard", group, place, PackedInt64Array()]
		_: # what a friend's computer should never send
			return [["build", "castle", spot, NAN, group, INF, 9], ["send", group], ["set_task", group, 5, -1], ["march", group, Vector3(NAN, 0, 1e30), false, 0.0, 0.0], ["nothing"], [], [7], ["join", group, 99999], ["remove", 99999999]][chance.randi() % 9]
