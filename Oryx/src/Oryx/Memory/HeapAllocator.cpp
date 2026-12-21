#include "oxpch.h"
#include "Oryx/Memory/HeapAllocator.h"

namespace oryx
{

void* HeapAllocator::allocate(size_t size, size_t alignment)
{
    if (alignment <= __STDCPP_DEFAULT_NEW_ALIGNMENT__)
    {
        return ::operator new(size);
    }
    return ::operator new(size, std::align_val_t(alignment));
}

void HeapAllocator::deallocate(void* pointer, size_t size, size_t alignment) noexcept
{
    if (alignment <= __STDCPP_DEFAULT_NEW_ALIGNMENT__)
    {
#if defined(__cpp_sized_deallocation)
        ::operator delete(pointer, size);
#else
        // clang with libstdc++ declares no sized operator delete unless -fsized-deallocation is on.
        (void)size;
        ::operator delete(pointer);
#endif
        return;
    }
#if defined(__cpp_sized_deallocation)
    ::operator delete(pointer, size, std::align_val_t(alignment));
#else
    (void)size;
    ::operator delete(pointer, std::align_val_t(alignment));
#endif
}

HeapAllocator& heap_allocator()
{
    // Never destroyed: the never-destroyed default pool keeps using it during static destruction.
    alignas(HeapAllocator) static std::byte storage[sizeof(HeapAllocator)];
    static HeapAllocator* instance = new (storage) HeapAllocator();
    return *instance;
}

} // namespace oryx
