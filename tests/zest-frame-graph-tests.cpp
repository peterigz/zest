#include "zest-tests.h"

//Empty Graph: Compile and execute an empty render graph. It should do nothing and not crash.
int test__empty_graph(ZestTests *tests, Test *test) {
	if (zest_BeginCommandGraph(tests->context, "Blank Screen")) {
		zest_frame_graph frame_graph = zest_EndFrameGraph();
		test->result |= zest_GetFrameGraphResult(frame_graph);
		zest_FlushFrameGraph(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

//Single Pass - No I/O: A graph with one pass that has no resource inputs or outputs. Should show status no work to do.
int test__single_pass(ZestTests *tests, Test *test) {
	if (zest_BeginCommandGraph(tests->context, "Single Pass Test")) {
		zest_pass_node clear_pass = zest_BeginRenderPass("Empty Pass");
		zest_frame_graph frame_graph = zest_EndFrameGraph();
		test->result |= zest_GetFrameGraphResult(frame_graph);
		zest_FlushFrameGraph(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

//Blank Screen: Compile and execute a blank screen. 
int test__blank_screen(ZestTests *tests, Test *test) {
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Blank Screen", 0)) {
			zest_ImportSwapchainResource();
			zest_BeginRenderPass("Draw Nothing");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, 0);
			zest_EndPass();
			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

//Unused Pass Culling: Define two passes, A and B. Pass A writes to a resource, but that resource is never used as an input to Pass B or as a final
//output. Verify that Pass A is culled and never executed.
int test__pass_culling(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Pass Culling", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_a = zest_AddTransientImageResource("Output A", &info);

			//This pass should get culled
			zest_BeginRenderPass("Pass A");
			zest_ConnectOutput(output_a);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Pass B");
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectSwapChainOutput();
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

//Unused Resource Culling: Declare a resource that is never used by any pass. The graph should compile and run without trying to allocate memory for it.
int test__resource_culling(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Resource Culling", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_a = zest_AddTransientImageResource("Output A", &info);
			zest_BeginRenderPass("Draw Nothing");
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectSwapChainOutput();
			zest_EndPass();
			zest_frame_graph frame_graph = zest_EndFrameGraph();
			test->result |= zest_GetFrameGraphCulledResourceCount(frame_graph) > 0 ? 1 : 0;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

//Chained Culling: Pass A writes to Resource X. Pass B reads from Resource X and writes to Resource Y. If Resource Y is not used as a final output, both
//Pass A and Pass B should be culled.
int test__chained_pass_culling(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Chained Pass Culling", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_x = zest_AddTransientImageResource("Output X", &info);
			zest_resource_node output_y = zest_AddTransientImageResource("Output Y", &info);

			//This pass should get culled
			zest_pass_node pass_a = zest_BeginRenderPass("Pass A");
			zest_ConnectOutput(output_x);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			//This pass should also get culled
			zest_BeginRenderPass("Pass B");
			zest_ConnectInput(output_x);
			zest_ConnectOutput(output_y);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Pass C");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		if (frame_graph && zest_GetFrameGraphCulledPassesCount(frame_graph) == 2) {
			test->result |= zest_GetFrameGraphResult(frame_graph);
		}
		test->result |= zest_GetValidationErrorCount(tests->device);
	}
	test->frame_count++;
	return test->result;
}

//Transient Resource Test: Pass A writes to a transient texture. Pass B reads from that texture. Verify the data is passed correctly. The graph should
//manage the creation and destruction of the transient texture in the appropriate passes.
int test__transient_image(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Transient Image", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_a = zest_AddTransientImageResource("Output A", &info);

			zest_pass_node pass_a = zest_BeginRenderPass("Pass A");
			zest_ConnectOutput(output_a);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_pass_node pass_b = zest_BeginRenderPass("Pass B");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(output_a);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
			test->result |= zest_GetFrameGraphResult(frame_graph);
			if (zest_GetFrameGraphFinalPassCount(frame_graph) == 2) {
				zest_uint create_size = zest_GetFrameGraphPassTransientCreateCount(frame_graph, zest_GetPassOutputKey(pass_a));
				if (create_size != 1) {
					test->result = 1;
				}
				zest_uint free_size = zest_GetFrameGraphPassTransientFreeCount(frame_graph, zest_GetPassOutputKey(pass_b));
				if (free_size != 1) {
					test->result = 1;
				}
			} else {
				test->result = 1;
			}
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

//Input/Output Test: A pass that takes a pre-existing resource (e.g., a user-created buffer) as input and writes to a 
//final output resource (e.g., the swapchain).
int test__import_image(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->texture)) {
		zest_image_info_t image_info = zest_CreateImageInfo(256, 256);
		image_info.flags = zest_image_preset_storage;
		tests->texture = zest_CreateImage(tests->device, &image_info);
	}
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Import Image", 0)) {
			zest_image image = zest_GetImage(tests->texture);
			zest_ImportSwapchainResource();
			zest_resource_node imported_image = zest_ImportImageResource("Imported Texture", image, 0);

			zest_BeginRenderPass("Pass B");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(imported_image);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
			test->result |= zest_GetFrameGraphResult(frame_graph);
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Automatic Barrier Test(Layout Transition) :
* Pass A : Renders to a texture(Color Attachment Optimal layout).
* Pass B : Uses that same texture as a shader input(Shader Read - Only Optimal layout).
* The graph must insert the correct pipeline barrier to transition the texture layout between passes.
*/
int test__image_barrier_tests(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Transient Image", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_a = zest_AddTransientImageResource("Output A", &info);

			zest_pass_node pass_a = zest_BeginRenderPass("Pass A");
			zest_ConnectOutput(output_a);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Pass B");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(output_a);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
			//zest_PrintCompiledRenderGraph(frame_graph);
			test->result |= zest_GetFrameGraphResult(frame_graph);
			if (zest_GetFrameGraphSubmissionCount(frame_graph)) {
				if (zest_GetFrameGraphSubmissionBatchCount(frame_graph, 0)) {
					const zest_submission_batch_t *batch = zest_GetFrameGraphSubmissionBatch(frame_graph, 0, 0);
					const zest_pass_group_t *grouped_pass = zest_GetFrameGraphFinalPass(frame_graph, batch->pass_indices[0]);
					const zest_execution_details_t *exe_details = &grouped_pass->execution_details;
					const zest_execution_barriers_t *barriers = &exe_details->barriers;
					zest_uint acquire_size = zest_vec_size(barriers->acquire_image_barriers);
					zest_uint release_size = zest_vec_size(barriers->release_image_barriers);
					if (acquire_size == 1 && release_size == 1) {
						test->result += barriers->acquire_image_barriers[0].old_layout == zest_image_layout_undefined ? 0 : 1;
						test->result += barriers->acquire_image_barriers[0].new_layout == zest_image_layout_color_attachment_optimal ? 0 : 1;
						test->result += barriers->acquire_image_barriers[0].src_access_mask == zest_access_none ? 0 : 1;
						test->result += barriers->acquire_image_barriers[0].dst_access_mask == zest_access_color_attachment_write_bit ? 0 : 1;
						test->result += barriers->release_image_barriers[0].old_layout == zest_image_layout_color_attachment_optimal ? 0 : 1;
						test->result += barriers->release_image_barriers[0].new_layout == zest_image_layout_shader_read_only_optimal ? 0 : 1;
						test->result += barriers->release_image_barriers[0].src_access_mask == zest_access_color_attachment_write_bit ? 0 : 1;
						test->result += barriers->release_image_barriers[0].dst_access_mask == zest_access_shader_read_bit ? 0 : 1;
					}
				} else {
					test->result += 1;
				}
			} else {
				test->result += 1;
			}
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

void zest_WriteBufferCompute(const zest_command_list command_list, void *user_data) {
	ZestTests *tests = (ZestTests *)user_data;
	zest_resource_node write_buffer = zest_GetPassOutputResource(command_list, "Write Buffer");
	ZEST_ASSERT_HANDLE(write_buffer);


	const zest_uint local_size_x = 8;
	const zest_uint local_size_y = 8;

	zest_compute compute = zest_GetCompute(tests->compute_write);

	// Bind the pipeline once before the loop
	zest_cmd_BindComputePipeline(command_list, compute);

	TestPushConstants push;

	// Update push constants for the current dispatch
	// Note: You may need to update the BlurPushConstants struct to remove dst_mip_index
	push.index1 = zest_GetTransientBufferBindlessIndex(command_list, write_buffer);

	zest_cmd_SendPushConstants(command_list, &push, sizeof(TestPushConstants));

	zest_uint group_count_x = (1000 + local_size_x - 1) / local_size_x;

	//Dispatch the compute shader
	zest_cmd_DispatchCompute(command_list, group_count_x, 1, 1);
}

void zest_VerifyBufferCompute(const zest_command_list command_list, void *user_data) {
	ZestTests *tests = (ZestTests *)user_data;
	zest_resource_node write_buffer = zest_GetPassInputResource(command_list, "Write Buffer");
	zest_resource_node verify_buffer = zest_GetPassOutputResource(command_list, "Verify Buffer");
	ZEST_ASSERT_HANDLE(write_buffer);
	ZEST_ASSERT_HANDLE(verify_buffer);

	const zest_uint local_size_x = 8;
	const zest_uint local_size_y = 8;

	zest_descriptor_set sets[] = {
		zest_GetBindlessSet(tests->device)
	};

	zest_compute compute_verify = zest_GetCompute(tests->compute_verify);

	// Bind the pipeline once before the loop
	zest_cmd_BindComputePipeline(command_list, compute_verify);

	TestPushConstants push;

	// Update push constants for the current dispatch
	// Note: You may need to update the BlurPushConstants struct to remove dst_mip_index
	push.index1 = zest_GetTransientBufferBindlessIndex(command_list, write_buffer);
	push.index2 = zest_GetTransientBufferBindlessIndex(command_list, verify_buffer);

	zest_cmd_SendPushConstants(command_list, &push, sizeof(TestPushConstants));

	zest_uint group_count_x = (1000 + local_size_x - 1) / local_size_x;

	//Dispatch the compute shader
	zest_cmd_DispatchCompute(command_list, group_count_x, 1, 1);
}

/*
10. Buffer Write/Read:
* Pass A (Compute): Writes a specific data pattern into a storage buffer.
* Pass B (Compute): Reads from the buffer and verifies the data is correct (e.g., by writing a success/fail flag to another buffer that can be read by
  the CPU).
* Also tests executing and waiting to finish
*/
int test__buffer_read_write(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->compute_write)) {
		char shader_path[256];
		zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/buffer_write.comp", shader_path, sizeof(shader_path)), "buffer_write.spv", zest_compute_shader, NULL, 1);
		tests->compute_write = zest_CreateCompute(tests->device, "Buffer Write", shader);
		if (!zest_IsValidHandle((void*)&tests->compute_write)) {
			test->frame_count++;
			test->result = -1;
			return test->result;
		}
	}
	if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
		char shader_path[256];
		zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/buffer_verify.comp", shader_path, sizeof(shader_path)), "buffer_verify.spv", zest_compute_shader, NULL, 1);
		tests->compute_verify = zest_CreateCompute(tests->device, "Buffer Verify", shader);
		if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
			test->frame_count++;
			test->result = -1;
			return test->result;
		}
	}
	if (!tests->cpu_buffer) {
		zest_buffer_info_t storage_buffer_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
		tests->cpu_buffer = zest_CreateBuffer(tests->device, sizeof(TestResults), &storage_buffer_info);
		tests->cpu_buffer_index = zest_AcquireStorageBufferIndex(tests->device, tests->cpu_buffer);
	}
	zest_buffer_resource_info_t info = {};
	info.size = sizeof(TestData) * 1000;
	zest_execution_timeline timeline = zest_CreateExecutionTimeline(tests->device);
	if (zest_BeginCommandGraph(tests->context, "Buffer Read/Write")) {
		zest_resource_node write_buffer = zest_AddTransientBufferResource("Write Buffer", &info);
		zest_resource_node verify_buffer = zest_ImportBufferResource("Verify Buffer", tests->cpu_buffer, 0);

		zest_compute compute_write = zest_GetCompute(tests->compute_write);
		zest_compute compute_verify = zest_GetCompute(tests->compute_verify);

		zest_BeginComputePass("Write Pass");
		zest_ConnectOutput(write_buffer);
		zest_SetPassTask(zest_WriteBufferCompute, tests);
		zest_EndPass();

		zest_BeginComputePass("Verify Pass");
		zest_ConnectInput(write_buffer);
		zest_ConnectOutput(verify_buffer);
		zest_SetPassTask(zest_VerifyBufferCompute, tests);
		zest_EndPass();

		zest_SignalTimeline(timeline);
		zest_frame_graph frame_graph = zest_EndFrameGraph();
		zest_semaphore_status status = zest_FlushFrameGraph(frame_graph);
		if (status != zest_semaphore_status_success) {
			test->result = 1;
		}
		test->result |= zest_GetFrameGraphResult(frame_graph);
		TestData *test_data = (TestData *)zest_BufferData(tests->cpu_buffer);
		if (test_data->vec.x != 1.f) {
			test->result = 1;
		}
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Multi-Reader Barrier Test: Pass A writes to a resource. Passes B and C both read from that same resource. 
The graph should correctly synchronize this so B and C only execute after A is complete.
*/
int test__multi_reader_barrier(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Multi Reader Barrier", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_a = zest_AddTransientImageResource("Output A", &info);

			zest_pass_node pass_a = zest_BeginRenderPass("Pass A");
			zest_ConnectOutput(output_a);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_pass_node pass_b = zest_BeginRenderPass("Pass B");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(output_a);
			zest_EndPass();

			zest_pass_node pass_c = zest_BeginRenderPass("Pass C");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(output_a);
			zest_EndPass();
			frame_graph = zest_EndFrameGraph();
			test->result |= zest_GetFrameGraphResult(frame_graph);
			int failed = 0;
			if (zest_GetFrameGraphSubmissionCount(frame_graph) == 1) {
				if (zest_GetFrameGraphSubmissionBatchCount(frame_graph, 0) == 1) {
					const zest_submission_batch_t *batch = zest_GetFrameGraphSubmissionBatch(frame_graph, 0, 0);
					if (zest_vec_size(batch->pass_indices) == 2) {
						const zest_pass_group_t *pass_group_a = zest_GetFrameGraphFinalPass(frame_graph, batch->pass_indices[0]);
						const zest_pass_group_t *pass_group_b = zest_GetFrameGraphFinalPass(frame_graph, batch->pass_indices[1]);
						if (zest_vec_size(pass_group_a->passes) == 1 && zest_vec_size(pass_group_b->passes) == 2) {
							int check = pass_group_a->passes[0] == pass_a ? 1 : 0;
							check += pass_group_b->passes[0] == pass_b ? 1 : 0;
							check += pass_group_b->passes[1] == pass_c ? 1 : 0;
							failed = check == 3 ? 0 : 1;
						}
					}
				}
			}
			test->result |= failed;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->frame_count++;
	return test->result;
}

void zest_VerifyImageCompute(const zest_command_list command_list, void *user_data) {
	ZestTests *tests = (ZestTests *)user_data;
	zest_resource_node read_image = zest_GetPassInputResource(command_list, "Write Buffer");
	zest_resource_node verify_buffer = zest_GetPassOutputResource(command_list, "Verify Buffer");
	ZEST_ASSERT_HANDLE(read_image);
	ZEST_ASSERT_HANDLE(verify_buffer);

	const zest_uint local_size_x = 8;
	const zest_uint local_size_y = 8;

	zest_descriptor_set sets[] = {
		zest_GetBindlessSet(tests->device)
	};

	zest_compute compute_verify = zest_GetCompute(tests->compute_verify);

	// Bind the pipeline once before the loop
	zest_cmd_BindComputePipeline(command_list, compute_verify);

	TestPushConstants push;

	if (!tests->sampler.value) {
		tests->sampler = zest_CreateSampler(tests->device, &tests->sampler_info);
		zest_sampler sampler = zest_GetSampler(tests->sampler);
		tests->sampler_index = zest_AcquireSamplerIndex(tests->device, sampler);
	}

	// Update push constants for the current dispatch
	// Note: You may need to update the BlurPushConstants struct to remove dst_mip_index
	push.index1 = zest_GetTransientSampledImageBindlessIndex(command_list, read_image, zest_texture_2d_binding);
	push.index2 = tests->cpu_buffer_index;
	push.index3 = tests->sampler_index;
	push.index4 = zest_ScreenWidth(tests->context);
	push.index5 = zest_ScreenHeight(tests->context);

	zest_cmd_SendPushConstants(command_list, &push, sizeof(TestPushConstants));

	zest_uint group_count_x = (zest_ScreenWidth(tests->context) + local_size_x - 1) / local_size_x;
	zest_uint group_count_y = (zest_ScreenHeight(tests->context) + local_size_y - 1) / local_size_y;

	//Dispatch the compute shader
	zest_cmd_DispatchCompute(command_list, group_count_x, group_count_y, 1);
}


/*
Image Write / Read(Clear Color) :
* Pass A(Graphics) : Clears a transient image to a specific color.
* Pass B(Compute) : Reads the image pixels and verifies they match the clear color.
*/
int test__image_read_write(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
		char shader_path[256];
		zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_verify.comp", shader_path, sizeof(shader_path)), "image_verify.spv", zest_compute_shader, NULL, 1);
		tests->compute_verify = zest_CreateCompute(tests->device, "Image Verify", shader);
		if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
			test->frame_count++;
			test->result = 1;
			return test->result;
		}
	}
	if (!tests->cpu_buffer) {
		zest_buffer_info_t storage_buffer_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
		tests->cpu_buffer = zest_CreateBuffer(tests->device, sizeof(TestResults), &storage_buffer_info);
		tests->cpu_buffer_index = zest_AcquireStorageBufferIndex(tests->device, tests->cpu_buffer);
			
	}
	zest_image_resource_info_t image_info = {zest_format_r8g8b8a8_unorm};
	zest_execution_timeline timeline = zest_CreateExecutionTimeline(tests->device);
	if (zest_BeginCommandGraph(tests->context, "Image Read Write")) {
		zest_resource_node write_buffer = zest_AddTransientImageResource("Write Buffer", &image_info);
		zest_resource_node verify_buffer = zest_ImportBufferResource("Verify Buffer", tests->cpu_buffer, 0);
		zest_SetResourceClearColor(write_buffer, 0.0f, 1.0f, 1.0f, 1.0f);

		zest_compute compute_verify = zest_GetCompute(tests->compute_verify);

		zest_pass_node pass_a = zest_BeginRenderPass("Pass A");
		zest_ConnectOutput(write_buffer);
		zest_SetPassTask(zest_EmptyRenderPass, NULL);
		zest_EndPass();

		zest_pass_node verify_pass = zest_BeginComputePass("Pass B");
		zest_ConnectInput(write_buffer);
		zest_ConnectOutput(verify_buffer);
		zest_SetPassTask(zest_VerifyImageCompute, tests);
		zest_EndPass();

		zest_SignalTimeline(timeline);
		zest_frame_graph frame_graph = zest_EndFrameGraph();
		zest_semaphore_status status = zest_FlushFrameGraph(frame_graph);
		if (status != zest_semaphore_status_success) {
			test->result = 1;
		}

		TestData *test_data = (TestData *)zest_BufferData(tests->cpu_buffer);
		test->result |= zest_GetFrameGraphResult(frame_graph);
		if (test_data->vec.x == 0.f) {
			test->result = 1;
		}
		if (test_data->vec.y == 1.f) {
			test->result = 1;
		}
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

void zest_CopyImageTransfer(const zest_command_list command_list, void *user_data) {
	zest_resource_node source = zest_GetPassInputResource(command_list, "Copy Source");
	zest_resource_node destination = zest_GetPassOutputResource(command_list, "Write Buffer");
	zest_cmd_CopyImageMip(command_list, source, destination, 0, zest_shader_compute_stage);
}

/*
Transfer Image Output:
* Pass A(Transfer) : Copies a cyan imported image into a second imported image, with no zest_DoNotCull.
* Pass B(Compute) : Reads the copy and verifies it is cyan.
The copy is the transfer pass's output, so the pass must survive culling and run before the verify pass.
*/
int test__transfer_image_output(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
		char shader_path[256];
		zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_verify.comp", shader_path, sizeof(shader_path)), "image_verify.spv", zest_compute_shader, NULL, 1);
		tests->compute_verify = zest_CreateCompute(tests->device, "Image Verify", shader);
		if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
			test->frame_count++;
			test->result = 1;
			return test->result;
		}
	}
	if (!tests->cpu_buffer) {
		zest_buffer_info_t storage_buffer_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
		tests->cpu_buffer = zest_CreateBuffer(tests->device, sizeof(TestResults), &storage_buffer_info);
		tests->cpu_buffer_index = zest_AcquireStorageBufferIndex(tests->device, tests->cpu_buffer);
	}
	memset(zest_BufferData(tests->cpu_buffer), 0, sizeof(TestResults));

	zest_image_info_t source_info = zest_CreateImageInfo(16, 16);
	source_info.format = zest_format_r8g8b8a8_unorm;
	source_info.flags = zest_image_preset_texture | zest_image_flag_transfer_src;
	zest_image_handle source_handle = zest_CreateImage(tests->device, &source_info);
	zest_image_info_t destination_info = zest_CreateImageInfo(16, 16);
	destination_info.format = zest_format_r8g8b8a8_unorm;
	destination_info.flags = zest_image_preset_texture;
	zest_image_handle destination_handle = zest_CreateImage(tests->device, &destination_info);
	zest_image source = zest_GetImage(source_handle);
	zest_image destination = zest_GetImage(destination_handle);

	//The color image_verify.comp expects
	zest_uint cyan_pixels[16 * 16];
	for (int pixel = 0; pixel != 16 * 16; ++pixel) cyan_pixels[pixel] = 0xFFFFFF00u;
	if (!zest_CopyBitmapToImage(tests->device, cyan_pixels, sizeof(cyan_pixels), source, 16, 16)) test->result = 1;

	if (zest_BeginCommandGraph(tests->context, "Transfer Image Output")) {
		zest_resource_node source_node = zest_ImportImageResource("Copy Source", source, 0);
		//zest_VerifyImageCompute reads the image by this name
		zest_resource_node destination_node = zest_ImportImageResource("Write Buffer", destination, 0);
		zest_resource_node verify_buffer = zest_ImportBufferResource("Verify Buffer", tests->cpu_buffer, 0);

		zest_BeginTransferPass("Pass A");
		zest_ConnectInput(source_node);
		zest_ConnectOutput(destination_node);
		zest_SetPassTask(zest_CopyImageTransfer, NULL);
		zest_EndPass();

		zest_BeginComputePass("Pass B");
		zest_ConnectInput(destination_node);
		zest_ConnectOutput(verify_buffer);
		zest_SetPassTask(zest_VerifyImageCompute, tests);
		zest_EndPass();

		zest_frame_graph frame_graph = zest_EndFrameGraph();
		if (zest_FlushFrameGraphAndWait(frame_graph) != zest_semaphore_status_success) test->result = 1;
		test->result |= zest_GetFrameGraphResult(frame_graph);
		test->result |= zest_GetFrameGraphCulledPassesCount(frame_graph) != 0;

		TestData *test_data = (TestData *)zest_BufferData(tests->cpu_buffer);
		test->result |= test_data->vec.x != 1.f || test_data->vec.y != 0.f;
	}
	zest_FreeImageNow(source_handle);
	zest_FreeImageNow(destination_handle);
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

void zest_BlitImageTransfer(const zest_command_list command_list, void *user_data) {
	zest_resource_node source = zest_GetPassInputResource(command_list, "Copy Source");
	zest_resource_node destination = zest_GetPassOutputResource(command_list, "Write Buffer");
	zest_cmd_BlitImageMip(command_list, source, destination, 0, zest_shader_compute_stage);
}

/*
Transfer Queue Blit Report (Vulkan only, as D3D12 blits the same format on the copy queue):
* Pass A(Graphics) : Clears a transient image, and a second transient that pass C reads.
* Pass B(Transfer) : Blits mip 0 of the first image into a third transient with zest_cmd_BlitImageMip.
* Pass C(Graphics) : Reads the second transient and draws to the swapchain.
* Pass D(Graphics) : Reads the third transient.
B and C share a wave, so the blit runs on the transfer queue, which has no graphics: the blit is reported once and skipped.
*/
int test__transfer_queue_blit_report(ZestTests *tests, Test *test) {
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Transfer Queue Blit Report", 0)) {
			zest_image_resource_info_t image_info = { zest_format_r8g8b8a8_unorm, zest_resource_usage_hint_copyable, 16, 16 };
			zest_ImportSwapchainResource();
			zest_resource_node source = zest_AddTransientImageResource("Copy Source", &image_info);
			zest_resource_node side_target = zest_AddTransientImageResource("Side Target", &image_info);
			//zest_BlitImageTransfer writes the image by this name
			zest_resource_node destination = zest_AddTransientImageResource("Write Buffer", &image_info);
			zest_resource_node read_target = zest_AddTransientImageResource("Read Target", &image_info);
			zest_FlagResourceAsEssential(read_target);

			zest_BeginRenderPass("Blit Report Clear");
			zest_ConnectOutput(source);
			zest_ConnectOutput(side_target);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginTransferPass("Blit Report Blit");
			zest_ConnectInput(source);
			zest_ConnectOutput(destination);
			zest_SetPassTask(zest_BlitImageTransfer, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Blit Report Present");
			zest_ConnectInput(side_target);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			//A reader gives the blit's destination a usage its view can be created for
			zest_BeginRenderPass("Blit Report Read");
			zest_ConnectInput(destination);
			zest_ConnectOutput(read_target);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
		zest_bool blit_found = ZEST_FALSE;
		zest_bool blit_without_graphics = ZEST_FALSE;
		for (zest_uint pass_index = 0; pass_index != zest_GetFrameGraphFinalPassCount(frame_graph); ++pass_index) {
			const zest_pass_group_t *pass_group = zest_GetFrameGraphFinalPass(frame_graph, pass_index);
			if (strcmp(pass_group->passes[0]->name, "Blit Report Blit") != 0) continue;
			blit_found = ZEST_TRUE;
			blit_without_graphics = !(pass_group->compiled_queue_info.queue->queue_manager->type & zest_queue_graphics);
		}
		test->result |= blit_found ? 0 : 16;
		zest_WaitForIdleDevice(tests->device);
		if (blit_found && !blit_without_graphics) {
			ZEST_PRINT("\tSkipped: the transfer pass ran on a queue family with graphics, so there's no blit to report");
			test->result |= zest_GetValidationErrorCount(tests->device) != 0 ? 2 : 0;
			test->frame_count++;
			return test->result;
		}
	}
	test->result |= zest_GetValidationErrorCount(tests->device) != 1 ? 4 : 0;
	test->result |= !validation_error_contains(tests->device, "zest_cmd_BlitImageMip needs the graphics queue on Vulkan, and pass Blit Report Blit") ? 8 : 0;
	test->frame_count++;
	return test->result;
}

/*
Transfer Queue Mip Copy:
* Pass A(Graphics) : Clears a transient image to cyan, and a second transient that pass C reads.
* Pass B(Transfer) : Copies mip 0 of the cyan image into a third transient with zest_cmd_CopyImageMip, read by the compute stage.
* Pass C(Graphics) : Reads the second transient and draws to the swapchain.
* Pass D(Compute) : Reads the copy and verifies it is cyan.
B and C share a wave, so the copy runs on the transfer queue, which can't run the compute stage the copy names.
*/
int test__transfer_queue_mip_copy(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
		char shader_path[256];
		zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_verify.comp", shader_path, sizeof(shader_path)), "image_verify.spv", zest_compute_shader, NULL, 1);
		tests->compute_verify = zest_CreateCompute(tests->device, "Image Verify", shader);
		if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
			test->frame_count++;
			test->result = 1;
			return test->result;
		}
	}
	if (!tests->cpu_buffer) {
		zest_buffer_info_t storage_buffer_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
		tests->cpu_buffer = zest_CreateBuffer(tests->device, sizeof(TestResults), &storage_buffer_info);
		tests->cpu_buffer_index = zest_AcquireStorageBufferIndex(tests->device, tests->cpu_buffer);
	}
	memset(zest_BufferData(tests->cpu_buffer), 0, sizeof(TestResults));

	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Transfer Queue Mip Copy", 0)) {
			zest_image_resource_info_t image_info = { zest_format_r8g8b8a8_unorm, zest_resource_usage_hint_copyable };
			zest_ImportSwapchainResource();
			zest_resource_node source = zest_AddTransientImageResource("Copy Source", &image_info);
			zest_resource_node side_target = zest_AddTransientImageResource("Side Target", &image_info);
			//zest_CopyImageTransfer writes and zest_VerifyImageCompute reads the image by this name
			zest_resource_node copy = zest_AddTransientImageResource("Write Buffer", &image_info);
			zest_resource_node verify_buffer = zest_ImportBufferResource("Verify Buffer", tests->cpu_buffer, 0);
			zest_SetResourceClearColor(source, 0.0f, 1.0f, 1.0f, 1.0f);

			zest_BeginRenderPass("Mip Copy Clear");
			zest_ConnectOutput(source);
			zest_ConnectOutput(side_target);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginTransferPass("Mip Copy");
			zest_ConnectInput(source);
			zest_ConnectOutput(copy);
			zest_SetPassTask(zest_CopyImageTransfer, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Mip Copy Present");
			zest_ConnectInput(side_target);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginComputePass("Mip Copy Verify");
			zest_ConnectInput(copy);
			zest_ConnectOutput(verify_buffer);
			zest_SetPassTask(zest_VerifyImageCompute, tests);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
		zest_bool copy_found = ZEST_FALSE;
		zest_bool copy_without_graphics = ZEST_FALSE;
		for (zest_uint pass_index = 0; pass_index != zest_GetFrameGraphFinalPassCount(frame_graph); ++pass_index) {
			const zest_pass_group_t *pass_group = zest_GetFrameGraphFinalPass(frame_graph, pass_index);
			if (strcmp(pass_group->passes[0]->name, "Mip Copy") != 0) continue;
			copy_found = ZEST_TRUE;
			copy_without_graphics = pass_group->compiled_queue_info.queue_type == zest_queue_transfer && !(pass_group->compiled_queue_info.queue->queue_manager->type & zest_queue_graphics);
		}
		//The copy is still checked, but without a dedicated transfer family it doesn't test the limited stages
		if (copy_found && !copy_without_graphics) ZEST_PRINT("\tThe copy ran on a queue family with graphics, so the transfer queue's limited stages weren't tested");
		zest_WaitForIdleDevice(tests->device);
		TestData *test_data = (TestData *)zest_BufferData(tests->cpu_buffer);
		test->result |= test_data->vec.x != 1.f || test_data->vec.y != 0.f ? 4 : 0;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Depth Attachment Test:
* Pass A: Renders geometry with depth testing/writing enabled to a transient depth buffer.
* Pass B: Renders geometry that should be occluded by the objects from Pass A.
* Verify the final image shows correct occlusion.
*/
int test__depth_attachment(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
	zest_image_resource_info_t depth_info = { zest_format_depth };
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Blank Screen", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node depth = zest_AddTransientImageResource("Depth Buffer", &depth_info);
			zest_FlagResourceAsEssential(depth);
			zest_BeginRenderPass("Draw Nothing");
			zest_ConnectSwapChainOutput();
			zest_ConnectOutput(depth);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_SetSwapchainClearColor(tests->context, 0.0f, 0.1f, 0.2f, 1.0f);
			zest_EndPass();
			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result = 1;
		if (zest_GetFrameGraphFinalPassCount(frame_graph) == 1) {
			const zest_pass_group_t *pass_group = zest_GetFrameGraphFinalPass(frame_graph, 0);
			if (zest_vec_size(pass_group->execution_details.color_attachments) == 1) {
				zest_rendering_attachment_info_t swapchain_resource = pass_group->execution_details.color_attachments[0];
				zest_rendering_attachment_info_t depth_resource = pass_group->execution_details.depth_attachment;
				if (swapchain_resource.image_view && depth_resource.image_view) {
					test->result = 0;
				}
			}
		}
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

void zest_TransferBuffer(const zest_command_list command_list, void *user_data) {
	zest_resource_node write_buffer = zest_GetPassOutputResource(command_list, "Output B");
	float dummy_data[1024];
	for (int i = 0; i != 1024; i++) {
		dummy_data[i] = (float)i;
	}
	zest_buffer staging_buffer = zest_CreateStagingBuffer(command_list->device, sizeof(float) * 1024, dummy_data);
	zest_cmd_CopyBuffer(command_list, staging_buffer, write_buffer->storage_buffer, write_buffer->storage_buffer->size);
}

void zest_WriteImageCompute(const zest_command_list command_list, void *user_data) {
	ZestTests *tests = (ZestTests *)user_data;
	zest_resource_node write_buffer = zest_GetPassOutputResource(command_list, "Output A");
	ZEST_ASSERT_HANDLE(write_buffer);

	const zest_uint local_size_x = 8;
	const zest_uint local_size_y = 8;

	zest_descriptor_set sets[] = {
		zest_GetBindlessSet(tests->device)
	};

	zest_compute compute_write = zest_GetCompute(tests->compute_write);

	// Bind the pipeline once before the loop
	zest_cmd_BindComputePipeline(command_list, compute_write);

	TestPushConstants push;

	if (!tests->sampler.value) {
		tests->sampler = zest_CreateSampler(tests->device, &tests->sampler_info);
		zest_sampler sampler = zest_GetSampler(tests->sampler);
		tests->sampler_index = zest_AcquireSamplerIndex(tests->device, sampler);
	}

	// Update push constants for the current dispatch
	// Note: You may need to update the BlurPushConstants struct to remove dst_mip_index
	push.index1 = zest_GetTransientSampledImageBindlessIndex(command_list, write_buffer, zest_storage_image_binding);

	zest_cmd_SendPushConstants(command_list, &push, sizeof(TestPushConstants));

	zest_image_info_t image_desc = zest_GetResourceImageDescription(write_buffer);
	zest_uint group_count_x = (image_desc.extent.width + local_size_x - 1) / local_size_x;
	zest_uint group_count_y = (image_desc.extent.height + local_size_y - 1) / local_size_y;

	//Dispatch the compute shader
	zest_cmd_DispatchCompute(command_list, group_count_x, group_count_y, 1);
}


/*
Multi-Queue Synchronization:
* Pass A (Compute Queue): Processes data in a buffer
* Pass B (Transfer Queue): Transfers data to a buffer
* Pass C (Graphics Queue): Uses the compute buffer as a vertex buffer for rendering.
* The graph must handle the queue ownership transfer and synchronization (semaphores). It must also run fine
* if the only queue available is the graphics queue.
*/
int test__multi_queue_sync(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->compute_write)) {
		char shader_path[256];
		zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_write2.comp", shader_path, sizeof(shader_path)), "image_write.spv", zest_compute_shader, NULL, 1);
		tests->compute_write = zest_CreateCompute(tests->device, "Buffer Write", shader);
		if (!zest_IsValidHandle((void*)&tests->compute_write)) {
			test->frame_count++;
			test->result = 1;
			return test->result;
		}
	}

	zest_SetSwapchainClearColor(tests->context, 0.f, .1f, .2f, 1.f);
	zest_image_resource_info_t image_info = { zest_format_r8g8b8a8_unorm };
	zest_buffer_resource_info_t buffer_info = {};
	buffer_info.size = sizeof(float) * 1024;
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Multi Queue Sync", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_a = zest_AddTransientImageResource("Output A", &image_info);
			zest_resource_node output_b = zest_AddTransientBufferResource("Output B", &buffer_info);

			zest_compute compute_write = zest_GetCompute(tests->compute_write);

			zest_BeginComputePass("Pass A");
			zest_ConnectOutput(output_a);
			zest_SetPassTask(zest_WriteImageCompute, tests);
			zest_EndPass();

			zest_BeginTransferPass("Pass B");
			zest_ConnectOutput(output_b);
			zest_SetPassTask(zest_TransferBuffer, tests);
			zest_EndPass();

			zest_BeginRenderPass("Pass C");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(output_a);
			zest_ConnectInput(output_b);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		//zest_PrintCompiledFrameGraph(frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

#define HANDOFF_WORD_COUNT 256

struct MultiQueueHandoff {
	zest_buffer staging_buffer;
	zest_buffer result_buffer;
	int cache_hits;
};

static void handoff_transfer_task(const zest_command_list command_list, void *user_data) {
	MultiQueueHandoff *handoff = (MultiQueueHandoff *)user_data;
	zest_resource_node result = zest_GetPassOutputResource(command_list, "Handoff Buffer");
	zest_cmd_CopyBuffer(command_list, handoff->staging_buffer, result->storage_buffer, sizeof(zest_uint) * HANDOFF_WORD_COUNT);
}

/*
Multi Queue Cached Handoff:
* Pass A(Graphics) : Clears a transient image to cyan.
* Pass B(Compute) : Writes red into a second transient image.
* Pass C(Transfer) : Copies a word pattern into an imported buffer.
* Pass D(Compute) : Reads the cyan image and verifies it.
* Pass E(Graphics) : Reads the red image and the buffer, and draws to the swapchain.
A, B and C share a wave on three queues, and D and E share the next, so images cross from graphics to compute and from compute to
graphics, and the buffer from transfer to graphics. The graph is cached and replayed for more frames than there are frames in flight.
The images are transient, so every replay starts them from undefined.
*/
int test__multi_queue_cached_handoff(ZestTests *tests, Test *test) {
	static MultiQueueHandoff handoff;
	if (test->frame_count == 0) {
		memset(&handoff, 0, sizeof(handoff));
		char shader_path[256];
		if (!zest_IsValidHandle((void*)&tests->compute_write)) {
			zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_write2.comp", shader_path, sizeof(shader_path)), "image_write.spv", zest_compute_shader, NULL, 1);
			tests->compute_write = zest_CreateCompute(tests->device, "Buffer Write", shader);
		}
		if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
			zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_verify.comp", shader_path, sizeof(shader_path)), "image_verify.spv", zest_compute_shader, NULL, 1);
			tests->compute_verify = zest_CreateCompute(tests->device, "Image Verify", shader);
		}
		if (!tests->cpu_buffer) {
			zest_buffer_info_t storage_buffer_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
			tests->cpu_buffer = zest_CreateBuffer(tests->device, sizeof(TestResults), &storage_buffer_info);
			tests->cpu_buffer_index = zest_AcquireStorageBufferIndex(tests->device, tests->cpu_buffer);
		}
		zest_uint words[HANDOFF_WORD_COUNT];
		for (int word = 0; word != HANDOFF_WORD_COUNT; ++word) words[word] = 0xA5000000u | (zest_uint)word;
		handoff.staging_buffer = zest_CreateStagingBuffer(tests->device, sizeof(words), words);
		zest_buffer_info_t result_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
		handoff.result_buffer = zest_CreateBuffer(tests->device, sizeof(words), &result_info);
		if (!zest_IsValidHandle((void*)&tests->compute_write) || !zest_IsValidHandle((void*)&tests->compute_verify) || !tests->cpu_buffer || !handoff.staging_buffer || !handoff.result_buffer) {
			test->result |= 1;
		} else {
			memset(zest_BufferData(handoff.result_buffer), 0, sizeof(words));
			memset(zest_BufferData(tests->cpu_buffer), 0, sizeof(TestResults));
		}
	}

	if (!test->result) {
		zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
			if (frame_graph) {
				handoff.cache_hits++;
			} else if (zest_BeginFrameGraph(tests->context, "Multi Queue Cached Handoff", &cache_key)) {
				zest_image_resource_info_t image_info = { zest_format_r8g8b8a8_unorm };
				zest_ImportSwapchainResource();
				//zest_VerifyImageCompute reads "Write Buffer" and zest_WriteImageCompute writes "Output A"
				zest_resource_node cyan_image = zest_AddTransientImageResource("Write Buffer", &image_info);
				zest_resource_node red_image = zest_AddTransientImageResource("Output A", &image_info);
				zest_resource_node handoff_buffer = zest_ImportBufferResource("Handoff Buffer", handoff.result_buffer, 0);
				zest_resource_node verify_buffer = zest_ImportBufferResource("Verify Buffer", tests->cpu_buffer, 0);
				zest_SetResourceClearColor(cyan_image, 0.0f, 1.0f, 1.0f, 1.0f);

				zest_BeginRenderPass("Handoff Clear");
				zest_ConnectOutput(cyan_image);
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginComputePass("Handoff Compute");
				zest_ConnectOutput(red_image);
				zest_SetPassTask(zest_WriteImageCompute, tests);
				zest_EndPass();

				zest_BeginTransferPass("Handoff Transfer");
				zest_ConnectOutput(handoff_buffer);
				zest_SetPassTask(handoff_transfer_task, &handoff);
				zest_EndPass();

				zest_BeginComputePass("Handoff Verify");
				zest_ConnectInput(cyan_image);
				zest_ConnectOutput(verify_buffer);
				zest_SetPassTask(zest_VerifyImageCompute, tests);
				zest_EndPass();

				zest_BeginRenderPass("Handoff Render");
				zest_ConnectInput(red_image);
				zest_ConnectInput(handoff_buffer);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
			test->result |= zest_GetFrameGraphResult(frame_graph);
		}
		test->result |= zest_GetValidationErrorCount(tests->device);
	}
	test->frame_count++;

	if (test->frame_count >= test->run_count || test->result) {
		test->frame_count = test->run_count;
		zest_WaitForIdleDevice(tests->device);
		if (!test->result) {
			test->result |= handoff.cache_hits != test->run_count - 1 ? 2 : 0;
			//image_verify.comp sets y when the image isn't cyan, so a failure in any frame stays visible
			TestData *test_data = (TestData *)zest_BufferData(tests->cpu_buffer);
			test->result |= test_data->vec.x != 1.f || test_data->vec.y != 0.f ? 4 : 0;
			const zest_uint *words = (const zest_uint *)zest_BufferData(handoff.result_buffer);
			for (int word = 0; word != HANDOFF_WORD_COUNT; ++word) {
				if (words[word] != (0xA5000000u | (zest_uint)word)) {
					test->result |= 8;
					break;
				}
			}
			test->result |= zest_GetValidationErrorCount(tests->device);
		}
		if (handoff.staging_buffer) zest_FreeBufferNow(handoff.staging_buffer);
		if (handoff.result_buffer) zest_FreeBufferNow(handoff.result_buffer);
	}
	return test->result;
}

struct CachedImportedImage {
	MultiQueueHandoff handoff;
	zest_image_handle write_image;
};

static zest_bool cached_image_pixels_are(zest_device device, zest_image image, zest_uint expected) {
	zest_uint pixels[16 * 16];
	memset(pixels, 0, sizeof(pixels));
	if (!zest_CopyImageToBitmap(device, image, pixels)) return ZEST_FALSE;
	for (int pixel = 0; pixel != 16 * 16; ++pixel) {
		if (pixels[pixel] != expected) {
			ZEST_PRINT("\tPixel %i is 0x%08x, expected 0x%08x", pixel, pixels[pixel], expected);
			return ZEST_FALSE;
		}
	}
	return ZEST_TRUE;
}

/*
Cached Imported Image:
* Pass A(Compute) : Writes red into an imported storage image.
* Pass B(Transfer) : Copies a word pattern into an imported buffer, only in the async version.
* Pass C(Graphics) : Reads the image (and the buffer) and draws to the swapchain.
Without the transfer pass every pass runs on the graphics queue. With it, A and B share a wave on the compute and transfer queues.
The graph is cached and replayed for more frames than there are frames in flight, so from the second frame the compute pass's first
use of the image starts from the layout the previous frame's render pass left it in.
*/
static int cached_imported_image_run(ZestTests *tests, Test *test, zest_bool async) {
	static CachedImportedImage cached;
	if (test->frame_count == 0) {
		memset(&cached, 0, sizeof(cached));
		if (!zest_IsValidHandle((void*)&tests->compute_write)) {
			char shader_path[256];
			zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_write2.comp", shader_path, sizeof(shader_path)), "image_write.spv", zest_compute_shader, NULL, 1);
			tests->compute_write = zest_CreateCompute(tests->device, "Buffer Write", shader);
		}
		zest_image_info_t write_info = zest_CreateImageInfo(16, 16);
		write_info.format = zest_format_r8g8b8a8_unorm;
		write_info.flags = zest_image_preset_storage | zest_image_flag_transfer_src;
		cached.write_image = zest_CreateImage(tests->device, &write_info);
		zest_uint words[HANDOFF_WORD_COUNT];
		for (int word = 0; word != HANDOFF_WORD_COUNT; ++word) words[word] = 0xA5000000u | (zest_uint)word;
		cached.handoff.staging_buffer = zest_CreateStagingBuffer(tests->device, sizeof(words), words);
		zest_buffer_info_t result_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
		cached.handoff.result_buffer = zest_CreateBuffer(tests->device, sizeof(words), &result_info);
		if (!zest_IsValidHandle((void*)&tests->compute_write) || !zest_GetImage(cached.write_image) || !cached.handoff.staging_buffer || !cached.handoff.result_buffer) {
			test->result |= 1;
		} else {
			memset(zest_BufferData(cached.handoff.result_buffer), 0, sizeof(words));
		}
	}

	if (!test->result) {
		zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
			if (frame_graph) {
				cached.handoff.cache_hits++;
			} else if (zest_BeginFrameGraph(tests->context, async ? "Cached Imported Image Async" : "Cached Imported Image", &cache_key)) {
				zest_ImportSwapchainResource();
				//zest_WriteImageCompute writes the image by this name
				zest_resource_node write_node = zest_ImportImageResource("Output A", zest_GetImage(cached.write_image), 0);
				zest_resource_node buffer_node = async ? zest_ImportBufferResource("Handoff Buffer", cached.handoff.result_buffer, 0) : NULL;

				zest_BeginComputePass("Cached Image Compute");
				zest_ConnectOutput(write_node);
				zest_SetPassTask(zest_WriteImageCompute, tests);
				zest_EndPass();

				if (async) {
					zest_BeginTransferPass("Cached Image Transfer");
					zest_ConnectOutput(buffer_node);
					zest_SetPassTask(handoff_transfer_task, &cached.handoff);
					zest_EndPass();
				}

				zest_BeginRenderPass("Cached Image Render");
				zest_ConnectInput(write_node);
				if (async) zest_ConnectInput(buffer_node);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
			test->result |= zest_GetFrameGraphResult(frame_graph);
		}
		test->result |= zest_GetValidationErrorCount(tests->device);
	}
	test->frame_count++;

	if (test->frame_count >= test->run_count || test->result) {
		test->frame_count = test->run_count;
		zest_WaitForIdleDevice(tests->device);
		if (!test->result) {
			test->result |= cached.handoff.cache_hits != test->run_count - 1 ? 2 : 0;
			//image_write2 stores (1, 0, 0, 0)
			test->result |= !cached_image_pixels_are(tests->device, zest_GetImage(cached.write_image), 0x000000FFu) ? 4 : 0;
			if (async) {
				const zest_uint *words = (const zest_uint *)zest_BufferData(cached.handoff.result_buffer);
				for (int word = 0; word != HANDOFF_WORD_COUNT; ++word) {
					if (words[word] != (0xA5000000u | (zest_uint)word)) {
						test->result |= 8;
						break;
					}
				}
			}
			test->result |= zest_GetValidationErrorCount(tests->device);
		}
		if (cached.write_image.value) zest_FreeImageNow(cached.write_image);
		if (cached.handoff.staging_buffer) zest_FreeBufferNow(cached.handoff.staging_buffer);
		if (cached.handoff.result_buffer) zest_FreeBufferNow(cached.handoff.result_buffer);
	}
	return test->result;
}

int test__cached_imported_image(ZestTests *tests, Test *test) {
	return cached_imported_image_run(tests, test, ZEST_FALSE);
}

int test__cached_imported_image_async(ZestTests *tests, Test *test) {
	return cached_imported_image_run(tests, test, ZEST_TRUE);
}

struct ImportedHandback {
	zest_image_handle destination;
	int cache_hits;
	zest_bool same_queue_family;
};

/*
Multi Queue Imported Handback:
* Pass A(Graphics) : Clears a transient image to cyan, and a second transient that pass C reads.
* Pass B(Transfer) : Copies mip 0 of the cyan image into a freshly created imported image.
* Pass C(Graphics) : Reads the second transient and draws to the swapchain.
* Pass D(Compute) : Reads the imported image and verifies it is cyan.
B and C share a wave, so the copy runs on the transfer queue, and D runs on the graphics queue in the next wave. The imported image's
graph starts on the transfer queue and ends on the graphics queue, so every execution hands it back to the transfer queue for the next.
*/
int test__multi_queue_imported_handback(ZestTests *tests, Test *test) {
	static ImportedHandback handback;
	if (test->frame_count == 0) {
		memset(&handback, 0, sizeof(handback));
		if (!zest_IsValidHandle((void*)&tests->compute_verify)) {
			char shader_path[256];
			zest_shader_handle shader = zest_CreateShaderFromFile(tests->device, TestShaderPath(tests->device, "tests/shaders/glsl/image_verify.comp", shader_path, sizeof(shader_path)), "image_verify.spv", zest_compute_shader, NULL, 1);
			tests->compute_verify = zest_CreateCompute(tests->device, "Image Verify", shader);
		}
		if (!tests->cpu_buffer) {
			zest_buffer_info_t storage_buffer_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
			tests->cpu_buffer = zest_CreateBuffer(tests->device, sizeof(TestResults), &storage_buffer_info);
			tests->cpu_buffer_index = zest_AcquireStorageBufferIndex(tests->device, tests->cpu_buffer);
		}
		zest_image_info_t destination_info = zest_CreateImageInfo(16, 16);
		destination_info.format = zest_format_r8g8b8a8_unorm;
		destination_info.flags = zest_image_preset_texture;
		handback.destination = zest_CreateImage(tests->device, &destination_info);
		if (!zest_IsValidHandle((void*)&tests->compute_verify) || !tests->cpu_buffer || !zest_GetImage(handback.destination)) {
			test->result |= 1;
		} else {
			memset(zest_BufferData(tests->cpu_buffer), 0, sizeof(TestResults));
		}
	}

	if (!test->result) {
		zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
			if (frame_graph) {
				handback.cache_hits++;
			} else if (zest_BeginFrameGraph(tests->context, "Multi Queue Imported Handback", &cache_key)) {
				zest_image_resource_info_t image_info = { zest_format_r8g8b8a8_unorm, zest_resource_usage_hint_copyable, 16, 16 };
				zest_ImportSwapchainResource();
				zest_resource_node source = zest_AddTransientImageResource("Copy Source", &image_info);
				zest_resource_node side_target = zest_AddTransientImageResource("Side Target", &image_info);
				//zest_CopyImageTransfer writes and zest_VerifyImageCompute reads the image by this name
				zest_resource_node destination = zest_ImportImageResource("Write Buffer", zest_GetImage(handback.destination), 0);
				zest_resource_node verify_buffer = zest_ImportBufferResource("Verify Buffer", tests->cpu_buffer, 0);
				zest_SetResourceClearColor(source, 0.0f, 1.0f, 1.0f, 1.0f);

				zest_BeginRenderPass("Handback Clear");
				zest_ConnectOutput(source);
				zest_ConnectOutput(side_target);
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginTransferPass("Handback Copy");
				zest_ConnectInput(source);
				zest_ConnectOutput(destination);
				zest_SetPassTask(zest_CopyImageTransfer, NULL);
				zest_EndPass();

				zest_BeginRenderPass("Handback Present");
				zest_ConnectInput(side_target);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginComputePass("Handback Verify");
				zest_ConnectInput(destination);
				zest_ConnectOutput(verify_buffer);
				zest_SetPassTask(zest_VerifyImageCompute, tests);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
			test->result |= zest_GetFrameGraphResult(frame_graph);
			//Without a transfer queue family of its own, the copy runs where the verify does and nothing is handed back
			zest_uint copy_family = ZEST_QUEUE_FAMILY_IGNORED;
			zest_uint verify_family = ZEST_QUEUE_FAMILY_IGNORED;
			for (zest_uint pass_index = 0; pass_index != zest_GetFrameGraphFinalPassCount(frame_graph); ++pass_index) {
				const zest_pass_group_t *pass_group = zest_GetFrameGraphFinalPass(frame_graph, pass_index);
				if (strcmp(pass_group->passes[0]->name, "Handback Copy") == 0) copy_family = pass_group->compiled_queue_info.queue_family_index;
				if (strcmp(pass_group->passes[0]->name, "Handback Verify") == 0) verify_family = pass_group->compiled_queue_info.queue_family_index;
			}
			if (copy_family != ZEST_QUEUE_FAMILY_IGNORED && copy_family == verify_family) handback.same_queue_family = ZEST_TRUE;
		}
		test->result |= zest_GetValidationErrorCount(tests->device);
	}
	test->frame_count++;

	if (test->frame_count >= test->run_count || test->result) {
		test->frame_count = test->run_count;
		zest_WaitForIdleDevice(tests->device);
		if (!test->result) {
			test->result |= handback.cache_hits != test->run_count - 1 ? 2 : 0;
			//image_verify.comp sets y when the image isn't cyan, so a failure in any frame stays visible
			TestData *test_data = (TestData *)zest_BufferData(tests->cpu_buffer);
			test->result |= test_data->vec.x != 1.f || test_data->vec.y != 0.f ? 4 : 0;
			test->result |= zest_GetValidationErrorCount(tests->device);
		}
		if (handback.same_queue_family) ZEST_PRINT("\tThe copy ran on the same queue family as the verify, so nothing was handed back");
		if (handback.destination.value) zest_FreeImageNow(handback.destination);
	}
	return test->result;
}

#define SHARED_READER_WIDTH 1920
#define SHARED_READER_HEIGHT 1080
#define SHARED_READER_FRAMES 120
#define SHARED_READER_RESULT_WORDS (4 + SHARED_READER_FRAMES)

//Integers below 2048, so rgba16f holds every value exactly. Flat, noisy and graded 32 pixel tiles, so DCC compresses some blocks and not others
#define SHARED_READER_PATTERN_GLSL \
	"vec4 shared_reader_pattern(uint x, uint y) {\n" \
	"	uint hash = (x * 73856093u) ^ (y * 19349663u);\n" \
	"	hash ^= hash >> 13; hash *= 0x5bd1e995u; hash ^= hash >> 15;\n" \
	"	uint tile = ((x >> 5) ^ (y >> 5)) & 3u;\n" \
	"	if (tile == 0u) return vec4(1.0, 2.0, 3.0, 1.0);\n" \
	"	if (tile == 1u) return vec4(float(hash & 1023u), float((hash >> 10) & 1023u), float((hash >> 20) & 1023u), 1.0);\n" \
	"	if (tile == 2u) return vec4(float(x), float(y), float((x + y) & 1023u), 1.0);\n" \
	"	return vec4(8.0, 16.0, 32.0, 1.0);\n" \
	"}\n"

#define SHARED_READER_PATTERN_HLSL \
	"float4 shared_reader_pattern(uint x, uint y) {\n" \
	"	uint hash = (x * 73856093u) ^ (y * 19349663u);\n" \
	"	hash ^= hash >> 13; hash *= 0x5bd1e995u; hash ^= hash >> 15;\n" \
	"	uint tile = ((x >> 5) ^ (y >> 5)) & 3u;\n" \
	"	if (tile == 0u) return float4(1.0, 2.0, 3.0, 1.0);\n" \
	"	if (tile == 1u) return float4(float(hash & 1023u), float((hash >> 10) & 1023u), float((hash >> 20) & 1023u), 1.0);\n" \
	"	if (tile == 2u) return float4(float(x), float(y), float((x + y) & 1023u), 1.0);\n" \
	"	return float4(8.0, 16.0, 32.0, 1.0);\n" \
	"}\n"

static const char *shared_reader_vertex_glsl =
	"#version 450\n"
	"void main() {\n"
	"	vec2 corner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);\n"
	"	gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);\n"
	"}\n";

static const char *shared_reader_vertex_hlsl =
	"float4 main(uint vertex_index : SV_VertexID) : SV_Position {\n"
	"	float2 corner = float2((vertex_index << 1) & 2, vertex_index & 2);\n"
	"	return float4(corner * 2.0 - 1.0, 0.0, 1.0);\n"
	"}\n";

static const char *shared_reader_pattern_glsl =
	"#version 450\n"
	"layout(location = 0) out vec4 out_color;\n"
	SHARED_READER_PATTERN_GLSL
	"void main() { out_color = shared_reader_pattern(uint(gl_FragCoord.x), uint(gl_FragCoord.y)); }\n";

static const char *shared_reader_pattern_hlsl =
	SHARED_READER_PATTERN_HLSL
	"float4 main(float4 position : SV_Position) : SV_Target0 { return shared_reader_pattern(uint(position.x), uint(position.y)); }\n";

static const char *shared_reader_present_glsl =
	"#version 450\n"
	"#extension GL_EXT_nonuniform_qualifier : require\n"
	"#extension GL_EXT_samplerless_texture_functions : require\n"
	"layout(location = 0) out vec4 out_color;\n"
	"layout(push_constant) uniform push_block { uint texture_index; uint result_index; uint width; uint height; uint frame; } push;\n"
	"layout(set = 0, binding = 3) uniform texture2DArray textures[];\n"
	"void main() {\n"
	"	ivec2 pixel = min(ivec2(gl_FragCoord.xy), ivec2(push.width - 1, push.height - 1));\n"
	"	vec4 value = texelFetch(textures[nonuniformEXT(push.texture_index)], ivec3(pixel, 0), 0);\n"
	"	out_color = vec4(value.xyz / 2048.0, 1.0);\n"
	"}\n";

static const char *shared_reader_present_hlsl =
	"cbuffer zest_push : register(b0, space0) { uint texture_index; uint result_index; uint width; uint height; uint frame; };\n"
	"Texture2DArray zest_texture_arrays[] : register(t0, space103);\n"
	"float4 main(float4 position : SV_Position) : SV_Target0 {\n"
	"	int2 pixel = min(int2(position.xy), int2(width - 1, height - 1));\n"
	"	float4 value = zest_texture_arrays[NonUniformResourceIndex(texture_index)].Load(int4(pixel, 0, 0));\n"
	"	return float4(value.xyz / 2048.0, 1.0);\n"
	"}\n";

//Words: groups checked times 64, mismatches, first and last mismatching pixel index, then mismatches per frame
static const char *shared_reader_check_glsl =
	"#version 450\n"
	"#extension GL_EXT_nonuniform_qualifier : require\n"
	"#extension GL_EXT_samplerless_texture_functions : require\n"
	"layout(local_size_x = 8, local_size_y = 8) in;\n"
	"layout(push_constant) uniform push_block { uint texture_index; uint result_index; uint width; uint height; uint frame; } push;\n"
	"layout(set = 0, binding = 3) uniform texture2DArray textures[];\n"
	"layout(std430, set = 0, binding = 5) buffer result_buffer { uint checked; uint mismatches; uint first_mismatch; uint last_mismatch; uint frame_mismatches[]; } results[];\n"
	SHARED_READER_PATTERN_GLSL
	"void main() {\n"
	"	uvec2 pixel = gl_GlobalInvocationID.xy;\n"
	"	if (gl_LocalInvocationIndex == 0) atomicAdd(results[push.result_index].checked, 64);\n"
	"	if (pixel.x >= push.width || pixel.y >= push.height) return;\n"
	"	vec4 value = texelFetch(textures[nonuniformEXT(push.texture_index)], ivec3(pixel, 0), 0);\n"
	"	if (value != shared_reader_pattern(pixel.x, pixel.y)) {\n"
	"		uint pixel_index = pixel.y * push.width + pixel.x;\n"
	"		atomicAdd(results[push.result_index].mismatches, 1);\n"
	"		atomicMin(results[push.result_index].first_mismatch, pixel_index);\n"
	"		atomicMax(results[push.result_index].last_mismatch, pixel_index);\n"
	"		atomicAdd(results[push.result_index].frame_mismatches[push.frame], 1);\n"
	"	}\n"
	"}\n";

static const char *shared_reader_check_hlsl =
	"cbuffer zest_push : register(b0, space0) { uint texture_index; uint result_index; uint width; uint height; uint frame; };\n"
	"Texture2DArray zest_texture_arrays[] : register(t0, space103);\n"
	"RWByteAddressBuffer zest_rw_buffers[] : register(u0, space105);\n"
	SHARED_READER_PATTERN_HLSL
	"[numthreads(8, 8, 1)]\n"
	"void main(uint3 pixel : SV_DispatchThreadID, uint local_index : SV_GroupIndex) {\n"
	"	if (local_index == 0) zest_rw_buffers[NonUniformResourceIndex(result_index)].InterlockedAdd(0, 64);\n"
	"	if (pixel.x >= width || pixel.y >= height) return;\n"
	"	float4 value = zest_texture_arrays[NonUniformResourceIndex(texture_index)].Load(int4(pixel.xy, 0, 0));\n"
	"	if (any(value != shared_reader_pattern(pixel.x, pixel.y))) {\n"
	"		uint pixel_index = pixel.y * width + pixel.x;\n"
	"		uint previous;\n"
	"		zest_rw_buffers[NonUniformResourceIndex(result_index)].InterlockedAdd(4, 1, previous);\n"
	"		zest_rw_buffers[NonUniformResourceIndex(result_index)].InterlockedMin(8, pixel_index, previous);\n"
	"		zest_rw_buffers[NonUniformResourceIndex(result_index)].InterlockedMax(12, pixel_index, previous);\n"
	"		zest_rw_buffers[NonUniformResourceIndex(result_index)].InterlockedAdd(16 + frame * 4, 1, previous);\n"
	"	}\n"
	"}\n";

struct SharedReaderPush {
	zest_uint texture_index;
	zest_uint result_index;
	zest_uint width;
	zest_uint height;
	zest_uint frame;
};

struct SharedReaderState {
	zest_shader_handle vertex_shader;
	zest_shader_handle pattern_shader;
	zest_shader_handle present_shader;
	zest_shader_handle check_shader;
	zest_pipeline_template pattern_pipeline;
	zest_pipeline_template present_pipeline;
	zest_compute_handle check;
	zest_buffer result_buffer;
	zest_uint result_index;
	zest_uint frame;
	int executed_frames;
	zest_device_queue_type check_queue_type;
};

static void shared_reader_draw_task(const zest_command_list command_list, void *user_data) {
	SharedReaderState *state = (SharedReaderState *)user_data;
	zest_viewport_t viewport = zest_CreateViewport(0.f, 0.f, (float)SHARED_READER_WIDTH, (float)SHARED_READER_HEIGHT, 0.f, 1.f);
	zest_scissor_rect_t scissor = zest_CreateRect2D(SHARED_READER_WIDTH, SHARED_READER_HEIGHT, 0, 0);
	zest_cmd_ViewPort(command_list, &viewport);
	zest_cmd_Scissor(command_list, &scissor);
	zest_pipeline pipeline = zest_GetPipeline(state->pattern_pipeline, command_list);
	if (!pipeline) return;
	zest_cmd_BindPipeline(command_list, pipeline);
	zest_cmd_Draw(command_list, 3, 1, 0, 0);
}

static void shared_reader_present_task(const zest_command_list command_list, void *user_data) {
	SharedReaderState *state = (SharedReaderState *)user_data;
	zest_resource_node target = zest_GetPassInputResource(command_list, "Shared Reader Target");
	zest_cmd_SetScreenSizedViewport(command_list, 0.f, 1.f);
	zest_pipeline pipeline = zest_GetPipeline(state->present_pipeline, command_list);
	if (!pipeline) return;
	SharedReaderPush push = { zest_GetTransientSampledImageBindlessIndex(command_list, target, zest_texture_array_binding), 0, SHARED_READER_WIDTH, SHARED_READER_HEIGHT, 0 };
	zest_cmd_BindPipeline(command_list, pipeline);
	zest_cmd_SendPushConstants(command_list, &push, sizeof(push));
	zest_cmd_Draw(command_list, 3, 1, 0, 0);
}

static void shared_reader_check_task(const zest_command_list command_list, void *user_data) {
	SharedReaderState *state = (SharedReaderState *)user_data;
	zest_resource_node target = zest_GetPassInputResource(command_list, "Shared Reader Target");
	SharedReaderPush push = { zest_GetTransientSampledImageBindlessIndex(command_list, target, zest_texture_array_binding), state->result_index, SHARED_READER_WIDTH, SHARED_READER_HEIGHT, state->frame };
	zest_cmd_BindComputePipeline(command_list, zest_GetCompute(state->check));
	zest_cmd_SendPushConstants(command_list, &push, sizeof(push));
	zest_cmd_DispatchCompute(command_list, SHARED_READER_WIDTH / 8, SHARED_READER_HEIGHT / 8, 1);
}

static zest_pipeline_template shared_reader_pipeline(zest_device device, const char *name, zest_shader_handle vertex_shader, zest_shader_handle fragment_shader) {
	zest_pipeline_template pipeline_template = zest_CreatePipelineTemplate(device, name);
	zest_SetPipelineShaders(pipeline_template, vertex_shader, fragment_shader);
	zest_SetPipelineDisableVertexInput(pipeline_template);
	zest_SetPipelineBlend(pipeline_template, zest_BlendStateOpaque());
	zest_SetPipelineCullMode(pipeline_template, zest_cull_mode_none);
	zest_SetPipelineDepthTest(pipeline_template, ZEST_FALSE, ZEST_FALSE);
	return pipeline_template;
}

/*
Multi Queue Shared Reader, the shape of a frame graph that packs video frames while it draws:
* Pass A(Graphics) : Draws a per pixel pattern into a 1920x1080 rgba16f transient.
* Pass B(Compute) : Loads every pixel of the transient through its bindless index and counts those that don't match the pattern.
* Pass C(Graphics) : Samples the transient into the swapchain.
B and C both depend only on A, so they share a wave. Nothing orders the batches of one wave, so B has to join C on the graphics queue.
The async version has C read another transient instead, which keeps B on the compute queue in the graph's last wave.
*/
static int shared_reader_run(ZestTests *tests, Test *test, zest_bool async) {
	static SharedReaderState state;
	zest_device device = tests->device;
	if (test->frame_count == 0) {
		memset(&state, 0, sizeof(state));
		zest_bool hlsl = zest_GetDevicePlatform(device) == zest_platform_d3d12;
		state.vertex_shader = zest_CreateShader(device, hlsl ? shared_reader_vertex_hlsl : shared_reader_vertex_glsl, zest_vertex_shader, "shared_reader_vert", NULL, ZEST_TRUE);
		state.pattern_shader = zest_CreateShader(device, hlsl ? shared_reader_pattern_hlsl : shared_reader_pattern_glsl, zest_fragment_shader, "shared_reader_pattern_frag", NULL, ZEST_TRUE);
		state.present_shader = zest_CreateShader(device, hlsl ? shared_reader_present_hlsl : shared_reader_present_glsl, zest_fragment_shader, "shared_reader_present_frag", NULL, ZEST_TRUE);
		state.check_shader = zest_CreateShader(device, hlsl ? shared_reader_check_hlsl : shared_reader_check_glsl, zest_compute_shader, "shared_reader_check_comp", NULL, ZEST_TRUE);
		state.check = zest_CreateCompute(device, "Shared Reader Check", state.check_shader);
		state.pattern_pipeline = shared_reader_pipeline(device, "Shared Reader Pattern", state.vertex_shader, state.pattern_shader);
		state.present_pipeline = shared_reader_pipeline(device, "Shared Reader Present", state.vertex_shader, state.present_shader);
		zest_buffer_info_t result_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
		state.result_buffer = zest_CreateBuffer(device, sizeof(zest_uint) * SHARED_READER_RESULT_WORDS, &result_info);
		state.check_queue_type = zest_queue_graphics;
		if (!state.check.value || !state.result_buffer) {
			test->result |= 1;
		} else {
			zest_uint *words = (zest_uint *)zest_BufferData(state.result_buffer);
			memset(words, 0, sizeof(zest_uint) * SHARED_READER_RESULT_WORDS);
			words[2] = 0xFFFFFFFFu;
			state.result_index = zest_AcquireStorageBufferIndex(device, state.result_buffer);
		}
	}

	if (!test->result) {
		zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
		zest_UpdateDevice(device);
		if (zest_BeginFrame(tests->context)) {
			state.frame = (zest_uint)test->frame_count;
			zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
			if (!frame_graph && zest_BeginFrameGraph(tests->context, "Multi Queue Shared Reader", &cache_key)) {
				zest_image_resource_info_t target_info = { zest_format_r16g16b16a16_sfloat, zest_resource_usage_hint_texture_array, SHARED_READER_WIDTH, SHARED_READER_HEIGHT, 1, 1 };
				zest_image_resource_info_t side_info = { zest_format_r8g8b8a8_unorm, zest_resource_usage_hint_none, 16, 16, 1, 1 };
				zest_ImportSwapchainResource();
				zest_resource_node target = zest_AddTransientImageResource("Shared Reader Target", &target_info);
				zest_resource_node side_target = async ? zest_AddTransientImageResource("Shared Reader Side", &side_info) : NULL;

				zest_BeginRenderPass("Shared Reader Draw");
				zest_ConnectOutput(target);
				zest_SetPassTask(shared_reader_draw_task, &state);
				zest_EndPass();

				if (side_target) {
					zest_BeginRenderPass("Shared Reader Side Clear");
					zest_ConnectOutput(side_target);
					zest_SetPassTask(zest_EmptyRenderPass, NULL);
					zest_EndPass();
				}

				//Writes a buffer outside the graph, so nothing reads an output and it has to be kept
				zest_BeginComputePass("Shared Reader Check");
				zest_ConnectInput(target);
				zest_DoNotCull();
				zest_SetPassTask(shared_reader_check_task, &state);
				zest_EndPass();

				zest_BeginRenderPass("Shared Reader Present");
				if (async) {
					zest_ConnectInput(side_target);
					zest_SetPassTask(zest_EmptyRenderPass, NULL);
				} else {
					zest_ConnectInput(target);
					zest_SetPassTask(shared_reader_present_task, &state);
				}
				zest_ConnectSwapChainOutput();
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
			test->result |= zest_GetFrameGraphResult(frame_graph);
			state.executed_frames++;
			for (zest_uint pass_index = 0; pass_index != zest_GetFrameGraphFinalPassCount(frame_graph); ++pass_index) {
				const zest_pass_group_t *pass_group = zest_GetFrameGraphFinalPass(frame_graph, pass_index);
				if (strcmp(pass_group->passes[0]->name, "Shared Reader Check") == 0) state.check_queue_type = pass_group->compiled_queue_info.queue_type;
			}
		}
		test->result |= zest_GetValidationErrorCount(device);
	}
	test->frame_count++;

	if (test->frame_count >= test->run_count || test->result) {
		test->frame_count = test->run_count;
		zest_WaitForIdleDevice(device);
		if (!test->result) {
			const zest_uint *words = (const zest_uint *)zest_BufferData(state.result_buffer);
			zest_uint frames_with_mismatches = 0;
			for (int frame = 0; frame != SHARED_READER_FRAMES; ++frame) {
				if (words[4 + frame]) frames_with_mismatches++;
			}
			ZEST_PRINT("\tThe check ran on the %s queue over %i frames: %u pixels checked, %u mismatched in %u frames", state.check_queue_type == zest_queue_compute ? "compute" : "graphics", state.executed_frames, words[0], words[1], frames_with_mismatches);
			if (words[1]) {
				ZEST_PRINT("\tFirst mismatch at (%u, %u), last at (%u, %u)", words[2] % SHARED_READER_WIDTH, words[2] / SHARED_READER_WIDTH, words[3] % SHARED_READER_WIDTH, words[3] / SHARED_READER_WIDTH);
			}
			test->result |= words[0] != (zest_uint)state.executed_frames * SHARED_READER_WIDTH * SHARED_READER_HEIGHT ? 2 : 0;
			test->result |= words[1] != 0 ? 4 : 0;
			test->result |= !async && state.check_queue_type != zest_queue_graphics ? 8 : 0;
			test->result |= zest_GetValidationErrorCount(device);
		}
		if (state.result_buffer) {
			zest_ReleaseStorageBufferIndex(device, state.result_index);
			zest_FreeBufferNow(state.result_buffer);
		}
		zest_FreePipelineTemplate(state.pattern_pipeline);
		zest_FreePipelineTemplate(state.present_pipeline);
		if (state.check.value) zest_FreeCompute(state.check);
		zest_FreeShader(state.vertex_shader);
		zest_FreeShader(state.pattern_shader);
		zest_FreeShader(state.present_shader);
		zest_FreeShader(state.check_shader);
	}
	return test->result;
}

int test__multi_queue_shared_reader(ZestTests *tests, Test *test) {
	return shared_reader_run(tests, test, ZEST_FALSE);
}

int test__multi_queue_shared_reader_async(ZestTests *tests, Test *test) {
	return shared_reader_run(tests, test, ZEST_TRUE);
}

/*
Pass Grouping :Define two graphics passes that render to the same render target but have no dependency on each other. The graph compiler should ideally
group these into a single render pass with two subpasses for efficiency.
*/
int test__pass_grouping(ZestTests *tests, Test *test) {
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Pass Grouping", 0)) {
			zest_ImportSwapchainResource();

			zest_BeginRenderPass("Draw Pass A");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Draw Pass B");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		zest_uint final_pass_count = zest_GetFrameGraphFinalPassCount(frame_graph);
		test->result |= final_pass_count == 1 ? 0 : 1;
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Compute Write/Write Barrier : Two compute passes write the same transient storage image. The second pass also reads it back
(read-modify-write feedback). They must NOT be merged into a single pass group - merging would drop the synchronisation between
them. Verify they end up in separate groups and that a barrier is emitted on the image so the second writer is ordered after the
first. Contrast with test__pass_grouping, where two graphics passes sharing a render target legitimately merge into one group.
*/
int test__compute_waw_barrier(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
	info.width = 64;
	info.height = 64;
	zest_execution_timeline timeline = zest_CreateExecutionTimeline(tests->device);
	if (zest_BeginCommandGraph(tests->context, "Compute WAW Barrier")) {
		zest_resource_node feedback_image = zest_AddTransientImageResource("Feedback Image", &info);
		zest_FlagResourceAsEssential(feedback_image);

		//First writer
		zest_BeginComputePass("Compute A");
		zest_ConnectOutput(feedback_image);
		zest_SetPassTask(zest_EmptyRenderPass, NULL);
		zest_EndPass();

		//Second writer reads what A wrote and writes it back (feedback). Must be ordered after A.
		zest_BeginComputePass("Compute B");
		zest_ConnectInput(feedback_image);
		zest_ConnectOutput(feedback_image);
		zest_SetPassTask(zest_EmptyRenderPass, NULL);
		zest_EndPass();

		zest_SignalTimeline(timeline);
		zest_frame_graph frame_graph = zest_EndFrameGraph();
		test->result |= zest_GetFrameGraphResult(frame_graph);

		//The two compute writers must not merge - expect two separate groups.
		test->result |= zest_GetFrameGraphFinalPassCount(frame_graph) == 2 ? 0 : 1;

		//And a barrier must be emitted on the image between them so B waits on A's write.
		int found_barrier = 0;
		zest_uint final_count = zest_GetFrameGraphFinalPassCount(frame_graph);
		for (zest_uint i = 0; i < final_count; i++) {
			const zest_pass_group_t *group = zest_GetFrameGraphFinalPass(frame_graph, i);
			if (zest_vec_size(group->execution_details.barriers.acquire_image_barriers) > 0) {
				found_barrier = 1;
			}
		}
		test->result |= found_barrier ? 0 : 1;

		zest_FlushFrameGraph(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Cyclic Dependency : Create a graph where Pass A depends on Pass B's output, and Pass B depends on Pass A's output.The graph compiler should detect this
cycle and return an error instead of crashing.
*/
int test__cyclic_dependency(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Cyclic Dependency", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node output_a = zest_AddTransientImageResource("Output A", &info);
			zest_resource_node output_b = zest_AddTransientImageResource("Output B", &info);

			zest_BeginRenderPass("Draw Pass A");
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(output_b);
			zest_ConnectOutput(output_a);
			zest_EndPass();

			zest_BeginRenderPass("Draw Pass B");
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_ConnectInput(output_a);
			zest_ConnectOutput(output_b);
			zest_EndPass();

			zest_BeginRenderPass("Draw Pass C");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Re-executing Graph : Compile a graph once, then execute it for multiple consecutive frames.
Verify that no memory leaks or synchronization issues occur.
*/
int test__simple_caching(ZestTests *tests, Test *test) {
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, "Blank Screen", &cache_key)) {
				zest_ImportSwapchainResource();

				zest_BeginRenderPass("Draw Nothing");
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();
				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	if (test->frame_count > 0) {
		test->result |= test->cache_count == 0;
	}
	test->frame_count++;
	return test->result;
}

/*
Cached Transient Persistence:
A cached frame graph's transient images should persist across executions - the whole point of the
arena placement is that when nothing about a transient changes, the image, view and binding stay
alive instead of being recreated every frame. This test caches a graph with two transient images:
one with a fixed size and one whose size is driven by an image provider (the pattern used for
variable-size render targets that track a UI panel). It runs for six frames, resizing the
provider-driven image once at frame 3, then verifies:
  - the fixed-size image keeps the same backend (i.e. the same API image) across all executions
    of the same frame-in-flight slot
  - the provider-driven image is recreated exactly when its size changes (per FIF slot, so one
    frame apart for the two slots) and then persists again at the new size
*/
struct CachedPersistenceCapture {
	void *stable_backend[8];
	void *resize_backend[8];
	zest_uint resize_width[8];
	int frame;
};

static zest_uint tst__resize_target_width = 128;
static zest_uint tst__resize_target_height = 128;

zest_image_view tst__resize_provider(zest_context context, zest_resource_node node) {
	zest_SetResourceWidth(node, tst__resize_target_width);
	zest_SetResourceHeight(node, tst__resize_target_height);
	return NULL;
}

void tst__persistence_capture(const zest_command_list command_list, void *user_data) {
	CachedPersistenceCapture *capture = (CachedPersistenceCapture *)user_data;
	zest_resource_node stable = zest_GetPassInputResource(command_list, "Stable Image");
	zest_resource_node resize = zest_GetPassInputResource(command_list, "Resize Target");
	if (stable && resize && capture->frame < 8) {
		capture->stable_backend[capture->frame] = (void *)stable->image.backend;
		capture->resize_backend[capture->frame] = (void *)resize->image.backend;
		capture->resize_width[capture->frame] = resize->image.info.extent.width;
		capture->frame++;
	}
}

int test__cached_transient_persistence(ZestTests *tests, Test *test) {
	static CachedPersistenceCapture capture;
	if (test->frame_count == 0) {
		memset(&capture, 0, sizeof(capture));
		tst__resize_target_width = 128;
		tst__resize_target_height = 128;
	}
	if (test->frame_count == 3) {
		//Resize the provider-driven target mid-run without recompiling the graph
		tst__resize_target_width = 320;
		tst__resize_target_height = 200;
	}
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, "Cached Transients", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_image_resource_info_t stable_info = { zest_format_r8g8b8a8_unorm };
				stable_info.width = 256;
				stable_info.height = 256;
				zest_image_resource_info_t resize_info = { zest_format_r8g8b8a8_unorm };
				resize_info.width = 128;
				resize_info.height = 128;
				zest_resource_node stable = zest_AddTransientImageResource("Stable Image", &stable_info);
				zest_resource_node resize = zest_AddTransientImageResource("Resize Target", &resize_info);
				zest_SetResourceImageProvider(resize, tst__resize_provider);

				//The two images have different sizes so they must be rendered in separate passes
				//(color attachments of one render pass share the framebuffer dimensions)
				zest_BeginRenderPass("Write Stable");
				zest_ConnectOutput(stable);
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginRenderPass("Write Resize");
				zest_ConnectOutput(resize);
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginRenderPass("Read Images");
				zest_ConnectInput(stable);
				zest_ConnectInput(resize);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(tst__persistence_capture, &capture);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == test->run_count) {
		if (test->cache_count == 0) {
			test->result |= 2;   //The graph never came from the cache
		}
		if (capture.frame < 6) {
			ZEST_PRINT("Cached Transients: only %i executions were captured", capture.frame);
			test->result |= 4;
		} else {
			//Executions alternate frame-in-flight slots, so compare captures two frames apart.
			//The stable image must never be recreated:
			int stable_persisted =
				capture.stable_backend[2] == capture.stable_backend[0] &&
				capture.stable_backend[4] == capture.stable_backend[0] &&
				capture.stable_backend[3] == capture.stable_backend[1] &&
				capture.stable_backend[5] == capture.stable_backend[1];
			//The resized image must be recreated exactly once per FIF slot (executions 3 and 4)
			//and then persist at the new size:
			int resize_recreated =
				capture.resize_backend[2] == capture.resize_backend[0] &&   //stable before the resize
				capture.resize_backend[3] != capture.resize_backend[1] &&   //recreated when the size changed
				capture.resize_backend[4] != capture.resize_backend[2] &&   //and for the other FIF slot too
				capture.resize_backend[5] == capture.resize_backend[3];     //stable again after
			int resize_applied = capture.resize_width[5] == 320 && capture.resize_width[2] == 128;
			ZEST_PRINT("Cached Transients: stable persisted: %s | resize recreated: %s | resize applied: %s",
				stable_persisted ? "yes" : "NO", resize_recreated ? "yes" : "NO", resize_applied ? "yes" : "NO");
			test->result |= stable_persisted ? 0 : 8;
			test->result |= resize_recreated ? 0 : 16;
			test->result |= resize_applied ? 0 : 32;
		}
		//Settle frames so deferred releases don't disturb the next test
		for (int frame = 0; frame < ZEST_MAX_FIF + 1; frame++) {
			zest_UpdateDevice(tests->device);
			if (zest_BeginFrame(tests->context)) {
				zest_EndFrame(tests->context, 0);
			}
		}
	}
	return test->result;
}

/*
Cached Transient Placement: a cached frame graph with two transient buffers written by the same
transfer pass every frame. "Grow Buffer" has a buffer provider (which resets storage_buffer each
execution) and grows after the first execution; "Stale Buffer" has no provider. Transient buffers
are placed as suballocations of the persistent per-FIF arena backings, and the placement pass must
re-place every transient buffer on every execution of a cached graph: a resource that keeps the
proxy from a previous execution stays bound to that execution's FIF backing and offset, so it both
writes into the wrong frame-in-flight's memory and overlaps whatever transient was re-placed over
those bytes. Sync validation catches the overlap as a WRITE_AFTER_WRITE between the two copies
once the FIF slot of the first execution comes around again and the grown buffer covers the stale
one's bytes.
*/
struct StalePlacementState {
	int execution_count;
};

zest_buffer tst__grow_buffer_provider(zest_context context, zest_resource_node node) {
	StalePlacementState *state = (StalePlacementState *)zest_GetResourceUserData(node);
	//256 bytes on the first execution, 66000 from then on so the re-placed buffer grows over the
	//bytes the stale buffer was given on the first execution.
	zest_SetResourceBufferSize(node, state->execution_count == 0 ? 256 : 66000);
	return NULL;
}

void tst__transfer_to_arena_buffers(const zest_command_list command_list, void *user_data) {
	StalePlacementState *state = (StalePlacementState *)user_data;
	zest_resource_node grow_buffer = zest_GetPassOutputResource(command_list, "Grow Buffer");
	zest_resource_node stale_buffer = zest_GetPassOutputResource(command_list, "Stale Buffer");
	zest_size grow_size = state->execution_count == 0 ? 256 : 66000;
	zest_buffer grow_staging = zest_CreateStagingBuffer(command_list->device, grow_size, 0);
	zest_cmd_CopyBuffer(command_list, grow_staging, zest_GetResourceBuffer(grow_buffer), grow_size);
	zest_FreeBuffer(grow_staging);
	zest_buffer stale_staging = zest_CreateStagingBuffer(command_list->device, 512, 0);
	zest_cmd_CopyBuffer(command_list, stale_staging, zest_GetResourceBuffer(stale_buffer), 512);
	zest_FreeBuffer(stale_staging);
	state->execution_count++;
}

static void tst__acquire_transient_mip_indexes(const zest_command_list command_list, void *user_data) {
	zest_resource_node mipped_target = zest_GetPassInputResource(command_list, "Mipped Target");
	if (mipped_target && zest_GetTransientSampledMipBindlessIndexes(command_list, mipped_target, zest_texture_2d_binding)) {
		*(int *)user_data += 1;
	}
}

//Per-mip views of a transient image are released when their frame in flight comes round again, which zest_BeginFrame
//does before it frees a frame graph allocator that grew.
//The test's context starts with a tiny frame graph allocator so the first frame in each slot grows it.
int test__transient_mip_views_allocator_growth(ZestTests *tests, Test *test) {
	static zest_bool slot_grew_with_views[ZEST_MAX_FIF];
	static int grown_slots_released;
	if (test->frame_count == 0) {
		memset(slot_grew_with_views, 0, sizeof(slot_grew_with_views));
		grown_slots_released = 0;
	}
	zest_context context = tests->context;
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(context)) {
		zest_uint fif = zest_CurrentFIF(context);
		if (slot_grew_with_views[fif]) {
			if (context->frame_graph_allocator[fif].next || zest_vec_size(context->deferred_resource_freeing_list.transient_view_arrays[fif])) {
				test->result = 1;
			}
			slot_grew_with_views[fif] = ZEST_FALSE;
			grown_slots_released++;
		}
		int acquired_count = 0;
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(context, "Transient Mip Views", 0)) {
			zest_ImportSwapchainResource();
			zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
			info.width = 64;
			info.height = 64;
			info.mip_levels = 4;
			zest_resource_node mipped_target = zest_AddTransientImageResource("Mipped Target", &info);

			zest_BeginRenderPass("Write Mip 0");
			zest_ConnectOutput(mipped_target);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Read Mips");
			zest_ConnectInput(mipped_target);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(tst__acquire_transient_mip_indexes, &acquired_count);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(context, frame_graph);
		if (frame_graph) {
			test->result |= zest_GetFrameGraphResult(frame_graph);
		}
		if (acquired_count != 1) {
			test->result = 1;
		}
		if (context->frame_graph_allocator[fif].next && zest_vec_size(context->deferred_resource_freeing_list.transient_view_arrays[fif])) {
			slot_grew_with_views[fif] = ZEST_TRUE;
		}
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	//The test proves nothing unless a slot that grew with views deferred came round again
	if (test->frame_count == test->run_count && grown_slots_released == 0) {
		test->result = 1;
	}
	return test->result;
}

#define CACHED_GROWTH_ALLOCATOR_SIZE zloc__KILOBYTE(64)
#define CACHED_GROWTH_PASS_COUNT 64

//Caching a graph gives its frame in flight slot a new frame graph allocator, which must still grow for a later,
//larger graph in that slot. The context's frame graph allocator holds the cached graph but not the large one.
int test__cached_graph_allocator_growth(ZestTests *tests, Test *test) {
	static zest_uint cached_fif;
	static int grown_graph_count;
	if (test->frame_count == 0) {
		cached_fif = ZEST_INVALID;
		grown_graph_count = 0;
	}
	zest_context context = tests->context;
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(context, 0, 0);
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(context)) {
		zest_uint fif = zest_CurrentFIF(context);
		zest_frame_graph frame_graph = NULL;
		if (fif == cached_fif) {
			if (zest_BeginFrameGraph(context, "Large Graph", 0)) {
				zest_ImportSwapchainResource();
				for (int pass = 0; pass != CACHED_GROWTH_PASS_COUNT; ++pass) {
					zest_BeginRenderPass("Pass");
					zest_ConnectSwapChainOutput();
					zest_SetPassTask(zest_EmptyRenderPass, NULL);
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			if (context->frame_graph_allocator[fif].next) {
				grown_graph_count++;
			}
		} else {
			frame_graph = zest_GetCachedFrameGraph(context, &cache_key);
			if (frame_graph) {
				test->cache_count++;
			} else if (zest_BeginFrameGraph(context, "Cached Graph", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_BeginRenderPass("Pass");
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();
				frame_graph = zest_EndFrameGraph();
				//A slot that can't grow would stop the run at the builder's assert when the large graph is built
				if (zest_GetCachedFrameGraph(context, &cache_key) != frame_graph || context->frame_graph_allocator[fif].user_data != context) {
					test->result |= 4;
				} else {
					cached_fif = fif;
				}
			}
		}
		zest_EndFrame(context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	//The test proves nothing unless the large graph grew the allocator that caching replaced
	if (test->frame_count == test->run_count && (grown_graph_count == 0 || test->cache_count == 0)) {
		test->result |= 2;
	}
	return test->result;
}

static zest_frame_graph tst__build_after_frame_graph(zest_context context, const char *name) {
	if (!zest_BeginCommandGraph(context, name)) return NULL;
	zest_buffer_resource_info_t info = {};
	info.size = 1024;
	zest_resource_node buffer = zest_AddTransientBufferResource("After Frame Buffer", &info);
	zest_FlagResourceAsEssential(buffer);
	zest_BeginComputePass("After Frame Pass");
	zest_ConnectOutput(buffer);
	zest_SetPassTask(zest_EmptyRenderPass, NULL);
	zest_EndPass();
	return zest_EndFrameGraph();
}

static zest_bool tst__in_frame_memory(zest_context context, zest_uint fif, void *pointer) {
	for (zloc_linear_allocator_t *block = &context->frame_graph_allocator[fif]; block; block = block->next) {
		char *start = (char *)block->data;
		if ((char *)pointer >= start && (char *)pointer < start + block->buffer_size) return ZEST_TRUE;
	}
	return ZEST_FALSE;
}

//Command graphs flushed between zest_EndFrame and zest_BeginFrame compile into the ended frame's frame in flight memory, and every
//flush resets it, so the frame graph's deferred per-mip views can't live there. The waited flush is last, on the same compute slot.
int test__command_graphs_after_end_frame(ZestTests *tests, Test *test) {
	static zest_bool slot_has_views[ZEST_MAX_FIF];
	static int drained_slots;
	if (test->frame_count == 0) {
		memset(slot_has_views, 0, sizeof(slot_has_views));
		drained_slots = 0;
	}
	const char *command_graph_names[3] = { "After Frame 1", "After Frame 2", "After Frame Waited" };
	zest_context context = tests->context;
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(context)) {
		zest_uint fif = zest_CurrentFIF(context);
		if (slot_has_views[fif]) {
			if (zest_vec_size(context->deferred_resource_freeing_list.transient_view_arrays[fif])) {
				ZEST_PRINT("zest_BeginFrame left the frame in flight's per-mip views queued.");
				test->result = 1;
			}
			for (zest_uint queue_slot = 0; queue_slot != ZEST_QUEUE_COUNT; ++queue_slot) {
				if (context->unwaited_ordering_values[fif][queue_slot]) {
					ZEST_PRINT("zest_BeginFrame left queue slot %u's ordering value recorded.", queue_slot);
					test->result = 1;
				}
			}
			slot_has_views[fif] = ZEST_FALSE;
			drained_slots++;
		}
		int acquired_count = 0;
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(context, "Frame Mip Views", 0)) {
			zest_ImportSwapchainResource();
			zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
			info.width = 64;
			info.height = 64;
			info.mip_levels = 4;
			zest_resource_node mipped_target = zest_AddTransientImageResource("Mipped Target", &info);

			zest_BeginRenderPass("Write Mip 0");
			zest_ConnectOutput(mipped_target);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			zest_BeginRenderPass("Read Mips");
			zest_ConnectInput(mipped_target);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(tst__acquire_transient_mip_indexes, &acquired_count);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
		if (acquired_count != 1) {
			test->result = 1;
		}
		for (int graph_index = 0; graph_index != 3; ++graph_index) {
			zest_frame_graph command_graph = tst__build_after_frame_graph(context, command_graph_names[graph_index]);
			if (!command_graph) {
				test->result = 1;
				continue;
			}
			test->result |= zest_GetFrameGraphResult(command_graph);
			zest_semaphore_status status = graph_index == 2 ? zest_FlushFrameGraphAndWait(command_graph) : zest_FlushFrameGraph(command_graph);
			test->result |= status != zest_semaphore_status_success;
		}
		//The waited flush signalled the utility timeline, which must not take the place of the frame's own
		if (context->frame_sync_timeline[fif] != &context->frame_timeline[fif]) {
			ZEST_PRINT("After the command graphs the frame in flight waits on %s, not its own frame timeline.", context->frame_sync_timeline[fif] ? "another timeline" : "no timeline");
			test->result = 1;
		}
		zest_image_view_array_t *view_arrays = context->deferred_resource_freeing_list.transient_view_arrays[fif];
		zest_uint view_array_count = zest_vec_size(view_arrays);
		zest_bool views_in_frame_memory = view_array_count && tst__in_frame_memory(context, fif, view_arrays[0].views);
		if (view_array_count != 1 || views_in_frame_memory) {
			ZEST_PRINT("The frame queued %u per-mip view arrays, %s frame memory, where 1 outside it was expected.", view_array_count, views_in_frame_memory ? "in" : "outside");
			test->result = 1;
		}
		slot_has_views[fif] = ZEST_TRUE;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	//The test proves nothing unless a slot that queued views came round again
	if (test->frame_count == test->run_count && drained_slots == 0) {
		test->result |= 2;
	}
	return test->result;
}

int test__cached_transient_placement(ZestTests *tests, Test *test) {
	static StalePlacementState state;
	if (test->frame_count == 0) {
		state.execution_count = 0;
	}
	zest_buffer_resource_info_t grow_info = {};
	grow_info.size = 256;
	zest_buffer_resource_info_t stale_info = {};
	stale_info.size = 512;
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, "Cached Transient Placement", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_resource_node grow_buffer = zest_AddTransientBufferResource("Grow Buffer", &grow_info);
				zest_SetResourceUserData(grow_buffer, &state);
				zest_SetResourceBufferProvider(grow_buffer, tst__grow_buffer_provider);
				zest_resource_node stale_buffer = zest_AddTransientBufferResource("Stale Buffer", &stale_info);

				zest_BeginTransferPass("Upload Pass");
				zest_ConnectOutput(grow_buffer);
				zest_ConnectOutput(stale_buffer);
				zest_SetPassTask(tst__transfer_to_arena_buffers, &state);
				zest_EndPass();

				zest_BeginRenderPass("Read Pass");
				zest_ConnectInput(grow_buffer);
				zest_ConnectInput(stale_buffer);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == test->run_count && test->cache_count == 0) {
		test->result |= 2;   //The graph never came from the cache so the stale-proxy path was not exercised
	}
	return test->result;
}

/*
Unbacked Transient Barrier: a cached frame graph with a transient buffer that has backing on the
first execution but resolves to zero size from then on - exactly what an instance/dynamic layer
does when it has nothing to draw (see zest__instance_layer_resource_provider, which returns NULL
and leaves buffer_desc.size at 0 for an empty layer). The transient placement pass skips a zero
sized buffer, so it reaches execution with storage_buffer == NULL while its producer->consumer
acquire/release barriers are still baked into the cached graph. Before the fix the barrier code
dereferenced storage_buffer unconditionally and crashed; the fix skips the barrier for any buffer
with no backing this frame (there is no memory to synchronise). A "Keep Buffer" that stays backed
sits alongside it so the barrier array contains a mix of backed and unbacked entries, exercising
the run-splitting submission path. In ZEST_TEST_MODE a *sized* resource with no buffer would be
recorded as a validation error instead of crashing; an empty (zero size) one must not, so the test
asserts a clean result across all executions.
*/
struct UnbackedBufferState {
	int execution_count;
};

zest_buffer tst__vanishing_buffer_provider(zest_context context, zest_resource_node node) {
	UnbackedBufferState *state = (UnbackedBufferState *)zest_GetResourceUserData(node);
	//Sized on the first execution so it gets a transient placement, then empty from then on so the
	//cached graph re-executes with a buffer resource that has no backing buffer this frame.
	zest_SetResourceBufferSize(node, state->execution_count == 0 ? 256 : 0);
	return NULL;
}

void tst__read_mixed_buffers(const zest_command_list command_list, void *user_data) {
	//"Keep Buffer" is always backed, so acquiring its bindless index is always safe.
	zest_resource_node keep_buffer = zest_GetPassInputResource(command_list, "Keep Buffer");
	zest_GetTransientBufferBindlessIndex(command_list, keep_buffer);
	//"Vanishing Buffer" has no backing buffer on empty executions. This is the recommended userland
	//pattern: check zest_ResourceBufferIsValid before touching the buffer / acquiring its index so
	//we skip the descriptor update that would otherwise dereference a null buffer.
	zest_resource_node vanishing_buffer = zest_GetPassInputResource(command_list, "Vanishing Buffer");
	if (zest_ResourceBufferIsValid(vanishing_buffer)) {
		zest_GetTransientBufferBindlessIndex(command_list, vanishing_buffer);
	}
}

void tst__transfer_to_mixed_buffers(const zest_command_list command_list, void *user_data) {
	UnbackedBufferState *state = (UnbackedBufferState *)user_data;
	zest_resource_node keep_buffer = zest_GetPassOutputResource(command_list, "Keep Buffer");
	zest_buffer keep_staging = zest_CreateStagingBuffer(command_list->device, 512, 0);
	zest_cmd_CopyBuffer(command_list, keep_staging, zest_GetResourceBuffer(keep_buffer), 512);
	zest_FreeBuffer(keep_staging);
	if (state->execution_count == 0) {
		//Only copy the vanishing buffer while it still has backing.
		zest_resource_node vanishing_buffer = zest_GetPassOutputResource(command_list, "Vanishing Buffer");
		zest_buffer vanishing_staging = zest_CreateStagingBuffer(command_list->device, 256, 0);
		zest_cmd_CopyBuffer(command_list, vanishing_staging, zest_GetResourceBuffer(vanishing_buffer), 256);
		zest_FreeBuffer(vanishing_staging);
	}
	state->execution_count++;
}

int test__unbacked_transient_barrier(ZestTests *tests, Test *test) {
	static UnbackedBufferState state;
	if (test->frame_count == 0) {
		state.execution_count = 0;
	}
	zest_buffer_resource_info_t vanishing_info = {};
	vanishing_info.size = 256;
	zest_buffer_resource_info_t keep_info = {};
	keep_info.size = 512;
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, "Unbacked Transient Barrier", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_resource_node vanishing_buffer = zest_AddTransientBufferResource("Vanishing Buffer", &vanishing_info);
				zest_SetResourceUserData(vanishing_buffer, &state);
				zest_SetResourceBufferProvider(vanishing_buffer, tst__vanishing_buffer_provider);
				zest_resource_node keep_buffer = zest_AddTransientBufferResource("Keep Buffer", &keep_info);

				zest_BeginTransferPass("Upload Pass");
				zest_ConnectOutput(vanishing_buffer);
				zest_ConnectOutput(keep_buffer);
				zest_SetPassTask(tst__transfer_to_mixed_buffers, &state);
				zest_EndPass();

				zest_BeginRenderPass("Read Pass");
				zest_ConnectInput(vanishing_buffer);
				zest_ConnectInput(keep_buffer);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(tst__read_mixed_buffers, &state);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == test->run_count && test->cache_count == 0) {
		test->result |= 2;   //The graph never came from the cache so the unbacked re-execution path was not exercised
	}
	return test->result;
}

//Placement that fails after creating unbound images must destroy them rather than leak them
struct PlacementFailureState {
	zest_device_memory_pool (*create_arena_backing)(zest_device device, zest_context context, zest_uint category, zest_size size);
	zest_bool (*create_transient_image_unbound)(zest_device device, zest_context context, zest_image image, zest_uint layer_count, zest_sample_count_flags sample_count, zest_image_flags flags, zest_transient_memory_info_t *info);
	void (*cleanup_image_backend)(zest_image image);
	int images_created;
	int images_destroyed;
};

static PlacementFailureState tst__placement_failure_state;

zest_device_memory_pool tst__failing_arena_backing(zest_device device, zest_context context, zest_uint category, zest_size size) {
	return NULL;
}

zest_bool tst__counting_create_transient_image_unbound(zest_device device, zest_context context, zest_image image, zest_uint layer_count, zest_sample_count_flags sample_count, zest_image_flags flags, zest_transient_memory_info_t *info) {
	zest_bool created = tst__placement_failure_state.create_transient_image_unbound(device, context, image, layer_count, sample_count, flags, info);
	if (created) {
		tst__placement_failure_state.images_created++;
	}
	return created;
}

void tst__counting_cleanup_image_backend(zest_image image) {
	if (image->backend && ZEST__FLAGGED(image->info.flags, zest_image_flag_transient)) {
		tst__placement_failure_state.images_destroyed++;
	}
	tst__placement_failure_state.cleanup_image_backend(image);
}

int test__transient_placement_failure(ZestTests *tests, Test *test) {
	PlacementFailureState *state = &tst__placement_failure_state;
	zest_platform platform = tests->device->platform;
	state->create_arena_backing = platform->create_arena_backing;
	state->create_transient_image_unbound = platform->create_transient_image_unbound;
	state->cleanup_image_backend = platform->cleanup_image_backend;
	state->images_created = 0;
	state->images_destroyed = 0;
	platform->create_arena_backing = tst__failing_arena_backing;
	platform->create_transient_image_unbound = tst__counting_create_transient_image_unbound;
	platform->cleanup_image_backend = tst__counting_cleanup_image_backend;

	zest_image_resource_info_t image_info = { zest_format_r8g8b8a8_unorm, zest_resource_usage_hint_copyable, 256, 256, 1 };
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Transient Placement Failure", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node image_a = zest_AddTransientImageResource("Image A", &image_info);
			zest_resource_node image_b = zest_AddTransientImageResource("Image B", &image_info);

			zest_BeginRenderPass("Write A");
			zest_ConnectOutput(image_a);
			zest_SetPassTask(zest_EmptyRenderPass, 0);
			zest_EndPass();

			zest_BeginRenderPass("Write B");
			zest_ConnectInput(image_a);
			zest_ConnectOutput(image_b);
			zest_SetPassTask(zest_EmptyRenderPass, 0);
			zest_EndPass();

			zest_BeginRenderPass("Present");
			zest_ConnectInput(image_b);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, 0);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		if (ZEST__NOT_FLAGGED(zest_GetFrameGraphResult(frame_graph), zest_fgs_transient_resource_failure)) {
			test->result |= 1;
		}
	}

	platform->create_arena_backing = state->create_arena_backing;
	platform->create_transient_image_unbound = state->create_transient_image_unbound;
	platform->cleanup_image_backend = state->cleanup_image_backend;
	if (state->images_created == 0 || state->images_destroyed != state->images_created) {
		ZEST_PRINT("\tPlacement failure created %i transient images but destroyed %i", state->images_created, state->images_destroyed);
		test->result |= 2;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

//A cached graph whose placement failed once must execute again on later frames instead of staying failed
int test__transient_placement_failure_retry(ZestTests *tests, Test *test) {
	zest_platform platform = tests->device->platform;
	zest_bool fail_placement = test->frame_count == 0;
	zest_device_memory_pool (*create_arena_backing)(zest_device, zest_context, zest_uint, zest_size) = platform->create_arena_backing;
	if (fail_placement) {
		platform->create_arena_backing = tst__failing_arena_backing;
	}

	zest_image_resource_info_t image_info = { zest_format_r8g8b8a8_unorm, zest_resource_usage_hint_copyable, 256, 256, 1 };
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, 0, 0);
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, "Transient Placement Failure Retry", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_resource_node image_a = zest_AddTransientImageResource("Image A", &image_info);

				zest_BeginRenderPass("Write A");
				zest_ConnectOutput(image_a);
				zest_SetPassTask(zest_EmptyRenderPass, 0);
				zest_EndPass();

				zest_BeginRenderPass("Present");
				zest_ConnectInput(image_a);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, 0);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		zest_frame_graph_result graph_result = zest_GetFrameGraphResult(frame_graph);
		if (fail_placement) {
			if (ZEST__NOT_FLAGGED(graph_result, zest_fgs_transient_resource_failure)) {
				test->result |= 1;
			}
		} else if (graph_result != zest_fgs_success) {
			ZEST_PRINT("\tCached graph still reports %u on frame %i after the placement failure", graph_result, test->frame_count);
			test->result |= 2;
		}
	}

	platform->create_arena_backing = create_arena_backing;
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == test->run_count && test->cache_count == 0) {
		test->result |= 4;   //The graph never came from the cache so the retry was not exercised
	}
	return test->result;
}

/*
Essential-but-unused transient: flag a transient image essential yet never connect it to any pass.
The transient-planning guard must still cull it (a flag alone is not "used") rather than indexing
pass_execution_order with its ZEST_INVALID first-usage. Guards the "used" half of the parenthesised
condition in Plan_transient_buffers (see item 2): the graph compiles, the resource is reported
culled, and nothing crashes.
*/
int test__essential_unused_transient(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Essential Unused Transient", 0)) {
			zest_ImportSwapchainResource();
			//Essential but connected to no pass - must be culled, not create/free planned.
			zest_resource_node orphan = zest_AddTransientImageResource("Orphan Output", &info);
			zest_FlagResourceAsEssential(orphan);

			zest_BeginRenderPass("Draw Nothing");
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
			test->result |= zest_GetFrameGraphResult(frame_graph);
			//The orphaned essential transient must have been culled.
			if (zest_GetFrameGraphCulledResourceCount(frame_graph) != 1) {
				test->result = 1;
			}
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Versioned transient: writing a transient a second time turns the second write into a read-modify-
write on an aliased version node that shares the original's memory (the compiler auto-adds the
original as an input to the second writer). A later read gives that version node a reference_count
> 0. This is the resource shape item 2 flags as the plausible trigger for the '||'/'&&' precedence
bug in Plan_transient_buffers. Written as a write -> overwrite -> read chain (a plain WAW second
write, so no reader of res feeds the second writer and name-based cycle detection is not tripped).
Regression guard: the versioned chain must compile and execute cleanly - no cyclic/critical error,
no validation errors, no crash - and the transient planning must not choke on the aliased version's
untouched lifetime.
*/
int test__versioned_transient(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Versioned Transient", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node res = zest_AddTransientImageResource("Versioned Res", &info);

			//Pass A: first write -> res version 0.
			zest_BeginRenderPass("Write A");
			zest_ConnectOutput(res);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			//Pass B: second write to res -> creates aliased version 1 that shares v0's memory.
			zest_BeginRenderPass("Write B");
			zest_ConnectOutput(res);
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			//Pass C: read res (v1) -> gives the aliased version node reference_count > 0, then feed
			//the swapchain so the chain survives culling. Before the fix this is the read that made
			//Plan_transient_buffers dereference the version node's ZEST_INVALID first-usage index.
			zest_BeginRenderPass("Read C");
			zest_ConnectInput(res);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
			//Must not be reported as cyclic or otherwise failed - a clean compile of the versioned chain.
			test->result |= zest_GetFrameGraphResult(frame_graph);
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	return test->result;
}

/*
Arena Memory Bound: the acceptance test for transient arena sharing. Build M distinct cached frame
graphs (the cache key varies by user state) and execute them one per frame, round robin, for
several cycles. Every graph places an identically sized transient image, so under arena sharing
the context's transient arena pool must stay at the live working set - at most ZEST_MAX_FIF arenas
for the one image category (a graph's return is deferred by one FIF cycle, so the pool ping-pongs
between two arenas) - no matter how many cache entries are resident. Before sharing, every
resident cache entry kept its arena checkout for the life of the entry, so the pool grew by one
arena set per cache key and the capacity scaled with M.
*/
#define ARENA_BOUND_KEY_COUNT 5

int test__arena_memory_bound(ZestTests *tests, Test *test) {
	static zest_size warm_capacity;
	static zest_uint warm_arena_count;
	if (test->frame_count == 0) {
		warm_capacity = 0;
		warm_arena_count = 0;
	}
	int key_index = test->frame_count % ARENA_BOUND_KEY_COUNT;
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, &key_index, sizeof(int));
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, "Arena Memory Bound", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
				info.width = 512;
				info.height = 512;
				zest_resource_node target = zest_AddTransientImageResource("Target", &info);

				zest_BeginRenderPass("Write Target");
				zest_ConnectOutput(target);
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginRenderPass("Read Target");
				zest_ConnectInput(target);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == ARENA_BOUND_KEY_COUNT * 2) {
		//All cache keys are resident and the arena pool has cycled: record the warm working set.
		zest_memory_usage_t usage = zest_GetMemoryUsage(tests->context);
		warm_capacity = usage.gpu_transient_capacity;
		warm_arena_count = usage.gpu_transient_arena_count;
	}
	if (test->frame_count == test->run_count) {
		zest_memory_usage_t usage = zest_GetMemoryUsage(tests->context);
		if (test->cache_count == 0) {
			test->result |= 2;   //The graphs never came from the cache
		}
		//The pool must stay at the live working set: for one transient image category that is at
		//most ZEST_MAX_FIF arenas (the FIF-deferred return alternates between two), not one arena
		//set per resident cache entry.
		if (usage.gpu_transient_arena_count > ZEST_MAX_FIF) {
			ZEST_PRINT("Arena Memory Bound: %u transient arenas for %u cache keys, expected at most %u",
				usage.gpu_transient_arena_count, (zest_uint)ARENA_BOUND_KEY_COUNT, (zest_uint)ZEST_MAX_FIF);
			test->result |= 4;
		}
		//And it must not have grown after all the cache keys were already resident.
		if (usage.gpu_transient_capacity > warm_capacity || usage.gpu_transient_arena_count > warm_arena_count) {
			ZEST_PRINT("Arena Memory Bound: arena pool grew after warm-up (%llu -> %llu bytes, %u -> %u arenas)",
				(zest_ull)warm_capacity, (zest_ull)usage.gpu_transient_capacity,
				warm_arena_count, usage.gpu_transient_arena_count);
			test->result |= 8;
		}
	}
	return test->result;
}

/*
Arena Alternation: two cached frame graphs alternate on one context in two-frame phases
(A A B B A A ...), so each graph re-executes on a frame-in-flight slot that the other graph placed
into in between. The foreign checkout must change the arena's backing identity, which drives the
recreate path when the first graph returns - its persistent images must NOT be reused, because the
other graph's work occupied those bytes with no barriers between the two graphs. The test captures
the transient image backend per execution and asserts each graph's images were recreated after the
other graph ran (equal backends would mean stale reuse; sync validation stays clean either way
because it cannot see cross-handle aliasing, hence the explicit pointer check).
*/
struct ArenaAlternationCapture {
	void *backends[2][16];
	int counts[2];
};

struct ArenaAlternationTaskData {
	ArenaAlternationCapture *capture;
	int graph_index;
};

void tst__alternation_capture(const zest_command_list command_list, void *user_data) {
	ArenaAlternationTaskData *task_data = (ArenaAlternationTaskData *)user_data;
	ArenaAlternationCapture *capture = task_data->capture;
	zest_resource_node target = zest_GetPassInputResource(command_list, "Target");
	if (target && capture->counts[task_data->graph_index] < 16) {
		capture->backends[task_data->graph_index][capture->counts[task_data->graph_index]] = (void *)target->image.backend;
		capture->counts[task_data->graph_index]++;
	}
}

int test__arena_alternation(ZestTests *tests, Test *test) {
	static ArenaAlternationCapture capture;
	static int graph_ids[2] = { 0, 1 };
	static ArenaAlternationTaskData task_data[2] = { { &capture, 0 }, { &capture, 1 } };
	if (test->frame_count == 0) {
		memset(&capture, 0, sizeof(capture));
	}
	int graph_index = (test->frame_count / 2) % 2;
	//Distinct user state per graph gives each its own cache entry
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, &graph_ids[graph_index], sizeof(int));
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, graph_index == 0 ? "Alternation A" : "Alternation B", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
				info.width = 256;
				info.height = 256;
				zest_resource_node target = zest_AddTransientImageResource("Target", &info);

				zest_BeginRenderPass("Write Target");
				zest_ConnectOutput(target);
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginRenderPass("Read Target");
				zest_ConnectInput(target);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(tst__alternation_capture, &task_data[graph_index]);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == test->run_count) {
		if (test->cache_count == 0) {
			test->result |= 2;   //The graphs never came from the cache
		}
		if (capture.counts[0] < 4 || capture.counts[1] < 4) {
			ZEST_PRINT("Arena Alternation: only %i/%i executions captured", capture.counts[0], capture.counts[1]);
			test->result |= 4;
		} else {
			//Each graph runs two consecutive frames (both FIF slots), so executions 2 and 3 are the
			//same FIF slots as 0 and 1 but with the other graph's placement in between. The images
			//must have been recreated - reuse would alias the other graph's bytes.
			int recreated =
				capture.backends[0][2] != capture.backends[0][0] &&
				capture.backends[0][3] != capture.backends[0][1] &&
				capture.backends[1][2] != capture.backends[1][0] &&
				capture.backends[1][3] != capture.backends[1][1];
			ZEST_PRINT("Arena Alternation: images recreated on graph switch: %s", recreated ? "yes" : "NO");
			if (!recreated) {
				test->result |= 8;
			}
		}
	}
	return test->result;
}

/*
Arena Trim: zest_TrimContextTransientMemory gives up the device memory the context's transient
arenas are holding without throwing away the compiled graphs. Run a graph with a large transient
image so an arena grows to fit it, trim, then run a graph with a small transient. The trim must
report exactly the bytes that were live, the capacity afterwards must be well below the peak
(rather than staying pinned at the largest thing the context ever ran, which is what the monotonic
high water mark would otherwise do), and the large graph must still be in the cache.
*/
#define ARENA_TRIM_FRAME (ZEST_MAX_FIF * 3)
#define ARENA_TRIM_RUN_COUNT (ZEST_MAX_FIF * 6)

int test__arena_trim(ZestTests *tests, Test *test) {
	static zest_size peak_capacity;
	static zest_size trim_released;
	static int big_key = 0;
	static int small_key = 1;
	if (test->frame_count == 0) {
		peak_capacity = 0;
		trim_released = 0;
	}
	zest_bool big_phase = test->frame_count < ARENA_TRIM_FRAME;
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, big_phase ? &big_key : &small_key, sizeof(int));
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, big_phase ? "Trim Big" : "Trim Small", &cache_key)) {
				zest_ImportSwapchainResource();
				zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
				info.width = big_phase ? 1024 : 64;
				info.height = big_phase ? 1024 : 64;
				zest_resource_node target = zest_AddTransientImageResource("Target", &info);

				zest_BeginRenderPass("Write Target");
				zest_ConnectOutput(target);
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				zest_BeginRenderPass("Read Target");
				zest_ConnectInput(target);
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, NULL);
				zest_EndPass();

				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == ARENA_TRIM_FRAME) {
		//Both FIF slots have run the large graph, so the arenas are at their peak. Trim outside of
		//any graph build - this is the level load / menu seam the function is meant for.
		peak_capacity = zest_GetMemoryUsage(tests->context).gpu_transient_capacity;
		trim_released = zest_TrimContextTransientMemory(tests->context);
	}
	if (test->frame_count == test->run_count) {
		zest_memory_usage_t usage = zest_GetMemoryUsage(tests->context);
		ZEST_PRINT("Arena Trim: peak %llu bytes, released %llu, settled at %llu",
			(zest_ull)peak_capacity, (zest_ull)trim_released, (zest_ull)usage.gpu_transient_capacity);
		if (test->cache_count == 0) {
			test->result |= 2;   //The graphs never came from the cache
		}
		//Trim reports what it queued for release, which is everything that was live at that moment.
		if (peak_capacity == 0 || trim_released != peak_capacity) {
			ZEST_PRINT("Arena Trim: released %llu bytes, expected the %llu that were live",
				(zest_ull)trim_released, (zest_ull)peak_capacity);
			test->result |= 4;
		}
		//The small graph must not inherit the large graph's high water mark.
		if (usage.gpu_transient_capacity >= peak_capacity) {
			ZEST_PRINT("Arena Trim: capacity still %llu bytes after trimming a %llu byte peak",
				(zest_ull)usage.gpu_transient_capacity, (zest_ull)peak_capacity);
			test->result |= 8;
		}
		//Only the memory is given up - the compiled graph stays cached.
		zest_frame_graph_cache_key_t big_cache_key = zest_InitialiseCacheKey(tests->context, &big_key, sizeof(int));
		if (!zest_GetCachedFrameGraph(tests->context, &big_cache_key)) {
			ZEST_PRINT("Arena Trim: the large graph was evicted from the cache");
			test->result |= 16;
		}
	}
	return test->result;
}

