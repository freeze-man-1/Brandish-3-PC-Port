extends Node
## --play=FILE: plays a script and compares Godot's picture with the engine's own, dot by dot. FILE is JSON:
## {"out": FOLDER, "do": [["wait", frames], ["key", code, frames], ["click", x, y, right], ["poke", address, value], ["load", file], ["save", file], ["check", name], ["checks", times, frames between], ["bench", seconds]]}
## At the game's own speed, with events as from the player's devices:
## ["real", seconds], ["pad", button, seconds held], ["stick", axis, value, seconds held], ["press", Godot's key, "alt" or "shift"], ["mouse", x, y, button], ["drag", button, x, y, x, y ...], ["unplug"], ["focus", in or out],
## ["menu", name] says whether the menu is open and takes its picture, ["set", setting, value], ["tell", what, address, bytes], ["settings"] all that can be set

var main: Node
var game: Game
var plan: Dictionary
var results := []
var shares := []                               # percent of the view that Godot draws

func _init(m: Node, file: String) -> void:
	main = m
	game = m.game
	plan = JSON.parse_string(FileAccess.get_file_as_string(file))

func _ready() -> void:
	game.running = false
	game._sound.stop()
	var began := Time.get_ticks_msec()
	var done := 0
	var told := false
	for d: Array in plan.do + [["wait", 0]]:
		done += 1
		if not told and game.engine.why_ended():
			told = true
			print("STOPPED before step ", done, ": ", game.engine.why_ended())
		if Time.get_ticks_msec() - began > (95000 if plan.do[-2][0] in ["everywhere", "rooms", "monkey", "keys"] else 100000):
			print(JSON.stringify({"stopped at": done, "of": plan.do.size()}))
			break
		match d[0]:
			"wait": run(d[1])
			"key":
				game.engine.key(int(d[1]), true)
				run(d[2])
				game.engine.key(int(d[1]), false)
				run(4)
			"click":
				game._at = Vector2(d[1], d[2])
				run(20)
				if d.size() > 3: game._right = true
				else: game._left = true
				run(6)
				game._left = false
				game._right = false
				run(6)
			"poke": game.engine.poke(int(d[1]), int(d[2]))
			"load": print("load ", game.engine.load(d[1]))
			"quit": get_tree().quit()
			"leave":                          # as if the window were closed, with the sound on
				game._sound.play()
				await real(1.0)
				get_tree().root.propagate_notification(NOTIFICATION_WM_CLOSE_REQUEST)
				await real(5.0)
				print("STILL HERE")
			"quicksave": game.engine.quick_save()
			"walker": game.engine.want_hero(int(d[1]))
			"costume": game.engine.want_costume(int(d[1]), int(d[2]))
			"quickload": game.engine.quick_load()
			"says": print("NOTE ", main._note.text)
			"save":
				for i in 600: if game.engine.busy(): run(1)
				print("save ", game.engine.save(d[1]))
			"check": await check(d[1], true)
			"checks":
				for i in d[1]:
					run(d[2])
					await check(str(results.size()), false)
			"bench": await bench(d[1], d.size() > 2)
			"talks": await talks(d[1])
			"door": await door(d[1], Vector2i(d[2], d[3]))
			"look": enhance(d[1])
			"full":
				get_window().mode = Window.MODE_FULLSCREEN
				for i in 30: await get_tree().process_frame
			"film": await film(d[1], d[2])
			"wide": game.show_wide(d[1])
			"shot": await shot(d[1])
			"real": await real(d[1])
			"pad":
				_pad_button(d[1], true)
				await real(d[2])
				_pad_button(d[1], false)
				await real(0.4)
			"padout":                         # and stays pressed
				_pad_button(d[1], true)
				await real(d[2])
			"axis": _pad_axis(d[1], d[2])         # and stays there
			"strip":                          # name, seconds: what kind of screen there is over a time, ["panel", "wide"] and since when
				var until := Time.get_ticks_msec() + int(float(d[2]) * 1000)
				var began_ := Time.get_ticks_msec()
				var said := []
				while Time.get_ticks_msec() < until:
					game.running = true
					await get_tree().process_frame
					var kind := "wide" if game._windows.region_enabled else "panel"
					if said.is_empty() or said[-1][1] != kind: said.append([Time.get_ticks_msec() - began_, kind])
				print(JSON.stringify({"strip": d[1], "screens": said}))
			"hud":                            # so many frames: what the status over the wide view needs of each, us
				var needs := []
				var whole := 0
				for i in int(d[1]):
					game.run_frame()
					var t := Time.get_ticks_usec()
					game._show_hud()
					needs.append(Time.get_ticks_usec() - t)
					whole += needs[-1]
					if i % 4 == 0: await get_tree().process_frame
				needs.sort()
				print(JSON.stringify({"hud": d[1], "mean": whole / needs.size(), "median": needs[needs.size() / 2], "p99": needs[needs.size() * 99 / 100], "worst": needs[-1]}))
			"mash":                           # button, seconds, pause in ms: pressed as fast as that; how often does the hero strike?
				var until := Time.get_ticks_msec() + int(float(d[2]) * 1000)
				var strikes := []
				var presses := 0
				var was := 0
				var next := 0
				var down := false
				var first := Time.get_ticks_msec()
				while Time.get_ticks_msec() < until:
					if Time.get_ticks_msec() >= next:
						down = not down
						_pad_button(d[1], down)
						presses += int(down)
						next = Time.get_ticks_msec() + int(d[3])
					game.running = true
					await get_tree().process_frame
					var doing := game.engine.peek(0xBD8)
					if doing != was: strikes.append([Time.get_ticks_msec() - first, doing])
					was = doing
				_pad_button(d[1], false)
				await real(0.6)
				print(JSON.stringify({"mash": d[3], "presses": presses, "doing": strikes, "left": game.engine.peek(0xBD8)}))
			"fight":                          # seconds, [keys held]: strikes again and again meanwhile, and measures like "bench"
				_strikes(d[1], d[2])
				await bench(d[1])
			"seek":                           # name: steps on every square until somebody speaks with a portrait; leaves the state just before it
				var e := game.engine
				var file: String = plan.out + "/" + d[1] + ".st"
				e.save(file)
				var till := Time.get_ticks_msec() + 45000
				for square in range(int(d[3]) * 32, 1024):
					var x := square >> 5
					var y := square & 31
					if square % 4 != d[2] or e.peek(0x1C02 + x * 32 + y) >> 2 > 9 or Time.get_ticks_msec() > till: continue
					for p in [[0xBDA, y * 4], [0xBDB, x * 4], [0xBDC, y * 4], [0xBDD, x * 4], [0xBD7, 0], [0xBD8, 0]]: e.poke(p[0], p[1])
					run(14)
					var waits := 0
					for i in 6:
						run(1)
						waits += int(e.busy())
					if waits < 6: continue
					var spoke := false
					for i in 25:
						game._left = i % 2 == 0
						run(10)
						if e.speaker() == 1:
							spoke = true
							break
					game._left = false
					print(JSON.stringify({"square": [x, y], "speaks": spoke, "map": e.peek(0x800)}))
					e.load(file)
					run(12)
					if not spoke: continue
					for p in [[0xBDA, y * 4], [0xBDB, x * 4], [0xBDC, y * 4], [0xBDD, x * 4], [0xBD7, 0], [0xBD8, 0]]: e.poke(p[0], p[1])
					e.save(file)
					break
			"win":                            # name, seconds: fights whoever comes near until somebody speaks with a portrait; saves on the way
				var e := game.engine
				var till := Time.get_ticks_msec() + int(d[2]) * 1000
				var n := 0
				var seen := ""
				while Time.get_ticks_msec() < till and e.speaker() != 1:
					if n % 4 == 0: e.save(plan.out + "/" + d[1] + ".st")
					var here := Vector2i(e.peek(0xBDB), e.peek(0xBDA))
					var best := Vector2i(99, 99)
					for i in range(1, 32):
						var c := 0xBD2 + i * 46
						var there := Vector2i(e.peek(c + 9), e.peek(c + 8)) - here
						if not e.peek(c) & 0x80 and there.length() < 12.0 and there.length() < best.length():
							best = there
							if n > 6000 and e.peek(c + 16) + e.peek(c + 17) * 256 > 1:
								e.poke(c + 16, 1)
								e.poke(c + 17, 0)
					if best.x < 90 and e.popup().size.x == 0: e.poke(0xBDE, (1 if best.x > 0 else 3) if absi(best.x) > absi(best.y) else (2 if best.y > 0 else 0))
					if e.peek(0xBE2) < 3: e.poke(0xBE2, 20)
					game._at = Vector2(320, 235)
					run(3)
					game._left = true
					run(6)
					game._left = false
					run(8)
					n += 1
					if n % 100 == 1: print(JSON.stringify({"at": [here.x, here.y], "next": [best.x, best.y], "busy": e.busy(), "life": e.peek(0xBE2), "map": e.peek(0x800)}))
					if n in [200, 600, 1000]:
						get_viewport().get_texture()
						await shot("%s_n%d" % [d[1], n])
				print(JSON.stringify({"win": d[1], "speaker": e.speaker(), "tries": n, "map": e.peek(0x800)}))
			"squares":                        # part, of how many: what a picture needs at every square of the map that can be stood on, in all four directions
				var e := game.engine
				var file: String = plan.out + "/squares%d.st" % d[1]
				e.save(file)
				var found := []
				var number := 0
				for square in 1024:
					var x := square >> 5
					var y := square & 31
					if e.peek(0x1C02 + x * 32 + y) >> 2 > 9: continue
					number += 1
					if number % int(d[2]) != int(d[1]): continue
					for p in [[0xBDA, y * 4], [0xBDB, x * 4], [0xBDC, y * 4], [0xBDD, x * 4], [0xBDE, number / int(d[2]) % 4], [0xBD7, 0], [0xBD8, 0]]: e.poke(p[0], p[1])
					var needs := []
					var gpu := 0.0
					var drawn := 0
					for i in 44:
						var began_ := Time.get_ticks_usec()
						e.sound_empty() if e.has_method("sound_empty") else null
						game.run_frame()
						var mid := Time.get_ticks_usec()
						game.show_all()
						game._show_view()
						game.view.show_time(0.017)
						if i < 14: continue
						needs.append((Time.get_ticks_usec() - began_) / 1000.0)
						gpu += (mid - began_) / 30000.0
					var sum := 0.0
					for v: float in needs: sum += v
					needs.sort()
					found.append([snappedf(sum / needs.size(), 0.1), snappedf(needs[-1], 0.1), snappedf(gpu, 0.1), drawn, x, y, e.busy(), e.peek(0x800)])
					e.load(file)
					if number % 16 == 0: await get_tree().process_frame
				found.sort()
				found.reverse()
				print(JSON.stringify({"slowest": found.slice(0, 12), "middle": found[found.size() / 2], "squares": found.size()}))
			"hands":                          # part, of how many: lays a hand on what is before every square of the map, and what the pictures after it need
				var e := game.engine
				var file: String = plan.out + "/hands%d.st" % d[1]
				e.save(file)
				var found := []
				var number := 0
				var till := Time.get_ticks_msec() + 44000
				for square in 1024 * 4:
					var x := square >> 7
					var y := square >> 2 & 31
					var f := square & 3
					if Time.get_ticks_msec() > till: break
					if e.peek(0x1C02 + x * 32 + y) >> 2 > 9: continue
					var to: Vector2i = Vector2i(x, y) + [Vector2i(0, -1), Vector2i(1, 0), Vector2i(0, 1), Vector2i(-1, 0)][f]
					if to.x < 0 or to.y < 0 or to.x > 31 or to.y > 31 or e.peek(0x1C02 + to.x * 32 + to.y) >> 2 <= 9: continue
					number += 1
					if number % int(d[2]) != int(d[1]): continue
					for p in [[0xBDA, y * 4], [0xBDB, x * 4], [0xBDC, y * 4], [0xBDD, x * 4], [0xBDE, f], [0xBD7, 0], [0xBD8, 0]]: e.poke(p[0], p[1])
					run(8)
					var ground := range(1024).map(func(i: int) -> int: return e.peek(0x1C02 + i))
					e.key(0x36, true)
					run(6)
					e.key(0x36, false)
					var sum := 0.0
					var most := 0.0
					for i in 40:
						var began_ := Time.get_ticks_usec()
						game.run_frame()
						game.show_all()
						game._show_view()
						game.view.show_time(0.017)
						var t := (Time.get_ticks_usec() - began_) / 1000.0
						sum += t / 40.0
						most = maxf(most, t)
					var changes := 0
					for i in 1024: changes += int(e.peek(0x1C02 + i) != ground[i])
					found.append([snappedf(sum, 0.1), snappedf(most, 0.1), x, y, f, "tiles", changes, e.busy(), e.peek(0x800), e.peek(at_tile(to))])
					e.load(file)
					if number % 16 == 0: await get_tree().process_frame
				found.sort()
				found.reverse()
				print(JSON.stringify({"slowest": found.slice(0, 8), "changed": found.filter(func(a: Array) -> bool: return a[6] > 0).slice(0, 12), "tried": found.size()}))
			"ground":                         # the map: height of every square, and what stands there
				print("MAP ", game.engine.peek(0x800), " HERO ", game.engine.peek(0xBDB) >> 2, ",", game.engine.peek(0xBDA) >> 2)
				for y in 32: print("ROW ", " ".join(range(32).map(func(x: int) -> String: return "%02x" % game.engine.peek(0x1C02 + x * 32 + y))))
				for i in range(1, 32):
					var c := 0xBD2 + i * 46
					if not game.engine.peek(c) & 0x80: print("WHO ", i, " ", game.engine.peek(c + 9) >> 2, ",", game.engine.peek(c + 8) >> 2, " ", range(12).map(func(k: int) -> int: return game.engine.peek(c + k)))
			"explore":                        # goes from square to square to the one at (x, y), over all that can be reached, as a player would who has seen the whole map
				var e := game.engine
				var seen_ := {}
				var here := Vector2i(e.peek(0xBDB) >> 2, e.peek(0xBDA) >> 2)
				var way: Array[Vector2i] = [here]
				seen_[here] = true
				var steps := 0
				var life := [e.peek(0xBE2), e.peek(0xBE3)]
				while way:
					here = way[-1]
					var next := Vector2i(-1, -1)
					for d_: Vector2i in [Vector2i(0, -1), Vector2i(1, 0), Vector2i(0, 1), Vector2i(-1, 0)]:
						var to := here + d_
						if to.x < 1 or to.y < 1 or to.x > 30 or to.y > 30 or seen_.has(to) or e.peek(0x1C02 + to.x * 32 + to.y) != 0 and to != Vector2i(d[1], d[2]): continue
						next = to
						break
					if next.x < 0:
						way.pop_back()
						if way: next = way[-1]
						else: break
					else:
						seen_[next] = true
						way.append(next)
					for p in [[0xBDA, next.y * 4], [0xBDB, next.x * 4], [0xBDC, next.y * 4], [0xBDD, next.x * 4], [0xBD7, 0], [0xBD8, 0], [0xBE2, life[0]], [0xBE3, life[1]]]: e.poke(p[0], p[1])
					run(7)
					steps += 1
					if steps % 40 == 0: await get_tree().process_frame
					if next == Vector2i(d[1], d[2]) and seen_.size() > 150: break
				print(JSON.stringify({"explored": seen_.size(), "steps": steps, "at": [e.peek(0xBDB) >> 2, e.peek(0xBDA) >> 2], "map": e.peek(0x800)}))
			"lands":                          # start, [maps]: what each map is made of, into files
				var e := game.engine
				for map: int in d[2]:
					e.load(d[1])
					run(10)
					for p in [[3031, 44], [33992, 1], [33993, 0], [33994, map], [33995, 0], [33996, 64], [33997, 64], [3042, 99], [3044, 120], [2414, 244], [2415, 5]]: e.poke(p[0], p[1])
					run(330)
					var f := FileAccess.open(d[3] + "/land_%d.bin" % map, FileAccess.WRITE)
					var bytes := PackedByteArray()
					for i in 65536: bytes.append(e.peek(i))
					f.store_buffer(bytes)
					var im: Image = e.land_image()
					var pal: PackedByteArray = (e.palette() as PackedVector3Array).to_byte_array()
					f.store_32(pal.size()); f.store_buffer(pal)
					f.store_32(im.get_width()); f.store_32(im.get_height()); f.store_32(im.get_format()); f.store_buffer(im.get_data())
					f.close()
					print(JSON.stringify({"land": map, "is": e.peek(0x800), "why": e.why_ended()}))
			"signs":                          # start, [maps], folder: walks one part of each map without going through a door, then takes the maps' pictures
				var e := game.engine
				game.show_wide(true)
				for map: int in d[2]:
					e.load(d[1])
					run(10)
					for p in [[3031, 44], [33992, 1], [33993, 0], [33994, map], [33995, 0], [33996, 64], [33997, 64], [3042, 99], [3044, 120], [2414, 244], [2415, 5]]: e.poke(p[0], p[1])
					run(330)
					var plain := range(1024).filter(func(i: int) -> bool: return e.peek(0x1C02 + i) >> 2 == 0)
					var best := []
					var most_ := 0.0
					var left_ := {}
					for i in plain: left_[i] = true
					while left_:                              # the largest part without a door
						var part := [left_.keys()[0]]
						left_.erase(part[0])
						var i_ := 0
						while i_ < part.size():
							for step_ in [-32, 32, -1, 1]:
								if left_.has(part[i_] + step_): left_.erase(part[i_] + step_); part.append(part[i_] + step_)
							i_ += 1
						var worth := part.size() / 100.0
						for i in part: for step_ in [-32, 32, -1, 1]: if i + step_ >= 0 and i + step_ < 1024 and (e.peek(0x1C02 + i + step_) >> 2) in [7, 8, 9, 10, 0x24, 0x25, 0x36, 0x38, 0x39, 0x2C]: worth += 1
						if worth > most_: most_ = worth; best = part
					for i in 1024: e.poke(0x1802 + i, 7)
					for i in best.slice(0, 130):
						for p in [[0xBDA, (i & 31) * 4], [0xBDB, (i >> 5) * 4], [0xBDC, (i & 31) * 4], [0xBDD, (i >> 5) * 4], [0xBD7, 0], [0xBD8, 0], [0xBE2, 200], [0xBE3, 0]]: e.poke(p[0], p[1])
						for sx in [-1, 0, 1]: for sy in [-1, 0, 1]:
							var c_: int = i + sx * 32 + sy
							if (i >> 5) + sx < 0 or (i >> 5) + sx > 31 or (i & 31) + sy < 0 or (i & 31) + sy > 31 or c_ == i: continue
							var h_ := e.peek(0x1C02 + c_) >> 2
							if e.peek(0x1802 + c_) & 0x7F == 7: e.poke(0x1802 + c_, 0x80 if h_ < e.peek(0x834E) else 0x81 if h_ < e.peek(0x834F) else 0x88)
						run(2)
					await get_tree().process_frame
					e.hud_look()
					e.hud_image(1).save_png(d[3] + "/small_%d.png" % map)
					var im: Image
					for on in [0, 1]:
						e.set_setting("finds", on); e.set_setting("newdoors", on)
						e.open_map()
						im = e.map_image(0.1)
						if im: im.save_png(d[3] + ("/book_%d.png" if on else "/plain_%d.png") % map)
						e.shut_map()
					var f := FileAccess.open(d[3] + "/mem_%d.bin" % map, FileAccess.WRITE)
					var bytes := PackedByteArray()
					for i in 0x8400: bytes.append(e.peek(i))
					f.store_buffer(bytes)
					f.close()
					print(JSON.stringify({"signs": map, "is": e.peek(0x800), "part": best.size(), "book": im != null, "why": e.why_ended()}))
			"monkey":                         # start, [maps], seconds for each, seed: random things in the bag, random keys and clicks
				var e := game.engine
				var dice := RandomNumberGenerator.new()
				for map: int in d[2]:
					dice.seed = map * 100 + int(d[4])
					e.load(d[1])
					run(10)
					for p in [[3031, 44], [33992, 1], [33993, 0], [33994, map], [33995, 0], [33996, 64], [33997, 64], [3042, 99], [3044, 120], [2414, 244], [2415, 5]]: e.poke(p[0], p[1])
					run(330)
					var till := Time.get_ticks_msec() + int(d[3] * 1000)
					var n_ := 0
					var seen_ := {}
					var plain := range(1024).filter(func(i: int) -> bool: return e.peek(0x1C02 + i) >> 2 == 0)
					var last_ := []
					while Time.get_ticks_msec() < till and not e.why_ended() and not e.ended():
						n_ += 1
						seen_[e.peek(0x82E0) * 256 + e.peek(0x831C)] = true
						if n_ % 40 == 1 and e.peek(0x82E0) == 0 and not e.busy():
							for i in 14:
								var item := dice.randi() % 0x70
								if dice.randi() % 3 == 0: item = [0x65, 0x66, 0x67, 0x68, 0x4C, 0x50, 0x5A, 0x5B][dice.randi() % 8]
								e.poke(0x840 + i * 4, item); e.poke(0x841 + i * 4, 1 + dice.randi() % 20)
							e.poke(0xBE6, 200); e.poke(0xBE8, 200)
							if plain:
								var q: int = plain[dice.randi() % plain.size()]
								for p in [[0xBDA, (q & 31) * 4], [0xBDB, (q >> 5) * 4], [0xBDC, (q & 31) * 4], [0xBDD, (q >> 5) * 4]]: e.poke(p[0], p[1])
						if n_ % 25 == 0: e.poke(0xBE2, dice.randi() % 100); e.poke(0xBE3, 0)
						if dice.randi() % 3 == 0:
							var k: int = [0x3A, 0x3B, 0x3C, 0x3D, 0x36, 0x37, 0x34, 0x35, 0x38, 0x1C, 1 + dice.randi() % 0x73][dice.randi() % 11]
							last_ = ["key", k]
							e.key(k, true); run(2 + dice.randi() % 9); e.key(k, false); run(3)
						else:
							game._at = Vector2(dice.randi() % 640, dice.randi() % 400)
							last_ = [game._at]
							if dice.randi() % 6 == 0: game._right = true
							else: game._left = true
							run(2 + dice.randi() % 6)
							if dice.randi() % 4 == 0: game._at = Vector2(dice.randi() % 640, dice.randi() % 400); run(3)
							game._left = false; game._right = false; run(4)
					print(JSON.stringify({"monkey": map, "map": e.peek(0x800), "steps": n_, "seen": seen_.size(), "why": e.why_ended(), "ended": e.ended(), "last": last_}))
					if e.ended(): break
			"keys":                           # start, map, hero program, first key, step, seconds, seed: each key from a fresh start, then clicks at random; the bag is full of odd things
				var e := game.engine
				var dice := RandomNumberGenerator.new()
				dice.seed = int(d[2]) * 100 + int(d[7])
				e.load(d[1])
				run(10)
				e.poke(0x802, int(d[3]))
				for p in [[3031, 44], [33992, 1], [33993, 0], [33994, d[2]], [33995, 0], [33996, 64], [33997, 64], [3042, 99], [3044, 120], [2414, 244], [2415, 5]]: e.poke(p[0], p[1])
				run(330)
				var file: String = plan.out + "/ke%d_%d.st" % [d[2], OS.get_process_id()]
				e.save(file)
				var till := Time.get_ticks_msec() + int(d[6] * 1000)
				var n_ := 0
				var k := int(d[4])
				var ends := 0
				while Time.get_ticks_msec() < till and not e.why_ended() and not e.ended():
					e.load(file)
					n_ += 1
					for i in 14:
						e.poke(0x840 + i * 4, dice.randi() % 0x70 if i & 1 else [0x65, 0x66, 0x67, 0x68, 0x4C, 0x50, 0x5A][i / 2])
						e.poke(0x841 + i * 4, 1 + dice.randi() % 20)
					for p in [[0xBE6, 60], [0xBE7, 0], [0xBE8, 60], [0xBE9, 0], [0xBE2, 1 + dice.randi() % 50], [0xBE3, 0]]: e.poke(p[0], p[1])
					run(4)
					e.key(k % 0x74, true); run(8)
					var held := dice.randi() % 4 == 0
					if not held: e.key(k % 0x74, false)
					for i in 26:
						if k % 0x74 == 0: break
						game._at = Vector2(dice.randi() % 640, dice.randi() % 400)
						if dice.randi() % 9 == 0: game._right = true
						else: game._left = true
						run(3)
						if dice.randi() % 4 == 0: game._at = Vector2(dice.randi() % 640, dice.randi() % 400); run(2)
						game._left = false; game._right = false; run(5)
					if held: e.key(k % 0x74, false); run(2)
					k += int(d[5])
				print(JSON.stringify({"keys": n_, "last": (k - int(d[5])) % 0x74, "hero": e.peek(0x831E), "map": e.peek(0x800), "why": e.why_ended(), "ended": e.ended()}))
			"rooms":                          # start, map, [[x, y], ...], clicks, seed: goes in there and clicks about at random
				var e := game.engine
				var dice := RandomNumberGenerator.new()
				dice.seed = d[5]
				e.load(d[1])
				run(10)
				for p in [[3031, 44], [33992, 1], [33993, 0], [33994, d[2]], [33995, 0], [33996, 64], [33997, 64], [3042, 99], [3044, 120], [2414, 244], [2415, 5], [2418, 90]]: e.poke(p[0], p[1])
				run(330)
				for i in 3:
					game._at = Vector2(320, 200); game._left = true; run(6); game._left = false; run(30)
				var file: String = plan.out + "/ro%d_%d.st" % [d[2], OS.get_process_id()]
				e.save(file)
				for square: Array in d[3]:
					var rooms := {}
					var opened := false
					for f in 4:
						e.load(file)
						var from: Vector2i = Vector2i(square[0], square[1]) - [Vector2i(0, -1), Vector2i(1, 0), Vector2i(0, 1), Vector2i(-1, 0)][f]
						if from.x < 0 or from.y < 0 or from.x > 31 or from.y > 31 or e.peek(0x1C02 + from.x * 32 + from.y) >> 2 >= 0x1E: continue
						for p in [[0xBDA, from.y * 4], [0xBDB, from.x * 4], [0xBDC, from.y * 4], [0xBDD, from.x * 4], [0xBDE, f], [0xBD7, 0], [0xBD8, 0]]: e.poke(p[0], p[1])
						run(8)
						e.key(0x36, true); run(8); e.key(0x36, false)
						for i in int(d[4]) / 4:
							game._at = Vector2(dice.randi() % 640, dice.randi() % 400)
							if dice.randi() % 25 == 0: game._right = true
							else: game._left = true
							run(3); game._left = false; game._right = false; run(6)
							rooms[e.peek(0x831C)] = 1 + rooms.get(e.peek(0x831C), 0)
						if e.why_ended(): break
					print(JSON.stringify({"rooms": rooms, "map": e.peek(0x800), "of": d[2], "square": square, "why": e.why_ended()}))
					if e.why_ended(): break
			"everywhere":                     # [maps], seconds for each, share of the squares: stands on the squares, lays a hand on what is around, and clicks about at random where the game waits
				var e := game.engine
				var file: String = plan.out + "/ev%d_%d.st" % [d[1][0], OS.get_process_id()]
				var dice := RandomNumberGenerator.new()
				for map: int in d[1]:
					dice.seed = map + 1000 * (int(d[5]) if d.size() > 5 else 0)
					var rooms := {}
					e.load(d[4])
					run(10)
					for p in [[3031, 44], [33992, 1], [33993, 0], [33994, map], [33995, 0], [33996, 64], [33997, 64], [3042, 99], [3044, 120], [2414, 244], [2415, 1]]: e.poke(p[0], p[1])
					run(330)
					for i in 3:
						game._at = Vector2(320, 200); game._left = true; run(6); game._left = false; run(30)
					e.save(file)
					var till := Time.get_ticks_msec() + int(d[2] * 1000)
					var n_ := 0
					var waited := 0
					var clicks := 0
					var all := range(1024).filter(func(i: int) -> bool: return e.peek(0x1C02 + i) >> 2 <= 9)
					var last_ := 0
					while all and Time.get_ticks_msec() < till and not e.why_ended():
						var square: int = all.pop_at(dice.randi() % all.size())
						if dice.randf() > d[3]: continue
						n_ += 1
						last_ = square
						e.load(file)
						for p in [[0xBDA, (square & 31) * 4], [0xBDB, (square >> 5) * 4], [0xBDC, (square & 31) * 4], [0xBDD, (square >> 5) * 4], [0xBDE, dice.randi() % 4], [0xBD7, 0], [0xBD8, 0], [0xBE2, 200], [0xBE4, 200]]: e.poke(p[0], p[1])
						run(10)
						for turn in 4:
							e.key(0x36, true); run(5); e.key(0x36, false); run(9)
							if e.busy(): break
							e.key(0x3C, true); run(3); e.key(0x3C, false); run(5)
						run(16)
						if e.busy():
							waited += 1
							for i in 30:
								clicks += 1
								game._at = Vector2(dice.randi() % 640, dice.randi() % 400)
								if dice.randi() % 5 == 0: game._right = true
								else: game._left = true
								run(4); game._left = false; game._right = false; run(9)
								rooms[e.peek(0x831C)] = true
					print(JSON.stringify({"everywhere": map, "map": e.peek(0x800), "squares": n_, "left": all.size(), "waited": waited, "rooms": rooms.keys(), "why": e.why_ended(), "at": [last_ >> 5, last_ & 31]}))
					if e.why_ended(): break
			"swapped":                        # start, [maps]: is a floor the same when another hero walks in? Then he strikes, jumps and casts there, in a costume
				var e := game.engine
				e.quick_load()
				run(120)
				var file: String = plan.out + "/sw_%d.st" % OS.get_process_id()
				e.save(file)
				for map: int in d[2]:
					var seen: Array = []
					var bad := ""
					for who in [-1, 0, 1, 3]:
						e.load(file)
						run(40)
						for i in 4: e.set_setting(["costume_ares", "costume_dela", "costume_amber", "costume_jinza"][i], (map + i) % 8 if who >= 0 else 0)
						if who >= 0:
							e.want_hero(who)
							run(40)
							if e.peek(0x802) != who: bad += "no change to %d; " % who
						for p in [[3031, 44], [33992, 1], [33993, 0], [33994, map], [33995, 0], [33996, 64], [33997, 64], [3042, 99], [3044, 120], [2414, 244], [2415, 1]]: e.poke(p[0], p[1])
						run(200)
						var now := []
						for c in range(1, 33):
							var at: int = 0xBD2 + c * 46
							now.append([e.peek(at + 0) & 0x80, e.peek(at + 12), e.peek(at + 13), e.peek(at + 44), e.peek(at + 45)])
						var land := []
						for i in 1024: land.append(e.peek(0x1C02 + i))
						if who < 0: seen = [now, land, e.peek(0x800)]
						else:
							if e.peek(0x800) != seen[2]: bad += "%d comes to %d not %d; " % [who, e.peek(0x800), seen[2]]
							for c in 32: if str(now[c]) != str(seen[0][c]): bad += "%d creature %d %s not %s; " % [who, c + 1, now[c], seen[0][c]]
							if land != seen[1]: bad += "%d land; " % who
							for i in 12:
								game._at = Vector2(320, 200)
								if i % 3 == 2: game._right = true
								else: game._left = true
								run(5); game._left = false; game._right = false; run(9)
								e.key(0x3A, true); run(5); e.key(0x3A, false); run(6)
						if e.why_ended(): bad += "ENDED " + e.why_ended()
					print(JSON.stringify({"swapped": map, "bad": bad}))
			"visit":                          # stands on every plain square of the map in turn: all is explored then, and the trail is as long as it can be
				var e := game.engine
				var n_ := 0
				for square in 1024:
					var x := square >> 5
					var y := square & 31 if x & 1 == 0 else 31 - (square & 31)
					if e.peek(0x1C02 + x * 32 + y) != 0: continue
					for p in [[0xBDA, y * 4], [0xBDB, x * 4], [0xBDC, y * 4], [0xBDD, x * 4], [0xBD7, 0], [0xBD8, 0], [0xBE2, 20], [0xBE3, 0]]: e.poke(p[0], p[1])
					run(12)
					n_ += 1
					if n_ % 40 == 0: await get_tree().process_frame
				print(JSON.stringify({"visited": n_, "map": e.peek(0x800)}))
			"stall":                          # every picture takes this much longer (ms), for so many seconds
				var till := Time.get_ticks_msec() + int(d[2] * 1000)
				while Time.get_ticks_msec() < till:
					OS.delay_msec(int(d[1]))
					await get_tree().process_frame
			"cycles":                         # what each page costs the graphics chip when it is drawn, in ms: a tenth of the pictures needed less, half of them less
				var ports := game.look._ports()
				for p in ports: RenderingServer.viewport_set_measure_render_time(p, true)
				var sums := []
				for p in ports: sums.append([])
				var ms := []
				game.running = true
				var till := Time.get_ticks_msec() + int(d[1] * 1000)
				while Time.get_ticks_msec() < till:
					game.view.changed = true
					await get_tree().process_frame
					var all := 0.0
					for i in ports.size():
						var t := RenderingServer.viewport_get_measured_render_time_gpu(ports[i])
						all += t
						sums[i].append(t)
					ms.append(all)
				var said := []
				for l: Array in sums:
					l.sort()
					said.append([snappedf(l[l.size() / 10], 0.01), snappedf(l[l.size() / 2], 0.01)])
				ms.sort()
				print(JSON.stringify({"cycles": said, "ms": snappedf(ms[ms.size() / 2], 0.1), "ms99": snappedf(ms[ms.size() * 99 / 100], 0.1), "n": ms.size()}))
			"size":                           # of the window
				get_window().mode = Window.MODE_WINDOWED
				get_window().size = Vector2i(d[1], d[2])
				await real(0.6)
				print(JSON.stringify({"size": [get_window().size.x, get_window().size.y], "stage": main.screen._stage.size.x if main.screen.used else 0, "scale": snappedf(get_viewport().get_screen_transform().get_scale().x, 0.001)}))
			"behind":                         # is what the window shows the picture just made, or the one before?
				var found := []
				game.view.smooth = true
				game.running = true
				for i in int(d[1]):
					await RenderingServer.frame_post_draw
					var page := (game.look._pages[Look.PAINTED] as SubViewport).get_texture().get_image()
					var stage: Image = main.screen._stage.get_texture().get_image()
					var other := 0
					for y in range(300, 700, 23): for x in range(500, 900, 23):
						var a := page.get_pixel(x, y)
						var b := stage.get_pixel(x, y)
						other += int(maxf(absf(a.r - b.r), maxf(absf(a.g - b.g), absf(a.b - b.b))) > 0.02)
					found.append(other)
				game.running = false
				print(JSON.stringify({"behind": found}))
			"ask": main._ask_more()
			"unask": main._go_on()
			"moves":                          # walks to and fro: how often the ground on the screen moves, and how far it jumps at a time
				game.view.smooth = game.engine.setting("gliding") == 1
				game.running = true
				var was := game.view.camera
				var jumps := []
				var gaps := []
				var since := Time.get_ticks_usec()
				var till := Time.get_ticks_msec() + int(d[1] * 1000)
				var began_ := Time.get_ticks_msec()
				while Time.get_ticks_msec() < till:
					var back: bool = (Time.get_ticks_msec() - began_) / 700 % 2 == 1
					game.engine.key(0x3A, not back)
					game.engine.key(0x3D, back)
					await get_tree().process_frame
					if game.view.camera != was:
						jumps.append(snappedf(game.view.camera.distance_to(was), 0.1))
						gaps.append(roundi((Time.get_ticks_usec() - since) / 1000.0))
						since = Time.get_ticks_usec()
						was = game.view.camera
				game.running = false
				for k in [0x3A, 0x3D]: game.engine.key(k, false)
				var few := jumps.duplicate()
				few.sort()
				print(JSON.stringify({"moves": snappedf(jumps.size() / float(d[1]), 0.1), "dots": few[few.size() / 2] if few else 0, "most": few[-1] if few else 0, "gaps": gaps.slice(0, 24)}))
			"speaks":                         # name, seconds: plays on (a click now and then) until a portrait is there; pictures of the way in, of it and of the way out
				var until := Time.get_ticks_msec() + int(d[2]) * 1000
				var was := 0
				var n := 0
				var next := 0
				var out := 0
				while Time.get_ticks_msec() < until and out < 12:
					await real(0.05)
					var is_: int = game.engine.speaker()
					if is_ or was or out:
						await RenderingServer.frame_post_draw
						if is_ != 1: out += 1
						if n < 5 or is_ != 1 or was != 1: get_viewport().get_texture().get_image().save_png("%s/%s_%d.png" % [plan.out, d[1], n])
						n += 1
					if is_ != was: print(JSON.stringify({"speaker": is_, "picture": n - 1}))
					was = is_
					if Time.get_ticks_msec() > next and (not is_ and not out or n > 25):
						next = Time.get_ticks_msec() + 700
						game._left = true
						await real(0.1)
						game._left = false
			"padname": game.engine.pad_named(d[1], int(d[2]), 0)      # as if this one were plugged in
			"stick":
				_pad_axis(d[1], d[2])
				await real(d[3])
				_pad_axis(d[1], 0)
				await real(0.4)
			"press":
				for down: bool in [true, false]:
					var k := InputEventKey.new()
					k.physical_keycode = int(d[1]) as Key
					k.pressed = down
					k.alt_pressed = d.size() > 2 and d[2] == "alt"
					k.shift_pressed = d.size() > 2 and d[2] == "shift"
					if d[1] >= 32 and d[1] < 127: k.unicode = int(d[1])
					Input.parse_input_event(k)
					await real(0.1)
			"hold":                           # Godot's keys, seconds, seconds afterwards
				for down: bool in [true, false]:
					for one: float in d[1]:
						var k := InputEventKey.new()
						k.physical_keycode = int(one) as Key
						k.pressed = down
						Input.parse_input_event(k)
					await real(d[2] if down else d[3])
			"down", "up":                     # Godot's key, and stays there
				var k := InputEventKey.new()
				k.physical_keycode = int(d[1]) as Key
				k.pressed = d[0] == "down"
				Input.parse_input_event(k)
			"spin":                           # name, seconds: turns again and again; what our own work takes of each picture, ms
				var needs := []
				var until := Time.get_ticks_msec() + int(float(d[2]) * 1000)
				var next := 0
				var down := false
				var most := 0.0
				var slow := []
				var was := game.frames
				while Time.get_ticks_msec() < until:
					if Time.get_ticks_msec() >= next:
						down = not down
						if d.size() < 4: game.engine.act(4, down)
						elif d[3]: game.engine.act(int(d[3]), true)
						next = Time.get_ticks_msec() + 180
					game.running = true
					await get_tree().process_frame
					needs.append(game.work_ms)
					if game.work_ms > 6.0: slow.append([snappedf(game.work_ms, 0.1), snappedf(game.engine_ms, 0.1), game.frames - was])
					was = game.frames
					most = maxf(most, game.look.graphics_ms())
				for i in [1, 2, 3, 4]: game.engine.act(i, false)
				needs.sort()
				print(JSON.stringify({"spin": d[1], "pictures": needs.size(), "median": needs[needs.size() / 2], "p99": needs[needs.size() * 99 / 100], "worst": needs[-1], "graphics_most": most, "slow_all_engine_steps": slow.slice(-12), "slow": slow.size()}))
			"now":                            # name: the picture as it is, and the angle in degrees that it looks to
				for j in 2: await RenderingServer.frame_post_draw
				get_viewport().get_texture().get_image().save_png("%s/%s.png" % [plan.out, d[1]])
				print(JSON.stringify({"tell": d[1], "looks": roundi(fposmod(game.view.looks(), 4.0) * 90), "facing": game.engine.place().z * 90}))
			"parts":                          # seconds: what each part of a game's frame needs, us: [median, 99 of 100]
				var needs := {}
				var add := func(n: String, t: int) -> int:
					var now := Time.get_ticks_usec()
					needs.get_or_add(n, []).append(now - t)
					return Time.get_ticks_usec()
				for i in int(float(d[1]) * 60):
					await get_tree().process_frame
					var t := Time.get_ticks_usec()
					game.engine.mouse(game._at, false, false)
					game.engine.frame()
					t = add.call("engine", t)
					game.engine.pour_sound(game._sound.get_stream_playback())
					t = add.call("sound", t)
					game.view.look()
					t = add.call("look", t)
					game.show_all()
					t = add.call("show", t)
					game.view.show_time(0.016)
					t = add.call("view", t)
				for n: String in needs:
					needs[n].sort()
					needs[n] = [needs[n][needs[n].size() / 2], needs[n][needs[n].size() * 99 / 100]]
				print(JSON.stringify({"parts": needs}))
			"turn":                           # name, PC-98 key, pictures: a turn, seen every 1 / 40 s
				game.engine.key(int(d[2]), true)
				var facing := game.engine.place().z
				for i in 60:
					run(1)
					if game.engine.place().z != facing: break
				game.engine.key(int(d[2]), false)
				for i in int(d[3]):
					game.view.show_time(0.025)
					game.show_all()
					for j in 2: await RenderingServer.frame_post_draw
					get_viewport().get_texture().get_image().save_png("%s/%s%d.png" % [plan.out, d[1], i])
			"drag":                           # button, x, y, x, y ...: pressed at the first place, let go at the last one
				for i in range(2, d.size() + 1, 2):
					var last: bool = i >= d.size() - 1
					var at: Vector2 = get_viewport().get_screen_transform() * Vector2(d[mini(i, d.size() - 2)], d[mini(i, d.size() - 2) + 1])
					var mask := 1 << (int(d[1]) - 1)
					var m := InputEventMouseMotion.new()
					m.position = at
					m.button_mask = mask if i > 2 else 0
					Input.parse_input_event(m)
					await real(0.05)
					if i == 2 or last:
						var b := InputEventMouseButton.new()
						b.position = at
						b.button_index = int(d[1]) as MouseButton
						b.pressed = i == 2
						b.button_mask = mask if i == 2 else 0
						Input.parse_input_event(b)
						await real(0.05)
						if i == 2 and last:
							b = b.duplicate()
							b.pressed = false
							b.button_mask = 0
							Input.parse_input_event(b)
							await real(0.05)
			"mouse":
				var m := InputEventMouseMotion.new()
				m.position = get_viewport().get_screen_transform() * Vector2(d[1], d[2])
				Input.parse_input_event(m)
				await real(0.1)
				for down: bool in [true, false]:
					var b := InputEventMouseButton.new()
					b.position = m.position
					b.button_index = int(d[3]) as MouseButton
					b.shift_pressed = d.size() > 4
					b.pressed = down
					Input.parse_input_event(b)
					await real(0.15)
			"unplug":
				Input.joy_connection_changed.emit(0, false)
				await real(0.1)
			"focus":
				game.notification(NOTIFICATION_APPLICATION_FOCUS_IN if d[1] else NOTIFICATION_APPLICATION_FOCUS_OUT)
				await real(0.1)
			"mopen":                          # pictures of the pages of the menu
				var e := game.engine
				e.open_menu()
				for k in 45:
					var im: Image = e.menu_image()
					if im: im.save_png(plan.out + "mop_%02d.png" % k)
					e.menu_key(game.MENU[KEY_DOWN], 1)
			"pshape": print(JSON.stringify({"pshape": d[1], "shape": game.engine.peek(12438), "button": game.engine.peek(0), "at": game._at}))
			"menu":
				for i in 2: await RenderingServer.frame_post_draw
				print(JSON.stringify({"menu": d[1], "open": game.engine.menu_open(), "frames": game.frames}))
				get_viewport().get_texture().get_image().save_png("%s/%s.png" % [plan.out, d[1]])
			"drop":                            # files on the window, as a player would
				get_tree().root.files_dropped.emit(PackedStringArray(d.slice(1)))
			"set": game.engine.set_setting(d[1], int(d[2]))
			"tell": print(JSON.stringify({"tell": d[1], "bytes": range(d[3]).map(func(i: int) -> int: return game.engine.peek(int(d[2]) + i)), "pointer": game._at, "focus": game._focus}))
			"settings":
				var all := {"volume_now": game._sound.volume_linear, "wide_now": game.wide, "gliding_now": game.view.smooth, "window": get_window().mode, "speed_now": main._fps.visible, "sound_waits": game._sound.stream_paused, "refills": game.refills, "frames": game.frames, "pause": game.engine.setting("pause"), "waits": game._away, "at": [int(game._at.x), int(game._at.y)]}
				for n: String in ["english", "volume", "music_volume", "effects_volume", "fullscreen", "wide", "gliding", "speed", "experience", "growth", "damage_dealt", "damage_taken", "weapon_wear", "gold", "poison", "walking"]: all[n] = game.engine.setting(n)
				print(JSON.stringify(all))
	var maps := {}
	for i in results.size(): maps[results[i][2]] = maxi(maps.get(results[i][2], 0), shares[i])
	print(JSON.stringify({"godot_draws_most_percent_by_map": maps, "whole": shares.count(100), "none": shares.count(0)}))
	print(JSON.stringify({"checks": results.size(), "same": results.filter(func(r: Array) -> bool: return r[1] == 0).size(), "different": results.filter(func(r: Array) -> bool: return r[1] != 0)}))
	get_tree().quit()

