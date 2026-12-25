shader_type spatial;
render_mode specular_disabled;
// The texture holds shading. Its alpha is lowest (0.1) where a citizen's own colour is
// multiplied in, and the vertex colour says which one: R skin, G hair,
// B clothes, A team. Everyone has a material of their own with these colours, because
// instance uniforms come out wrong on some phones and have room for only some hundred.

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap, repeat_enable;
uniform vec3 skin_color : source_color = vec3(0.85, 0.62, 0.48);
uniform vec3 hair_color : source_color = vec3(0.3, 0.18, 0.1);
uniform vec3 clothes_color : source_color = vec3(0.6, 0.5, 0.35);
uniform vec3 team_color : source_color = vec3(0.1, 0.25, 0.75);

void fragment() {
	vec4 tex = texture(albedo_texture, UV);
	vec3 tint = skin_color * COLOR.r + hair_color * COLOR.g + clothes_color * COLOR.b + team_color * COLOR.a;
	ALBEDO = tex.rgb * mix(tint, vec3(1.0), clamp((tex.a - 0.1) / 0.9, 0.0, 1.0));
	ROUGHNESS = 1.0;
}
