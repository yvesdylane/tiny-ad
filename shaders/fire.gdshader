shader_type spatial;
render_mode unshaded, blend_premul_alpha, depth_draw_never, cull_disabled, shadows_disabled, skip_vertex_transform;
// A whole fire in one draw call and without work for the processor: the picture cards of
// cpp/src/models/fire.cpp all lie at its origin, and are moved here. Lengths are in heights of the flames.

const float GLOW = 0.0, SMOKE = 1.0, FLAME = 2.0, SPARK = 3.0; // what a card shows, in UV2.y

varying flat vec3 card; // what it shows, its age from 0 to 1, a number of its own
varying flat float flicker;

float pick(float seed) {
	return fract(sin(seed * 91.345) * 4375.85);
}

float noise(vec2 at) {
	vec2 i = floor(at), f = fract(at);
	f = f * f * (3.0 - 2.0 * f);
	vec4 corners = fract(sin(vec4(i.x, i.x + 1.0, i.x, i.x + 1.0) * 12.99 + vec4(i.y, i.y, i.y + 1.0, i.y + 1.0) * 78.23) * 4375.85);
	return mix(mix(corners.x, corners.y, f.x), mix(corners.z, corners.w, f.x), f.y);
}

void vertex() {
	vec3 origin = MODEL_MATRIX[3].xyz, right = INV_VIEW_MATRIX[0].xyz, up = vec3(0.0, 1.0, 0.0);
	float size = length(MODEL_MATRIX[1].xyz), seed = UV2.x + pick(origin.x * 0.37 + origin.z * 0.11);
	float what = UV2.y, seconds = what == SMOKE ? 4.5 : what == SPARK ? 1.7 : 0.85;
	float turns = TIME / seconds + seed, age = fract(turns), own = pick(floor(turns) * 0.17 + UV2.x);
	float angle = own * 6.283, away = sqrt(pick(own + 0.3));
	vec3 place = vec3(cos(angle), 0.0, sin(angle));
	vec2 wide;
	flicker = 0.8 + 0.2 * sin(TIME * 11.0 + origin.x) * sin(TIME * 7.3 + origin.z);
	if (what == GLOW) {
		right = vec3(1.0, 0.0, 0.0);
		up = vec3(0.0, 0.0, 1.0);
		place = vec3(0.0, 0.03, 0.0);
		wide = vec2(4.6) * (0.94 + 0.06 * flicker);
	} else if (what == SMOKE) {
		up = INV_VIEW_MATRIX[1].xyz;
		place *= 0.12 * away;
		place += vec3(0.25 * age + 0.75 * age * age, 0.75 + 2.9 * age, 0.3 * age * age);
		wide = vec2(0.45 + 1.3 * age);
	} else if (what == FLAME) {
		place *= 0.24 * away * (1.0 - 0.75 * age);
		place.y = 0.2 + (0.72 - 0.35 * away) * age;
		wide = vec2(0.46, 0.7) * (1.0 - 0.55 * age) * (0.75 + 0.5 * pick(own));
	} else {
		place *= 0.15 + 0.4 * age * own;
		place += vec3(0.3 * age * age + 0.06 * sin(TIME * 9.0 + own * 40.0), 0.4 + (1.1 + own) * age, 0.0);
		wide = vec2(0.085) * (1.0 - 0.6 * age);
	}
	vec3 at = origin + size * (place + right * (UV.x - 0.5) * wide.x + up * (UV.y - 0.5) * wide.y);
	VERTEX = (VIEW_MATRIX * vec4(at, 1.0)).xyz;
	card = vec3(what, age, own);
}

void fragment() {
	vec2 at = UV * 2.0 - 1.0;
	float age = card.y, soft = max(1.0 - length(at), 0.0);
	vec3 light;
	float cover = 0.0;
	if (card.x < 0.5) {
		light = vec3(0.6, 0.23, 0.05) * soft * soft * 0.75 * flicker;
	} else if (card.x < 1.5) {
		cover = smoothstep(0.0, 0.7, soft * (0.45 + 0.9 * noise(UV * 3.5 + card.z * 20.0 - age))) * smoothstep(0.0, 0.18, age) * (1.0 - age) * 0.75;
		light = vec3(0.5, 0.49, 0.47) * cover;
	} else if (card.x < 2.5) {
		// A drop, wide below and pointed above, torn by noise that rises through it
		float rise = UV.y, wide = sqrt(rise) * (1.0 - rise) * 2.4;
		float bend = (noise(vec2(rise * 3.0 - TIME * 3.0, card.z * 30.0)) - 0.5) * 0.7 * rise;
		float heat = 1.0 - abs(at.x + bend) / max(wide, 0.01);
		heat = heat * 1.25 - 0.8 * noise(vec2(UV.x * 5.0 + card.z * 30.0, rise * 4.0 - TIME * 3.5)) * (0.35 + rise) - 0.45 * age;
		cover = smoothstep(0.02, 0.28, heat) * smoothstep(0.0, 0.12, age) * smoothstep(1.0, 0.6, age);
		light = mix(vec3(0.85, 0.16, 0.02), vec3(1.0, 0.55, 0.1), smoothstep(0.08, 0.45, heat));
		light = mix(light, vec3(1.0, 0.88, 0.45), smoothstep(0.45, 0.85, heat)) * cover;
		cover *= 0.75;
	} else {
		light = vec3(1.0, 0.6, 0.2) * smoothstep(0.0, 0.5, soft) * (1.0 - age * age);
		cover = light.r * 0.5;
	}
	ALBEDO = light;
	ALPHA = cover;
}
