class_name Game
extends Node2D
## The running game: gives the engine its time, the player's keys, mouse and gamepad, and shows and plays what comes out.

signal settings_changed
signal files_wanted

const RATE := 56.4229                          # pictures of the original's screen in a second
const VIEW := Rect2i(160, 16, 320, 320)
const MOVIE := 2.0                             # films are enlarged so much at the most
const MOVIE_WORDS := 1.2                       # in the endings: there is room for three lines of words below
const RESERVE := 0.07                          # seconds of sound kept waiting, so that a late picture is not heard

var engine := Brandish3Engine.new()
var view: DungeonView
var look: Look
var wide := false
var fast := false
var running := true
var frames := 0                                # of the engine
var engine_ms := 0.0                           # what the last picture needed of it
var work_ms := 0.0                             # and of everything here: the engine, handing its pictures to Godot, the view
var _frame: Control                            # cuts the view off at its edges
var _windows: Sprite2D
var _turns: Array[Texture2D] = [null, null, null]
var _turn := 0
var _curtain: TextureRect                      # over all of the wide view while the game covers its own
var _popup: Sprite2D                           # a question that lies beside the view
var _hud: Array[Sprite2D] = []                 # over the wide view: strengths, map, equipment, the creature hit last, messages, the hero on the map
var _hud_seen := PackedInt32Array([-1, -1, -1, -1, -1, -1, -1])
const Talk := preload("res://live/talk.gd")
var _talk: Talk
var _signs: Sprite2D                            # of shops and the like, on the screen with the whole map
var _signs_seen := -1
var _bag: Array[Sprite2D] = []                 # the bag over the wide view, the quick slots, the sheet about a thing, the four heroes
var _bag_seen := PackedInt32Array([-1, -1, -1, -1])
var _book: Sprite2D                             # the big map with the player's own marks
var _pointer: Sprite2D
var _menu: Sprite2D
var _settings := -1
var _focus := true
var _turned := false                          # its cross comes in another order, see cross_turned
var _pad_used := -1000                         # when it last said something, ms
var _pad := 0                                  # the gamepad in use
var _away := false                             # another window is in front: the game waits, without a sound
var _sound: AudioStreamPlayer
var refills := 0                               # how often the sound ran dry
var _playback: AudioStreamGeneratorPlayback
var _leaving := false
var _room := 0
var _clock := 0.0
var _seen := PackedInt32Array([-1, -1, -1, -1, -1, -1])
var _left := false
var _right := false
var _at := Vector2(320, 200)
var _hidden := 0
var _step := -1
var _still := 0
var _playing := false
var _movie := 1.0                              # how much a film is enlarged
var _since_dark := 9.0                         # seconds
var _movie_dots: ShaderMaterial
var _flash := 0.0

var _couch := OS.get_environment("RECOMPLAUNCHER_MODE") == "bigpicture"       # from the launcher's screen for the couch: full screen, without changing the setting

func start(work: String, music: String) -> String:
	var folder := ProjectSettings.globalize_path(work)
	var font := folder.path_join("font.bmp")
	if not FileAccess.file_exists(font): FileAccess.open(font, FileAccess.WRITE).store_buffer(FileAccess.get_file_as_bytes("res://live/font.bin"))
	var texts := folder.path_join("english.tsv")
	var mods := folder.get_base_dir().path_join("mods")
	DirAccess.make_dir_recursive_absolute(mods)
	return engine.start(folder, folder, texts if FileAccess.file_exists(texts) else "", music, mods)