/*
Transient Report: the per graph transient report exists because an arena's high water mark cannot
say WHICH graph drove it - arenas are recycled between graphs, so their high water is a max over
everything that ever used them. Run a large graph and a small graph alternately against the same
arena and check the report attributes each peak to the right graph, accounts for the aliasing the
packer achieved (the large graph chains four passes so its third transient can reuse the first
one's bytes), and keeps those figures across a trim.
*/
#define REPORT_TRIM_FRAME (ZEST_MAX_FIF * 4)
#define REPORT_RUN_COUNT (ZEST_MAX_FIF * 6)

static void tst__build_report_graph(zest_bool big) {
	zest_ImportSwapchainResource();
	zest_image_resource_info_t info = { zest_format_r8g8b8a8_unorm };
	info.width = big ? 1024 : 64;
	info.height = big ? 1024 : 64;
	zest_resource_node t1 = zest_AddTransientImageResource("T1", &info);
	zest_resource_node t2 = zest_AddTransientImageResource("T2", &info);
	zest_resource_node t3 = zest_AddTransientImageResource("T3", &info);

	zest_BeginRenderPass("Write T1");
	zest_ConnectOutput(t1);
	zest_SetPassTask(zest_EmptyRenderPass, NULL);
	zest_EndPass();

	zest_BeginRenderPass("T1 to T2");
	zest_ConnectInput(t1);
	zest_ConnectOutput(t2);
	zest_SetPassTask(zest_EmptyRenderPass, NULL);
	zest_EndPass();

	//T1 is dead from here, so T3 can be packed into its bytes
	zest_BeginRenderPass("T2 to T3");
	zest_ConnectInput(t2);
	zest_ConnectOutput(t3);
	zest_SetPassTask(zest_EmptyRenderPass, NULL);
	zest_EndPass();

	zest_BeginRenderPass("T3 to Screen");
	zest_ConnectInput(t3);
	zest_ConnectSwapChainOutput();
	zest_SetPassTask(zest_EmptyRenderPass, NULL);
	zest_EndPass();
}

