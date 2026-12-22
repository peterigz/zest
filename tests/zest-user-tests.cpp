#include "zest-tests.h"

//Test that various usage errors are gracefully handled and reported to the user with clear instructions
//on how to fix

//Test zest_BeginFrame zest_UpdateDevice omission.
int test__no_update_device(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	if (zest_BeginFrame(tests->context)) {
		zest_EndFrame(tests->context, 0);
	}
	test->result |= (zest_GetValidationErrorCount(tests->device) != 1);
	test->frame_count++;
	return test->result;
}

//Test zest_BeginFrame zest_EndFrame omission.
int test__no_end_frame(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	for(int i = 0; i != 2; i++) {
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
		}
	}
	test->result |= (zest_GetValidationErrorCount(tests->device) != 1);
	test->frame_count++;
	return test->result;
}

//Test output to swap chain but didn't import
int test__no_swapchain_import(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	zest_UpdateDevice(tests->device);
	if (zest_BeginFrame(tests->context)) {
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginFrameGraph(tests->context, "Blank Screen", 0)) {
			zest_BeginRenderPass("Draw Nothing"); {
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, 0);
				zest_EndPass();
			}
			frame_graph = zest_EndFrameGraph();
		}
		zest_EndFrame(tests->context, frame_graph);
	}
	test->result |= (zest_GetValidationErrorCount(tests->device) != 1);
	test->frame_count++;
	return test->result;
}

//Test that a frame graph still works with or without the zest_EndPass function. If zest_EndPass is omitted
//it should be called anyway inside a begin pass function
int test__no_end_pass(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};

	int passed_tests = 0;
	int total_tests = 0;
	{
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Blank Screen", 0)) {
				zest_ImportSwapchainResource();
				zest_BeginRenderPass("Draw Nothing"); {
					zest_ConnectSwapChainOutput();
					zest_SetPassTask(zest_EmptyRenderPass, 0);
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 0);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 1, phase_passed == phase_total);
	}

	{
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Blank Screen", 0)) {
				zest_ImportSwapchainResource();
				zest_BeginRenderPass("Initial Pass"); {
					zest_ConnectSwapChainOutput();
					zest_SetPassTask(zest_EmptyRenderPass, 0);
				}
				zest_BeginRenderPass("Draw Nothing"); {
					zest_ConnectSwapChainOutput();
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 0);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 2, phase_passed == phase_total);
	}

	test->result |= (total_tests != passed_tests);
	test->frame_count++;
	return test->result;
}

