shader_type spatial;
render_mode specular_disabled;
// Tools and weapons: like structures.gdshader, but everyone has the same team colour, because the
// renderer has room for only some hundred instances with colours of their own.
// The texture is one sheet for all of them, repeating sideways. The vertex colour holds a tint with
// baked soft shadows; its alpha is 0 where the team colour goes.

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap, repeat_enable;
uniform vec3 team_color : source_color = vec3(0.1, 0.25, 0.75);

void fragment() {
	ALBEDO = texture(albedo_texture, UV).rgb * COLOR.rgb * mix(team_color, vec3(1.0), COLOR.a);
	ROUGHNESS = 1.0;
}
