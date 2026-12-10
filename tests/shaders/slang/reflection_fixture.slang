#pragma warning(disable: 39001)

//Self-contained Slang fixture covering struct strides across 16 to 128 bytes and compute, vertex and fragment DXIL reflection.

struct fixture_row_16 {
	float3 position;
	uint flags;
};

struct fixture_row_32 {
	float3 position;
	uint flags;
	float3 velocity;
	float age;
};

struct fixture_row_48 {
	float4 color;
	float4 bounds;
	float3 normal;
	uint material_index;
};

struct fixture_row_64 {
	float4x4 transform;
};

struct fixture_row_96 {
	float4x4 transform;
	float4 color;
	float4 parameters;
};

struct fixture_row_112 {
	float4x4 transform;
	float4 color;
	float4 parameters;
	float3 origin;
	uint count;
};

struct fixture_row_128 {
	float4x4 model;
	float4x4 view_proj;
};

struct fixture_uniform {
	float4x4 view_proj;
	float4 tint;
};

struct fixture_push_constants {
	uint sampler_index;
	uint texture_index;
	uint array_index;
	uint uniform_index;
	uint read_buffer_index;
	uint write_buffer_index;
	uint raw_buffer_index;
	uint element_count;
};

struct fixture_vertex_input {
	float3 position : POSITION0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
};

struct fixture_varyings {
	float4 position : SV_Position;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
};

[[vk::push_constant]] ConstantBuffer<fixture_push_constants> push_constants : register(b0, space0);
//Separate space 0 registers for the split-push root-signature pair test (b2 vertex, b1 pixel)
[[vk::push_constant]] ConstantBuffer<fixture_push_constants> split_vertex_push : register(b2, space0);
[[vk::push_constant]] ConstantBuffer<fixture_push_constants> split_fragment_push : register(b1, space0);

[[vk::binding(0, 0)]] SamplerState samplers[] : register(s0, space100);
[[vk::binding(1, 0)]] Texture2D textures_2d[] : register(t0, space101);
[[vk::binding(3, 0)]] Texture2DArray texture_arrays[] : register(t0, space103);
[[vk::binding(5, 0)]] StructuredBuffer<fixture_row_48> read_rows[] : register(t0, space106);
[[vk::binding(5, 0)]] ByteAddressBuffer raw_buffers[] : register(t0, space107);
[[vk::binding(5, 0)]] RWStructuredBuffer<fixture_row_32> write_rows[] : register(u0, space108);
[[vk::binding(4, 0)]] RWTexture2D<float4> storage_images[] : register(u0, space110);
[[vk::binding(7, 0)]] ConstantBuffer<fixture_uniform> uniforms[] : register(b0, space111);

[shader("compute")]
[numthreads(64, 1, 1)]
void compute_update(uint3 dispatch_id : SV_DispatchThreadID) {
	if (dispatch_id.x >= push_constants.element_count) return;
	fixture_row_48 source = read_rows[NonUniformResourceIndex(push_constants.read_buffer_index)][dispatch_id.x];
	uint raw_word = raw_buffers[NonUniformResourceIndex(push_constants.raw_buffer_index)].Load(dispatch_id.x * 4);
	fixture_row_32 output;
	output.position = source.normal + float3(float(raw_word), 0.0, 0.0);
	output.flags = source.material_index;
	output.velocity = source.color.xyz;
	output.age = source.bounds.w;
	write_rows[NonUniformResourceIndex(push_constants.write_buffer_index)][dispatch_id.x] = output;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void compute_image(uint3 dispatch_id : SV_DispatchThreadID) {
	float4 tint = uniforms[NonUniformResourceIndex(push_constants.uniform_index)].tint;
	storage_images[NonUniformResourceIndex(push_constants.texture_index)][dispatch_id.xy] = tint;
}

[shader("vertex")]
fixture_varyings vertex_main(fixture_vertex_input input, uint instance_id : SV_InstanceID) {
	fixture_uniform ubo = uniforms[NonUniformResourceIndex(push_constants.uniform_index)];
	fixture_row_48 row = read_rows[NonUniformResourceIndex(push_constants.read_buffer_index)][instance_id];
	fixture_varyings output;
	output.position = mul(ubo.view_proj, float4(input.position + row.normal, 1.0));
	output.uv = input.uv;
	output.color = input.color * row.color * ubo.tint;
	return output;
}

[shader("fragment")]
float4 fragment_main(fixture_varyings input) : SV_Target0 {
	SamplerState active_sampler = samplers[NonUniformResourceIndex(push_constants.sampler_index)];
	float4 albedo = textures_2d[NonUniformResourceIndex(push_constants.texture_index)].Sample(active_sampler, input.uv);
	float4 layer_sample = texture_arrays[NonUniformResourceIndex(push_constants.array_index)].Sample(active_sampler, float3(input.uv, 0.0));
	return albedo * layer_sample * input.color;
}

[shader("vertex")]
fixture_varyings vertex_split_push(fixture_vertex_input input, uint instance_id : SV_InstanceID) {
	fixture_uniform ubo = uniforms[NonUniformResourceIndex(split_vertex_push.uniform_index)];
	fixture_row_48 row = read_rows[NonUniformResourceIndex(split_vertex_push.read_buffer_index)][instance_id];
	fixture_varyings output;
	output.position = mul(ubo.view_proj, float4(input.position + row.normal, 1.0));
	output.uv = input.uv;
	output.color = input.color * row.color * ubo.tint;
	return output;
}

[shader("fragment")]
float4 fragment_split_push(fixture_varyings input) : SV_Target0 {
	SamplerState active_sampler = samplers[NonUniformResourceIndex(split_fragment_push.sampler_index)];
	float4 albedo = textures_2d[NonUniformResourceIndex(split_fragment_push.texture_index)].Sample(active_sampler, input.uv);
	return albedo * input.color;
}