int test__transient_report(ZestTests *tests, Test *test) {
	static zest_frame_graph big_graph;
	static zest_frame_graph small_graph;
	static zest_size big_peak_before_trim;
	static int big_key = 0;
	static int small_key = 1;
	if (test->frame_count == 0) {
		big_graph = NULL;
		small_graph = NULL;
		big_peak_before_trim = 0;
	}
	zest_bool big = ((test->frame_count / ZEST_MAX_FIF) % 2) == 0;
	zest_frame_graph_cache_key_t cache_key = zest_InitialiseCacheKey(tests->context, big ? &big_key : &small_key, sizeof(int));
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = zest_GetCachedFrameGraph(tests->context, &cache_key);
		if (!frame_graph) {
			if (zest_BeginFrameGraph(tests->context, big ? "Report Big" : "Report Small", &cache_key)) {
				tst__build_report_graph(big);
				frame_graph = zest_EndFrameGraph();
			}
		} else {
			test->cache_count++;
		}
		if (big) big_graph = frame_graph; else small_graph = frame_graph;
		zest_EndFrame(tests->context, frame_graph);
		test->result |= zest_GetFrameGraphResult(frame_graph);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;

	if (test->frame_count == REPORT_TRIM_FRAME) {
		zest_frame_graph_transient_report_t reports[ZEST_MAX_GRAPH_ARENAS];
		zest_uint count = zest_GetFrameGraphTransientReport(big_graph, reports, ZEST_MAX_GRAPH_ARENAS);
		for (zest_uint i = 0; i != count; ++i) {
			big_peak_before_trim = ZEST__MAX(big_peak_before_trim, reports[i].peak_watermark);
		}
		zest_TrimContextTransientMemory(tests->context);
	}

	if (test->frame_count == test->run_count) {
		zest_PrintTransientMemoryReport(tests->context);

		zest_frame_graph_transient_report_t big_reports[ZEST_MAX_GRAPH_ARENAS];
		zest_frame_graph_transient_report_t small_reports[ZEST_MAX_GRAPH_ARENAS];
		zest_uint big_count = zest_GetFrameGraphTransientReport(big_graph, big_reports, ZEST_MAX_GRAPH_ARENAS);
		zest_uint small_count = zest_GetFrameGraphTransientReport(small_graph, small_reports, ZEST_MAX_GRAPH_ARENAS);
		if (big_count == 0 || small_count == 0) {
			ZEST_PRINT("Transient Report: no categories reported (big %u, small %u)", big_count, small_count);
			test->result |= 2;
			return test->result;
		}
		zest_size big_peak = 0, small_peak = 0, big_unaliased = 0;
		zest_uint big_executions = 0, big_resources = 0;
		for (zest_uint i = 0; i != big_count; ++i) {
			if (big_reports[i].peak_watermark > big_peak) {
				big_peak = big_reports[i].peak_watermark;
				big_unaliased = big_reports[i].unaliased_size;
				big_executions = big_reports[i].execution_count;
				big_resources = big_reports[i].resource_count;
			}
		}
		for (zest_uint i = 0; i != small_count; ++i) {
			small_peak = ZEST__MAX(small_peak, small_reports[i].peak_watermark);
		}
		//Each peak has to be attributed to the graph that actually needed it.
		if (big_peak <= small_peak) {
			ZEST_PRINT("Transient Report: peaks not attributed per graph (big %llu, small %llu)",
				(zest_ull)big_peak, (zest_ull)small_peak);
			test->result |= 4;
		}
		//Three transients placed, and the packer aliased one of them away.
		if (big_resources != 3 || big_unaliased <= big_peak) {
			ZEST_PRINT("Transient Report: expected 3 transients with aliasing, got %u placed, peak %llu, unaliased %llu",
				big_resources, (zest_ull)big_peak, (zest_ull)big_unaliased);
			test->result |= 8;
		}
		//The figures accumulate over executions and survive the trim at REPORT_TRIM_FRAME.
		if (big_executions < 2 || big_peak_before_trim == 0 || big_peak != big_peak_before_trim) {
			ZEST_PRINT("Transient Report: peak did not survive the trim (%llu before, %llu after, %u executions)",
				(zest_ull)big_peak_before_trim, (zest_ull)big_peak, big_executions);
			test->result |= 16;
		}
		//The arena the two graphs share cannot tell them apart - its high water is a max over both,
		//which is exactly why the per graph report has to exist.
		zest_arena_report_t arenas[16];
		zest_uint arena_count = zest_GetContextArenaReport(tests->context, arenas, 16);
		zest_size arena_high_water = 0;
		for (zest_uint i = 0; i != arena_count; ++i) {
			zest_ForEachFrameInFlight(fif) {
				arena_high_water = ZEST__MAX(arena_high_water, arenas[i].high_water[fif]);
			}
		}
		if (arena_count == 0 || arena_high_water < big_peak) {
			ZEST_PRINT("Transient Report: %u arenas, high water %llu, expected at least the big graph's %llu",
				arena_count, (zest_ull)arena_high_water, (zest_ull)big_peak);
			test->result |= 32;
		}
	}
	return test->result;
}

