#include "shader_code.h"

#include <stdio.h>
#include <string.h>

// How submissions ended. With --overfill, by hand: heaps are added until one fails, which must be reported, with a reason and only when its work is missing.

namespace
{

struct Root
{
    uint32* output;
    uint32 value;
};

struct Test
{
    gpu::Device* device;
    gpu::PSO* pso;
    gpu::TimelineSemaphore* timeline;
    gpu::CommandPool* pool;
    gpu::GpuHeap roots;
    gpu::GpuHeap readback;
    uint64 value;
    const char* message;
};

uint32 count_of(const Test& test)
{
    uint32 count = 0;
    memcpy(&count, test.readback.range.cpu, sizeof(count));
    return count;
}

gpu::SubmissionStatus settled(Test& test)
{
    const gpu::TimelinePoint point{.semaphore = test.timeline, .value = test.value};
    gpu::wait_timeline(point);
    gpu::SubmissionStatus status = gpu::SubmissionStatus::pending;
    while (status == gpu::SubmissionStatus::pending) status = gpu::submission_status(point, &test.message);
    return status;
}

gpu::SubmissionStatus count_once(Test& test)
{
    const Root root{.output = reinterpret_cast<uint32*>(test.readback.range.gpu), .value = 1};
    memcpy(test.roots.range.cpu, &root, sizeof(root));
    gpu::CommandBuffer* commands = gpu::begin_commands(test.pool);
    gpu::bind_pso(commands, test.pso);
    gpu::dispatch(commands, test.roots.range.gpu, {.x = 1, .y = 1, .z = 1});
    gpu::end_commands(commands);
    gpu::submit(test.device, {.commands = {commands}, .completion = {.semaphore = test.timeline, .value = ++test.value}});
    const gpu::SubmissionStatus status = settled(test);
    gpu::reset_command_pool(test.pool);
    return status;
}

bool overfill(Test& test)
{
    gpu::GpuHeap heaps[60]{};
    bool failed = false;
    bool valid = true;
    for (uint32 i = 0; i < 60 && !failed && valid; ++i)
    {
        heaps[i] = gpu::create_gpu_heap(test.device, 512ull << 20, gpu::MemoryType::gpu_only);
        if (!heaps[i].owner) break;
        const uint32 before = count_of(test);
        const gpu::SubmissionStatus status = count_once(test);
        failed = status != gpu::SubmissionStatus::completed;
        valid = failed ? test.message && test.message[0] : count_of(test) == before + 1;
        if (failed || !valid)
            printf("%u MiB: status %u, counted %u, %s\n", (i + 1) * 512, uint32(status), count_of(test) - before, test.message ? test.message : "no message");
    }
    for (const gpu::GpuHeap& heap : heaps) gpu::destroy_gpu_heap(heap);
    if (!failed) printf("no submission failed\n");
    // With room again the next one is well.
    return valid && failed && count_once(test) == gpu::SubmissionStatus::completed;
}

}

int main(int argc, char** argv)
{
    const gpu::DeviceInit init = gpu::create_device();
    if (!init.device) return init.error == gpu::Error::unsupported ? 77 : 1;
    const gpu::Span<byte> code = read_shader(NOGRAPHICSAPI_METAL_COUNT_SHADER);
    if (!code.data) return 1;
    Test test{.device = init.device};
    test.pso = gpu::create_compute_pso(test.device, {.code = {code.data, code.size}, .entry_point = "countMain", .threadgroup_size = {.x = 4, .y = 1, .z = 1}});
    free(code.data);
    if (!test.pso) return 1;
    test.timeline = gpu::create_timeline_semaphore(test.device);
    test.pool = gpu::create_command_pool(test.device);
    test.roots = gpu::create_gpu_heap(test.device, 256);
    test.readback = gpu::create_gpu_heap(test.device, 256, gpu::MemoryType::readback);
    memset(test.readback.range.cpu, 0, test.readback.range.size);
    bool valid = gpu::submission_status({.semaphore = test.timeline, .value = 1}) == gpu::SubmissionStatus::pending;
    // More than are remembered at a time.
    for (uint32 i = 0; i < 300; ++i) valid = count_once(test) == gpu::SubmissionStatus::completed && valid;
    valid = valid && count_of(test) == 300 && gpu::submission_status({.semaphore = test.timeline, .value = 299}) == gpu::SubmissionStatus::completed;
    // A submission of no commands only signals.
    gpu::submit(test.device, {.completion = {.semaphore = test.timeline, .value = ++test.value}});
    valid = valid && settled(test) == gpu::SubmissionStatus::completed;
    if (argc > 1 && !strcmp(argv[1], "--overfill")) valid = overfill(test) && valid;
    gpu::wait_idle(test.device);
    gpu::destroy_gpu_heap(test.readback);
    gpu::destroy_gpu_heap(test.roots);
    gpu::destroy_command_pool(test.pool);
    gpu::destroy_timeline_semaphore(test.timeline);
    gpu::destroy_pso(test.pso);
    gpu::destroy_device(test.device);
    printf("submission status: %s\n", valid ? "ok" : "FAILED");
    return valid ? 0 : 1;
}
