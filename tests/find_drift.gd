extends "res://tests/check_link.gd"
# Finds when two copies of the game drift apart. Plays one battle without a link and writes a number for every
# tenth of a second. Run it twice, once for each side, and compare the two files: the first line that differs is
# the moment (from 1). Then run both again with that number less 1 as TURN to write down everything that is there.
# One copy draws after every turn, the other one seldom, as two computers that are not equally fast.
# Usage: godot --headless --path . --script tests/find_drift.gd -- SEED SIDE DAYS FILE [TURN]

func run() -> void:
	var a := OS.get_cmdline_user_args()
	link = LinkCheck.new(); root.add_child(link)
	link.play_alone("hall", { "map": ["twin_valleys","wolf_gap","goblin_pass","minotaur_heart"][int(a[0]) % 4], "wealth": 1500, "seed": int(a[0]) }, int(a[1]), "hard")
	var f := FileAccess.open(a[3], FileAccess.WRITE)
	var chances := [RandomNumberGenerator.new(), RandomNumberGenerator.new()]
	chances[0].seed = int(a[0]) * 2; chances[1].seed = int(a[0]) * 2 + 1
	var dump := int(a[4]) if a.size() > 4 else -1
	for t in int(float(a[2]) * 300):
		if t % 20 == 0 and t < 8000:
			for side in 2:
				link.look_from(side); chance = chances[side]
				var town := link.look()
				if town.people.size() > 0: link.give_to(side, make_order(town))
		if t == dump:
			for k in 6:
				link.pass_turn(1)
				var h := FileAccess.open(a[3] + ".step%d" % k, FileAccess.WRITE); h.store_string("\n".join(link.describe())); h.close()
		else: link.pass_turn(6)
		if t % (1 if a[1] == "0" else 7) == 0: await process_frame
		f.store_line(str(link.look().state))
		if t == dump or t == dump - 1:
			var g := FileAccess.open(a[3] + ".%d" % t, FileAccess.WRITE); g.store_string("\n".join(link.describe())); g.close()
		if t == dump: break
	f.close(); quit()