func real(seconds: float) -> void:
	game.running = true
	if not game._sound.playing and not game._sound.stream_paused: game._sound.play()
	var until := Time.get_ticks_msec() + seconds * 1000
	while Time.get_ticks_msec() < until: await get_tree().process_frame
	game.running = false
func _pad_button(button: int, down: bool) -> void:
	var e := InputEventJoypadButton.new()
	e.button_index = button as JoyButton
	e.pressed = down
	Input.parse_input_event(e)
func _pad_axis(axis: int, value: float) -> void:
	var e := InputEventJoypadMotion.new()
	e.axis = axis as JoyAxis
	e.axis_value = value
	Input.parse_input_event(e)

func run(n: int) -> void:
	for i in n:
		game.run_frame()
		if n > 1000 and i < n - 300: continue      # quickly there
		if game.engine.movie_reach().x >= 0 or game._movie != 1.0: game._show_movie(1.0 / Game.RATE)

func check(name_: String, keep: bool) -> void:
	game.view.smooth = false
	game.view.stop_turning()
	game.show_all()
	game._show_view()
	game._pointer.visible = false
	game.view.show_time(0)
	await RenderingServer.frame_post_draw
	await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var ours := get_viewport().get_texture().get_image()
	if ours.get_width() != 640: ours.resize(640, 400, Image.INTERPOLATE_NEAREST)
	ours.convert(Image.FORMAT_RGB8)
	var theirs := game.engine.own_picture()
	theirs.convert(Image.FORMAT_RGB8)
	var wrong := Brandish3Engine.differences(ours, theirs, 9)
	var above := game.engine.windows_image().get_region(Game.VIEW)
	above.convert(Image.FORMAT_LA8)
	var clear_ := 0
	for y in range(4, 320, 8): for x in range(4, 320, 8): if above.get_pixel(x, y).a == 0: clear_ += 1
	shares.append(clear_ / 16)
	results.append([name_, wrong, game.engine.facts()[0], game.engine.peek(0x82C0)])
	if plan.has("out") and (keep or (wrong and results.filter(func(r: Array) -> bool: return r[1] != 0).size() < 8)):
		ours.save_png("%s/%s_godot.png" % [plan.out, name_])
		theirs.save_png("%s/%s_game.png" % [plan.out, name_])