func _ready() -> void:
	_frame = Control.new()
	_frame.clip_contents = true
	_frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_frame)
	view = DungeonView.new(engine)
	_frame.add_child(view)
	look = Look.new(view)
	_frame.add_child(look)
	_curtain = TextureRect.new()
	_curtain.stretch_mode = TextureRect.STRETCH_TILE
	_curtain.size = Vector2(640, 400)
	_curtain.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_curtain.visible = false
	add_child(_curtain)
	_windows = Sprite2D.new()
	_windows.centered = false
	_movie_dots = ShaderMaterial.new()
	_movie_dots.shader = preload("res://live/movie.gdshader")
	for i in 6:
		var part := Sprite2D.new()
		part.centered = false
		part.visible = false
		add_child(part)
		_hud.append(part)
	add_child(_windows)
	_talk = Talk.new(_movie_dots)
	add_child(_talk)
	_signs = Sprite2D.new()
	_signs.centered = false
	_signs.visible = false
	add_child(_signs)
	_popup = Sprite2D.new()
	_popup.centered = false
	_popup.region_enabled = true
	_popup.visible = false
	add_child(_popup)
	for i in 4:
		var part := Sprite2D.new()
		part.centered = false
		part.visible = false
		part.z_index = 1
		add_child(part)
		_bag.append(part)
	_pointer = Sprite2D.new()
	_pointer.centered = false
	_pointer.z_index = 2
	add_child(_pointer)
	_menu = Sprite2D.new()
	_menu.centered = false
	_menu.z_index = 3
	_menu.visible = false
	add_child(_menu)
	_book = Sprite2D.new()
	_book.centered = false
	_book.z_index = 3
	_book.visible = false
	add_child(_book)
	_sound = AudioStreamPlayer.new()
	var made := AudioStreamGenerator.new()
	made.mix_rate = 44100
	made.buffer_length = 0.25
	_sound.stream = made
	add_child(_sound)
	_sound.play()
	show_wide(false)
	_apply_settings()
	Input.joy_connection_changed.connect(func(device: int, _there: bool) -> void:
		if device == _pad: _drop_pad()
		_name_pad())
	_name_pad()

## What the engine does not do itself.
func _apply_settings() -> void:
	_settings = engine.settings_version()
	_sound.volume_linear = engine.setting("volume") / 100.0
	if wide != (engine.setting("wide") == 1): show_wide(not wide)
	_show_panel()
	view.smooth = engine.setting("gliding") == 1
	view.turning = engine.setting("turning") > 0
	var now := [engine.setting("picture"), engine.setting("lamp") == 1, engine.setting("shadows") == 1, engine.setting("weather") == 1]
	if now != [look.smooth, look.lamp, look.shadows, look.weather]:
		look.smooth = now[0]
		look.lamp = now[1]
		look.shadows = now[2]
		look.weather = now[3]
		look.change()
		look.rest(not _frame.visible)
	var window := get_window()
	var full := window.mode >= Window.MODE_FULLSCREEN
	if engine.setting("fullscreen") == 1: _couch = false
	if full != (engine.setting("fullscreen") == 1 or _couch): window.mode = Window.MODE_WINDOWED if full else Window.MODE_FULLSCREEN
	settings_changed.emit()

func _switch(key: String) -> void: engine.set_setting(key, 1 - engine.setting(key))

func show_wide(on: bool) -> void:
	wide = on
	var r := Rect2i(0, 0, 640, 400) if on else VIEW
	_frame.position = r.position
	_frame.size = r.size
	view.view_size(r.size / 16, Vector2i(18, 16) if on else Vector2i(8, 15))      # he stands at the same place of the screen
	look.view_size(r.size)
	_show_panel()

func _process(delta: float) -> void:
	var start := Time.get_ticks_usec()
	_picture(delta)
	work_ms = (Time.get_ticks_usec() - start) / 1000.0

func _picture(delta: float) -> void:
	if _leaving: return
	if _settings != engine.settings_version(): _apply_settings()
	if not running or _away: return
	if _menu.visible != engine.menu_open() or _book.visible != engine.map_open(): _show_menu()
	if _book.visible:
		var page := engine.map_image(delta)
		if page: _book.texture = _new(_book.texture, page)
		return
	if _menu.visible:                          # the game stands still
		var picture := engine.menu_image()
		if picture: _menu.texture = _new(_menu.texture, picture)
		return
	var pace := RATE
	var queued := 0.0
	if _sound.playing and not fast:
		var to := _sound.get_stream_playback() as AudioStreamGeneratorPlayback
		if to != _playback:                    # new: how much it can hold is not what was asked for
			_playback = to
			_room = to.get_frames_available()
		queued = (_room - to.get_frames_available()) / 44100.0
		if queued < 0.005:                     # a short silence rather than many small ones
			var hush := PackedVector2Array()
			hush.resize(int(RESERVE * 44100))
			to.push_buffer(hush)
			refills += 1
		elif queued < RESERVE - 0.02: pace *= 1.03
		elif queued > RESERVE * 2: pace *= 0.97
	_clock = minf(_clock + delta * pace, 4.0) if not fast else 8.0
	var start_ := Time.get_ticks_usec()
	var n := 0
	while _clock >= 1.0:
		_clock -= 1.0
		run_frame()
		n += 1
	engine_ms = (Time.get_ticks_usec() - start_) / 1000.0
	if n: show_all()
	_show_movie(delta)
	if engine.ended():
		if engine.why_ended(): OS.alert("The game had to stop: %s.\nYour saves are safe. Please send this line on, so it can be mended." % engine.why_ended(), "Brandish 3")
		leave()
		return
	if engine.wants_files(): files_wanted.emit()
	_show_view()
	if not _frame.visible: return
	view.show_time(delta)
	look.show_time(delta)