/*
Intraframe Two Graphs: a command graph flushed (without a timeline wait) in the same frame as the
render graph, both placing a transient buffer of the same category. The command graph's arena
return is deferred by one FIF cycle precisely because its GPU work may still be in flight with no
synchronisation against the render graph, so the render graph must check out a DIFFERENT arena -
the two buffers must land in different device memory backings. The pass tasks capture each
transient buffer's memory pool and the test asserts they never share one.
*/
struct IntraframeArenaCapture {
	void *command_graph_pool;
	void *render_graph_pool;
	int mismatch_frames;
	int captured_frames;
};

void tst__intraframe_command_write(const zest_command_list command_list, void *user_data) {
	IntraframeArenaCapture *capture = (IntraframeArenaCapture *)user_data;
	zest_resource_node buffer = zest_GetPassOutputResource(command_list, "CG Buffer");
	zest_buffer staging = zest_CreateStagingBuffer(command_list->device, 1024, 0);
	zest_cmd_CopyBuffer(command_list, staging, zest_GetResourceBuffer(buffer), 1024);
	zest_FreeBuffer(staging);
	capture->command_graph_pool = (void *)zest_GetResourceBuffer(buffer)->memory_pool;
}

void tst__intraframe_render_write(const zest_command_list command_list, void *user_data) {
	IntraframeArenaCapture *capture = (IntraframeArenaCapture *)user_data;
	zest_resource_node buffer = zest_GetPassOutputResource(command_list, "RG Buffer");
	zest_buffer staging = zest_CreateStagingBuffer(command_list->device, 1024, 0);
	zest_cmd_CopyBuffer(command_list, staging, zest_GetResourceBuffer(buffer), 1024);
	zest_FreeBuffer(staging);
	capture->render_graph_pool = (void *)zest_GetResourceBuffer(buffer)->memory_pool;
	capture->captured_frames++;
	if (capture->command_graph_pool && capture->command_graph_pool != capture->render_graph_pool) {
		capture->mismatch_frames++;
	}
}

