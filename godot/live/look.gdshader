shader_type canvas_item;
render_mode unshaded;
// The enhanced look: the finished picture of the dungeon, drawn anew at the resolution of the window. The game's colour effects are in it already.
// look.gd says what is switched on.
uniform sampler2D picture : filter_nearest, repeat_disable;
uniform sampler2D mask : filter_linear, repeat_disable;     // red: rises (wall 1, tops of trees 0.5), green: creatures, blue: seen by the hero
uniform sampler2D clean : filter_linear, repeat_disable;      // see look_clean.gdshader and look_soft.gdshader
uniform sampler2D soft : filter_linear, repeat_disable;
uniform sampler2D edges : filter_linear, repeat_disable;      // see look_edges.gdshader
uniform sampler2D painted : filter_linear, repeat_disable;    // see look_painted.gdshader
uniform float smoothing = 0.0;                 // 0 the dots as they are, 1 smooth edges, 2 painted
uniform float light = 0.0;
uniform float shadows = 0.0;
uniform float rain = 0.0;
uniform float snow = 0.0;
uniform float mist = 0.0;
uniform vec3 around = vec3(0.45, 0.5, 0.65);   // light from everywhere
uniform vec3 lamp = vec3(1.25, 0.95, 0.6);
uniform float reach = 210.0;
uniform vec2 hero = vec2(160.0, 250.0);        // in dots
uniform vec2 moved = vec2(0.0);                // how far the ground has moved, so that splashes stay on it
uniform float clock = 0.0;

vec3 raw(ivec2 p) { return texelFetch(picture, clamp(p, ivec2(0), textureSize(picture, 0) - 1), 0).rgb; }
vec4 colour(vec2 at) {
	if (smoothing < 0.5) return vec4(raw(ivec2(floor(at))), 1.0);
	vec2 uv = at / vec2(textureSize(picture, 0));
	return smoothing < 1.5 ? texture(edges, uv) : texture(painted, uv);
}
float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
vec3 at_mask(vec2 at, vec2 size) { return texture(mask, at / size).rgb; }