## The sound ends first: what still plays when the program closes would be left over.
func leave() -> void:
	if _leaving: return
	_leaving = true
	_playback = null
	_sound.stop()
	_sound.stream = null
	await get_tree().create_timer(0.1, true, false, true).timeout
	get_tree().quit()

func _show_view() -> void:
	var seen := engine.view_seen()
	if seen == _frame.visible: return
	_frame.visible = seen
	if not seen: view.stop_turning()
	look.rest(not seen)

## The films show most scenes in a small frame in the middle of the screen: those are enlarged until they fill it.
func _show_movie(delta: float) -> void:
	var reach := engine.movie_reach() if engine.setting("movies") == 1 else -Vector3i.ONE
	var most := MOVIE_WORDS if reach.z == 2 else MOVIE
	if reach.x < 0:
		if _movie == 1.0 and _since_dark > 1.0: return
		_movie = 1.0
		_since_dark = 9.0
		_show_panel()
	elif reach.x == 0:                         # dark: the next scene starts anew
		_movie = most
		_since_dark = 0.0
		_flash = 4.0 if reach.y else 0.0
	else:
		_since_dark += delta
		var fits := clampf(minf(320.0 / reach.x, 200.0 / reach.y), 1.0, most)
		_flash -= delta
		if fits > _movie and _flash > 0.0: _movie = minf(fits, _movie + delta * 3.0)        # what is left of a flash fades away around the next picture
		if fits < _movie: _movie = fits if _since_dark < 0.5 else maxf(fits, _movie - delta * 3.0)
	_windows.material = _movie_dots if _movie > 1.0 else null
	_windows.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR if _movie > 1.0 else CanvasItem.TEXTURE_FILTER_PARENT_NODE
	_windows.scale = Vector2.ONE * _movie
	if _movie > 1.0 or reach.x >= 0: _windows.position = Vector2(320, 200) * (1.0 - _movie)

func _show_menu() -> void:
	_menu.visible = engine.menu_open()
	_book.visible = engine.map_open()
	var waits := _menu.visible or _book.visible
	_pointer.visible = not waits and _hidden < 4
	_sound.stream_paused = waits or _away
	look.rest(waits or not _frame.visible)     # nothing moves behind them
	if waits: let_go()

## One picture's time of the game.
func run_frame() -> void:
	_at = engine.pad_frame(_at, _still < 40)
	engine.mouse(_at, _left and not engine.hidden_panel(_at), _right)
	engine.bag_pointer(_at)
	engine.frame()
	engine.pour_sound(_sound.get_stream_playback() if _sound.playing and not fast else null)
	frames += 1
	view.look()
	var step := engine.peek(0x82C0)            # the game counts its steps; a screen of its own lets the counter stand still
	_still = 0 if step != _step else _still + 1
	_step = step

