#version 450
#extension GL_EXT_nonuniform_qualifier : enable

layout(binding = 0) uniform sampler samplers[];
layout(binding = 1) uniform texture2D textures[];
layout(binding = 3) uniform texture2DArray texture_arrays[];

layout(location = 0) in vec3 in_normal;
layout(location = 1) in vec3 in_uv;

layout(location = 0) out vec4 out_color;

layout(binding = 7) uniform UniformPrimary {
	vec4 splits;
	mat4 inverse_view;
	vec3 light_direction;
	float pad;
} primary_uniforms[];

layout(binding = 7) uniform UniformSecondary {
	mat4 matrices[4];
} secondary_uniforms[];

layout(push_constant) uniform PushConstants {
	uint sampler_index;
	uint texture_index;
	uint array_index;
	uint primary_index;
	uint secondary_index;
} push_constants;

void main() {
	vec4 sample_color = texture(sampler2D(textures[push_constants.texture_index], samplers[push_constants.sampler_index]), in_uv.xy);
	float depth_sample = texture(sampler2DArray(texture_arrays[push_constants.array_index], samplers[push_constants.sampler_index]), in_uv).r;
	vec4 projected = secondary_uniforms[push_constants.secondary_index].matrices[0] * vec4(in_normal, 1.0);
	float ndotl = max(dot(normalize(in_normal), normalize(primary_uniforms[push_constants.primary_index].light_direction)), 0.0);
	out_color = sample_color * (ndotl + depth_sample) + projected * 0.001;
}
