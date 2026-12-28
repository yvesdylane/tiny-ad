shader_type canvas_item;
// The same darkness as in darkness.gdshader, laid over the small map. That one is seen from the south, so it is turned around.

uniform sampler2D known : filter_linear, repeat_disable;
uniform float share = 0.95; // the part of the picture that the small map shows

void fragment() {
	vec2 light = smoothstep(0.0, 1.0, texture(known, (0.5 - UV) * share + 0.5).rg);
	COLOR = vec4(0.0, 0.0, 0.0, 1.0 - light.r * mix(0.7, 1.0, light.g));
}
