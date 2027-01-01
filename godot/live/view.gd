class_name DungeonView
extends Node2D
## The dungeon as the engine has it after its last step. What moves glides there from where it was a step before.

const TILE := 16
const STEP := 6 / 56.4229                      # seconds from one step of the game to the next
const TURN := 0.2                              # seconds for a quarter turn, if it is to be seen
const LAST := 124                              # the last place on the map for somebody four steps wide

var engine: Brandish3Engine
var smooth := true
var turning := true
var map := -1
var weather := false
var changed := true                            # it looks different from when somebody last set this to false
var hero_at := Vector2.ZERO                    # his middle in the view, in dots
var camera := Vector2.ZERO
var _steps := Vector2i(20, 20)
var _hero_at := Vector2i(8, 15)
var _under: ColorRect
var _people: Node2D
var _over: ColorRect
var _textures := {}
var _colours := PackedVector3Array()
var _versions := PackedInt32Array([-1, -1, -1, -1, -1, -1])
var _place := Vector2i.ZERO                    # steps, four to a square
var _before := Vector2i.ZERO
var _facing := 0
var _map := -1
var _who: PackedInt32Array                     # six numbers each: who, picture, x, y, mode, lifted
var _from: PackedVector2Array                  # where they were
var _time := 0.0
var _moves := false                            # somebody is under way from one step to the next
var _part := 1.0                               # and how far that is shown
var _length := STEP                            # of the present step: the walking speed can be raised
var _frames := 0                               # since the last step
var _camera := Vector2i.ZERO
var _turned := 0.0                             # quarters that the picture is still behind the hero, right is positive
var _shown_turned := false
var _turn_from := 0.0
var _turn_time := 0.0

func _init(e: Brandish3Engine) -> void: engine = e

func _ready() -> void:
	_under = _land(false)
	_people = Node2D.new()
	_people.material = _material(preload("res://live/people.gdshader"))
	_people.draw.connect(func() -> void: _draw_people(_people))
	add_child(_people)
	_over = _land(true)
	_numbers = Node2D.new()
	_numbers.draw.connect(_draw_numbers)
	add_child(_numbers)
	view_size(_steps, _hero_at)

func _material(shader: Shader) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = shader
	return m
func _land(above: bool) -> ColorRect:
	var r := ColorRect.new()
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	r.material = _material(preload("res://live/land.gdshader"))
	r.material.set_shader_parameter("above", above)
	add_child(r)
	return r
func _tell(what: StringName, value: Variant) -> void:
	for r: ColorRect in [_under, _over] + _mask_land: r.material.set_shader_parameter(what, value)

## The same picture once more under another node, which only tells what is what. Null: no longer.
var _mask_land: Array[ColorRect] = []
var _mask_people: Node2D
func mask_into(to: Node) -> void:
	for r in _mask_land: r.queue_free()
	_mask_land.clear()
	if _mask_people: _mask_people.queue_free()
	_mask_people = null
	if to:
		for above: bool in [false, true]:
			var r := _land(above)
			r.reparent(to, false)
			for p: StringName in [&"masking", &"plain", &"dry"]: r.material.set_shader_parameter(p, true)
			_mask_land.append(r)
			if not above:
				_mask_people = Node2D.new()
				_mask_people.material = _material(preload("res://live/people.gdshader"))
				_mask_people.material.set_shader_parameter(&"masking", true)
				_mask_people.draw.connect(func() -> void: _draw_people(_mask_people))
				to.add_child(_mask_people)
	refresh()
## Everything is told to the shaders once more.
func refresh() -> void:
	changed = true
	for t: StringName in _textures: _tell(t, _textures[t])
	_tell(&"palette", engine.palette())
	_tell(&"border", _border)
	_tell(&"raining", weather)
	_tell(&"facing", _facing)
	view_size(_steps, _hero_at)
	_camera = Vector2i(99999, 0)
	show_time(0.0)                             # the game may be standing still
## Leaves the game's own weather out.
func dry(on: bool) -> void: for r: ColorRect in [_under, _over]: r.material.set_shader_parameter(&"dry", on)
var _border := 0

