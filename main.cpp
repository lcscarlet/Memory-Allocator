#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <sys/mman.h>
#include <unistd.h>
#include <cstring>
#include <new>

//Each allocated block has a header with its size and a pointer to the next free block.

struct BlockHeader {
    std::size_t size;
    BlockHeader* next;
};

//Freed blocks are pushed here and used later.

static BlockHeader* freeList = nullptr;
static std::mutex globalAllocatorMutex; //A single global mutex - this makes the allocator thread-safe, but not scalable.


//AlignUp: Rounds n up to the nearest multiple a, to gurarantee proper alignment.
constexpr std::size_t AlignUp(std::size_t n, std::size_t a) {
    return (n + a - 1) & ~(a - 1);
}

//This is our simple version of malloc. It aligns the requested size, searches the list for a suitable lock, and if it's found, reuses it. If not, nmap asks for new memory from the OS.

void* simple_malloc(std::size_t bytes) {
    if (bytes == 0) return nullptr;

    const std::size_t alignment = alignof(std::max_align_t);
    std::size_t total = AlignUp(bytes, alignment);

    std::lock_guard lock(globalAllocatorMutex);

    // First-fit free block
    for (BlockHeader** pp = &freeList; *pp; pp = &(*pp)->next) {
        if ((*pp)->size >= total) {
            BlockHeader* found = *pp;
            *pp = found->next;
            return reinterpret_cast<void*>(found + 1);
        }
    }

    // No free block — mmap a new region
    std::size_t pagesize = static_cast<std::size_t>(getpagesize());
    std::size_t requestSize = AlignUp(total + sizeof(BlockHeader), pagesize);
    void* ptr = mmap(nullptr, requestSize,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if (ptr == MAP_FAILED) return nullptr;

    auto hdr = static_cast<BlockHeader*>(ptr);
    hdr->size = requestSize - sizeof(BlockHeader);
    return reinterpret_cast<void*>(hdr + 1);
}

//This is the simple free - Converts user pointer back into BlockHeader and pushes it onto free list.

void simple_free(void* p) noexcept {
    if (!p) return;
    auto hdr = reinterpret_cast<BlockHeader*>(p) - 1;
    std::lock_guard lock(globalAllocatorMutex);
    hdr->next = freeList;
    freeList = hdr;
}

//Allocates memory and zero-initializes it.

void* simple_calloc(std::size_t n, std::size_t s) {
    std::size_t total = n * s;
    void* p = simple_malloc(total);
    if (!p) return nullptr;
    std::memset(p, 0, total);
    return p;
}

//The simple realloc: If the new size is smaller or equal to the current block, it returns the same pointer. Otherwise, it allocates a new block, copies the data, and frees the old block.

void* simple_realloc(void* p, std::size_t newSize) {
    if (!p) return simple_malloc(newSize);
    if (newSize == 0) {
        simple_free(p);
        return nullptr;
    }
    auto hdr = reinterpret_cast<BlockHeader*>(p) - 1;
    if (hdr->size >= newSize) return p;

    void* newP = simple_malloc(newSize);
    if (newP) {
        std::memcpy(newP, p, hdr->size);
        simple_free(p);
    }
    return newP;
}
