shader_type canvas_item;
render_mode unshaded, blend_disabled;
// The picture without its chequered mixtures, at the original's size. By the lamp alpha is 0 in the dark, where he sees nothing: a pattern of faint dots, which the pages drawn from this one need not take pains with.
uniform sampler2D picture : filter_nearest, repeat_disable;
uniform sampler2D mask : filter_linear, repeat_disable;       // blue: seen by the hero
uniform float smoothing;
uniform bool lamp;                             // without it the dark is bright enough to look at

vec3 raw(ivec2 p) { return texelFetch(picture, clamp(p, ivec2(0), textureSize(picture, 0) - 1), 0).rgb; }
float far(vec3 a, vec3 b) { vec3 d = a - b; float y = dot(d, vec3(0.299, 0.587, 0.114)); return abs(y) * 48.0 + abs(d.b - y) * 7.0 + abs(d.r - y) * 6.0; }
// The original mixes colours with a chequered pattern of dots: where one stands, their mean is what is meant.
vec3 dot_at(ivec2 p) {
	vec3 c = raw(p);
	if (smoothing < 0.5) return c;
	vec3 l = raw(p + ivec2(-1, 0)), r = raw(p + ivec2(1, 0)), u = raw(p + ivec2(0, -1)), d = raw(p + ivec2(0, 1));
	vec3 a = raw(p + ivec2(-1, -1)), b = raw(p + ivec2(1, -1)), e = raw(p + ivec2(-1, 1)), f = raw(p + ivec2(1, 1));
	const float same = 3.0;
	float sides = step(far(l, r), same) + step(far(u, d), same) + step(far(l, u), same) + step(far(r, d), same);
	float corners = step(far(c, a), same) + step(far(c, b), same) + step(far(c, e), same) + step(far(c, f), same);
	float other = step(same, far(c, l)) + step(same, far(c, r)) + step(same, far(c, u)) + step(same, far(c, d));
	float chequered = smoothstep(7.0, 10.0, sides + corners + other);
	return mix(c, c * 0.5 + (l + r + u + d) * 0.125, chequered);
}
void fragment() {
	vec2 size = vec2(textureSize(picture, 0)), at = floor(UV * size) + 0.5;
	float seen = float(!lamp);                 // not next to what he sees, either
	if (lamp) for (int i = 0; i < 4; i++) seen += textureLod(mask, (at + vec2(i < 2 ? -2.5 : 2.5, i % 2 == 0 ? -2.5 : 2.5)) / size, 0.0).b;
	COLOR = seen == 0.0 ? vec4(raw(ivec2(at)), 0.0) : vec4(dot_at(ivec2(at)), 1.0);
}
