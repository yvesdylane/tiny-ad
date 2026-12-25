shader_type spatial;
render_mode specular_disabled;
// Tools, weapons, bags and carried goods. The vertex colour is a tint, and the
// texture's alpha is 0 where the team colour goes.

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap, repeat_disable;
uniform vec3 team_color : source_color = vec3(0.1, 0.25, 0.75);

void fragment() {
	vec4 tex = texture(albedo_texture, UV);
	ALBEDO = tex.rgb * COLOR.rgb * mix(team_color * 1.6, vec3(1.0), tex.a);
	ROUGHNESS = 1.0;
}
