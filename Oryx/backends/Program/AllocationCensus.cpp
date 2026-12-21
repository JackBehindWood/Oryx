#include "oxpch.h"
#include "Oryx/Debug/MemoryTracker.h"

#include <cstddef>
#include <cstdlib>
#include <new>

#if defined(__APPLE__)
    #include <malloc/malloc.h>
#else
    #include <malloc.h>
#endif

// TEMPORARY DIAGNOSTIC (remove): on Linux, remember a short stack for every allocation so a test can print
// where a "warm frame allocates nothing" budget went.
#if defined(__linux__)
#include <dlfcn.h>
#include <unistd.h>
#include <execinfo.h>
#include <cstdio>
#include <cstdlib>
extern "C"
{
constexpr int k_trace_depth = 14;
constexpr int k_trace_max = 64;
void* oryx_trace_frames[k_trace_max][k_trace_depth];
int oryx_trace_depths[k_trace_max];
size_t oryx_trace_sizes[k_trace_max];
int oryx_trace_count = 0;
thread_local bool oryx_trace_busy = false;

void oryx_trace_note(size_t size)
{
    if (oryx_trace_busy || oryx_trace_count >= k_trace_max)
    {
        return;
    }
    oryx_trace_busy = true;
    const int slot = oryx_trace_count++;
    oryx_trace_depths[slot] = backtrace(oryx_trace_frames[slot], k_trace_depth);
    oryx_trace_sizes[slot] = size;
    oryx_trace_busy = false;
}

// Prints the stacks recorded since the last report (only windows of 1 to 12 allocations) and clears them.
void oryx_trace_report()
{
    const int count = oryx_trace_count;
    oryx_trace_busy = true;
    if (count > 0 && count <= 12)
    {
        std::fprintf(stderr, "ALLOCTRACE window of %d allocation(s)\n", count);
        for (int i = 0; i < count; ++i)
        {
            std::fprintf(stderr, "ALLOCTRACE  size %zu\n", oryx_trace_sizes[i]);
            char command[2048];
            char exe[512] = {0};
            const ssize_t exe_length = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
            (void)exe_length;
            int length = std::snprintf(command, sizeof(command), "addr2line -f -C -p -e %s", exe);
            for (int d = 1; d < oryx_trace_depths[i]; ++d)
            {
                Dl_info info;
                if (dladdr(oryx_trace_frames[i][d], &info) == 0 || info.dli_fbase == nullptr)
                {
                    continue;
                }
                const unsigned long offset = reinterpret_cast<unsigned long>(oryx_trace_frames[i][d]) - reinterpret_cast<unsigned long>(info.dli_fbase) - 1;
                length += std::snprintf(command + length, sizeof(command) - static_cast<size_t>(length), " 0x%lx", offset);
            }
            std::fflush(stderr);
            if (FILE* pipe = popen(command, "r"))
            {
                char line[400];
                while (std::fgets(line, sizeof(line), pipe) != nullptr)
                {
                    std::fprintf(stderr, "ALLOCTRACE    %s", line);
                }
                pclose(pipe);
            }
        }
    }
    oryx_trace_count = 0;
    oryx_trace_busy = false;
}
}
#endif


