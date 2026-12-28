// list.h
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
