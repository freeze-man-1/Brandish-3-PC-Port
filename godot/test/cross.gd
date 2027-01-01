extends SceneTree
# What the cross of a gamepad says: --mend with our own table for the wireless Xbox 360 receiver
func _init() -> void:
	var game = load("res://live/game.gd")
	var w := Watch.new()
	w.game = game if "--mend" in OS.get_cmdline_user_args() else null
	root.add_child(w)
	for i in 60:
		await create_timer(0.1).timeout
	quit()
class Watch extends Node:
	var game
	func _input(e: InputEvent) -> void:
		if e is InputEventJoypadButton and e.pressed:
			var i := Input.get_joy_info(e.device)
			var b: int = e.button_index
			if game and game.cross_turned(int(i.vendor_id), int(i.product_id)): b = game.TURNED.get(b, b)
			print("dev ", i.get("serial_number", "virtual"), " button ", {11: "UP", 12: "DOWN", 13: "LEFT", 14: "RIGHT", 6: "START", 4: "SELECT"}.get(b, b))
