class_name Look
extends ColorRect
## The enhanced look of the dungeon. Each part can be switched on alone; with none of them this draws nothing and costs nothing.

enum Smooth { OFF, EDGES, PAINTED }
const WEATHER := {1: &"rain", 12: &"mist", 31: &"snow", 33: &"snow"}      # what the game's drifting pictures are on these maps

# The pages: each is drawn from the ones before it, and only when it is needed and what it shows has changed.
enum { PICTURE, MASK, CLEAN, SOFT, EDGES, PAINTED, PAGES }
const SHADERS := {CLEAN: preload("res://live/look_clean.gdshader"), SOFT: preload("res://live/look_soft.gdshader"), EDGES: preload("res://live/look_edges.gdshader"), PAINTED: preload("res://live/look_painted.gdshader")}
var smooth := Smooth.OFF
var lamp := false
var shadows := false
var weather := false
var active: bool:
	get: return smooth != Smooth.OFF or lamp or shadows or weather
var _view: DungeonView
var _pages: Array[SubViewport] = []            # the picture, what is what in it, without chequers, soft things; at the window's resolution: smooth edges, painted
var _old := FRESH                              # for how many pictures the pages are still to be drawn anew, whatever happens
const FRESH := 3                               # new and resized pages are not right at once: they are drawn from each other
var _resting := false
var _drawn := 0                                # how many of the last pictures needed the pages anew
var _shown := 0
var _around := Color.WHITE
var _glow := Color.WHITE
var _map := -1
var _bright := 0.0
var _looks := 0                                # how often the map's brightness is still to be measured: it may be fading in
var _clock := 0.0
var _measured := false
var _stage: SubViewport                        # where the game is drawn while the window shows a picture of it, see screen.gd
var _steps := 0                                # the size of it

func _init(view: DungeonView) -> void:
	_view = view
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	material = ShaderMaterial.new()
	(material as ShaderMaterial).shader = preload("res://live/look.gdshader")
	visible = false

## To be called when one of the switches has changed.
func change() -> void:
	if active and _pages.is_empty(): _begin()
	elif not active and not _pages.is_empty(): _end()
	if not active: return
	material.set_shader_parameter(&"smoothing", float(smooth))
	material.set_shader_parameter(&"light", float(lamp))
	material.set_shader_parameter(&"shadows", float(shadows))
	(_pages[CLEAN].get_child(0) as ColorRect).material.set_shader_parameter(&"smoothing", float(smooth))
	(_pages[CLEAN].get_child(0) as ColorRect).material.set_shader_parameter(&"lamp", lamp)
	for i: int in [CLEAN, EDGES, PAINTED]: _pages[i].transparent_bg = lamp          # alpha tells where it is dark; without it the colours are finer
	_map = -1
	_old = FRESH

func _begin() -> void:
	for i in PAGES:
		var page := SubViewport.new()
		page.disable_3d = true
		page.transparent_bg = i == SOFT
		page.size = size * (_sharp() if i >= EDGES else 1)
		page.render_target_update_mode = SubViewport.UPDATE_DISABLED
		add_child(page)
		_pages.append(page)
		if i < CLEAN: continue
		var r := ColorRect.new()
		r.set_anchors_preset(Control.PRESET_FULL_RECT)
		r.material = ShaderMaterial.new()
		(r.material as ShaderMaterial).shader = SHADERS[i]
		page.add_child(r)
		_inputs(r.material)
	_inputs(material)
	material.set_shader_parameter(&"clean", _pages[CLEAN].get_texture())
	material.set_shader_parameter(&"soft", _pages[SOFT].get_texture())
	material.set_shader_parameter(&"edges", _pages[EDGES].get_texture())
	material.set_shader_parameter(&"painted", _pages[PAINTED].get_texture())
	(_pages[PAINTED].get_child(0) as ColorRect).material.set_shader_parameter(&"edges", _pages[EDGES].get_texture())
	(_pages[PAINTED].get_child(0) as ColorRect).material.set_shader_parameter(&"dots", size)
	(_pages[EDGES].get_child(0) as ColorRect).material.set_shader_parameter(&"clean", _pages[CLEAN].get_texture())
	_view.reparent(_pages[PICTURE], false)
	_view.mask_into(_pages[MASK])
	visible = true
func _inputs(m: ShaderMaterial) -> void:
	m.set_shader_parameter(&"picture", _pages[PICTURE].get_texture())
	m.set_shader_parameter(&"mask", _pages[MASK].get_texture())
