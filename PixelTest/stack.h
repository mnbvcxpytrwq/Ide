#pragma once

// TODO: Macro-ize

#include "parser.h"

typedef struct Stack_SyntaxNode {
    int count;
    int capacity;
    /// @brief if you had to reallocate them it'd be a pain I imagine so I'm gonna just double pointer it for now.
    /// ^no you're wrong cause you're reallocating the list but you're leaving the list as a pointer.
    SyntaxNode** items;
} Stack_SyntaxNode;

void Stack_SyntaxNode_push(Stack_SyntaxNode* stack, SyntaxNode* node);

SyntaxNode* Stack_SyntaxNode_peek(Stack_SyntaxNode* stack);

SyntaxNode* Stack_SyntaxNode_pop(Stack_SyntaxNode* stack);

void Stack_SyntaxNode_clear(Stack_SyntaxNode* stack);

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

void Stack_ValueTuple_SyntaxNode_int_bool_push(Stack_ValueTuple_SyntaxNode_int_bool* stack, ValueTuple_SyntaxNode_int_bool item);

ValueTuple_SyntaxNode_int_bool Stack_ValueTuple_SyntaxNode_int_bool_peek(Stack_ValueTuple_SyntaxNode_int_bool* stack);

ValueTuple_SyntaxNode_int_bool Stack_ValueTuple_SyntaxNode_int_bool_pop(Stack_ValueTuple_SyntaxNode_int_bool* stack);

void Stack_ValueTuple_SyntaxNode_int_bool_clear(Stack_ValueTuple_SyntaxNode_int_bool* stack);
