#version 450
#extension GL_EXT_nonuniform_qualifier : enable

layout(set = 0, binding = 0) uniform sampler samplers[];
layout(set = 0, binding = 1) uniform texture2D textures_2d[];
layout(set = 0, binding = 2) uniform textureCube textures_cube[];

layout(location = 0) in vec2 in_uv;
layout(location = 0) out vec4 out_color;

layout(binding = 7) uniform UniformCamera {
	mat4 view;
	mat4 proj;
	vec2 screen_size;
	float exposure;
	float gamma;
} camera_uniforms[];

layout(binding = 7) uniform UniformLights {
	vec4 lights[4];
	vec4 ambient;
} light_uniforms[];

layout(push_constant) uniform PushConstants {
	uint sampler_index;
	uint albedo_index;
	uint env_index;
	uint camera_index;
	uint lights_index;
} push_constants;

void main() {
	vec4 albedo = texture(sampler2D(textures_2d[push_constants.albedo_index], samplers[push_constants.sampler_index]), in_uv);
	vec3 direction = normalize(vec3(in_uv * 2.0 - 1.0, 1.0));
	vec4 env = texture(samplerCube(textures_cube[push_constants.env_index], samplers[push_constants.sampler_index]), direction);
	float exposure = camera_uniforms[push_constants.camera_index].exposure;
	vec4 light_sum = light_uniforms[push_constants.lights_index].lights[0] + light_uniforms[push_constants.lights_index].ambient;
	out_color = (albedo * light_sum + env) * exposure;
}
