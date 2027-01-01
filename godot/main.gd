extends Node
## Start: find the player's disks, or ask for them; then the game runs.
## Behind `--`:  --disks=FOLDER  --texts=FILE  --work=FOLDER  --play=FILE (tests)
##   --wide  --steps (no gliding): as if chosen in the menu  --prepare: only take the game's files out of a copy (import/prepare.gd)

const Slow := preload("res://live/slow.gd")
const Screen := preload("res://live/screen.gd")
const Prepare := preload("res://import/prepare.gd")
var game: Game
var _slow: Slow
var screen: Screen
var options := {}
var _text: Label
var _fps: Label
var _worst := 0.0
var _own := 0.0
var _count := 0
var _most := 0.0
var _since := 0.0
var _adding := false
var _more: FileDialog
var _note: Label
var _note_until := 0

func _ready() -> void:
	get_tree().auto_accept_quit = false
	for a in OS.get_cmdline_user_args():
		var p := a.trim_prefix("--").split("=", true, 1)
		options[p[0]] = p[1] if p.size() > 1 else ""
	if options.has("prepare"):
		get_tree().quit(Prepare.run(options, _work()))
		return
	_text = _label(Vector2(40, 60), 14)
	_fps = _label(Vector2(4, 382), 10)
	_fps.visible = false
	_note = _label(Vector2(40, 340), 12)
	_note.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_note.add_theme_constant_override("outline_size", 6)
	_note.add_theme_color_override("font_outline_color", Color.BLACK)
	_note.visible = false
	PlayerFiles.from_before(_work())
	if options.has("disks"): PlayerFiles.add_folder(options.disks, _work())
	if options.has("texts"): PlayerFiles.add([options.texts], _work())
	if PlayerFiles.ready(_work()): start()
	else: _ask()

func _notification(what: int) -> void:
	if what != NOTIFICATION_WM_CLOSE_REQUEST: return
	if game and game.is_inside_tree(): game.leave()
	else: get_tree().quit()

func _work() -> String: return options.get("work", PlayerFiles.FOLDER)
func _label(at: Vector2, size: int) -> Label:
	var l := Label.new()
	l.position = at
	l.size = Vector2(560, 0)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_font_size_override("font_size", size)
	l.z_index = 20
	add_child(l)
	return l

const NO_CLEAN := "Brandish 3\n\nThe game is there, but your disk 0 has been played on. New games (also randomized ones and the dungeon) begin from a copy on which nobody has played.\n\nChoose one now and you will never be asked for your files again: the master disk (8), another disk 0, a zip with them, or the CD. Your saved games stay as they are."
func _ask() -> void:
	_text.text = "Brandish 3\n\nThis program contains nothing of the original game. Choose your own copy: the disk images (.d88), the CD version (.chd, .cue with its .bin, or .iso), a zip with them, or the folder they are in. You can also drop them here. For English, add the fan translation by CODEC BABEL (its .zip or .bps, from romhacking.net). The game files are taken out of it once; after that it is not needed any more."
	if PlayerFiles.missing(_work()).is_empty(): _text.text = NO_CLEAN
	else: _text.text += "\n\nStill missing: %s" % _missing()
	var row := HBoxContainer.new()
	row.position = Vector2(40, 290)
	row.add_theme_constant_override("separation", 12)
	add_child(row)
	var dialog := _picker()
	for way: Array in [["Choose a folder", FileDialog.FILE_MODE_OPEN_DIR], ["Choose files", FileDialog.FILE_MODE_OPEN_FILES]]:
		var b := Button.new()
		b.text = way[0]
		b.pressed.connect(func() -> void:
			dialog.file_mode = way[1]
			dialog.popup_centered(Vector2i(600, 340)))
		row.add_child(b)
	var without := Button.new()                # only when nothing else is missing
	without.text = "Play without new games"
	without.visible = PlayerFiles.missing(_work()).is_empty()
	row.add_child(without)
	(row.get_child(0) as Button).grab_focus()
	var done := func() -> void:
		row.queue_free()
		dialog.queue_free()
		start()
	without.pressed.connect(func() -> void:
		if _adding: return
		PlayerFiles.go_without(_work())
		done.call())
	var asked := [without.visible]
	var take := func(paths: PackedStringArray) -> void:
		if _adding or not row.visible: return
		row.visible = false
		_text.text = "Brandish 3\n\nReading your files. This can take a moment."
		var wrong := await _add(paths)
		if PlayerFiles.ready(_work()):
			done.call()
			return
		row.visible = true
		(row.get_child(0) as Button).grab_focus()
		without.visible = PlayerFiles.missing(_work()).is_empty()
		if without.visible: _text.text = NO_CLEAN if not asked[0] else "There is no copy in there on which nobody has played.\n\n" + NO_CLEAN.get_slice("\n\n", 2)
		else: _text.text = "%s\n\nStill missing: %s" % [wrong if wrong else "Not all of them yet.", _missing()]
		asked[0] = without.visible
	dialog.files_selected.connect(take)
	dialog.dir_selected.connect(func(dir: String) -> void: take.call(PackedStringArray([dir])))
	get_window().files_dropped.connect(take)

