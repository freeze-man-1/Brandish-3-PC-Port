shader_type canvas_item;
render_mode unshaded, blend_disabled;
// The picture with smooth edges, at the resolution of the window.
uniform sampler2D clean : filter_nearest, repeat_disable;      // see look_clean.gdshader

vec3 dot_at(ivec2 p) { return texelFetch(clean, clamp(p, ivec2(0), textureSize(clean, 0) - 1), 0).rgb; }
float far(vec3 a, vec3 b) { vec3 d = a - b; float y = dot(d, vec3(0.299, 0.587, 0.114)); return abs(y) * 48.0 + abs(d.b - y) * 7.0 + abs(d.r - y) * 6.0; }
vec3 smooth_at(vec2 at, float wide) {                      // edges that run askew are cut along their line, after the idea of xBR
	ivec2 p = ivec2(floor(at));
	vec2 f = at - vec2(p) - 0.5;
	ivec2 s = ivec2(f.x < 0.0 ? -1 : 1, f.y < 0.0 ? -1 : 1);
	f = abs(f);                                // from here on: the lower right corner
	ivec2 x = ivec2(s.x, 0), y = ivec2(0, s.y);
	vec3 K = dot_at(p), F = dot_at(p + x), H = dot_at(p + y);
	if (F == K && H == K) return K;            // nothing to mix with; true of much of the picture
	vec3 I = dot_at(p + x + y);
	vec3 B = dot_at(p - y), D = dot_at(p - x), C = dot_at(p + x - y), G = dot_at(p - x + y);
	vec3 F4 = dot_at(p + 2 * x), H5 = dot_at(p + 2 * y), I4 = dot_at(p + 2 * x + y), I5 = dot_at(p + x + 2 * y);
	float along = far(K, C) + far(K, G) + far(I, H5) + far(I, F4) + 4.0 * far(H, F);
	float across = far(H, D) + far(H, I5) + far(F, I4) + far(F, B) + 4.0 * far(K, I);
	if (along >= across) return K;
	vec3 n = far(K, F) <= far(K, H) ? F : H;
	float flat_ = far(F, G), steep = far(H, C);
	float line = f.x + f.y - 0.5;
	if (flat_ * 2.0 <= steep && far(K, G) > 1.0 && far(D, G) > 1.0) line = max(line, f.x * 0.5 + f.y - 0.25);
	if (flat_ >= steep * 2.0 && far(K, C) > 1.0 && far(B, C) > 1.0) line = max(line, f.x + f.y * 0.5 - 0.25);
	float w = max(wide, 0.05);
	return mix(K, n, smoothstep(-w, w, line) * (along * 1.15 < across ? 1.0 : 0.5));
}
void fragment() {
	vec2 at = UV * vec2(textureSize(clean, 0));
	float wide = fwidth(at.x);
	vec4 here = texelFetch(clean, ivec2(floor(at)), 0);
	COLOR = here.a == 0.0 ? here : vec4(smooth_at(at, wide), 1.0);           // in the dark the dots stay as they are
}