int test__intraframe_two_graphs(ZestTests *tests, Test *test) {
	static IntraframeArenaCapture capture;
	if (test->frame_count == 0) {
		memset(&capture, 0, sizeof(capture));
	}
	zest_buffer_resource_info_t info = {};
	info.size = 1024;
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		capture.command_graph_pool = NULL;
		capture.render_graph_pool = NULL;
		//A command graph in the same frame as the render graph: no timeline signal, so nothing
		//waits on its GPU work and its arena must stay unavailable until the FIF slot cycles.
		if (zest_BeginCommandGraph(tests->context, "Intraframe Command Graph")) {
			zest_resource_node cg_buffer = zest_AddTransientBufferResource("CG Buffer", &info);
			zest_FlagResourceAsEssential(cg_buffer);

			zest_BeginTransferPass("CG Upload");
			zest_ConnectOutput(cg_buffer);
			zest_SetPassTask(tst__intraframe_command_write, &capture);
			zest_EndPass();

			zest_frame_graph command_graph = zest_EndFrameGraph();
			test->result |= zest_GetFrameGraphResult(command_graph);
			zest_FlushFrameGraph(command_graph);
		}
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Intraframe Render Graph", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node rg_buffer = zest_AddTransientBufferResource("RG Buffer", &info);

			zest_BeginTransferPass("RG Upload");
			zest_ConnectOutput(rg_buffer);
			zest_SetPassTask(tst__intraframe_render_write, &capture);
			zest_EndPass();

			zest_BeginRenderPass("Read Buffer");
			zest_ConnectInput(rg_buffer);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
		//A fire-and-forget command graph's command buffer stays in the pending state as far as
		//validation is concerned (nothing ever waits on it), so the next frame's per-FIF command
		//pool reset would trip VUID-vkResetCommandPool-commandPool-00040 - a pre-existing hazard
		//of unwaited command graphs, unrelated to arenas. Idling the device retires the command
		//buffers; the deferred arena returns still only drain on the FIF cycle, so the
		//distinct-backing assertion above stays meaningful.
		zest_WaitForIdleDevice(tests->device);
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == test->run_count) {
		if (capture.captured_frames == 0) {
			test->result |= 2;   //The graphs never executed their transfer passes
		} else if (capture.mismatch_frames != capture.captured_frames) {
			ZEST_PRINT("Intraframe Two Graphs: buffers shared a backing on %i of %i frames",
				capture.captured_frames - capture.mismatch_frames, capture.captured_frames);
			test->result |= 4;
		}
	}
	return test->result;
}