func show_all() -> void:
	var now := _in_dungeon()
	if _playing != now:
		_playing = now
		_show_panel()                          # first of all, as the picture of the windows follows from it
	var versions := engine.versions()
	_new_windows(versions[3])
	if versions[4] != _seen[4]: _pointer.texture = _new(_pointer.texture, engine.pointer_image())
	_seen = versions
	_hidden = 0 if engine.pointer_shown() else _hidden + 1
	_pointer.visible = _hidden < 4
	_pointer.position = Vector2i(_at)
	var closed := engine.curtain() if wide and _playing else null
	if _curtain.visible != (closed != null):
		_curtain.visible = closed != null
		for part in _hud: part.z_index = int(_curtain.visible)              # above the dark; windows are above it otherwise
	if closed: _curtain.texture = _new(_curtain.texture, closed)
	var talks := wide and engine.speaker() == 1 and engine.setting("talks") == 1
	_windows.visible = not talks
	if talks: _talk.show_picture(_windows.texture)
	else: _talk.visible = false
	var asked := engine.popup() if wide and _playing or talks else Rect2i()
	_popup.visible = asked.size.x > 0
	if _popup.visible:
		_popup.texture = _windows.texture
		_popup.region_rect = asked
		_popup.position = asked.position
	if _hud[0].visible: _show_hud()
	var bag := engine.bag_look()
	for i in 4:
		_bag[i].visible = bag[i] >= 0
		if not _bag[i].visible: continue
		_bag[i].position = engine.bag_place(i)
		if bag[i] == _bag_seen[i]: continue
		_bag_seen[i] = bag[i]
		_bag[i].texture = _new(_bag[i].texture, engine.bag_image(i))
	var harms := engine.harms()
	if engine.setting("harm") == 1: for i in range(0, harms.size(), 5): view.show_harm(harms[i], Vector2(harms[i + 1], harms[i + 2]), harms[i + 3], harms[i + 4] == 1)
	var signs := engine.whole_map_look()
	_signs.visible = signs >= 0
	if signs >= 0 and signs != _signs_seen:
		_signs_seen = signs
		_signs.texture = _new(_signs.texture, engine.hud_image(6))
		_signs.position = engine.hud_place(6)

func _new_windows(version: int) -> void:
	if version == _seen[3]: return
	_seen[3] = version
	_turn = (_turn + 1) % _turns.size()        # three in turn: nobody has to wait until the last picture has been drawn with one
	_turns[_turn] = _new(_turns[_turn], engine.windows_image())
	_windows.texture = _turns[_turn]
func _new(t: Texture2D, image: Image) -> ImageTexture:
	if t == null: return ImageTexture.create_from_image(image)
	if Vector2i(t.get_size()) != image.get_size(): (t as ImageTexture).set_image(image)
	else: (t as ImageTexture).update(image)
	return t
## The wide view covers the panel while he walks and talks; it comes back for the screens that need it.
func _show_panel() -> void:
	_windows.region_enabled = wide and _playing
	engine.cover_panel(wide and _playing)
	_new_windows(engine.versions()[3])         # the game may be standing still behind the menu
	_windows.region_rect = VIEW
	_windows.position = VIEW.position if wide and _playing else Vector2i.ZERO
	for part in _hud: part.visible = wide and _playing and engine.setting("hud") == 1

## Is he in the dungeon, walking or talking? Not in a film, a shop or a screen that is worked with the panel.
func _in_dungeon() -> bool:
	if engine.panel_needed() or engine.speaker() == 1: return false
	if engine.speaker() == 2 and engine.setting("talks") == 1: return true      # the view opens again behind the curtain
	return _still < 20 or engine.view_seen() and engine.movie_reach().x < 0

func _show_hud() -> void:
	engine.hud_turn(view.looks())
	var now := engine.hud_look()
	for i in _hud.size():
		if now[i] == _hud_seen[i]: continue
		_hud[i].texture = _new(_hud[i].texture, engine.hud_image(i))
		_hud[i].position = engine.hud_place(i)
	_hud_seen = now

# ---- keys: the codes of the original's keyboard

static var KEYS := _keys()
static func _keys() -> Dictionary:
	var k := {KEY_ESCAPE: 0, KEY_BACKSPACE: 0x0E, KEY_TAB: 0x0F, KEY_ENTER: 0x1C, KEY_KP_ENTER: 0x1C, KEY_SPACE: 0x34, KEY_PAGEUP: 0x37, KEY_PAGEDOWN: 0x36, KEY_INSERT: 0x38, KEY_DELETE: 0x39,
		KEY_UP: 0x3A, KEY_LEFT: 0x3B, KEY_RIGHT: 0x3C, KEY_DOWN: 0x3D, KEY_HOME: 0x3E, KEY_END: 0x3F, KEY_SHIFT: 0x70, KEY_CTRL: 0x74, KEY_ALT: 0x73, KEY_MINUS: 0x0B, KEY_COMMA: 0x30, KEY_PERIOD: 0x31, KEY_SLASH: 0x32}
	var rows := {"1234567890": 0x01, "QWERTYUIOP": 0x10, "ASDFGHJKL": 0x1D, "ZXCVBNM": 0x29}
	for row: String in rows: for i in row.length(): k[row.unicode_at(i)] = rows[row] + i
	for i in 9: k[KEY_F1 + i] = 0x62 + i
	var pad := [0x4E, 0x4A, 0x4B, 0x4C, 0x46, 0x47, 0x48, 0x42, 0x43, 0x44]
	for i in 10: k[KEY_KP_0 + i] = pad[i]
	return k