func _missing() -> String:
	var rest := PlayerFiles.missing(_work())
	return "all disks, or the CD" if rest.size() == 8 else ", ".join(rest)

## In a thread: a CD in a zip takes some seconds.
func _add(paths: PackedStringArray) -> String:
	_adding = true
	var thread := Thread.new()
	thread.start(PlayerFiles.add.bind(paths, _work()))
	while thread.is_alive(): await get_tree().process_frame
	_adding = false
	return thread.wait_to_finish()

func _picker() -> FileDialog:
	var own := not (Brandish3Engine.real_windows() or options.has("native"))      # Windows' own picker can bring the program down under Wine
	get_window().gui_embed_subwindows = own
	var dialog := FileDialog.new()
	dialog.access = FileDialog.ACCESS_FILESYSTEM
	dialog.use_native_dialog = not own
	dialog.filters = ["*.d88,*.D88,*.chd,*.CHD,*.cue,*.CUE,*.bin,*.BIN,*.iso,*.ISO,*.img,*.IMG,*.zip,*.ZIP,*.bps,*.BPS,*.tsv;Disks, CD, zip and English patch"]
	dialog.theme = Theme.new()
	dialog.theme.default_font_size = 10
	dialog.current_dir = OS.get_system_dir(OS.SYSTEM_DIR_DOWNLOADS)
	add_child(dialog)
	if own: _double_clicks(dialog)
	return dialog

## The game runs already: the CD's music or texts come later. The game stands still while the player looks for them.
func _ask_more() -> void:
	if _more or _adding: return
	_more = _picker()
	_more.file_mode = FileDialog.FILE_MODE_OPEN_FILES
	game.process_mode = Node.PROCESS_MODE_DISABLED
	screen.hold(true)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_more.files_selected.connect(func(paths: PackedStringArray) -> void:
		_go_on()
		_add_more(paths))
	_more.canceled.connect(_go_on)
	_more.popup_centered(Vector2i(600, 340))
func _go_on() -> void:
	if not _more: return
	_more.queue_free()
	_more = null
	game.process_mode = Node.PROCESS_MODE_INHERIT
	screen.hold(false)
	Input.mouse_mode = Input.MOUSE_MODE_HIDDEN
func _add_more(paths: PackedStringArray) -> void:
	if _adding: return
	var work := ProjectSettings.globalize_path(_work())
	var had := [PlayerFiles.has_cd_music(_work()), FileAccess.get_modified_time(_work().path_join(PlayerFiles.TEXTS)), Brandish3Engine.has_untouched(work)]
	_say("Reading your files ...", 60)
	var wrong := await _add(paths)
	game.engine.files_added()
	if not had[0] and PlayerFiles.has_cd_music(_work()): _say("The CD's music is there: menu, Display, CD music.", 6)
	elif FileAccess.get_modified_time(_work().path_join(PlayerFiles.TEXTS)) != had[1]: _say("The texts are used from the next start on.", 6)
	elif not had[2] and Brandish3Engine.has_untouched(work): _say("The files of an untouched disk: now you can begin new games. Menu, New game.", 6)
	else: _say(wrong if wrong else "Nothing new for the game in there.", 6)
