shader_type canvas_item;
render_mode unshaded;
// The ground of the dungeon, turned so that the hero looks up. Once below the creatures, and once above them: what rises, walls,
// weather and the dark. Pictures hold colour numbers: 0-15, +16 a hole, +32 part of a wall.
uniform bool above;
uniform bool plain;                            // without the dark, and without the weather: look.gdshader makes its own
uniform bool dry;
uniform bool masking;                          // red: rises (walls 1, tops of trees 0.5), green: creatures, blue: seen by the hero
uniform vec3 palette[16];
uniform sampler2D ground : filter_nearest;     // 32 x 32 squares, a row for each column of the map
uniform sampler2D land : filter_nearest;       // for each picture what rises above the square, then the square
uniform sampler2D dark : filter_nearest;
uniform sampler2D weather : filter_nearest;
uniform sampler2D sight : filter_nearest;      // a dot for each step
uniform bool raining;
uniform int border;
uniform int facing;
uniform vec2 size;                             // of the view in dots
uniform ivec2 corner;                          // of the view on the turned map, in dots
uniform ivec2 sight_corner;                    // in steps
// While the dungeon turns around the hero: the views before and after, each turned so far that they lie on each other, and one fades into the other.
uniform bool turning;
uniform vec2 pivot;                            // his middle, in dots of the view
uniform ivec2 facings;
uniform ivec4 corners;                         // of both views, as above
uniform vec4 turns;                            // cosine and sine for each
uniform vec2 turn_now;                         // and for the view that will stay
uniform float fade;
int number(sampler2D from, ivec2 at) { return int(texelFetch(from, at, 0).r * 255.0 + 0.5); }
int picture(ivec2 t, int facing_) {
	ivec2 s = facing_ == 1 ? ivec2(31 - t.y, t.x) : facing_ == 2 ? ivec2(31) - t : facing_ == 3 ? ivec2(t.y, 31 - t.x) : t;
	if (any(lessThan(s, ivec2(0))) || any(greaterThan(s, ivec2(31)))) return border;
	int cell = number(ground, s.yx);
	return (cell & 252) | ((cell - facing_) & 3);
}
vec4 looks(ivec2 at, int facing_, float seen, ivec2 dot_) {
	ivec2 square = at >> ivec2(6);
	ivec2 inside = at & ivec2(63);
	int p = picture(square, facing_);
	int low = number(land, ivec2((p & 15) * 64, (p >> 4) * 128 + 64) + inside);
	int n = low & 15;
	float rises = (low & 32) != 0 ? 1.0 : 0.0;
	if (above) {
		if (seen == 0.0 && !plain) n = number(dark, at & ivec2(15));
		else {
			int q = picture(square + ivec2(0, 1), facing_);
			int high = number(land, ivec2((q & 15) * 64, (q >> 4) * 128) + inside);
			int drops = raining && !dry ? number(weather, dot_ % ivec2(320)) : 16;
			if ((high & 32) != 0) n = high & 15;
			else if ((low & 32) != 0) n = low & 15;
			else if ((high & 16) == 0) n = high;
			else n = 16;
			rises = ((high | low) & 32) != 0 ? 1.0 : 0.5;
			if (drops < 16 && ((high | low) & 32) == 0) n = drops;
		}
	}
	if (n > 15) return vec4(0.0);
	return masking ? vec4(rises, 0.0, seen, 1.0) : vec4(palette[n], 1.0);
}
float is_seen(ivec2 at) {
	ivec2 s = (at >> ivec2(4)) - sight_corner;
	if (turning && (any(lessThan(s, ivec2(0))) || any(greaterThanEqual(s, textureSize(sight, 0))))) return 0.0;
	return number(sight, s) < 128 ? 0.0 : 1.0;
}
vec2 back(vec2 d, vec2 t) { return pivot + vec2(d.x * t.x + d.y * t.y, d.y * t.x - d.x * t.y); }
void fragment() {
	ivec2 dot_ = ivec2(floor(UV * size));
	if (!turning) {
		ivec2 at = dot_ + corner;
		COLOR = looks(at, facing, is_seen(at), dot_);
	} else {
		vec2 d = UV * size - pivot;
		float seen = is_seen(ivec2(floor(back(d, turn_now))) + corner);
		vec4 a = fade < 1.0 ? looks(ivec2(floor(back(d, turns.xy))) + corners.xy, facings.x, seen, dot_) : vec4(0.0);
		vec4 b = fade > 0.0 ? looks(ivec2(floor(back(d, turns.zw))) + corners.zw, facings.y, seen, dot_) : vec4(0.0);
		float all = mix(a.a, b.a, fade);
		COLOR = all > 0.0 ? vec4(mix(a.rgb * a.a, b.rgb * b.a, fade) / all, all) : vec4(0.0);
	}
}
