extends ColorRect
## Sharp scaling and scanlines. The game's canvas is drawn a second way: once, in whole steps of its size, and that picture is laid on the window.
## With both switched off, or where it would change nothing, the window shows the game itself as ever and this costs nothing.

const LAYER := 2                               # what the window shows of the canvas meanwhile: only this
const DARK := [0.0, 0.5, 0.9]
const SIZE := Vector2i(640, 400)
var used := false
var _game: Game
var _stage: SubViewport
var _held := false

func _init(game: Game) -> void:
	_game = game
	size = SIZE
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visibility_layer = LAYER
	visible = false
	material = ShaderMaterial.new()
	(material as ShaderMaterial).shader = preload("res://live/screen.gdshader")
	_stage = SubViewport.new()
	_stage.disable_3d = true
	_stage.size_2d_override = SIZE
	_stage.size_2d_override_stretch = true
	_stage.canvas_item_default_texture_filter = Viewport.DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST
	_stage.canvas_cull_mask = ~LAYER & 0xFFFFF
	_stage.render_target_update_mode = SubViewport.UPDATE_DISABLED
	add_child(_stage)
	material.set_shader_parameter(&"stage", _stage.get_texture())

func _ready() -> void:
	_stage.world_2d = get_viewport().world_2d
	get_window().size_changed.connect(change)
	change()

## While a window of Godot's own lies over the game, the game is shown as ever.
func hold(on: bool) -> void:
	_held = on
	change()

func change() -> void:
	var window := get_window()
	var fills := _game.engine.setting("fill") == 1
	var how := Window.CONTENT_SCALE_STRETCH_FRACTIONAL if fills else Window.CONTENT_SCALE_STRETCH_INTEGER
	if window.content_scale_stretch != how: window.content_scale_stretch = how
	var room := Vector2(window.size) / Vector2(SIZE)
	var scale_ := minf(room.x, room.y)
	if not fills: scale_ = maxf(floorf(scale_), 1.0)
	var lines: float = DARK[clampi(_game.engine.setting("scanlines"), 0, 2)]
	used = not _held and (lines > 0.0 or fills and absf(scale_ - roundf(scale_)) > 0.002)
	var steps := clampi(maxi(int(scale_ + 0.002), int(scale_ >= 1.5) * 2), 1, 6)        # more than the window can show would only cost
	material.set_shader_parameter(&"lines", lines)
	visible = used
	if used: _stage.size = SIZE * steps
	_stage.render_target_update_mode = SubViewport.UPDATE_ALWAYS if used else SubViewport.UPDATE_DISABLED
	window.canvas_cull_mask = LAYER if used else 0xFFFFFFFF
	_game.look.on_stage(_stage if used else null, steps)
	last()

## The look's pages are drawn before the stage only if it was switched on after them.
func last() -> void:
	if not used: return
	RenderingServer.viewport_set_active(_stage.get_viewport_rid(), false)
	RenderingServer.viewport_set_active(_stage.get_viewport_rid(), true)
