#include "parser_second_layer.h"

#include <stdint.h>
#include <stdbool.h>
#include "parser.h"

Stack_List_ScopeUndoEntry _undoStack = {0};
int scopeDepth_indentationPerDepth = 4;
parser_debug_indentation variable_parser_debug_indentation = {0};
RecursiveSearch_Args variable_RecursiveSearch_Args = {0};

void Stack_SyntaxNode_push(Stack_SyntaxNode* stack, SyntaxNode* node) {
    if (stack->count == stack->capacity) {
        uint32_t new_cap = (stack->capacity == 0) ? 8 : (stack->capacity * 2);
        SyntaxNode** new_items = realloc(stack->items, sizeof(SyntaxNode*) * (size_t)new_cap);
        if (new_items == NULL) {
            // throw FATAL;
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
    // throw FATAL;
}

SyntaxNode* Stack_SyntaxNode_pop(Stack_SyntaxNode* stack) {
    if (stack->count > 0) {
        SyntaxNode* entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = NULL;
        stack->count--;
        return entry;
    }
    // throw FATAL;
}

void Stack_SyntaxNode_clear(Stack_SyntaxNode* stack) {
    while (stack->count > 0) {
        //SyntaxNode* entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = NULL;
        stack->count--;
        //return entry;
    }
    // throw FATAL;
}

// ====

void Stack_ValueTuple_SyntaxNode_int_bool_push(Stack_ValueTuple_SyntaxNode_int_bool* stack, ValueTuple_SyntaxNode_int_bool item) {
    if (stack->count == stack->capacity) {
        uint32_t new_cap = (stack->capacity == 0) ? 8 : (stack->capacity * 2);
        ValueTuple_SyntaxNode_int_bool* new_items = realloc(stack->items, sizeof(ValueTuple_SyntaxNode_int_bool*) * (size_t)new_cap);
        if (new_items == NULL) {
            // throw FATAL;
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
    // throw FATAL;
}

ValueTuple_SyntaxNode_int_bool Stack_ValueTuple_SyntaxNode_int_bool_pop(Stack_ValueTuple_SyntaxNode_int_bool* stack) {
    if (stack->count > 0) {
        ValueTuple_SyntaxNode_int_bool entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = (ValueTuple_SyntaxNode_int_bool){0};
        stack->count--;
        return entry;
    }
    // throw FATAL;
}

void Stack_ValueTuple_SyntaxNode_int_bool_clear(Stack_ValueTuple_SyntaxNode_int_bool* stack) {
    while (stack->count > 0) {
        //SyntaxNode* entry = stack->items[stack->count - 1];
        stack->items[stack->count - 1] = (ValueTuple_SyntaxNode_int_bool){0};
        stack->count--;
        //return entry;
    }
    // throw FATAL;
}

// ====

void List_ScopeUndoEntry_add(List_ScopeUndoEntry* list_ScopeUndoEntry, ScopeUndoEntry scopeUndoEntry) {
    if (list_ScopeUndoEntry->count == list_ScopeUndoEntry->capacity) {
        uint32_t new_cap = (list_ScopeUndoEntry->capacity == 0) ? 8 : (list_ScopeUndoEntry->capacity * 2);
        ScopeUndoEntry* new_items = realloc(list_ScopeUndoEntry->items, sizeof(ScopeUndoEntry) * (size_t)new_cap);
        if (new_items == NULL) {
            // throw FATAL;
        }
        list_ScopeUndoEntry->capacity = new_cap;
        list_ScopeUndoEntry->items = new_items;
    }

    list_ScopeUndoEntry->items[list_ScopeUndoEntry->count] = scopeUndoEntry;
    list_ScopeUndoEntry->count++;
}

// ====

void Stack_List_ScopeUndoEntry_push(List_ScopeUndoEntry scopeUndoEntry) {
    if (_undoStack.count == _undoStack.capacity) {
        uint32_t new_cap = (_undoStack.capacity == 0) ? 8 : (_undoStack.capacity * 2);
        List_ScopeUndoEntry* new_items = realloc(_undoStack.items, sizeof(List_ScopeUndoEntry) * (size_t)new_cap);
        if (new_items == NULL) {
            // throw FATAL;
        }
        _undoStack.capacity = new_cap;
        _undoStack.items = new_items;
    }

    _undoStack.items[_undoStack.count] = scopeUndoEntry;
    _undoStack.count++;
}

List_ScopeUndoEntry* Stack_List_ScopeUndoEntry_peek() {
    if (_undoStack.count > 0) {
        return &_undoStack.items[_undoStack.count - 1];
    }
    // throw FATAL;
}

List_ScopeUndoEntry Stack_List_ScopeUndoEntry_pop() {
    if (_undoStack.count > 0) {
        List_ScopeUndoEntry entry = _undoStack.items[_undoStack.count - 1];
        _undoStack.items[_undoStack.count - 1].count = 0;
        _undoStack.items[_undoStack.count - 1].capacity = 0;
        //free(_undoStack.items[_undoStack.count - 1].items);
        _undoStack.items[_undoStack.count - 1].items = NULL;

        _undoStack.count--;
        return entry;
    }
    // throw FATAL;
}