//Test bad ordering of frame graph functions
int test__bad_frame_graph_ordering(ZestTests *tests, Test *test) {
	zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
	int passed_tests = 0;
	int total_tests = 0;

	{
		//Phase 1: Connect swap chain must go inside a pass
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Blank Screen", 0)) {
				zest_ImportSwapchainResource();
				zest_ConnectSwapChainOutput();
				zest_BeginRenderPass("Draw Nothing"); {
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 1);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 1, phase_passed == phase_total);
	}

	zest_ResetValidationErrors(tests->device);

	{
		//Phase 2: Connect ouput must go inside/after the transfer pass
		zest_buffer_resource_info_t buffer_info = {};
		buffer_info.size = sizeof(float) * 1024;
		int phase_total = 0;
		int phase_passed = 0;
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginCommandGraph(tests->context, "Blank Screen")) {
			zest_resource_node output_a = zest_AddTransientBufferResource("Output A", &buffer_info);

			zest_ConnectOutput(output_a);
			zest_BeginTransferPass("Transfer"); {
				zest_SetPassTask(zest_TransferBuffer, tests);
			}
			frame_graph = zest_EndFrameGraph();
			zest_FlushFrameGraph(frame_graph);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 1);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 2, phase_passed == phase_total);
	}

	zest_ResetValidationErrors(tests->device);

	{
		//Phase 3: Can only connect swapchain inside a zest_BeginFrame
		zest_buffer_resource_info_t buffer_info = {};
		buffer_info.size = sizeof(float) * 1024;
		int phase_total = 0;
		int phase_passed = 0;
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginCommandGraph(tests->context, "Blank Screen")) {
			zest_ImportSwapchainResource();
			zest_BeginRenderPass("Draw Nothing"); {
				zest_SetPassTask(zest_EmptyRenderPass, 0);
				zest_ConnectSwapChainOutput();
				zest_EndPass();
			}
			frame_graph = zest_EndFrameGraph();
			zest_FlushFrameGraph(frame_graph);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 2);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 3, phase_passed == phase_total);
	}

	zest_ResetValidationErrors(tests->device);

	{
		//Phase 4: Call zest_BeginFrame without a corresponding zest_EndFrame
		zest_buffer_resource_info_t buffer_info = {};
		buffer_info.size = sizeof(float) * 1024;
		int phase_total = 0;
		int phase_passed = 0;
		zest_frame_graph frame_graph = NULL;
		zest_UpdateDevice(tests->device);
		zest_BeginFrame(tests->context);
		zest_BeginFrame(tests->context);
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 1);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 4, phase_passed == phase_total);
	}

	zest_ResetValidationErrors(tests->device);

	{
		//Phase 5: Call zest_EndFrame without a corresponding zest_BeginFrame
		zest_buffer_resource_info_t buffer_info = {};
		buffer_info.size = sizeof(float) * 1024;
		int phase_total = 0;
		int phase_passed = 0;
		zest_frame_graph frame_graph = NULL;
		zest_UpdateDevice(tests->device);
		zest_EndFrame(tests->context, 0);
		zest_EndFrame(tests->context, 0);
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 1);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 5, phase_passed == phase_total);
	}

	{
		//Phase 6: Try and connect an invalid resource
		zest_buffer_resource_info_t buffer_info = {};
		buffer_info.size = sizeof(float) * 1024;
		int phase_total = 0;
		int phase_passed = 0;
		zest_frame_graph frame_graph = NULL;
		if (zest_BeginCommandGraph(tests->context, "Blank Screen")) {
			zest_BeginRenderPass("Draw Nothing"); {
				zest_SetPassTask(zest_EmptyRenderPass, 0);
				zest_ConnectInput((zest_resource_node)&phase_total);
				zest_ConnectOutput((zest_resource_node)&phase_total);
				zest_EndPass();
			}
			frame_graph = zest_EndFrameGraph();
			zest_FlushFrameGraph(frame_graph);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 2);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 6, phase_passed == phase_total);
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

