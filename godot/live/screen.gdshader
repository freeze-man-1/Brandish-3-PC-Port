shader_type canvas_item;
render_mode unshaded, blend_disabled;
// The finished picture on the window. Every dot counts for as much as it covers of a point of the window: even dots at any size, one look at the picture.
uniform sampler2D stage : filter_linear, repeat_disable;
uniform float lines = 0.0;                     // how much darker the lines between the rows are

const float ROWS = 400.0;
float dark_until(float y) { return floor(y) * 0.5 + max(fract(y) - 0.5, 0.0); }      // the lower half of every row is dark: how much of it is above y
void fragment() {
	vec2 size = vec2(textureSize(stage, 0));
	vec2 wide = clamp(fwidth(UV) * size, 1e-5, 1.0);
	vec2 from = UV * size - 0.5 * wide;
	vec2 next = clamp((fract(from) - 1.0 + wide) / wide, 0.0, 1.0);
	vec3 c = texture(stage, (floor(from) + 0.5 + next) / size).rgb;
	if (lines > 0.0) {
		float high = fwidth(UV.y) * ROWS;      // of a point of the window, in rows
		float y = UV.y * ROWS;
		float dark = (dark_until(y + high * 0.5) - dark_until(y - high * 0.5)) / high;
		c *= 1.0 + lines * (0.3 - dark) * smoothstep(0.6, 0.5, high);       // a little brighter between them; none where the window has no room for them
	}
	COLOR = vec4(c, 1.0);
}
