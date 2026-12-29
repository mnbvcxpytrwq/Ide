#include <stdint.h>
#include <stdbool.h>
#include "parser.h"

typedef struct Stack_SyntaxNode {
    int count;
    int capacity;
    /// @brief if you had to reallocate them it'd be a pain I imagine so I'm gonna just double pointer it for now.
    /// ^no you're wrong cause you're reallocating the list but you're leaving the list as a pointer.
    SyntaxNode** items;
} Stack_SyntaxNode;

void Stack_SyntaxNode_push(Stack_SyntaxNode* stack, SyntaxNode* node) {
    if (stack->count == stack->capacity) {
        uint32_t new_cap = (stack->capacity == 0) ? 8 : (stack->capacity * 2);
        SyntaxNode** new_items = realloc(stack->items, sizeof(SyntaxNode*) * (size_t)new_cap);
        if (new_items == NULL) {
            FATAL();
        }
        stack->capacity = new_cap;
        stack->items = new_items;
    }

    stack->items[stack->count] = node;
    stack->count++;
}

SyntaxNode* Stack_SyntaxNode_peek(Stack_SyntaxNode* stack) {
    if (stack->count > 0) {
        return stack->items[stack->count - 1];
    }
    FATAL();
}

SyntaxNode* Stack_SyntaxNode_pop(Stack_SyntaxNode* stack) {
    if (stack->count > 0) {
        SyntaxNode* entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = NULL;
        stack->count--;
        return entry;
    }
    FATAL();
}

void Stack_SyntaxNode_clear(Stack_SyntaxNode* stack) {
    while (stack->count > 0) {
        //SyntaxNode* entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = NULL;
        stack->count--;
        //return entry;
    }
    FATAL();
}

typedef struct ValueTuple_SyntaxNode_int_bool {
    SyntaxNode* ScopeProvider;
    int ChildIndexOfScopeProviderAmongItsSiblings;
    bool IsAtAnAfter;
} ValueTuple_SyntaxNode_int_bool;

typedef struct Stack_ValueTuple_SyntaxNode_int_bool {
    int count;
    int capacity;
    /// @brief if you had to reallocate them it'd be a pain I imagine so I'm gonna just double pointer it for now.
    /// ^no you're wrong cause you're reallocating the list but you're leaving the list as a pointer.
    ValueTuple_SyntaxNode_int_bool* items;
} Stack_ValueTuple_SyntaxNode_int_bool;

void Stack_ValueTuple_SyntaxNode_int_bool_push(Stack_ValueTuple_SyntaxNode_int_bool* stack, ValueTuple_SyntaxNode_int_bool item) {
    if (stack->count == stack->capacity) {
        uint32_t new_cap = (stack->capacity == 0) ? 8 : (stack->capacity * 2);
        ValueTuple_SyntaxNode_int_bool* new_items = realloc(stack->items, sizeof(ValueTuple_SyntaxNode_int_bool*) * (size_t)new_cap);
        if (new_items == NULL) {
            FATAL();
        }
        stack->capacity = new_cap;
        stack->items = new_items;
    }

    stack->items[stack->count] = item;
    stack->count++;
}

ValueTuple_SyntaxNode_int_bool Stack_ValueTuple_SyntaxNode_int_bool_peek(Stack_ValueTuple_SyntaxNode_int_bool* stack) {
    if (stack->count > 0) {
        return stack->items[stack->count - 1];
    }
    FATAL();
}

ValueTuple_SyntaxNode_int_bool Stack_ValueTuple_SyntaxNode_int_bool_pop(Stack_ValueTuple_SyntaxNode_int_bool* stack) {
    if (stack->count > 0) {
        ValueTuple_SyntaxNode_int_bool entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = (ValueTuple_SyntaxNode_int_bool){0};
        stack->count--;
        return entry;
    }
    FATAL();
}

void Stack_ValueTuple_SyntaxNode_int_bool_clear(Stack_ValueTuple_SyntaxNode_int_bool* stack) {
    while (stack->count > 0) {
        //SyntaxNode* entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = (ValueTuple_SyntaxNode_int_bool){0};
        stack->count--;
        //return entry;
    }
    FATAL();
}