func _end() -> void:
	_view.mask_into(null)
	_view.dry(false)
	_view.reparent(get_parent(), false)
	for page in _pages: page.queue_free()
	_pages.clear()
	visible = false

## While nothing of the dungeon is to be seen, nothing is drawn.
func rest(on: bool) -> void:
	if on != _resting: _old = FRESH
	_resting = on
	measure(_measured)

## What the graphics chip needs for one picture; measured only while the speed is shown.
func measure(on: bool) -> void:
	_measured = on
	for p in _ports(): RenderingServer.viewport_set_measure_render_time(p, on)
## On the average: the pages are not drawn for every picture.
func graphics_ms() -> float:
	var sum := 0.0
	for i in _pages.size(): if _needed(i): sum += RenderingServer.viewport_get_measured_render_time_gpu(_pages[i].get_viewport_rid())
	sum *= float(_drawn) / maxi(_shown, 1)
	_drawn = 0
	_shown = 0
	if _stage: sum += RenderingServer.viewport_get_measured_render_time_gpu(_stage.get_viewport_rid())
	return sum + RenderingServer.viewport_get_measured_render_time_gpu(get_viewport().get_viewport_rid())
func _needed(page: int) -> bool:
	match page:
		MASK, SOFT: return lamp or shadows or weather
		CLEAN: return smooth != Smooth.OFF or lamp
		EDGES: return smooth != Smooth.OFF
		PAINTED: return smooth == Smooth.PAINTED
	return true
func _ports() -> Array[RID]:
	var all: Array[RID] = [get_viewport().get_viewport_rid()]
	for page in _pages: all.append(page.get_viewport_rid())
	if _stage: all.append(_stage.get_viewport_rid())
	return all

func on_stage(stage: SubViewport, steps: int) -> void:
	_stage = stage
	_steps = steps if stage else 0
	_sizes()
	measure(_measured)

func view_size(dots: Vector2i) -> void:
	size = dots
	_sizes()

## How many of the window's dots one of the game's has.
func _sharp() -> int: return _steps if _steps else clampi(roundi(get_viewport().get_final_transform().get_scale().x), 1, 6) if is_inside_tree() else 1
func _sizes() -> void:
	for i in _pages.size():
		var now := Vector2i(size) * (_sharp() if i >= EDGES else 1)
		if _pages[i].size == now: continue
		_pages[i].size = now
		_old = FRESH
	if _pages: (_pages[PAINTED].get_child(0) as ColorRect).material.set_shader_parameter(&"dots", size)

func show_time(delta: float) -> void:
	if not active: return
	if _pages[EDGES].size.x != int(size.x) * _sharp(): _sizes()
	_clock = fmod(_clock + delta, 600.0)
	if _view.map != _map:
		_map = _view.map
		_bright = 0.0
		_looks = 4
	if _looks and Engine.get_process_frames() % 20 == 0:
		_looks -= 1
		_bright = maxf(_bright, _view.engine.brightness())
	# Lit places keep their light and the lamp hardly shows; what is drawn dark already is not darkened much more.
	var day := smoothstep(0.22, 0.6, _bright)
	var night := smoothstep(0.2, 0.08, _bright)
	_around = _around.lerp(Color(0.42, 0.45, 0.58).lerp(Color(0.97, 0.96, 0.95), day).lerp(Color(0.84, 0.86, 0.95), night), minf(delta * 4.0, 1.0))
	_glow = _glow.lerp(Color(1.25, 0.95, 0.6) * (1.0 - 0.8 * day), minf(delta * 4.0, 1.0))
	var falls: StringName = WEATHER.get(_map, &"") if weather else &""
	_view.dry(falls != &"")
	var soft: ShaderMaterial = (_pages[SOFT].get_child(0) as ColorRect).material
	soft.set_shader_parameter(&"shadows", shadows)
	soft.set_shader_parameter(&"falls", falls != &"")
	for w: StringName in [&"rain", &"snow", &"mist"]: material.set_shader_parameter(w, float(w == falls and _view.weather))
	material.set_shader_parameter(&"around", _around)
	material.set_shader_parameter(&"lamp", _glow)
	material.set_shader_parameter(&"clock", _clock)
	material.set_shader_parameter(&"moved", _view.camera)
	material.set_shader_parameter(&"hero", _view.hero_at)
	soft.set_shader_parameter(&"hero", _view.hero_at)
	_shown += 1
	if _resting or not (_old or _view.changed): return
	_old = maxi(_old - 1, 0)
	_view.changed = false
	_drawn += 1
	for i in PAGES: if _needed(i): _pages[i].render_target_update_mode = SubViewport.UPDATE_ONCE
