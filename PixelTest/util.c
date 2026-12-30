#include "util.h"

void edi_throwException(ExceptionKind exceptionKind) {
    // TODO: ??? somehow this will work one day
    // TODO: write a TODO() macro
}

bool ensure_capacity_uint8_t_buffer(size_t index,
                                    size_t count,
                                    const size_t* currentCount,
                                    size_t* currentCapacity,
                                    uint8_t** currentBuffer) {
    // Dereference pointers to read their actual values
    size_t cur_count = *currentCount;
    size_t cur_cap = *currentCapacity;

    // Check for addition overflow before calculating requiredCapacity
    if (SIZE_MAX - cur_count < count) {
        FATAL();
        return false;
    }
    const size_t requiredCapacity = max_int(cur_count + count, index);

    // If we already have enough capacity, do nothing and succeed
    if (requiredCapacity <= cur_cap) {
        return true;
    }

    size_t capacityNew = cur_cap;

    // 1. Scale geometrically by 1.125x (with overflow check)
    size_t growth = capacityNew >> 3;
    if (SIZE_MAX - capacityNew < growth) {
        return false;
    }
    capacityNew += growth;

    // 2. Minimum growth step: at least 1024 bytes
    const size_t minGrowth = (SIZE_MAX - cur_cap >= 1024) ? (cur_cap + 1024) : SIZE_MAX;
    if (capacityNew < minGrowth) {
        capacityNew = minGrowth;
    }

    // 3. Safety fallback for massive inserts
    if (capacityNew < requiredCapacity) {
        if (SIZE_MAX - requiredCapacity < 1024) {
            return false;
        }
        capacityNew = requiredCapacity + 1024;
    }

    // 4. Allocate and copy in one step using realloc.
    // Always assign to a temporary pointer first in case realloc fails!
    // TODO: When you realloc you don't have to free the original? Assumedly that's done for you but I gotta make sure.
    uint8_t* bufferNew = (uint8_t*)realloc(*currentBuffer, capacityNew * sizeof(uint8_t));
    if (bufferNew == NULL) {
        // Out of memory: *currentBuffer is still intact and untouched
        FATAL();
        return false;
    }

    // 5. Commit the changes back to the caller's variables
    *currentBuffer = bufferNew;
    *currentCapacity = capacityNew;

    return true;
}

// Returns true on success, false on overflow or out-of-memory
bool ensure_capacity_uint32_t_buffer(size_t index,
                                     size_t count,
                                     const size_t* currentCount,
                                     size_t* currentCapacity,
                                     uint32_t** currentBuffer) {
    // Dereference pointers to read their actual values
    size_t cur_count = *currentCount;
    size_t cur_cap = *currentCapacity;

    // Check for addition overflow before calculating requiredCapacity
    if (SIZE_MAX - cur_count < count) {
        return false; 
    }
    const size_t requiredCapacity = max_int(cur_count + count, index);

    // If we already have enough capacity, do nothing and succeed
    if (requiredCapacity <= cur_cap) {
        return true;
    }

    size_t capacityNew = cur_cap;

    // 1. Scale geometrically by 1.125x (with overflow check)
    size_t growth = capacityNew >> 3;
    if (SIZE_MAX - capacityNew < growth) {
        return false;
    }
    capacityNew += growth;

    // 2. Minimum growth step: at least 1024 bytes
    const size_t minGrowth = (SIZE_MAX - cur_cap >= 1024) ? (cur_cap + 1024) : SIZE_MAX;
    if (capacityNew < minGrowth) {
        capacityNew = minGrowth;
    }

    // 3. Safety fallback for massive inserts
    if (capacityNew < requiredCapacity) {
        if (SIZE_MAX - requiredCapacity < 1024) {
            return false;
        }
        capacityNew = requiredCapacity + 1024;
    }

    // 4. Allocate and copy in one step using realloc.
    // Always assign to a temporary pointer first in case realloc fails!
    // TODO: When you realloc you don't have to free the original? Assumedly that's done for you but I gotta make sure.
    uint32_t* bufferNew = (uint32_t*)realloc(*currentBuffer, capacityNew * sizeof(uint32_t));
    if (bufferNew == NULL) {
        // Out of memory: *currentBuffer is still intact and untouched
        return false;
    }

    // 5. Commit the changes back to the caller's variables
    *currentBuffer = bufferNew;
    *currentCapacity = capacityNew;

    return true;
}