func shot(name_: String) -> void:                     # as a player sees it, half way between two steps
	for i in 2: await get_tree().process_frame  # settings are taken over
	game.view.smooth = true
	game.show_all()
	game._show_view()
	game.view.show_time(DungeonView.STEP * (2.0 if game.look.active else 0.5))
	for i in 90 if game.look.active else 0:
		game.look.show_time(0.05)
		await get_tree().process_frame
	for i in 3: await get_tree().process_frame
	for i in 2: await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png("%s/%s.png" % [plan.out, name_])

## Goes to everybody on the map, faces them and reaches out: whoever makes the game wait has something to say.
func talks(name_: String) -> void:
	var e := game.engine
	var file: String = plan.out + "/" + name_ + ".st"
	for i in 200: if e.busy(): run(1)
	if not e.save(file): return
	var found := 0
	for n in range(1, 32):
		var c := 0xBD2 + n * 46
		if e.peek(c) & 0x80 or not e.peek(c + 1) & 4 or found >= 4: continue
		var at := Vector2i(e.peek(c + 9) & 0x7C, e.peek(c + 8) & 0x7C)
		for f in 4:
			var from := at - Vector2i([0, 1, 0, -1][f], [-1, 0, 1, 0][f]) * 4
			if from.x < 0 or from.y < 0 or from.x > 124 or from.y > 124 or e.peek(0x1C02 + (from.x >> 2) * 32 + (from.y >> 2)) >> 2 > 9: continue
			for p in [[0xBDA, from.y], [0xBDB, from.x], [0xBDC, from.y], [0xBDD, from.x], [0xBDE, f], [0xBD7, 0], [0xBD8, 0]]: e.poke(p[0], p[1])
			run(8)
			game.engine.key(0x36, true)
			run(8)
			game.engine.key(0x36, false)
			run(40)
			var waits := 0
			for i in 30:
				run(1)
				waits += int(e.busy())
			if waits == 30:
				found += 1
				await check("%s_%d" % [name_, n], true)
				for i in 3:
					run(20)
					await check("%s_%d" % [name_, n], false)
			e.load(file)
			run(12)
			break

