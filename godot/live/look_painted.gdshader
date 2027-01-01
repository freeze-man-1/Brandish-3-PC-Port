shader_type canvas_item;
render_mode unshaded, blend_disabled;
// Painted: like colours run into each other, edges stay. At the resolution of the window.
uniform sampler2D edges : filter_linear, repeat_disable;      // see look_edges.gdshader
uniform vec2 dots;                             // the original's size

const vec2 NEAR[8] = {vec2(0.4157788, 0.0000000), vec2(-0.5310161, 0.4864544), vec2(0.0812801, -0.9261498), vec2(0.6693121, 0.8729979), vec2(-1.2282691, -0.2172624), vec2(1.1635227, -0.7401398), vec2(-0.3891739, 1.4477153), vec2(-0.7422029, -1.4290608)};      // a spiral: cos and sin of i * 2.4, sqrt(i + 0.5) * 0.588
float far(vec3 a, vec3 b) { vec3 d = a - b; float y = dot(d, vec3(0.299, 0.587, 0.114)); return abs(y) * 48.0 + abs(d.b - y) * 7.0 + abs(d.r - y) * 6.0; }
void fragment() {
	vec4 here = texture(edges, UV);
	vec3 c = here.rgb;
	if (here.a == 0.0) {                       // the dark: only softened
		vec2 o = 0.75 / dots;
		vec3 near = textureLod(edges, UV + o, 0.0).rgb + textureLod(edges, UV - o, 0.0).rgb + textureLod(edges, UV + vec2(o.x, -o.y), 0.0).rgb + textureLod(edges, UV + vec2(-o.x, o.y), 0.0).rgb;
		COLOR = vec4(c * 0.5 + near * 0.125, 0.0);
	} else {
	vec3 sum = c * 2.0;
	float all = 2.0;
	for (int i = 0; i < 8; i++) {
		vec3 o = textureLod(edges, UV + NEAR[i] / dots, 0.0).rgb;
		float f = far(o, c);
		float w = exp(-f * f * 0.018);
		sum += o * w;
		all += w;
	}
	COLOR = vec4(sum / all, 1.0);
	}
}