# ---- what blows have done: numbers that rise from who was hit
const RISES := 0.9                             # seconds
var _numbers: Node2D
var _harms: Array[Dictionary] = []
var _digits := {}                              # number and whose it is: its picture
func show_harm(who: int, at: Vector2, much: int, hero: bool) -> void:
	for i in _from.size(): if _who[i * 6] == who: at = Vector2(_who[i * 6 + 2], _who[i * 6 + 3])
	var key := much * 2 + int(hero)
	if _digits.size() > 200: _digits.clear()
	if not _digits.has(key): _digits[key] = ImageTexture.create_from_image(engine.number_image(much, hero))
	if _harms.size() > 30: _harms.pop_front()
	_harms.append({at = at, age = 0.0, map = _map, picture = _digits[key], aside = (_harms.size() % 3 - 1) * 10.0})
func _draw_numbers() -> void:
	for h in _harms:
		var at := turned(h.at, _facing) * TILE - Vector2(_camera) + Vector2(32, 32)
		if _turned: at = _pivot() + (at - _pivot()).rotated(_turned * PI / 2)
		var part: float = h.age / RISES
		at += Vector2(h.aside - h.picture.get_width() / 2.0, -28.0 - 26.0 * part * (2.0 - part))
		_numbers.draw_texture(h.picture, at.round(), Color(1, 1, 1, clampf((1.0 - part) * 3.0, 0.0, 1.0)))

## steps: how much of the dungeon is seen; hero_at: where in it he stands.
func view_size(steps: Vector2i, hero_at_: Vector2i) -> void:
	_steps = steps
	_hero_at = hero_at_
	hero_at = Vector2(hero_at_ * TILE) + Vector2(32, 20)
	for r: ColorRect in [_under, _over] + _mask_land: r.size = steps * TILE
	_tell(&"size", Vector2(steps * TILE))
	if _map >= 0: _see()

func _picture(what: StringName, image: Image) -> void:
	var t: ImageTexture = _textures.get(what)
	if t and t.get_size() == Vector2(image.get_size()): t.update(image)
	else:
		t = ImageTexture.create_from_image(image)
		_textures[what] = t
		_tell(what, t)

static func turned(at: Vector2, facing: int) -> Vector2:
	match facing:
		1: return Vector2(at.y, LAST - at.x)
		2: return Vector2(LAST - at.x, LAST - at.y)
		3: return Vector2(LAST - at.y, at.x)
	return at

## To be called when the engine has run.
func look() -> void:
	_frames += 1
	var versions := engine.versions()
	if versions[2] != _versions[2]:
		var colours := engine.palette()
		var blinks := _colours.size() == 16 and colours.slice(0, 15) == _colours.slice(0, 15)
		if colours != _colours and not (blinks and not engine.last_colour_seen()):
			changed = true
		if colours != _colours:                # they are often written anew without a change
			_colours = colours
			_tell(&"palette", colours)
			(_people.material as ShaderMaterial).set_shader_parameter(&"palette", colours)
	if not engine.new_view():
		_versions[2] = versions[2]
		return
	if versions[0] != _versions[0]:
		_picture(&"land", engine.land_image())
		_picture(&"dark", engine.dark_image())
	if versions[1] != _versions[1]: _picture(&"people", engine.sprite_image())
	if versions[5] != _versions[5]: _picture(&"weather", engine.weather_image())
	changed = true
	_versions = versions
	var facts := engine.facts()
	var at := engine.place()
	var was := {}
	for i in range(0, _who.size(), 6): if _who[i]: was[_who[i]] = Vector2i(_who[i + 2], _who[i + 3])
	_before = _place
	_place = Vector2i(at.x, at.y)
	var same := facts[0] == _map
	if not same or not _near(_before, _place, 2): _before = _place
	_map = facts[0]
	var turn := posmod(at.z - _facing + 1, 4) - 1
	_facing = at.z
	if same and turning and absi(turn) == 1:
		_turn_from = clampf(_turned + turn, -1.5, 1.5)
		_turned = _turn_from
		_turn_time = 0.0
	elif turn or not same: stop_turning()
	_who = engine.sprites()
	_from.resize(_who.size() / 6)
	_moves = _before != _place
	for i in _from.size():
		var to := Vector2i(_who[i * 6 + 2], _who[i * 6 + 3])
		var from: Vector2i = was.get(_who[i * 6], to)
		_from[i] = Vector2(from if _near(from, to, 4) else to)
		_moves = _moves or _from[i] != Vector2(to)
	_picture(&"ground", engine.ground_image())
	map = _map
	weather = facts[3] != 0
	_border = facts[2]
	_tell(&"border", _border)
	_tell(&"raining", weather)
	_tell(&"facing", _facing)
	_time = 0.0
	_length = minf(_frames / Game.RATE, STEP)
	_frames = 0
	_see()

static func _near(a: Vector2i, b: Vector2i, most: int) -> bool: return absi(a.x - b.x) <= most and absi(a.y - b.y) <= most