## Looks at a square from each side that can be stood on, until something opens.
func door(name_: String, square: Vector2i) -> void:
	var e := game.engine
	for f in 4:
		var from := square - Vector2i([0, 1, 0, -1][f], [-1, 0, 1, 0][f])
		if from.x < 0 or from.y < 0 or from.x > 31 or from.y > 31 or e.peek(0x1C02 + from.x * 32 + from.y) >> 2 >= 0x1E: continue
		for p in [[0xBDA, from.y * 4], [0xBDB, from.x * 4], [0xBDC, from.y * 4], [0xBDD, from.x * 4], [0xBDE, f], [0xBD7, 0], [0xBD8, 0]]: e.poke(p[0], p[1])
		run(8)
		e.key(0x36, true)
		run(8)
		e.key(0x36, false)
		run(150)
		var waits := 0
		for i in 30:
			run(1)
			waits += int(e.busy())
		if waits == 30:
			await check(name_, true)
			return
	print("nothing opens at ", square, " map ", e.facts()[0])

func enhance(on: Dictionary) -> void:                  # {"picture": 0-2, "lamp": 0-1, "shadows": 0-1, "weather": 0-1}
	for o: String in on: game.engine.set_setting(o, int(on[o]))
	game._apply_settings()

func film(name_: String, many: int) -> void:        # walks ahead, turns, walks; every second picture of the game
	var keys := [0x3A, 0x3A, 0x3C, 0x3A, 0x3B, 0x3B, 0x3A, 0x3A]
	for i in many:
		var k: int = keys[i * keys.size() / many]
		var turns := k != 0x3A
		game.engine.key(k, i * keys.size() % many < (many / 4 if turns else many))
		if not turns: for other: int in [0x3B, 0x3C]: game.engine.key(other, false)
		run(2)
		game.view.smooth = game.look.active
		game.show_all()
		game.view.show_time(2 / 56.4229)
		game.look.show_time(2 / 56.4229)
		for j in 2: await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_jpg("%s/%s%03d.jpg" % [plan.out, name_, i], 0.95)
	for k: int in keys: game.engine.key(k, false)

