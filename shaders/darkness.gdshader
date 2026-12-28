shader_type spatial;
render_mode unshaded, blend_mul, cull_disabled, depth_test_disabled, depth_draw_never, shadows_disabled, fog_disabled;
// Covers the whole window. Finds the place on the map of each pixel, and darkens it as Exploration says.

uniform sampler2D depth_picture : hint_depth_texture, filter_nearest, repeat_disable;
uniform sampler2D known : filter_linear, repeat_disable; // red: known, green: in view
uniform float width = 280.0; // how many units that covers
uniform vec3 unseen : source_color = vec3(0.7, 0.73, 0.8); // known, but nobody sees it now

void vertex() {
	POSITION = vec4(VERTEX.xy, 1.0, 1.0);
}

void fragment() {
	float depth = texture(depth_picture, SCREEN_UV).r;
#if CURRENT_RENDERER == RENDERER_COMPATIBILITY
	vec3 point = vec3(SCREEN_UV, depth) * 2.0 - 1.0;
#else
	vec3 point = vec3(SCREEN_UV * 2.0 - 1.0, depth);
#endif
	vec4 place = INV_PROJECTION_MATRIX * vec4(point, 1.0);
	place = INV_VIEW_MATRIX * vec4(place.xyz / place.w, 1.0);
	vec2 light = smoothstep(0.0, 1.0, texture(known, place.xz / width + 0.5).rg);
	ALBEDO = mix(unseen, vec3(1.0), light.g) * light.r;
}