# MenuKey of the engine
const MENU := {KEY_BACKSPACE: 10, KEY_DELETE: 10, KEY_UP: 11, KEY_KP_8: 11, KEY_DOWN: 12, KEY_KP_2: 12, KEY_LEFT: 13, KEY_KP_4: 13, KEY_RIGHT: 14, KEY_KP_6: 14, KEY_PAGEDOWN: 15, KEY_PAGEUP: 16,
	KEY_ENTER: 17, KEY_KP_ENTER: 17, KEY_SPACE: 17, KEY_ESCAPE: 18, KEY_HOME: 19, KEY_END: 20}
# PadDo of the engine: what a key of the player's choice does
const DO_MAP := 18
const DO_BAG := 19
const DO_QUICK := 20
const DO_HERO := 24
# in the window with the four heroes
const HEROES := {KEY_LEFT: 0, KEY_KP_4: 0, KEY_RIGHT: 1, KEY_KP_6: 1, KEY_ENTER: 2, KEY_KP_ENTER: 2, KEY_SPACE: 2, KEY_ESCAPE: 3, KEY_C: 4, KEY_1: 5, KEY_2: 6, KEY_3: 7, KEY_4: 8}
# BookKey of the engine
const BOOK := {KEY_LEFT: 0, KEY_KP_4: 0, KEY_RIGHT: 1, KEY_KP_6: 1, KEY_UP: 2, KEY_KP_8: 2, KEY_DOWN: 3, KEY_KP_2: 3, KEY_ENTER: 4, KEY_KP_ENTER: 4, KEY_SPACE: 4, KEY_DELETE: 5, KEY_BACKSPACE: 5, KEY_N: 6,
	KEY_TAB: 7, KEY_E: 7, KEY_Q: 8, KEY_A: 0, KEY_D: 1, KEY_W: 2, KEY_S: 3, KEY_PAGEDOWN: 9, KEY_PAGEUP: 10, KEY_C: 11, KEY_ESCAPE: 13}
const PAD := [0, 1, 2, 3, 4, -1, 5, 6, 7, 8, 9, 10, 11, 12, 13]      # Godot's buttons as PadButton of the engine

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey: _key(event)
	elif event is InputEventMouse:
		_at = event.position.clamp(Vector2.ZERO, Vector2(639, 399))
		if event is InputEventMouseMotion: engine.pad_mouse()
		if engine.map_open(): _book_mouse(event)
		elif engine.menu_open(): _menu_mouse(event)
		elif event is InputEventMouseButton:
			if event.pressed and event.button_index in [MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT]:
				engine.bag_pointer(_at)
				if engine.bag_click(event.button_index == MOUSE_BUTTON_RIGHT, event.shift_pressed): return
			if event.pressed and event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]: engine.shelf_wheel(1 if event.button_index == MOUSE_BUTTON_WHEEL_DOWN else -1)
			if event.button_index == MOUSE_BUTTON_LEFT: _left = event.pressed
			if event.button_index == MOUSE_BUTTON_RIGHT: _right = event.pressed
	elif not _focus or not _is_pad(event): return
	elif event is InputEventJoypadButton:
		var button: int = TURNED.get(event.button_index, event.button_index) if _turned else event.button_index
		if button < PAD.size(): engine.pad_button(PAD[button], event.pressed)
	elif event is InputEventJoypadMotion: engine.pad_axis(event.axis, event.axis_value)

