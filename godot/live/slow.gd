extends RefCounted
## Writes down the seconds in which the game was not fluid, and where the time went: logs/slow.txt in the player's folder, begun anew at each start; the one before stays as slow-before.txt.

const FEW := 50                                # pictures a second
const LONG := 45.0                             # ms for one of them
const MOST := 600                              # lines
var _file: FileAccess
var _lines := 0
var _from := Time.get_ticks_msec()
var _pictures := 0
var _frames := 0
var _own := 0.0
var _most := 0.0
var _engine := 0.0
var _longest := 0.0
var _late := []                                # the slowest pictures: how long, our own work in it
var _last := 0                                 # the clock at the last picture (us): Godot's own step is smoothed

func _init(folder: String) -> void:
	DirAccess.make_dir_recursive_absolute(folder)
	var file := folder.path_join("slow.txt")
	if FileAccess.file_exists(file): DirAccess.rename_absolute(file, folder.path_join("slow-before.txt"))
	_file = FileAccess.open(file, FileAccess.WRITE)
	if _file: _file.store_line("Seconds with fewer than %d pictures, or with one that took longer than %d ms" % [FEW, LONG])

## Before each picture: the game's numbers are still those of the last one.
func picture(game: Game) -> void:
	var clock := Time.get_ticks_usec()
	var ms := (clock - _last) / 1000.0 if _last else 0.0
	_last = clock
	var now := Time.get_ticks_msec()
	_pictures += 1
	_own += game.work_ms
	_most = maxf(_most, game.work_ms)
	_engine += game.engine_ms
	_longest = maxf(_longest, ms)
	if ms > 25.0 and _late.size() < 8: _late.append("%d/%d" % [ms, game.work_ms])
	if now - _from < 1000: return
	var seconds := (now - _from) / 1000.0
	if _file and _lines < MOST and seconds < 3.0 and not game._away and (_pictures / seconds < FEW or _longest > LONG): _write(game, seconds)
	_from = now
	_pictures = 0
	_frames = game.frames
	_own = 0.0
	_most = 0.0
	_engine = 0.0
	_longest = 0.0
	_late = []

func _write(game: Game, seconds: float) -> void:
	var at := game.engine.place()
	var gpu := []
	for port in game.look._ports(): gpu.append("%.1f+%.1f" % [RenderingServer.viewport_get_measured_render_time_gpu(port), RenderingServer.viewport_get_measured_render_time_cpu(port)])
	var window := game.get_window()
	_file.store_line("%s  %d pictures, longest %d ms, late (ms/own work in it) %s | own %.1f most %.1f, engine %.1f, %d game frames | map %d at %d,%d looks %d, %d sprites, menu %s book %s talk %s wide %s | graphics gpu+cpu %s | window %s mode %d, screen %d Hz, sound refills %d, video %d MB%s" % [
		Time.get_time_string_from_system(), _pictures / seconds, _longest, _late, _own / _pictures, _most, _engine / _pictures, game.frames - _frames,
		game.view.map, at.x >> 2, at.y >> 2, at.z, game.view._who.size() / 6, game._menu.visible, game._book.visible, game.engine.speaker(), game.wide,
		gpu, window.size, window.mode, DisplayServer.screen_get_refresh_rate(window.current_screen), game.refills, Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED) / 1048576.0, _machine()])
	_file.flush()
	_lines += 1

func _machine() -> String:                     # how fast it runs just now, where it tells
	if OS.get_name() != "Linux": return ""
	var said := ""
	for path: String in ["/proc/loadavg", "/sys/class/drm/card0/gt_act_freq_mhz", "/sys/class/drm/card1/gt_act_freq_mhz", "/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq"]:
		if FileAccess.file_exists(path):
			var f := FileAccess.open(path, FileAccess.READ)
			if f: said += " " + f.get_line()
	return " | machine" + said
