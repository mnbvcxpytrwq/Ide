#pragma once

#include "util.h"

// 1. Macro for just the struct layout (only needs a pointer to T)
#define PTR_DECLARE_LIST_TYPE(T, ListName) \
    typedef struct {                   \
        T** items;                      \
        uint32_t count;                \
        uint32_t capacity;             \
    } ListName;

// 2. Macro for the functions (needs the full definition of T)
#define PTR_DEFINE_LIST_FUNCS(T, ListName)                                           \
    static inline void ListName##_push(ListName* list, T* item) {                 \
        list->items = list_ensure_capacity(list->items, list->count, &list->capacity, sizeof(T*)); \
        /*list->items = list_ensure_capacity(list->items, &list->capacity,*/         \
                                           /*list->count + 1, sizeof(T));*/          \
        list->items[list->count++] = item;                                       \
    }                                                                            \
    /* ... rest of your generated functions ... */

//// Convenience macro for normal non-recursive structs
//#define DEFINE_LIST(T, ListName)     \
//    DECLARE_LIST_TYPE(T, ListName)   \
//    DEFINE_LIST_FUNCS(T, ListName)


/// @brief TODO: DEFINE_LIST should use 'DECLARE_LIST_TYPE' and 'DEFINE_LIST_FUNCS' internally.
#define DEFINE_LIST(Type, Name) \
    typedef struct { \
        Type* items; \
        uint32_t count; \
        uint32_t capacity; \
    } Name; \
    static inline void Name##_Add(Name* list, Type value) { \
        list->items = list_ensure_capacity(list->items, list->count, &list->capacity, sizeof(Type)); \
        list->items[list->count++] = value; \
    } \
    static inline void Name##_Clear(Name* list) { \
        list->count = 0; \
    } \
    static inline void Name##_Free(Name* list) { \
        free(list->items); \
        *list = (Name){0}; \
    }
