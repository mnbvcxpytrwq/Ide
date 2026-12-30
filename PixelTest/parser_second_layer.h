// TODO: parser.c is really annoying to read, I look at it and I think "I wish this code block just wasn't in the file and collapsing it isn't sufficient."

#pragma once

#include "parser.h"

// TODO: Macro-ize


typedef struct ScopeUndoEntry {
    int IdentifierHash;
    bool ExistedBefore;
    /// @brief Null if ExistedBefore is false
    SyntaxNode* PreviousNode;
} ScopeUndoEntry;


typedef struct parser_debug_indentation {
    int scopeDepth;
    int lenIndentation;
    char* indentation;
} parser_debug_indentation;


typedef struct ValueTuple_SyntaxNode_int_bool {
    SyntaxNode* ScopeProvider;
    int ChildIndexOfScopeProviderAmongItsSiblings;
    bool IsAtAnAfter;
} ValueTuple_SyntaxNode_int_bool;


int scopeDepth_indentationPerDepth;
parser_debug_indentation variable_parser_debug_indentation;


typedef struct List_ScopeUndoEntry {
    int count;
    int capacity;
    ScopeUndoEntry* items;
} List_ScopeUndoEntry;
//
void List_ScopeUndoEntry_add(List_ScopeUndoEntry* list_ScopeUndoEntry, ScopeUndoEntry scopeUndoEntry);


typedef struct Stack_List_ScopeUndoEntry {
    int count;
    int capacity;
    /// @brief if you had to reallocate them it'd be a pain I imagine so I'm gonna just double pointer it for now.
    /// ^no you're wrong cause you're reallocating the list but you're leaving the list as a pointer.
    List_ScopeUndoEntry* items;
} Stack_List_ScopeUndoEntry;
//
Stack_List_ScopeUndoEntry _undoStack;
//
void Stack_List_ScopeUndoEntry_push(List_ScopeUndoEntry scopeUndoEntry);
List_ScopeUndoEntry* Stack_List_ScopeUndoEntry_peek();
List_ScopeUndoEntry Stack_List_ScopeUndoEntry_pop();


typedef struct Stack_SyntaxNode {
    int count;
    int capacity;
    /// @brief if you had to reallocate them it'd be a pain I imagine so I'm gonna just double pointer it for now.
    /// ^no you're wrong cause you're reallocating the list but you're leaving the list as a pointer.
    SyntaxNode** items;
} Stack_SyntaxNode;
//
void Stack_SyntaxNode_push(Stack_SyntaxNode* stack, SyntaxNode* node);
SyntaxNode* Stack_SyntaxNode_peek(Stack_SyntaxNode* stack);
SyntaxNode* Stack_SyntaxNode_pop(Stack_SyntaxNode* stack);
void Stack_SyntaxNode_clear(Stack_SyntaxNode* stack);


typedef struct Stack_ValueTuple_SyntaxNode_int_bool {
    int count;
    int capacity;
    /// @brief if you had to reallocate them it'd be a pain I imagine so I'm gonna just double pointer it for now.
    /// ^no you're wrong cause you're reallocating the list but you're leaving the list as a pointer.
    ValueTuple_SyntaxNode_int_bool* items;
} Stack_ValueTuple_SyntaxNode_int_bool;
//
void Stack_ValueTuple_SyntaxNode_int_bool_push(Stack_ValueTuple_SyntaxNode_int_bool* stack, ValueTuple_SyntaxNode_int_bool item);
ValueTuple_SyntaxNode_int_bool Stack_ValueTuple_SyntaxNode_int_bool_peek(Stack_ValueTuple_SyntaxNode_int_bool* stack);
ValueTuple_SyntaxNode_int_bool Stack_ValueTuple_SyntaxNode_int_bool_pop(Stack_ValueTuple_SyntaxNode_int_bool* stack);
void Stack_ValueTuple_SyntaxNode_int_bool_clear(Stack_ValueTuple_SyntaxNode_int_bool* stack);