#define TRANSIENT_VIEW_ROWS 64
#define TRANSIENT_VIEW_ROW_WORDS 12
#define TRANSIENT_VIEW_ROW_BYTES 48

//Mode 0 writes row r, word k as r * 12 + k + 7 through 48 byte rows. Mode 1 checks every word through the rows and through uvec4s
static const char *transient_view_glsl =
	"#version 450\n"
	"#extension GL_EXT_nonuniform_qualifier : require\n"
	"layout(local_size_x = 64) in;\n"
	"layout(push_constant) uniform push_block { uint rows_index; uint quads_index; uint result_index; uint row_count; uint mode; } push;\n"
	"struct transient_row { uint values[12]; };\n"
	"layout(std430, set = 0, binding = 5) buffer row_buffer { transient_row rows[]; } row_buffers[];\n"
	"layout(std430, set = 0, binding = 5) buffer quad_buffer { uvec4 quads[]; } quad_buffers[];\n"
	"layout(std430, set = 0, binding = 5) buffer result_buffer { uint checked; uint mismatches; } result_buffers[];\n"
	"void main() {\n"
	"	uint row = gl_GlobalInvocationID.x;\n"
	"	if (row >= push.row_count) return;\n"
	"	if (push.mode == 0) {\n"
	"		for (uint word = 0; word != 12; ++word) row_buffers[push.rows_index].rows[row].values[word] = row * 12 + word + 7;\n"
	"		return;\n"
	"	}\n"
	"	uint mismatches = 0;\n"
	"	for (uint word = 0; word != 12; ++word) {\n"
	"		if (row_buffers[push.rows_index].rows[row].values[word] != row * 12 + word + 7) mismatches++;\n"
	"	}\n"
	"	for (uint quad = 0; quad != 3; ++quad) {\n"
	"		uvec4 values = quad_buffers[push.quads_index].quads[row * 3 + quad];\n"
	"		for (uint lane = 0; lane != 4; ++lane) {\n"
	"			if (values[lane] != row * 12 + quad * 4 + lane + 7) mismatches++;\n"
	"		}\n"
	"	}\n"
	"	atomicAdd(result_buffers[push.result_index].checked, 24);\n"
	"	if (mismatches != 0) atomicAdd(result_buffers[push.result_index].mismatches, mismatches);\n"
	"}\n";

