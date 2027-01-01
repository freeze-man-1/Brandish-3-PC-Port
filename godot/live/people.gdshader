shader_type canvas_item;
render_mode unshaded;
// Creatures and things. The red part of their colour tells how: 0 as they are, 1 hidden (only their black lines), 2 frozen, 3 hit, 4 hit hard, 5 furious.
uniform vec3 palette[16];
uniform bool masking;                          // see land.gdshader
varying flat int how;
void vertex() { how = int(COLOR.r * 255.0 + 0.5); }
void fragment() {
	int n = int(texture(TEXTURE, UV).r * 255.0 + 0.5);
	if (n < 16) switch (how) {
		case 1: n = n == 0 ? 0 : 16; break;
		case 2: n = n == 0 ? 0 : 8; break;
		case 3: n = n | 6; break;
		case 4: n = (n ^ 1) | 6; break;
		case 5: n = n == 6 ? 3 : n == 11 ? 2 : n; break;
	}
	if (masking) COLOR = n > 15 ? vec4(0.0) : vec4(0.0, 1.0, 1.0, 1.0);
	else COLOR = n > 15 ? vec4(0.0) : vec4(palette[n], 1.0);
}
