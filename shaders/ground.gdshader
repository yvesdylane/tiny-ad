shader_type spatial;
render_mode specular_disabled;
// Dry and green grass in patches, and worn earth where Town painted its mask.

uniform sampler2D grass : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D grass_green : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D dirt : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D mask : filter_linear, repeat_disable;
uniform float reach = 240.0; // how many units the mask covers
uniform float tile = 34.0;
uniform float edge = 0.0; // of a round map, or 0

varying vec2 place;

void vertex() {
	place = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xz;
}

void fragment() {
	vec3 dry = texture(grass, place / tile).rgb;
	vec3 green = texture(grass_green, place / tile).rgb;
	vec3 earth = texture(dirt, place / tile).rgb * vec3(1.0, 0.95, 0.85);
	float patches = texture(dirt, place.yx / (tile * 4.7)).g; // the same picture, much larger, as noise
	float worn = texture(mask, place / reach + 0.5).r;
	worn = smoothstep(0.3, 0.7, worn + (earth.g - 0.29) * 0.5 + (patches - 0.34) * 0.5);
	ALBEDO = mix(mix(dry, green, smoothstep(0.42, 0.24, patches) * 0.8), earth, worn);
	ALBEDO *= edge > 0.0 ? smoothstep(edge + 5.0, edge - 9.0, length(place)) : 1.0;
	ROUGHNESS = 1.0;
}