static const char *transient_view_hlsl =
	"cbuffer zest_push : register(b0, space0) { uint rows_index; uint quads_index; uint result_index; uint row_count; uint mode; };\n"
	"struct transient_row { uint values[12]; };\n"
	"RWStructuredBuffer<transient_row> zest_write_rows[] : register(u0, space105);\n"
	"StructuredBuffer<transient_row> zest_rows[] : register(t0, space105);\n"
	"StructuredBuffer<uint4> zest_quads[] : register(t0, space109);\n"
	"RWByteAddressBuffer zest_results[] : register(u0, space110);\n"
	"[numthreads(64, 1, 1)]\n"
	"void main(uint3 thread_id : SV_DispatchThreadID) {\n"
	"	uint row = thread_id.x;\n"
	"	if (row >= row_count) return;\n"
	"	if (mode == 0) {\n"
	"		for (uint word = 0; word != 12; ++word) zest_write_rows[NonUniformResourceIndex(rows_index)][row].values[word] = row * 12 + word + 7;\n"
	"		return;\n"
	"	}\n"
	"	uint mismatches = 0;\n"
	"	for (uint word = 0; word != 12; ++word) {\n"
	"		if (zest_rows[NonUniformResourceIndex(rows_index)][row].values[word] != row * 12 + word + 7) mismatches++;\n"
	"	}\n"
	"	for (uint quad = 0; quad != 3; ++quad) {\n"
	"		uint4 values = zest_quads[NonUniformResourceIndex(quads_index)][row * 3 + quad];\n"
	"		for (uint lane = 0; lane != 4; ++lane) {\n"
	"			if (values[lane] != row * 12 + quad * 4 + lane + 7) mismatches++;\n"
	"		}\n"
	"	}\n"
	"	zest_results[NonUniformResourceIndex(result_index)].InterlockedAdd(0, 24);\n"
	"	if (mismatches != 0) zest_results[NonUniformResourceIndex(result_index)].InterlockedAdd(4, mismatches);\n"
	"}\n";