## One gamepad at a time: some are there twice, and one would undo what the other says. Another one takes over when this one has been quiet.
func _is_pad(event: InputEvent) -> bool:
	var used: bool = event is InputEventJoypadButton or event is InputEventJoypadMotion and absf(event.axis_value) > 0.6
	var now := Time.get_ticks_msec()
	if event.device != _pad:
		if not used or event is InputEventJoypadButton and not event.pressed or now - _pad_used < 1000: return false
		_drop_pad()
	if used: _pad_used = now
	if _pad != event.device:
		_pad = event.device
		_name_pad()
	return true

## The receiver of the wireless Xbox 360 pads: newer Linux kernels give its cross in the order up, down, left, right, while Godot's table of
## gamepads (4.8) still has left, right, up, down: up becomes left. Asked of the kernel itself, as older ones are right.
const TURNED := {JOY_BUTTON_DPAD_LEFT: JOY_BUTTON_DPAD_UP, JOY_BUTTON_DPAD_RIGHT: JOY_BUTTON_DPAD_DOWN, JOY_BUTTON_DPAD_UP: JOY_BUTTON_DPAD_LEFT, JOY_BUTTON_DPAD_DOWN: JOY_BUTTON_DPAD_RIGHT}
static func cross_turned(vendor: int, product: int) -> bool:
	if OS.get_name() != "Linux" or vendor != 0x045E or product not in [0x02A1, 0x0291, 0x0719]: return false
	var list := FileAccess.open("/proc/bus/input/devices", FileAccess.READ)
	var ours := false
	for i in 2000:                             # lines; such a file has no length
		if not list or list.eof_reached(): break
		var line := list.get_line()
		if line.begins_with("I:"): ours = "Vendor=045e Product=%04x" % product in line
		if not ours or not line.begins_with("B: KEY="): continue
		var words := line.substr(7).strip_edges().split(" ")      # 64 keys each, the last ones first
		if words.size() > 8 and words[words.size() - 9].hex_to_int() >> 32 & 15 == 15: return true          # BTN_DPAD_UP .. RIGHT, 0x220
	return false

## So that its buttons can be called what is written on them.
func _name_pad() -> void:
	var there := Input.get_connected_joypads()
	var one := _pad if _pad in there else there[0] if there else -1
	var about := Input.get_joy_info(one) if one >= 0 else {}
	_turned = cross_turned(int(about.get("vendor_id", 0)), int(about.get("product_id", 0)))
	engine.pad_named(Input.get_joy_name(one) if one >= 0 else "", int(about.get("vendor_id", 0)), int(about.get("product_id", 0)))

## The letters that this keyboard has at the places where ours has others.
func _name_keys() -> void:
	for code: int in range(KEY_A, KEY_Z + 1) + [KEY_QUOTELEFT, KEY_MINUS, KEY_EQUAL, KEY_BRACKETLEFT, KEY_BRACKETRIGHT, KEY_BACKSLASH, KEY_SEMICOLON, KEY_APOSTROPHE, KEY_COMMA, KEY_PERIOD, KEY_SLASH]:
		var label := DisplayServer.keyboard_get_label_from_physical(code as Key)
		if label > 32 and label < 127: engine.name_key(code, String.chr(label))

func _drop_pad() -> void:
	for axis in 6: engine.pad_axis(axis, 0.0)
	engine.pad_let_go()