func _see() -> void:
	changed = true
	var steps := _steps
	var hero := _hero_at
	if turning and _steps.x > 20:              # corners of the turned view reach further: always as large, so that no turn has to wait for a new texture. The small one keeps to what the original shows
		var far := ceili((Vector2(_steps * TILE) - _pivot()).max(_pivot()).length() / TILE) + 1
		steps = Vector2i.ONE * far * 2
		hero = Vector2i.ONE * (far - 2)
	_picture(&"sight", engine.sight_image(steps, hero))
	_tell(&"sight_corner", Vector2i(turned(_place, _facing)) - hero - Vector2i.ONE)

func _pivot() -> Vector2: return Vector2(_hero_at * TILE) + Vector2(32, 32)
## Where the picture looks: 0 north, 1 east, in between while it turns.
func looks() -> float: return _facing - _turned
func stop_turning() -> void:
	_turned = 0.0
	if not _shown_turned: return
	_shown_turned = false
	_tell(&"turning", false)
	changed = true

func _show_turn(delta: float, place: Vector2) -> void:
	_turn_time += delta
	var rest := maxf(1.0 - _turn_time / TURN, 0.0) if turning else 0.0
	_turned = _turn_from * rest * rest * (3.0 - 2.0 * rest) if absf(_turn_from) <= 1.0 else _turn_from * rest
	if absf(_turned) < 0.0005: return stop_turning()
	_shown_turned = true
	var pair := [floorf(looks()), floorf(looks()) + 1.0]       # the views on both sides of the angle, by how near they are
	var all := PackedInt32Array()
	var turns := PackedFloat32Array()
	for f: float in pair:
		var facing := posmod(int(f), 4)
		var corner := Vector2i((turned(place, facing) * TILE).round()) - _hero_at * TILE
		all.append_array([facing, corner.x, corner.y])
		turns.append_array([cos((f - looks()) * PI / 2), sin((f - looks()) * PI / 2)])
	_tell(&"facings", Vector2i(all[0], all[3]))
	_tell(&"corners", Vector4i(all[1], all[2], all[4], all[5]))
	_tell(&"turns", Vector4(turns[0], turns[1], turns[2], turns[3]))
	_tell(&"turn_now", Vector2.from_angle(_turned * PI / 2))
	_tell(&"pivot", _pivot())
	_tell(&"fade", smoothstep(0.25, 0.75, looks() - floorf(looks())))
	_tell(&"turning", true)

func show_time(delta: float) -> void:
	if _map < 0: return
	_time += delta
	var part := clampf(_time / _length, 0.0, 1.0) if smooth else 1.0
	var shown := part if _moves else 1.0
	if _turned or _shown_turned or _harms or shown != _part: changed = true
	_part = shown
	if _turned or _shown_turned: _show_turn(delta, Vector2(_before).lerp(_place, part))
	var to := Vector2i((turned(Vector2(_before).lerp(_place, part), _facing) * TILE).round()) - _hero_at * TILE
	if to != _camera:
		_camera = to
		changed = true
		_tell(&"corner", to)
	camera = Vector2(_camera)
	if _harms:
		for h in _harms: h.age += delta
		_harms = _harms.filter(func(h: Dictionary) -> bool: return h.age < RISES and h.map == _map)
		_numbers.queue_redraw()
	if not changed: return
	_people.queue_redraw()
	if _mask_people: _mask_people.queue_redraw()

func _draw_people(on: Node2D) -> void:
	if not on: return                          # the masks have just been switched off
	var part := clampf(_time / _length, 0.0, 1.0) if smooth else 1.0
	var texture: Texture2D = _textures.get(&"people")
	var room := Rect2(Vector2(-64, -64), Vector2(_steps * TILE) + Vector2(64, 64))
	for i in _from.size():
		var n := i * 6
		var at := (turned(_from[i].lerp(Vector2(_who[n + 2], _who[n + 3]), part), _facing) * TILE).round() - Vector2(_camera)
		if _turned: at = _pivot() + (at + Vector2(32, 32) - _pivot()).rotated(_turned * PI / 2) - Vector2(32, 32)
		if _who[n + 5]: at.y -= TILE
		if not room.has_point(at): continue
		var p := _who[n + 1]
		on.draw_texture_rect_region(texture, Rect2(at, Vector2(64, 64)), Rect2((p & 31) * 64, (p >> 5) * 64, 64, 64), Color8(_who[n + 4], 0, 0))