//Test frame graph state errors: nested BeginFrameGraph, EndFrameGraph without Begin, pass outside scope
int test__frame_graph_state_errors(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		//Phase 1: Call BeginFrameGraph twice without EndFrameGraph
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_BeginFrameGraph(tests->context, "First Graph", 0);
			zest_BeginFrameGraph(tests->context, "Second Graph", 0);
			zest_EndFrame(tests->context, 0);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) >= 1);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 1, phase_passed == phase_total);
	}

	zest_ResetValidationErrors(tests->device);

	{
		//Phase 2: Call EndFrameGraph without BeginFrameGraph
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		zest_frame_graph frame_graph = 0;
		if (zest_BeginFrame(tests->context)) {
			frame_graph = zest_EndFrameGraph();
			zest_EndFrame(tests->context, frame_graph);
		}
		phase_passed = !frame_graph;
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 2, phase_passed == phase_total);
	}

	zest_ResetValidationErrors(tests->device);

	{
		//Phase 3: Call BeginRenderPass outside frame graph scope
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		zest_pass_node pass = 0;
		if (zest_BeginFrame(tests->context)) {
			pass = zest_BeginRenderPass("Orphan Pass");
			zest_EndFrame(tests->context, 0);
		}
		phase_passed = !pass;
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
		PrintTestUpdate(test, 3, phase_passed == phase_total);
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

//Test that a pass without a task callback is reported
int test__pass_without_task(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Taskless Pass Test", 0)) {
				zest_ImportSwapchainResource();
				zest_BeginRenderPass("No Task Pass"); {
					zest_ConnectSwapChainOutput();
					//Deliberately omit zest_SetPassTask
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		zest_PrintReports(tests->context);
		phase_passed = (zest_ReportCount(tests->context) >= 3);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

//Test that an imported resource that is never connected is reported
int test__unused_imported_resource(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Unused Resource Test", 0)) {
				zest_ImportSwapchainResource();
				//Create a transient image but never connect it
				zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
				info.width = 256;
				info.height = 256;
				zest_resource_node unused_resource = zest_AddTransientImageResource("Unused Image", &info);

				zest_BeginRenderPass("Draw Pass"); {
					zest_ConnectSwapChainOutput();
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		//Should report about the unused/culled resource
		phase_passed = (zest_ReportCount(tests->context) >= 1);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

//Test that importing swapchain but never outputting to it is reported
int test__unused_swapchain(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Unused Swapchain Test", 0)) {
				zest_ImportSwapchainResource();
				//Import swapchain but never connect it as output
				zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
				info.width = 256;
				info.height = 256;
				zest_resource_node output = zest_AddTransientImageResource("Output Image", &info);
				zest_FlagResourceAsEssential(output);

				zest_BeginRenderPass("Draw Pass"); {
					zest_ConnectOutput(output);
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		//Should report about the unused swapchain
		zest_PrintReports(tests->context);
		phase_passed = (zest_ReportCount(tests->context) >= 3);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

//Test that buffer outputs in render passes are allowed (valid use case for storage buffers, etc)
int test__buffer_output_in_render_pass(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		//Phase 1: Connect a buffer as output in a render pass - this should be allowed
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Buffer Output Test", 0)) {
				zest_ImportSwapchainResource();
				zest_buffer_resource_info_t buffer_info = {};
				buffer_info.size = sizeof(float) * 1024;
				zest_resource_node buffer_resource = zest_AddTransientBufferResource("Buffer", &buffer_info);
				zest_FlagResourceAsEssential(buffer_resource);

				zest_BeginRenderPass("Draw Pass"); {
					zest_ConnectSwapChainOutput();
					//Buffer output in render pass is valid (e.g., storage buffer writes)
					zest_ConnectOutput(buffer_resource);
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		//Should compile and execute without errors
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 0);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

//Test importing swapchain multiple times in one graph
int test__multiple_swapchain_imports(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Multiple Swapchain Test", 0)) {
				zest_ImportSwapchainResource();
				zest_ImportSwapchainResource(); //Second import - should error

				zest_BeginRenderPass("Draw Pass"); {
					zest_ConnectSwapChainOutput();
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		phase_passed = (zest_GetValidationErrorCount(tests->device) >= 1);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

//Test that the frame graph compiler correctly reorders passes for transient resource dependencies
int test__transient_dependency_ordering(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		int phase_total = 0;
		int phase_passed = 0;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Dependency Ordering Test", 0)) {
				zest_ImportSwapchainResource();

				//Create transient image resource
				zest_image_resource_info_t info = {zest_format_r8g8b8a8_unorm};
				info.width = 256;
				info.height = 256;
				zest_resource_node intermediate = zest_AddTransientImageResource("Intermediate", &info);

				//Pass A: reads the intermediate (declared first, but should execute second)
				zest_BeginRenderPass("Pass A - Reader"); {
					zest_ConnectInput(intermediate);
					zest_ConnectSwapChainOutput();
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}

				//Pass B: writes the intermediate (declared second, but should execute first)
				zest_BeginRenderPass("Pass B - Writer"); {
					zest_ConnectOutput(intermediate);
					zest_SetPassTask(zest_EmptyRenderPass, 0);
					zest_EndPass();
				}

				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		//Should compile without errors - compiler should reorder correctly
		phase_passed = (zest_GetValidationErrorCount(tests->device) == 0);
		phase_total += 1;
		passed_tests += phase_passed;
		total_tests += phase_total;
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

int test__resources_with_same_name(ZestTests *tests, Test *test) {
	int passed_tests = 0;
	int total_tests = 0;

	{
		zest_buffer_resource_info_t buffer_info = {};
		buffer_info.size = sizeof(float) * 1024;
		zest_image_resource_info_t image_info = {zest_format_r8g8b8a8_unorm};
		image_info.width = 256;
		image_info.height = 256;
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Multiple Resources with the same name test", 0)) {
				zest_ImportSwapchainResource();
				zest_resource_node buffer_a = zest_AddTransientBufferResource("Buffer", &buffer_info);
				zest_resource_node buffer_b = zest_AddTransientBufferResource("Buffer", &buffer_info);
				zest_resource_node image_a = zest_AddTransientImageResource("Image", &image_info);
				zest_resource_node image_b = zest_AddTransientImageResource("Image", &image_info);

				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		total_tests += 1;
	}

	zest_uint validation_count = zest_GetValidationErrorCount(tests->device);
	test->result |= (validation_count == 0);
	test->frame_count++;
	return test->result;
}

int test__add_2_resources_the_same(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->texture)) {
		zest_image_info_t image_info = zest_CreateImageInfo(256, 256);
		image_info.flags = zest_image_preset_storage;
		tests->texture = zest_CreateImage(tests->device, &image_info);
	}

	int passed_tests = 0;
	int total_tests = 0;

	{
		zest_buffer_info_t buffer_info = zest_CreateBufferInfo(zest_buffer_type_vertex, zest_memory_usage_gpu_only);
		zest_buffer buffer = zest_CreateBuffer(tests->device, 1024, &buffer_info);
		zest_image_resource_info_t image_info = {zest_format_r8g8b8a8_unorm};
		image_info.width = 256;
		image_info.height = 256;
		zest_UpdateDevice(tests->device);
		zest_image image = zest_GetImage(tests->texture);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "2 Resources the same test", 0)) {
				zest_ImportSwapchainResource();
				zest_resource_node buffer_a = zest_ImportBufferResource("Buffer a", buffer, 0);
				zest_resource_node buffer_b = zest_ImportBufferResource("Buffer b", buffer, 0);
				zest_resource_node image_a = zest_ImportImageResource("Image a", image, 0);
				zest_resource_node image_b = zest_ImportImageResource("Image b", image, 0);

				if (buffer_b == NULL && image_b == NULL) {
					passed_tests++;
				}

				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		total_tests += 1;
	}

	test->result |= (passed_tests != total_tests);
	test->frame_count++;
	return test->result;
}

int test__acquire_release_resources(ZestTests *tests, Test *test) {
	if (!zest_IsValidHandle((void*)&tests->texture)) {
		zest_image_info_t image_info = zest_CreateImageInfo(256, 256);
		image_info.flags = zest_image_preset_storage;
		tests->texture = zest_CreateImage(tests->device, &image_info);
	}

	zest_image image = zest_GetImage(tests->texture);

	zest_uint indexes[2];
	indexes[0] = zest_AcquireSampledImageIndex(tests->device, image, zest_texture_2d_binding);
	indexes[1] = zest_AcquireSampledImageIndex(tests->device, image, zest_texture_array_binding);

	zest_ReleaseImageIndex(tests->device, image, zest_texture_2d_binding);
	zest_ReleaseImageIndex(tests->device, image, zest_texture_array_binding);
	zest_ReleaseImageIndex(tests->device, image, zest_texture_2d_binding);
	zest_ReleaseImageIndex(tests->device, image, zest_texture_array_binding);

	zest_ReleaseBindlessIndex(tests->device, indexes[0], zest_texture_2d_binding);
	zest_ReleaseBindlessIndex(tests->device, indexes[1], zest_texture_array_binding);

	zest_ReleaseBindlessIndex(tests->device, 10, zest_texture_2d_binding);
	zest_ReleaseBindlessIndex(tests->device, 11, zest_texture_array_binding);

	zest_ReleaseBindlessIndex(tests->device, 10, zest_texture_2d_binding);
	zest_ReleaseBindlessIndex(tests->device, 11, zest_texture_array_binding);

	zest_uint report_count = zest_ReportCount(tests->context);

	test->result |= (report_count != 4);
	test->frame_count++;
	return test->result;
}

int test__device_platform_query(ZestTests *tests, Test *test) {
	test->result = zest_GetDevicePlatform(tests->device) == tests->platform ? 0 : 1;
	test->frame_count++;
	return 0;
}

//Reads the flag after every frame, because the next zest_BeginFrame clears it
static zest_bool run_frames_until_swapchain_recreated(ZestTests *tests) {
	for (int frame = 0; frame != 10; ++frame) {
		SDL_Event event;
		while (SDL_PollEvent(&event)) {}
		zest_UpdateDevice(tests->device);
		if (zest_BeginFrame(tests->context)) {
			zest_frame_graph frame_graph = NULL;
			if (zest_BeginFrameGraph(tests->context, "Swapchain Resize", 0)) {
				zest_ImportSwapchainResource();
				zest_BeginRenderPass("Clear Swapchain");
				zest_ConnectSwapChainOutput();
				zest_SetPassTask(zest_EmptyRenderPass, 0);
				zest_EndPass();
				frame_graph = zest_EndFrameGraph();
			}
			zest_EndFrame(tests->context, frame_graph);
		}
		if (zest_SwapchainWasRecreated(tests->context)) return ZEST_TRUE;
	}
	return ZEST_FALSE;
}

static int resize_window_and_check_swapchain(ZestTests *tests, int width, int height) {
	zest_window_data_t *window_data = &tests->context->window_data;
	SDL_SetWindowSize((SDL_Window *)window_data->window_handle, width, height);
	int failed = !run_frames_until_swapchain_recreated(tests);
	int framebuffer_width = 0, framebuffer_height = 0, window_width = 0, window_height = 0;
	window_data->window_sizes_callback(window_data, &framebuffer_width, &framebuffer_height, &window_width, &window_height);
	zest_extent2d_t extent = zest_GetSwapChainExtent(tests->context);
	failed |= extent.width != (zest_uint)framebuffer_width || extent.height != (zest_uint)framebuffer_height;
	return failed;
}

int test__swapchain_resize(ZestTests *tests, Test *test) {
	zest_window_data_t *window_data = &tests->context->window_data;
	int framebuffer_width = 0, framebuffer_height = 0, window_width = 0, window_height = 0;
	window_data->window_sizes_callback(window_data, &framebuffer_width, &framebuffer_height, &window_width, &window_height);
	int phase_failed = resize_window_and_check_swapchain(tests, 640, 400);
	PrintTestUpdate(test, 1, !phase_failed);
	test->result |= phase_failed;
	phase_failed = resize_window_and_check_swapchain(tests, window_width, window_height);
	zest_extent2d_t extent = zest_GetSwapChainExtent(tests->context);
	phase_failed |= extent.width != (zest_uint)framebuffer_width || extent.height != (zest_uint)framebuffer_height;
	PrintTestUpdate(test, 2, !phase_failed);
	test->result |= phase_failed;
	test->result |= zest_GetValidationErrorCount(tests->device) != 0;
	test->frame_count++;
	return test->result;
}

//Fails the way a backend does when the API rejects the pool: it frees the pool's backend and leaves the pool to the caller
static zest_bool failing_create_set_pool(zest_device device, zest_context context, zest_descriptor_pool pool, zest_set_layout layout, zest_uint max_set_count, zest_bool bindless) {
	zloc_allocator *allocator = context ? context->allocator : device->allocator;
	ZEST__FREE(allocator, pool->backend);
	pool->backend = NULL;
	return ZEST_FALSE;
}

int test__descriptor_pool_failure(ZestTests *tests, Test *test) {
	zest_device device = tests->device;
	zest_set_layout_builder_t builder = zest_BeginSetLayoutBuilder(device->allocator);
	zest_AddLayoutBuilderBinding(&builder, ZEST_STRUCT_LITERAL(zest_descriptor_binding_desc_t, 0, zest_descriptor_type_sampler, 1, zest_shader_all_stages));
	zest_bool (*create_set_pool)(zest_device, zest_context, zest_descriptor_pool, zest_set_layout, zest_uint, zest_bool) = device->platform->create_set_pool;
	device->platform->create_set_pool = failing_create_set_pool;
	zest_set_layout layout = zest_FinishDescriptorSetLayoutForBindless(device, &builder, 1, "Failing Pool Layout");
	device->platform->create_set_pool = create_set_pool;
	zest_vec_free(device->allocator, builder.bindings);
	test->result = layout != NULL;
	test->frame_count++;
	return 0;
}

#if defined(ZEST_ENABLE_VULKAN) || defined(ZEST_ENABLE_D3D12)
static zest__platform_setup original_platform_setup = NULL;

static void failing_pool_platform_setup(zest_platform_t *platform) {
	original_platform_setup(platform);
	platform->create_set_pool = failing_create_set_pool;
}

//Installed after the builder exists because the Begin*DeviceBuilder functions register the platform's own setup
static zest_device create_device_with_failing_pool(zest_device_builder builder) {
	zest_platform_type platform = builder->platform;
	original_platform_setup = zest__platform_setup_callbacks[platform];
	zest__platform_setup_callbacks[platform] = failing_pool_platform_setup;
	zest_device device = zest_EndDeviceBuilder(builder);
	zest__platform_setup_callbacks[platform] = original_platform_setup;
	return device;
}
#endif

#ifdef ZEST_ENABLE_VULKAN
int test__device_creation_pool_failure(ZestTests *tests, Test *test) {
	zest_device_builder builder = zest_BeginVulkanDeviceBuilder(0);
	//The Vulkan backend needs at least one instance extension
	zest_AddDeviceBuilderExtension(builder, VK_KHR_SURFACE_EXTENSION_NAME);
	zest_device device = create_device_with_failing_pool(builder);
	test->result = device != NULL;
	test->result |= tests->device->platform->create_set_pool == failing_create_set_pool;
	test->result |= zest_GetValidationErrorCount(tests->device) != 0;
	test->frame_count++;
	return 0;
}

int test__sync_validation_flag(ZestTests *tests, Test *test) {
	zest_device_t device = {};
	device.setup_info.flags = zest_device_init_flag_enable_validation_layers;
	test->result = zest__validation_layers_with_sync_are_enabled(&device) != ZEST_FALSE;
	device.setup_info.flags = zest_device_init_flag_enable_validation_layers_with_sync;
	test->result |= zest__validation_layers_with_sync_are_enabled(&device) != ZEST_TRUE;
	test->frame_count++;
	return 0;
}

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

//Bytes the debug CRT heap holds, which includes every Zest pool since they come from malloc
static size_t live_crt_heap_bytes(void) {
#if defined(_MSC_VER) && defined(_DEBUG)
	_CrtMemState state;
	_CrtMemCheckpoint(&state);
	return state.lSizes[_NORMAL_BLOCK];
#else
	return 0;
#endif
}

int test__device_builder_freed(ZestTests *tests, Test *test) {
	size_t bytes_before = live_crt_heap_bytes();
	zest_device_builder builder = zest_BeginVulkanDeviceBuilder(0);
	zest_AddDeviceBuilderExtension(builder, VK_KHR_SURFACE_EXTENSION_NAME);
	zest_device device = zest_EndDeviceBuilder(builder);
	test->result = device == NULL;
	if (device) {
		//The device keeps its own copy of the extension names once the builder is gone
		test->result |= zest_vec_size(device->setup_info.required_instance_extensions) != 1;
		test->result |= strcmp(device->setup_info.required_instance_extensions[0], VK_KHR_SURFACE_EXTENSION_NAME) != 0;
		zest_DestroyDevice(device);
	}
	builder = zest_BeginVulkanDeviceBuilder(0);
	zest_AddDeviceBuilderExtension(builder, VK_KHR_SURFACE_EXTENSION_NAME);
	test->result |= create_device_with_failing_pool(builder) != NULL;
	//Each leaked builder would leave its 1 MB pool behind
	test->result |= live_crt_heap_bytes() >= bytes_before + zloc__MEGABYTE(1);
	test->frame_count++;
	return 0;
}
#endif

#ifdef ZEST_ENABLE_VULKAN
//The debug overlay's shaders are embedded SPIR-V, so creating them never starts shaderc
int test__builtin_shaders_need_no_compiler(ZestTests *tests, Test *test) {
	zest_device_builder builder = zest_BeginVulkanDeviceBuilder(0);
	zest_AddDeviceBuilderExtension(builder, VK_KHR_SURFACE_EXTENSION_NAME);
	zest_device device = zest_EndDeviceBuilder(builder);
	test->result = device == NULL;
	if (device) {
		zest_shader_handle vertex = device->platform->get_db_overlay_vertex_shader(device);
		zest_shader_handle fragment = device->platform->get_db_overlay_fragment_shader(device);
		zest_bool valid = zest_IsValidHandle(&vertex) && zest_IsValidHandle(&fragment);
		test->result |= !valid || shader_binary_magic(zest_GetShader(vertex)) != 0x07230203 || shader_binary_magic(zest_GetShader(fragment)) != 0x07230203;
#ifndef ZEST_NO_SHADERC
		test->result |= device->backend->shaderc_compiler != NULL;
#endif
		if (zest_IsValidHandle(&vertex)) zest_FreeShader(vertex);
		if (zest_IsValidHandle(&fragment)) zest_FreeShader(fragment);
		zest_DestroyDevice(device);
	}
	test->frame_count++;
	return 0;
}

static int check_vk_allocation_callbacks(VkAllocationCallbacks *callbacks, zloc_allocator *allocator) {
	int failed = 0;
	int blocks_before = allocator->stats.blocks_in_use;
	const size_t alignments[8] = { 1, 4, 8, 16, 32, 64, 128, 256 };
	void *allocations[8] = {};

	for (int alignment_index = 0; alignment_index != 8; ++alignment_index) {
		size_t alignment = alignments[alignment_index];
		size_t byte_count = 37 + (size_t)alignment_index * 19;
		void *memory = callbacks->pfnAllocation(callbacks->pUserData, byte_count, alignment, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
		if (!memory || ((uintptr_t)memory % alignment) != 0) {
			failed |= 1;
		} else {
			memset(memory, 0xA0 + alignment_index, byte_count);
			zest_vk_allocation_header_t *header = ((zest_vk_allocation_header_t *)memory) - 1;
			zest_platform_memory_info_t *memory_info = (zest_platform_memory_info_t *)header->raw;
			if (!(ZEST_IS_INTITIALISED(memory_info->context_info))) {
				failed |= 2;
			}
		}
		allocations[alignment_index] = memory;
	}
	for (int alignment_index = 0; alignment_index != 8; ++alignment_index) {
		callbacks->pfnFree(callbacks->pUserData, allocations[alignment_index]);
	}

	//Reallocate from NULL behaves like allocate, then grow and shrink with stricter alignments
	zest_byte *buffer = (zest_byte *)callbacks->pfnReallocation(callbacks->pUserData, NULL, 32, 8, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
	if (!buffer || ((uintptr_t)buffer % 8) != 0) {
		failed |= 4;
	} else {
		for (zest_uint byte_index = 0; byte_index != 32; ++byte_index) buffer[byte_index] = (zest_byte)(byte_index + 1);
		buffer = (zest_byte *)callbacks->pfnReallocation(callbacks->pUserData, buffer, 128, 64, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
		if (!buffer || ((uintptr_t)buffer % 64) != 0) {
			failed |= 8;
		} else {
			for (zest_uint byte_index = 0; byte_index != 32; ++byte_index) {
				if (buffer[byte_index] != (zest_byte)(byte_index + 1)) failed |= 16;
			}
			buffer = (zest_byte *)callbacks->pfnReallocation(callbacks->pUserData, buffer, 16, 128, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
			if (!buffer || ((uintptr_t)buffer % 128) != 0) {
				failed |= 32;
			} else {
				for (zest_uint byte_index = 0; byte_index != 16; ++byte_index) {
					if (buffer[byte_index] != (zest_byte)(byte_index + 1)) failed |= 64;
				}
			}
		}
		if (callbacks->pfnReallocation(callbacks->pUserData, buffer, 0, 16, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT) != NULL) {
			failed |= 128;
		}
	}

	if (callbacks->pfnReallocation(callbacks->pUserData, NULL, 0, 16, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT) != NULL) {
		failed |= 256;
	}
	callbacks->pfnFree(callbacks->pUserData, NULL);
	if (allocator->stats.blocks_in_use != blocks_before) {
		failed |= 512;
	}
	return failed;
}

int test__vk_allocation_callback_alignment(ZestTests *tests, Test *test) {
	ZEST_SET_MEMORY_CONTEXT(tests->device, zest_memory_context_device, zest_command_buffer);
	test->result |= check_vk_allocation_callbacks(&tests->device->backend->allocation_callbacks, tests->device->allocator);
	ZEST_SET_MEMORY_CONTEXT(tests->context, zest_memory_context_context, zest_command_buffer);
	test->result |= check_vk_allocation_callbacks(&tests->context->backend->allocation_callbacks, tests->context->allocator);
	test->frame_count++;
	return test->result;
}

int test__vk_present_mode_priority(ZestTests *tests, Test *test) {
	VkPresentModeKHR mailbox_first[3] = { VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_FIFO_KHR };
	VkPresentModeKHR fifo_first[3] = { VK_PRESENT_MODE_FIFO_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR };
	VkPresentModeKHR mailbox_only[2] = { VK_PRESENT_MODE_FIFO_KHR, VK_PRESENT_MODE_MAILBOX_KHR };
	VkPresentModeKHR fifo_only[1] = { VK_PRESENT_MODE_FIFO_KHR };

	test->result |= zest__vk_choose_present_mode(mailbox_first, 3, ZEST_TRUE) != VK_PRESENT_MODE_FIFO_KHR;
	test->result |= zest__vk_choose_present_mode(mailbox_first, 3, ZEST_FALSE) != VK_PRESENT_MODE_IMMEDIATE_KHR;
	test->result |= zest__vk_choose_present_mode(fifo_first, 3, ZEST_FALSE) != VK_PRESENT_MODE_IMMEDIATE_KHR;
	test->result |= zest__vk_choose_present_mode(mailbox_only, 2, ZEST_FALSE) != VK_PRESENT_MODE_MAILBOX_KHR;
	test->result |= zest__vk_choose_present_mode(fifo_only, 1, ZEST_FALSE) != VK_PRESENT_MODE_FIFO_KHR;
	test->frame_count++;
	return test->result;
}
#endif