func _key(event: InputEventKey) -> void:
	var key: Key = event.physical_keycode if event.physical_keycode else event.keycode
	var once := event.pressed and not event.echo
	if engine.wants_key():                     # the page of the menu where the keys get their work
		if once: engine.take_key(key)
		return
	if key == KEY_F10 or (event.alt_pressed and key == KEY_M):
		if not once: return
		if event.shift_pressed: _switch("speed")
		elif engine.menu_open(): engine.shut_menu()
		else:
			_name_keys()
			engine.open_menu()
	elif key == KEY_F11 or (event.alt_pressed and key == KEY_ENTER):
		if once and _couch:
			_couch = false
			get_window().mode = Window.MODE_WINDOWED
		elif once: engine.set_setting("fullscreen", 0 if get_window().mode >= Window.MODE_FULLSCREEN else 1)
	elif engine.map_open() and not event.alt_pressed: _book_key(key, event)
	elif engine.menu_open() and not event.alt_pressed:
		if not event.pressed: return
		if key == KEY_TAB: engine.menu_key(16 if event.shift_pressed else 15, 1)
		elif key >= KEY_0 and key <= KEY_9: engine.menu_key(key - KEY_0, 1)
		elif MENU.has(key): engine.menu_key(MENU[key], 10 if event.shift_pressed else 1)
	elif event.echo: return
	elif once and event.alt_pressed and key == KEY_V: _switch("wide")
	elif once and event.alt_pressed and key == KEY_G: _switch("gliding")
	elif once and event.alt_pressed and key == KEY_E: _switch("english")
	elif once and event.alt_pressed and key == KEY_S: engine.quick_save()
	elif once and event.alt_pressed and key == KEY_L:
		engine.shut_menu()
		engine.shut_map()
		engine.quick_load()
	elif engine.menu_open() or engine.map_open(): return
	elif key == KEY_F12: fast = event.pressed
	elif engine.heroes_open() and event.pressed and HEROES.has(key): engine.heroes_key(HEROES[key])
	elif _own_key(key, event): return
	elif KEYS.has(key): engine.key(KEYS[key], event.pressed)

## A key that the player has given some work. false: the game may have it.
func _own_key(key: Key, event: InputEventKey) -> bool:
	var what := engine.key_does(key)
	if what == 0: return false
	if what == DO_HERO:
		if engine.setting("heroes") != 1: return false
		if event.pressed and not event.alt_pressed: engine.open_heroes()
		return true
	if what >= DO_QUICK: return event.pressed and not event.alt_pressed and engine.quick_slot(what - DO_QUICK, event.shift_pressed)
	var down := event.pressed and not event.alt_pressed
	match what:
		DO_MAP: if down: engine.open_map()
		DO_BAG:
			if not (_playing or engine.bag_open() or engine.page_open()): return false
			if down: engine.open_bag()
		_: engine.act(what, down)
	return true

func _book_key(key: Key, event: InputEventKey) -> void:
	var writes := engine.map_writing()
	if event.pressed and not event.echo and not writes and engine.key_does(key) == DO_MAP: engine.shut_map()
	elif writes and event.unicode >= 32 and event.unicode < 127:
		if event.pressed and not event.echo: engine.map_type(event.unicode)
	elif BOOK.has(key) and not (event.echo and BOOK[key] in [4, 5, 11, 13] and not (writes and key == KEY_BACKSPACE)):
		engine.map_key(8 if key == KEY_TAB and event.shift_pressed else BOOK[key], event.pressed)

func _book_mouse(event: InputEventMouse) -> void:
	if event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP: engine.map_wheel(1)
		if event.button_index == MOUSE_BUTTON_WHEEL_DOWN: engine.map_wheel(-1)
	engine.map_mouse(_at, event.button_mask & MOUSE_BUTTON_MASK_LEFT != 0, event.button_mask & MOUSE_BUTTON_MASK_RIGHT != 0)

func _menu_mouse(event: InputEventMouse) -> void:
	engine.menu_pointer(_at)
	if event is not InputEventMouseButton or not event.pressed: return
	match event.button_index:
		MOUSE_BUTTON_LEFT: engine.menu_click(false)
		MOUSE_BUTTON_RIGHT: engine.menu_click(true)
		MOUSE_BUTTON_WHEEL_UP: engine.menu_wheel(1)
		MOUSE_BUTTON_WHEEL_DOWN: engine.menu_wheel(-1)

func let_go() -> void:
	for code: int in KEYS.values(): engine.key(code, false)
	_left = false
	_right = false
	fast = false
	engine.pad_let_go()
func _notification(what: int) -> void:
	if what == NOTIFICATION_EXIT_TREE and engine: engine.finish()       # what is still to be saved
	if what == NOTIFICATION_APPLICATION_FOCUS_IN:
		_focus = true
		_wait_away(false)
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT:
		_focus = false
		let_go()
		if engine.setting("pause") == 1: _wait_away(true)

func _wait_away(on: bool) -> void:
	if on == _away: return
	_away = on
	_clock = 0.0                               # nothing to catch up with afterwards
	_sound.stream_paused = on or _menu.visible or _book.visible
	Engine.max_fps = 20 if on else 0           # nothing moves