void fragment() {
	vec2 size = vec2(textureSize(picture, 0));
	vec2 at = UV * size;
	vec4 here = colour(at);                    // alpha is 0 in the dark, see look_clean.gdshader
	vec3 c = here.rgb;
	if (light + shadows + rain + snow + mist == 0.0) {              // the other pages are not needed
		COLOR = vec4(c, 1.0);
	} else {
	vec3 m = at_mask(at, size);
	vec4 soft_ = texture(soft, UV);
	float open = soft_.r, there = soft_.a * soft_.b;
	float seen = light > 0.0 ? mix(0.38, 1.0, soft_.b) : 1.0;       // what he cannot see stays, but dim
	float floor_ = 1.0 - step(0.4, m.r);
	vec2 to = hero - at;
	float distance_ = length(to * vec2(1.0, 1.15));
	c *= 1.0 - shadows * 0.55 * floor_ * (1.0 - m.g) * soft_.g;
	open = mix(1.0, open, shadows * floor_);
	if (light > 0.0) {
		// the drawing itself tells what sticks out: bright from above, dark below
		const vec3 grey = vec3(0.299, 0.587, 0.114);
		vec2 slope = vec2(0.0);
		if (here.a > 0.0) slope = vec2(dot(textureLod(clean, (at + vec2(1.2, 0.0)) / size, 0.0).rgb - textureLod(clean, (at - vec2(1.2, 0.0)) / size, 0.0).rgb, grey), dot(textureLod(clean, (at + vec2(0.0, 1.2)) / size, 0.0).rgb - textureLod(clean, (at - vec2(0.0, 1.2)) / size, 0.0).rgb, grey));
		vec3 normal = normalize(vec3(-slope * 1.1, 1.0));
		vec3 ray = normalize(vec3(to, 85.0));
		float flicker = 1.0 + 0.03 * sin(clock * 11.0) + 0.02 * sin(clock * 17.3);
		float fall = pow(clamp(1.0 - distance_ / reach, 0.0, 1.0), 1.35) * flicker;
		vec3 lit = around + lamp * fall * open * max(dot(normal, ray), 0.0) * 1.25;
		c = mix(c, c * lit, light);
		c = mix(c, c / (1.0 + max(max(c.r, max(c.g, c.b)) - 0.9, 0.0)), light);
	} else c *= mix(1.0, 0.5 + 0.5 * open, clamp(1.4 - distance_ / reach * 1.4, 0.0, 1.0));
	if (rain > 0.0) {
		float wet = floor_ * (1.0 - m.g);
		for (int layer = 0; layer < 3; layer++) {       // three depths: far drops are small, slow and pale
			float z = float(layer);
			vec2 g = vec2(at.x + at.y * 0.34, at.y) / vec2(9.0 + z * 6.0, 62.0 + z * 34.0);
			float column = floor(g.x);
			g.y -= clock * (4.2 + z * 0.9) + hash(vec2(column, z)) * 17.0;
			vec2 inside = fract(g);
			float is = step(0.62, hash(vec2(column + z * 31.0, floor(g.y))));
			float thin = smoothstep(0.075, 0.0, abs(inside.x - 0.5) * (0.65 + z * 0.35));
			float tail = smoothstep(0.52, 0.86, inside.y) * smoothstep(0.92, 0.88, inside.y);
			c += vec3(0.55, 0.66, 0.85) * is * thin * tail * (0.2 + 0.16 * z) * rain * there;
		}
		vec2 ground_ = (at + moved) / vec2(23.0, 17.0);                 // rings where they land
		vec2 cell = floor(ground_);
		float when = clock * 1.7 + hash(cell) * 9.0;
		vec2 centre = 0.3 + 0.4 * vec2(hash(cell + floor(when)), hash(cell.yx + floor(when) + 7.0));
		float age = fract(when);
		float ring = abs(length((fract(ground_) - centre) * vec2(23.0, 27.0)) - age * 6.0);
		c += vec3(0.5, 0.6, 0.75) * smoothstep(1.0, 0.0, ring) * (1.0 - age) * 0.38 * wet * step(0.45, hash(cell + 3.0 + floor(when))) * rain * there;
		c = mix(c, c * vec3(0.86, 0.94, 1.1), rain * 0.6);
	}
	if (snow > 0.0) for (int layer = 0; layer < 4; layer++) {
		float z = float(layer);
		vec2 g = (at + moved * 0.8) / (19.0 + z * 9.0);
		g.y -= clock * (1.5 - z * 0.12);
		g.x += sin(clock * 0.7 + z * 2.0 + g.y * 0.6) * 0.35;
		vec2 cell = floor(g);
		vec2 centre = 0.25 + 0.5 * vec2(hash(cell + z * 17.0), hash(cell.yx + z * 5.0 + 3.0));
		float wide = (0.9 + z * 0.35) / (19.0 + z * 9.0);
		c += vec3(0.85, 0.92, 1.0) * smoothstep(wide, wide * 0.25, length(fract(g) - centre)) * step(0.45, hash(cell + z + 11.0)) * 0.75 * there * snow;
	}
	if (mist > 0.0) {
		vec2 g = (at + moved) / vec2(74.0, 44.0);
		float thick = 0.0, part = 0.55;
		for (int i = 0; i < 4; i++) {
			vec2 q = g + vec2(clock * (0.16 + 0.05 * float(i)), sin(clock * 0.2 + float(i)) * 0.2);
			vec2 cell = floor(q), f = smoothstep(0.0, 1.0, fract(q));
			thick += part * mix(mix(hash(cell), hash(cell + vec2(1.0, 0.0)), f.x), mix(hash(cell + vec2(0.0, 1.0)), hash(cell + 1.0), f.x), f.y);
			g *= 2.03;
			part *= 0.5;
		}
		c = mix(c, vec3(0.62, 0.6, 0.64) * (light > 0.0 ? around + lamp * 0.35 * clamp(1.0 - distance_ / reach, 0.0, 1.0) : vec3(1.0)), smoothstep(0.42, 0.85, thick) * 0.62 * there * mist);
	}
	c *= seen;
	COLOR = vec4(c, 1.0);
	}
}