namespace
{

// Must be __STDCPP_DEFAULT_NEW_ALIGNMENT__, not alignof(std::max_align_t): on Apple Clang/AArch64 the two differ (16 vs 8).
constexpr size_t k_default_alignment = __STDCPP_DEFAULT_NEW_ALIGNMENT__;

// Sized by the platform, not a header of ours: libc++'s dylib allocates some blocks with the platform allocator that reach our delete.
size_t usable_size(void* pointer)
{
#if defined(__APPLE__)
    return malloc_size(pointer);
#elif defined(_WIN32)
    return _msize(pointer);
#else
    return malloc_usable_size(pointer);
#endif
}

void* platform_allocate(size_t size, size_t alignment) noexcept
{
    if (alignment <= k_default_alignment)
    {
        return std::malloc(size);
    }
#if defined(_WIN32)
    return _aligned_malloc(size, alignment);
#else
    return std::aligned_alloc(alignment, (size + alignment - 1) / alignment * alignment);
#endif
}

size_t platform_size(void* pointer, size_t alignment)
{
#if defined(_WIN32)
    if (alignment > k_default_alignment)
    {
        return _aligned_msize(pointer, alignment, 0);
    }
#endif
    (void)alignment;
    return usable_size(pointer);
}

void platform_free(void* pointer, size_t alignment) noexcept
{
#if defined(_WIN32)
    if (alignment > k_default_alignment)
    {
        _aligned_free(pointer);
        return;
    }
#endif
    (void)alignment;
    std::free(pointer);
}

void* tracked_allocate(size_t size, size_t alignment) noexcept
{
    void* pointer = platform_allocate(size, alignment);
    if (pointer == nullptr)
    {
        return nullptr;
    }

    oryx::detail::record_allocation(platform_size(pointer, alignment));
#if defined(__linux__)
    oryx_trace_note(size);
#endif
    return pointer;
}

void tracked_free(void* pointer, size_t alignment = k_default_alignment) noexcept
{
    if (pointer == nullptr)
    {
        return;
    }

    oryx::detail::record_deallocation(platform_size(pointer, alignment));
    platform_free(pointer, alignment);
}

void* allocate_or_throw(size_t size, size_t alignment)
{
    void* pointer = tracked_allocate(size, alignment);
    if (pointer == nullptr)
    {
        throw std::bad_alloc();
    }
    return pointer;
}

size_t to_size(std::align_val_t alignment)
{
    return static_cast<size_t>(alignment);
}

} // namespace

void* operator new(size_t size) { return allocate_or_throw(size, k_default_alignment); }
void* operator new[](size_t size) { return allocate_or_throw(size, k_default_alignment); }
void* operator new(size_t size, const std::nothrow_t&) noexcept { return tracked_allocate(size, k_default_alignment); }
void* operator new[](size_t size, const std::nothrow_t&) noexcept { return tracked_allocate(size, k_default_alignment); }

void* operator new(size_t size, std::align_val_t alignment) { return allocate_or_throw(size, to_size(alignment)); }
void* operator new[](size_t size, std::align_val_t alignment) { return allocate_or_throw(size, to_size(alignment)); }
void* operator new(size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept { return tracked_allocate(size, to_size(alignment)); }
void* operator new[](size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept { return tracked_allocate(size, to_size(alignment)); }

void operator delete(void* pointer) noexcept { tracked_free(pointer); }
void operator delete[](void* pointer) noexcept { tracked_free(pointer); }
void operator delete(void* pointer, size_t) noexcept { tracked_free(pointer); }
void operator delete[](void* pointer, size_t) noexcept { tracked_free(pointer); }
void operator delete(void* pointer, const std::nothrow_t&) noexcept { tracked_free(pointer); }
void operator delete[](void* pointer, const std::nothrow_t&) noexcept { tracked_free(pointer); }

void operator delete(void* pointer, std::align_val_t alignment) noexcept { tracked_free(pointer, to_size(alignment)); }
void operator delete[](void* pointer, std::align_val_t alignment) noexcept { tracked_free(pointer, to_size(alignment)); }
void operator delete(void* pointer, size_t, std::align_val_t alignment) noexcept { tracked_free(pointer, to_size(alignment)); }
void operator delete[](void* pointer, size_t, std::align_val_t alignment) noexcept { tracked_free(pointer, to_size(alignment)); }
void operator delete(void* pointer, std::align_val_t alignment, const std::nothrow_t&) noexcept { tracked_free(pointer, to_size(alignment)); }
void operator delete[](void* pointer, std::align_val_t alignment, const std::nothrow_t&) noexcept { tracked_free(pointer, to_size(alignment)); }