func _say(what: String, seconds: float) -> void:
	_note.text = what
	_note.visible = true
	_note_until = Time.get_ticks_msec() + int(seconds * 1000)

## Not every system says that two quick clicks are a double click: then the folder is opened here.
func _double_clicks(dialog: FileDialog) -> void:
	for list: ItemList in dialog.find_children("*", "ItemList", true, false):
		var last := [-1, -1000]                # the entry clicked last, and when (ms)
		list.item_clicked.connect(func(i: int, _at: Vector2, button: int) -> void:
			var now := Time.get_ticks_msec()
			var twice: bool = button == MOUSE_BUTTON_LEFT and last[0] == i and now - last[1] < 500
			last[0] = -1 if twice else i
			last[1] = now
			if not twice: return
			var dir := dialog.current_dir
			await get_tree().process_frame     # when the system did say so, it is open by now
			if is_instance_valid(dialog) and dialog.visible and dialog.current_dir == dir and i < list.item_count: list.item_activated.emit(i))

func start() -> void:
	game = Game.new()
	var wrong := game.start(_work(), ProjectSettings.globalize_path("user://music"))
	if wrong:
		_text.text = "The game cannot start: %s" % wrong
		push_error(wrong)
		return
	_text.visible = false
	add_child(game)
	_slow = Slow.new(_work().get_base_dir().path_join("logs"))
	screen = Screen.new(game)
	add_child(screen)
	game.settings_changed.connect(screen.change)
	game.settings_changed.connect(_show_speed)
	game.files_wanted.connect(_ask_more)
	for c in get_window().files_dropped.get_connections(): get_window().files_dropped.disconnect(c.callable)
	get_window().files_dropped.connect(_add_more)
	_show_speed()
	if options.has("steps"): game.engine.set_setting("gliding", 0)
	if options.has("wide"): game.engine.set_setting("wide", 1)
	Input.mouse_mode = Input.MOUSE_MODE_HIDDEN
	if options.has("play"): add_child((load("res://test/live.gd") as GDScript).new(self, options.play))

func _process(delta: float) -> void:
	if options.has("prepare"): return
	if game:
		var note: String = game.engine.take_note()
		if note: _say(note.trim_prefix("!"), 12 if note.begins_with("!") else 2.5)
	_note.position.y = 298 if game and game.engine.menu_open() else 340     # not over the menu's help
	if _note.visible and Time.get_ticks_msec() > _note_until: _note.visible = false
	_fps.modulate.a = 0.0 if game and game.engine.map_open() else 1.0     # its last line of help is there
	if _slow: _slow.picture(game)
	if not _fps.visible: return
	_worst = maxf(_worst, delta * 1000)
	_own += game.work_ms
	_most = maxf(_most, game.work_ms)
	_count += 1
	_since += delta
	if _since < 1.0: return
	_fps.text = "%d pictures a second, longest wait %.1f ms. Work: game %.1f (most %.1f), graphics %.1f ms" % [Engine.get_frames_per_second(), _worst, _own / _count, _most, game.look.graphics_ms()]
	_worst = 0.0
	_most = 0.0
	_own = 0.0
	_count = 0
	_since = 0.0

func _show_speed() -> void:
	_fps.visible = game.engine.setting("speed") == 1
	game.look.measure(_fps.visible)

func _unhandled_key_input(event: InputEvent) -> void:      # the running game has its own keys
	if game and game.is_inside_tree() or not event.pressed or event.echo or event.keycode != KEY_F11: return
	get_window().mode = Window.MODE_WINDOWED if get_window().mode == Window.MODE_FULLSCREEN else Window.MODE_FULLSCREEN
