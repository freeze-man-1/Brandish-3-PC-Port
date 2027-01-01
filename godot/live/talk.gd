extends Node2D
## Somebody's name, portrait and words, larger and without the panel around them, while the wide view is on.
## They are cut out of the game's picture, so whatever the game does in them is seen here.

const LARGER := 1.5
const PARTS := [[Rect2(214, 62, 212, 132), 20.0], [Rect2(254, 30, 132, 20), 2.0], [Rect2(174, 206, 292, 118), 221.0]]      # where the game has them with their frames, and how high they go: the name lies on the edge of the portrait
const GROUND := Rect2(160, 16, 16, 16)         # one piece of the pattern behind them

var texture: Texture2D

func _init(dots: ShaderMaterial) -> void:
	material = dots
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	visible = false

func show_picture(t: Texture2D) -> void:
	texture = t
	visible = true
	queue_redraw()

func _draw() -> void:
	var tile := GROUND.size * LARGER
	for y in ceili(400 / tile.y): for x in ceili(640 / tile.x): draw_texture_rect_region(texture, Rect2(Vector2(x, y) * tile, tile), GROUND)
	for part: Array in PARTS:
		var from: Rect2 = part[0]
		draw_texture_rect_region(texture, Rect2(Vector2(320 - from.size.x * LARGER / 2, part[1]), from.size * LARGER), from)
