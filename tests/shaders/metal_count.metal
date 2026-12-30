#include <metal_stdlib>
using namespace metal;
struct Root { device atomic_uint* output; uint value; };
kernel void countMain(constant Root& root [[buffer(0)]], uint tid [[thread_position_in_grid]])
{
    atomic_fetch_add_explicit(root.output + tid, root.value, memory_order_relaxed);
}
