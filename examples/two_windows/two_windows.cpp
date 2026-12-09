// Two windows drawn by one device: the device's own window and one from create_swapchain.
// Both are recorded in their own command buffers and presented together by one submit_and_present.
// Prints the frame rate every two seconds; with vsync on both windows should hold the display's rate.
// Pass --vsync-off to present both without waiting for vertical blank.
#include "example_support.hpp"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace gpu;

int main(int argc, char** argv)
{
    constexpr uint32 width = 512;
    constexpr uint32 height = 384;
    const bool vsync = !(argc == 2 && strcmp(argv[1], "--vsync-off") == 0);

    void* windows[2] = {open_example_window("NoGraphicsAPI two windows: first", width, height),
                        open_example_window("NoGraphicsAPI two windows: second", width, height)};
    Device* device = create_device({.window = windows[0], .swapchain_format = Format::bgra8_srgb, .vsync = vsync, .max_windows = 2}).device;
    Swapchain* swapchains[2] = {device ? get_device_swapchain(device) : nullptr,
                                device ? create_swapchain(device, {.window = windows[1], .vsync = vsync}) : nullptr};
    if (!windows[0] || !windows[1] || !device || !swapchains[1])
    {
        fprintf(stderr, "two windows: setup failed\n");
        if (device) destroy_swapchain(swapchains[1]);
        destroy_device(device);
        close_example_window(windows[1]);
        close_example_window(windows[0]);
        return 1;
    }

    printf("Using %s, vsync %s\n", get_device_caps(device).device_name, vsync ? "on" : "off");

    const gpu::Span<byte> vertex_code = read_shader(NOGRAPHICSAPI_VERTEX_SHADER_PATH);
    const gpu::Span<byte> fragment_code = read_shader(NOGRAPHICSAPI_FRAGMENT_SHADER_PATH);
    PSO* triangle_pso = create_graphics_pso(device, {
        .vertex = {.code = {vertex_code.data, vertex_code.size}, .entry_point = "vertexMain"},
        .fragment = {.code = {fragment_code.data, fragment_code.size}, .entry_point = "fragmentMain"},
        .color_targets = { { .format = Format::bgra8_srgb } }
    });
    free(fragment_code.data);
    free(vertex_code.data);
    if (!triangle_pso)
    {
        destroy_swapchain(swapchains[1]);
        destroy_device(device);
        close_example_window(windows[1]);
        close_example_window(windows[0]);
        return 1;
    }

    TimelinePoint latest_completion{ .semaphore = create_timeline_semaphore(device) };
    CommandPool* command_pools[] = {create_command_pool(device), create_command_pool(device)};
    const double start = example_time_seconds();
    double report_time = start;
    uint32 frames = 0;

    while (pump_example_window(windows[0]) && pump_example_window(windows[1]))
    {
        if (latest_completion.value >= 2)
            wait_timeline({.semaphore = latest_completion.semaphore, .value = latest_completion.value - 1});
        CommandPool* command_pool = command_pools[latest_completion.value % 2];
        reset_command_pool(command_pool);

        // One buffer per window; a window with no drawable (minimized) is left out of this frame.
        CommandBuffer* submitted[2]{};
        uint32 submitted_count = 0;
        const float t = float(example_time_seconds() - start);
        for (uint32 index = 0; index < 2; ++index)
        {
            CommandBuffer* commands = begin_commands(command_pool);
            const SwapchainFrame frame = acquire(commands, swapchains[index]);
            if (frame.render_view)
            {
                const float pulse = 0.5f + 0.5f * sinf(t * 2.0f + float(index) * 3.14159f);
                begin_render_pass(commands, {
                    .colors = { { .render_view = frame.render_view, .load = LoadOp::clear,
                                  .clear = {.x = index == 0 ? 0.05f + 0.25f * pulse : 0.02f, .y = 0.03f, .z = index == 1 ? 0.05f + 0.25f * pulse : 0.02f} } },
                });
                bind_pso(commands, triangle_pso);
                draw(commands, {}, 3);
                end_render_pass(commands);
            }
            end_commands(commands);
            if (frame.render_view)
                submitted[submitted_count++] = commands;
        }
        if (submitted_count == 0)
            continue;
        latest_completion.value++;
        submit_and_present(device, {.commands = {submitted, submitted_count}, .completion = latest_completion});

        ++frames;
        const double now = example_time_seconds();
        if (now - report_time >= 2.0)
        {
            printf("%.1f frames per second (both windows each frame)\n", double(frames) / (now - report_time));
            fflush(stdout);
            frames = 0;
            report_time = now;
        }
    }

    wait_idle(device);

    destroy_command_pool(command_pools[1]);
    destroy_command_pool(command_pools[0]);
    destroy_timeline_semaphore(latest_completion.semaphore);
    destroy_pso(triangle_pso);
    destroy_swapchain(swapchains[1]);

    destroy_device(device);
    close_example_window(windows[1]);
    close_example_window(windows[0]);
    return 0;
}
