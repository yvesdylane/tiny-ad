shader_type spatial;
render_mode specular_disabled, cull_disabled;
// Leaves, crops and trunks, swaying a little in the wind. Leaf normals point
// away from the middle of the crown, so a tree is shaded as one round shape.

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap, repeat_enable;
uniform float wind = 0.012;

void vertex() {
	vec3 place = MODEL_MATRIX[3].xyz;
	float swing = sin(TIME * 1.3 + place.x * 0.35 + place.z * 0.27 + VERTEX.x * 0.3);
	VERTEX.x += swing * wind * VERTEX.y;
}

void fragment() {
	vec4 leaf = texture(albedo_texture, UV);
	ALBEDO = leaf.rgb * COLOR.rgb;
	// A leaf card seen from its edge would show as a streak, so hide it. The bark is below 0.87.
	vec3 facing = normalize(cross(dFdx(VERTEX), dFdy(VERTEX)));
	ALPHA = UV.y < 0.87 && abs(dot(facing, VIEW)) < 0.22 ? 0.0 : leaf.a;
	ALPHA_SCISSOR_THRESHOLD = 0.4;
	NORMAL = FRONT_FACING ? NORMAL : -NORMAL;
	ROUGHNESS = 1.0;
}