struct TransientViewPush {
	zest_uint rows_index;
	zest_uint quads_index;
	zest_uint result_index;
	zest_uint row_count;
	zest_uint mode;
};

struct TransientViewState {
	zest_compute_handle compute;
	zest_uint result_index;
	zest_uint write_index;			//Stride 48 in the writing pass
	zest_uint read_index;			//Stride 48 again in the reading pass
	zest_uint quads_index;			//Stride 16
	zest_uint extra_indexes[2];		//Strides 32 and 64, which fill the table
	zest_uint overflow_index;		//Stride 96, one more than the table holds
	zest_size offset_remainder;		//The buffer's offset modulo 48
};

static void transient_view_write_task(const zest_command_list command_list, void *user_data) {
	TransientViewState *state = (TransientViewState *)user_data;
	zest_resource_node rows = zest_GetPassOutputResource(command_list, "Structured Rows");
	state->write_index = zest_GetTransientStructuredBufferIndex(command_list, rows, TRANSIENT_VIEW_ROW_BYTES);
	zest_cmd_BindComputePipeline(command_list, zest_GetCompute(state->compute));
	TransientViewPush push = { state->write_index, 0, 0, TRANSIENT_VIEW_ROWS, 0 };
	zest_cmd_SendPushConstants(command_list, &push, sizeof(push));
	zest_cmd_DispatchCompute(command_list, 1, 1, 1);
}

static void transient_view_read_task(const zest_command_list command_list, void *user_data) {
	TransientViewState *state = (TransientViewState *)user_data;
	zest_resource_node rows = zest_GetPassInputResource(command_list, "Structured Rows");
	state->offset_remainder = rows->storage_buffer->memory_offset % TRANSIENT_VIEW_ROW_BYTES;
	state->read_index = zest_GetTransientStructuredBufferIndex(command_list, rows, TRANSIENT_VIEW_ROW_BYTES);
	state->quads_index = zest_GetTransientStructuredBufferIndex(command_list, rows, 16);
	state->extra_indexes[0] = zest_GetTransientStructuredBufferIndex(command_list, rows, 32);
	state->extra_indexes[1] = zest_GetTransientStructuredBufferIndex(command_list, rows, 64);
	state->overflow_index = zest_GetTransientStructuredBufferIndex(command_list, rows, 96);
	zest_cmd_BindComputePipeline(command_list, zest_GetCompute(state->compute));
	TransientViewPush push = { state->read_index, state->quads_index, state->result_index, TRANSIENT_VIEW_ROWS, 1 };
	zest_cmd_SendPushConstants(command_list, &push, sizeof(push));
	zest_cmd_DispatchCompute(command_list, 1, 1, 1);
}

//Four structured views of one transient, one per stride, each reading the rows where the raw bytes put them, and a fifth refused
int test__transient_structured_buffer(ZestTests *tests, Test *test) {
	zest_device device = tests->device;
	test->frame_count++;
	zest_bool hlsl = zest_GetDevicePlatform(device) == zest_platform_d3d12;
	zest_shader_handle shader = zest_CreateShader(device, hlsl ? transient_view_hlsl : transient_view_glsl, zest_compute_shader, "transient_view_comp", NULL, ZEST_TRUE);
	TransientViewState state = {};
	state.compute = zest_CreateCompute(device, "Transient Structured Buffer", shader);
	zest_buffer_info_t result_info = zest_CreateBufferInfo(zest_buffer_type_storage, zest_memory_usage_gpu_to_cpu);
	zest_buffer result_buffer = zest_CreateBuffer(device, sizeof(zest_uint) * 2, &result_info);
	int failed = !state.compute.value || !result_buffer;
	if (!failed) {
		memset(zest_BufferData(result_buffer), 0, sizeof(zest_uint) * 2);
		state.result_index = zest_AcquireStorageBufferIndex(device, result_buffer);
		if (zest_BeginCommandGraph(tests->context, "Transient Structured Buffer")) {
			zest_buffer_resource_info_t rows_info = {};
			rows_info.size = TRANSIENT_VIEW_ROW_BYTES * TRANSIENT_VIEW_ROWS;
			//A common multiple of 16, 32, 48, 64 and 96
			rows_info.element_alignment = 192;
			zest_resource_node rows = zest_AddTransientBufferResource("Structured Rows", &rows_info);
			zest_resource_node result = zest_ImportBufferResource("Structured Result", result_buffer, 0);
			zest_BeginComputePass("Write Rows");
			zest_ConnectOutput(rows);
			zest_SetPassTask(transient_view_write_task, &state);
			zest_EndPass();
			zest_BeginComputePass("Read Rows");
			zest_ConnectInput(rows);
			zest_ConnectOutput(result);
			zest_SetPassTask(transient_view_read_task, &state);
			zest_EndPass();
			zest_frame_graph frame_graph = zest_EndFrameGraph();
			failed |= frame_graph == NULL || zest_FlushFrameGraphAndWait(frame_graph) != zest_semaphore_status_success;
		} else {
			failed = 1;
		}
		zest_uint *counts = (zest_uint *)zest_BufferData(result_buffer);
		if (counts[0] != TRANSIENT_VIEW_ROWS * TRANSIENT_VIEW_ROW_WORDS * 2 || counts[1] != 0) {
			ZEST_PRINT("\t%u values checked, %u mismatches, expected %u and 0", counts[0], counts[1], TRANSIENT_VIEW_ROWS * TRANSIENT_VIEW_ROW_WORDS * 2);
			failed = 1;
		}
		if (state.offset_remainder != 0) {
			ZEST_PRINT("\tThe transient's offset isn't a multiple of 48");
			failed = 1;
		}
		if (state.write_index == ZEST_INVALID || state.read_index != state.write_index) {
			ZEST_PRINT("\tStride 48 gave %u in the writing pass and %u in the reading pass", state.write_index, state.read_index);
			failed = 1;
		}
		zest_uint indexes[4] = { state.read_index, state.quads_index, state.extra_indexes[0], state.extra_indexes[1] };
		zest_bool distinct = ZEST_TRUE;
		for (int first = 0; first != 4; ++first) {
			distinct &= indexes[first] != ZEST_INVALID;
			for (int second = first + 1; second != 4; ++second) {
				distinct &= indexes[first] != indexes[second];
			}
		}
		if (!distinct) {
			ZEST_PRINT("\tThe views for strides 48, 16, 32 and 64 aren't four distinct indexes: %u, %u, %u, %u", indexes[0], indexes[1], indexes[2], indexes[3]);
			failed = 1;
		}
		if (state.overflow_index != ZEST_INVALID) {
			ZEST_PRINT("\tA fifth stride gave index %u rather than ZEST_INVALID", state.overflow_index);
			failed = 1;
		}
		if (zest_GetValidationErrorCount(device) != 1) {
			ZEST_PRINT("\t%u validation errors, expected the one for the fifth stride", zest_GetValidationErrorCount(device));
			failed = 1;
		}
		zest_ResetValidationErrors(device);
		zest_ReleaseStorageBufferIndex(device, state.result_index);
	}
	if (result_buffer) zest_FreeBufferNow(result_buffer);
	if (state.compute.value) zest_FreeCompute(state.compute);
	zest_FreeShader(shader);
	test->result = failed;
	test->result |= zest_GetValidationErrorCount(device);
	return test->result;
}

#define GPU_PROFILE_BUFFER_SIZE 1024

struct GPUProfileTestState {
	int recorded_frames[ZEST_MAX_FIF];	//The test frame each frame in flight last recorded, -1 before its first
	int checked_frames;
};

static void gpu_profile_upload_task(const zest_command_list command_list, void *user_data) {
	zest_resource_node buffer = zest_GetPassOutputResource(command_list, "Profile Upload Buffer");
	zest_buffer staging = zest_CreateStagingBuffer(command_list->device, GPU_PROFILE_BUFFER_SIZE, 0);
	zest_cmd_CopyBuffer(command_list, staging, zest_GetResourceBuffer(buffer), GPU_PROFILE_BUFFER_SIZE);
	zest_FreeBuffer(staging);
}

static void gpu_profile_compute_task(const zest_command_list command_list, void *user_data) {
	Test *test = (Test *)user_data;
	zest_BeginGPUProfile(command_list, "Profile Region %d", test->frame_count);
	zest_EndGPUProfile(command_list);
	//Toggle a second region on alternating FIF cycles so later passes' query indices shift across queues
	if (((test->frame_count / ZEST_MAX_FIF) % 2) == 1) {
		zest_BeginGPUProfile(command_list, "Profile Extra Region");
		zest_EndGPUProfile(command_list);
	}
}

static zest_bool gpu_profile_has_result(zest_gpu_profile_result_t *results, zest_uint count, const char *name, zest_uint depth) {
	for (zest_uint result_index = 0; result_index != count; ++result_index) {
		if (results[result_index].depth == depth && strcmp(results[result_index].name, name) == 0) return ZEST_TRUE;
	}
	return ZEST_FALSE;
}

static zest_bool gpu_profile_has_smoothed(zest_gpu_profile_smoothed_t *smoothed, zest_uint count, const char *name) {
	for (zest_uint smoothed_index = 0; smoothed_index != count; ++smoothed_index) {
		if (smoothed[smoothed_index].depth == 0 && strcmp(smoothed[smoothed_index].name, name) == 0) return ZEST_TRUE;
	}
	return ZEST_FALSE;
}

static const char *gpu_profile_pass_names[3] = { "Profile Upload", "Profile Compute", "Profile Draw" };

//The results zest_BeginFrame read back must be the ones recorded_frame wrote, with every timing in range
static int gpu_profile_check_results(zest_context context, int recorded_frame) {
	int failed = 0;
	zest_uint count = 0;
	zest_gpu_profile_result_t *results = zest_GetGPUProfileResults(context, &count);
	for (int pass = 0; pass != 3; ++pass) {
		if (!gpu_profile_has_result(results, count, gpu_profile_pass_names[pass], 0)) {
			ZEST_PRINT("\tThe results read back for frame %d have no \"%s\" at depth 0", recorded_frame, gpu_profile_pass_names[pass]);
			failed |= 2;
		}
	}
	char region_name[ZEST_GPU_PROFILE_NAME_LENGTH];
	snprintf(region_name, sizeof(region_name), "Profile Region %d", recorded_frame);
	if (!gpu_profile_has_result(results, count, region_name, 1)) {
		ZEST_PRINT("\tThe results read back for frame %d have no \"%s\" at depth 1, so they came from another frame", recorded_frame, region_name);
		failed |= 4;
	}
	zest_bool expect_extra = ((recorded_frame / ZEST_MAX_FIF) % 2) == 1;
	zest_bool has_extra = gpu_profile_has_result(results, count, "Profile Extra Region", 1);
	if (has_extra != expect_extra) {
		ZEST_PRINT("\tFrame %d %s \"Profile Extra Region\" at depth 1", recorded_frame, has_extra ? "unexpectedly had" : "missed");
		failed |= 128;
	}
	for (zest_uint result_index = 0; result_index != count; ++result_index) {
		double microseconds = results[result_index].microseconds;
		if (microseconds < 0.0 || microseconds > 1000000.0) {
			ZEST_PRINT("\t\"%s\" took %f microseconds in frame %d, expected 0 to 1000000", results[result_index].name, microseconds, recorded_frame);
			failed |= 8;
		}
	}
	if (zest_GetGPUProfileTotalTime(context) <= 0.0) {
		ZEST_PRINT("\tThe GPU profile total for frame %d is %f microseconds, expected more than 0", recorded_frame, zest_GetGPUProfileTotalTime(context));
		failed |= 16;
	}
	return failed;
}

//Transfer, compute and graphics passes on their own queues, each frame's timings read back once its frame in flight comes round again
int test__gpu_profiler_timestamps(ZestTests *tests, Test *test) {
	static GPUProfileTestState state;
	if (test->frame_count == 0) {
		for (int fif = 0; fif != ZEST_MAX_FIF; ++fif) state.recorded_frames[fif] = -1;
		state.checked_frames = 0;
	}
	zest_buffer_resource_info_t info = {};
	info.size = GPU_PROFILE_BUFFER_SIZE;
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_uint fif = zest_CurrentFIF(tests->context);
		if (state.recorded_frames[fif] >= 0) {
			test->result |= gpu_profile_check_results(tests->context, state.recorded_frames[fif]);
			state.checked_frames++;
		}
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "GPU Profile Graph", 0)) {
			zest_ImportSwapchainResource();
			zest_resource_node upload_buffer = zest_AddTransientBufferResource("Profile Upload Buffer", &info);
			zest_resource_node compute_buffer = zest_AddTransientBufferResource("Profile Compute Buffer", &info);

			zest_BeginTransferPass("Profile Upload");
			zest_ConnectOutput(upload_buffer);
			zest_SetPassTask(gpu_profile_upload_task, NULL);
			zest_EndPass();

			//Independent of the upload so the two share a wave, which is what puts them on their own queues
			zest_BeginComputePass("Profile Compute");
			zest_ConnectOutput(compute_buffer);
			zest_SetPassTask(gpu_profile_compute_task, test);
			zest_EndPass();

			zest_BeginRenderPass("Profile Draw");
			zest_ConnectInput(upload_buffer);
			zest_ConnectInput(compute_buffer);
			zest_ConnectSwapChainOutput();
			zest_SetPassTask(zest_EmptyRenderPass, NULL);
			zest_EndPass();

			frame_graph = zest_EndFrameGraph();
		}
		state.recorded_frames[fif] = test->frame_count;
		zest_EndFrame(tests->context, frame_graph);
		test->result |= frame_graph ? zest_GetFrameGraphResult(frame_graph) : 1;
	}
	test->result |= zest_GetValidationErrorCount(tests->device);
	test->frame_count++;
	if (test->frame_count == test->run_count) {
		if (state.checked_frames == 0) {
			ZEST_PRINT("\tNo frame read back another frame's GPU timings");
			test->result |= 32;
		}
		zest_uint smoothed_count = 0;
		zest_gpu_profile_smoothed_t *smoothed = zest_GetGPUProfileSmoothedResults(tests->context, &smoothed_count);
		for (int pass = 0; pass != 3; ++pass) {
			if (!gpu_profile_has_smoothed(smoothed, smoothed_count, gpu_profile_pass_names[pass])) {
				ZEST_PRINT("\tThe smoothed GPU results have no \"%s\"", gpu_profile_pass_names[pass]);
				test->result |= 64;
			}
		}
	}
	return test->result;
}