func bench(seconds: float, stands := false) -> void:
	game.view.smooth = game.engine.setting("gliding") == 1
	game.running = not stands
	game._sound.play()
	game._playback = null
	for i in 3: await get_tree().process_frame
	game.refills = 0
	var skips := (game._sound.get_stream_playback() as AudioStreamGeneratorPlayback).get_skips()
	var times := PackedFloat32Array()
	var engine_times := PackedFloat32Array()
	var late := []                             # of each late picture: its time, the engine's, how many steps, all of our own work
	var was := game.frames
	var gpu := PackedFloat32Array()
	var cpu := PackedFloat32Array()
	var ports := [get_viewport().get_viewport_rid()]
	for p: SubViewport in game.look._pages: ports.append(p.get_viewport_rid())
	for p: RID in ports: RenderingServer.viewport_set_measure_render_time(p, true)
	var until := Time.get_ticks_msec() + seconds * 1000
	var last := Time.get_ticks_usec()
	var first := game.frames
	var drawn := game.look._drawn
	while Time.get_ticks_msec() < until:
		await get_tree().process_frame
		var t := Time.get_ticks_usec()
		times.append((t - last) / 1000.0)
		engine_times.append(game.work_ms)
		if times[-1] > 20.0: late.append([snappedf(times[-1], 0.1), snappedf(game.engine_ms, 0.1), snappedf(game.work_ms, 0.1), game.frames - was, snappedf(Performance.get_monitor(Performance.TIME_PROCESS) * 1000, 0.1)])
		was = game.frames
		var sum := Vector2.ZERO
		for i in ports.size():
			if i and (drawn == game.look._drawn or not game.look._needed(i - 1)): continue      # this page was not drawn anew
			sum += Vector2(RenderingServer.viewport_get_measured_render_time_gpu(ports[i]), RenderingServer.viewport_get_measured_render_time_cpu(ports[i]))
		drawn = game.look._drawn
		gpu.append(sum.x)
		cpu.append(sum.y)
		last = t
	game.running = false
	skips = (game._sound.get_stream_playback() as AudioStreamGeneratorPlayback).get_skips() - skips
	game._sound.stop()
	times.sort()
	engine_times.sort()
	gpu.sort()
	cpu.sort()
	print(JSON.stringify({"gpu_median_ms": gpu[gpu.size() / 2], "gpu_p99_ms": gpu[gpu.size() * 99 / 100], "draw_cpu_ms": cpu[cpu.size() / 2], "late": late, "refills": game.refills, "sound_gaps": skips, "pictures": times.size(), "median_ms": times[times.size() / 2], "p99_ms": times[times.size() * 99 / 100], "worst_ms": times[-1], "engine_median_ms": engine_times[engine_times.size() / 2], "engine_p99_ms": engine_times[times.size() * 99 / 100], "engine_worst_ms": engine_times[-1],
		"game_speed": (game.frames - first) / seconds / Game.RATE, "video_mb": Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED) / 1048576.0, "draws": Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME)}))

func _strikes(seconds: float, keys: Array) -> void:
	var until := Time.get_ticks_msec() + int(seconds * 1000) - 200
	var n := 0
	while Time.get_ticks_msec() < until:
		for one: float in keys: _held(int(one), n % 4 < 2)
		_pad_button(0, n % 2 == 0)
		n += 1
		await get_tree().create_timer(0.12).timeout
	for one: float in keys: _held(int(one), false)
	_pad_button(0, false)
func _held(code: int, down: bool) -> void:
	var k := InputEventKey.new()
	k.physical_keycode = code as Key
	k.pressed = down
	Input.parse_input_event(k)

func at_tile(to: Vector2i) -> int: return 0x1C02 + to.x * 32 + to.y