typedef struct RecursiveSearch_Args {
    // Contains both IsScopeProvider==true nodes and IsScopeProvider==false nodes
    // BECAUSE it contains the definition node itself as the first thing that gets pushed.
    // Other than that first pushed node everything is IsScopeProvider==true.
    Stack_SyntaxNode InclusiveFinalNodeToConsiderAtEachDepth;
    /// <summary>
    /// IsAtAnAfter is being ignored in this function, but the same Stack object is being pooled from a scenario where IsAtAnAfter is necessary.
    /// </summary>
    /// <remarks>
    /// As of writing this 'remarks' the only scenario where IsAtAnAfter is necessary is for tracking the 'before', 'among', and 'after' nodes.
    /// The GC overhead of a separate app level Stack solely for one less variable in the value tuple is certainly not worthwhile.
    /// Especially because size of this stack is arbitrary -- based on the nesting of the code being parsed --, and thus
    /// may or may not be a "large object".
    /// </remarks>
    Stack_ValueTuple_SyntaxNode_int_bool ReturnStack;

    int TotalChecks;
    int CurrentIndexPosition;
    int TargetIndexPosition;
    
    SyntaxNode* ScopeProvider;
    SyntaxNode* TargetNode;
} RecursiveSearch_Args;
//
RecursiveSearch_Args variable_RecursiveSearch_Args;


int parser_calc_DJB2_arbitrary_span(uint8_t* source, uint32_t start, uint32_t end);
SyntaxToken Lex_IdentifierOrKeyword(size_t* position);
SyntaxToken Lex_SingleLineComment(void);
/// 'Lex_MultiLineComment' is completely Google AI generated at the moment.
SyntaxToken Lex_MultiLineComment(void);
/// completely Google AI generated at the moment
SyntaxToken Lex_String(char terminator);
SyntaxToken Lex(void);
SyntaxToken PeekToken();
SyntaxToken ConsumePeekToken();
SyntaxToken NextToken();
SyntaxToken Defensive_SkipUntil_LexFor_OrEof(SyntaxKind syntaxKind);
// Called when the parser/binder sees a declaration (e.g., `let foo = ...`)
static inline void EnvVarList_Set(EnvVarList* map, int hash, SyntaxNode* declNode);
// Called on F12 after finding the reference node under the cursor
static inline SyntaxNode* EnvVarList_Get(const EnvVarList* map, int hash);
char* debug_syntaxKind(SyntaxKind syntaxKind);
char* debug_syntaxKind_simpleName(SyntaxKind syntaxKind);
void OpenScope(SyntaxNode* scopeProviderNode, int tokenLength);
void CloseScope();
void DeclareVariable(int identifierHash, SyntaxNode* node);
void parseVariableDeclaration(SyntaxToken currentToken, SyntaxToken previousToken, int currentTokenHash);
SyntaxNode* PUBLIC_EnvVarList_Get(int identifierHash);
void parseReference();
bool SyntaxKindIsTypeAlias(SyntaxKind syntaxKind);
void parseBlockNode(SyntaxToken token);
void parseFunctionDeclaration(SyntaxToken identifierToken);
void lex_non_trivia();
void parse(void);
void for_loop_over_SyntaxNodeList_to_see_each_item_in_debugger(SyntaxNodeList* list);
void RecursiveSearch_Args_reset(int targetIndexPosition);
int SyntaxNodeList_IndexOf(SyntaxNodeList* list, SyntaxNode* item);
/// @brief Walk the "AST" until you reach 'positionIndex', and then 'return EnvVarList_Get(&_environmentVariables, identifierHash);'.
SyntaxNode* DeserializeContent_Definition(int positionIndex, int identifierHash);
/// @brief Internally is implemented as a 'while' loop.
void RecursiveSearch();
void OpenScope_DEBUG_MESSAGE(SyntaxNode* scopeProviderNode);
void CloseScope_DEBUG_MESSAGE(void);
void parseVariableDeclaration_DEBUG_MESSAGE(void);
void parseFunctionDeclaration_DEBUG_MESSAGE(void);
void parse_DEBUG_MESSAGE(void);
void DeclareVariable_DEBUG_MESSAGE(void);
void parseReference_DEBUG_MESSAGE(void);
void parseBlockNode_DEBUG_MESSAGE(void);





