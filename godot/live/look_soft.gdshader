shader_type canvas_item;
render_mode unshaded, blend_disabled;
// At the original's size, as all of it is soft: red how much of the lamp's light arrives, green how near the walls are, blue what is seen, alpha where there is anything.
uniform sampler2D picture : filter_nearest, repeat_disable;
uniform sampler2D mask : filter_linear, repeat_disable;
uniform vec2 hero;
uniform bool shadows;                          // only what is switched on is worked out: this is drawn for every picture while the view turns
uniform bool falls;                            // rain, snow or mist
const vec2 SPREAD[16] = {vec2(0.1767767, 0.0000000), vec2(-0.2257721, 0.2068259), vec2(0.0345579, -0.3937712), vec2(0.2845715, 0.3711726), vec2(-0.5222233, -0.0923734), vec2(0.4946950, -0.3146853), vec2(-0.1654651, 0.6155252), vec2(-0.3155624, -0.6075939), vec2(0.6846426, 0.2500290), vec2(-0.7122555, 0.2940104), vec2(0.3433528, -0.7337294), vec2(0.2537323, 0.8089313), vec2(-0.7647471, -0.4431838), vec2(0.8971334, -0.1972351), vec2(-0.5475044, 0.7787740), vec2(-0.1264901, -0.9760893)};      // a spiral: cos and sin of i * 2.4, sqrt((i + 0.5) / 16)

vec3 raw(ivec2 p) { return texelFetch(picture, clamp(p, ivec2(0), textureSize(picture, 0) - 1), 0).rgb; }
float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
vec3 at_mask(vec2 at, vec2 size) { return texture(mask, at / size).rgb; }

void fragment() {
	vec2 size = vec2(textureSize(picture, 0));
	vec2 at = floor(UV * size) + 0.5;
	vec3 m = at_mask(at, size);
	float seen = 0.0, near_wall = 0.0, there = 0.0;
	for (int i = 0; i < 16; i++) {
		vec2 o = SPREAD[i];
		seen += at_mask(at + o * 9.0, size).b;
		if (falls) there += step(0.12, dot(raw(ivec2(at + o * 11.0)), vec3(1.0)));
		if (shadows) near_wall += step(0.8, at_mask(at + o * 13.0 + vec2(0.0, -5.0), size).r);
	}
	seen = smoothstep(0.35, 1.0, seen / 16.0);
	there = smoothstep(0.15, 0.6, there / 16.0);               // the black behind the walls is no place
	float floor_ = 1.0 - step(0.4, m.r);
	float open = 1.0;
	if (shadows && floor_ > 0.5) {   // what stands between here and his lamp
		float hidden = 0.0;
		float jitter = hash(floor(at * 2.0)) * 0.6;
		for (int i = 0; i < 22; i++) {
			float t = (float(i) + 0.4 + jitter) / 24.0;
			vec2 q = mix(at, hero + vec2(jitter - 0.3, 0.0) * 30.0, t);
			if (length(hero - q) < 26.0) break;
			vec3 k = at_mask(q, size);
			float soft = smoothstep(0.0, 14.0, length(q - at));
			hidden += (step(0.8, k.r) * 0.35 + k.g * 0.3 * (1.0 - m.g)) * soft;
		}
		open = exp(-hidden);
	}
	COLOR = vec4(open, near_wall / 16.0, seen, there);
}
