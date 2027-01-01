shader_type canvas_item;
// Enlarges the films by any amount: dots stay sharp, only their edges are blended, so that all look equally large.
void fragment() {
	vec2 at = UV / TEXTURE_PIXEL_SIZE;
	vec2 dot_ = floor(at - 0.5) + 0.5;
	vec2 part = clamp((at - dot_ - 0.5) / fwidth(at) + 0.5, 0.0, 1.0);
	COLOR = texture(TEXTURE, (dot_ + part) * TEXTURE_PIXEL_SIZE);
}
