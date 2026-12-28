#pragma once

#include "list.h"

typedef enum SyntaxKind {

    SyntaxKind_None = 0,

    // "default" Tokens
    SyntaxKind_IdentifierToken,
    SyntaxKind_NumberToken,
    SyntaxKind_EndOfFileToken,
    SyntaxKind_WhitespaceToken,
    SyntaxKind_StringToken,
    SyntaxKind_SingleLineCommentToken,
    SyntaxKind_MultiLineCommentToken,
    SyntaxKind_OpenParenthesisToken,
    SyntaxKind_CloseParenthesisToken,
    SyntaxKind_OpenBraceToken,
    SyntaxKind_CloseBraceToken,
    SyntaxKind_CommaToken,
    SyntaxKind_SemicolonToken,
    SyntaxKind_OpenSquareToken,
    SyntaxKind_CloseSquareToken,
    SyntaxKind_EqualsToken,
    SyntaxKind_OpenAngleToken,
    SyntaxKind_CloseAngleToken,
    SyntaxKind_AmpersandToken,
    SyntaxKind_PeriodToken,
    SyntaxKind_PipeToken,
    SyntaxKind_ColonToken,
    SyntaxKind_QuestionMarkToken,
    SyntaxKind_PlusToken,
    SyntaxKind_MinusToken,
    SyntaxKind_ArrowToken,
    SyntaxKind_StarToken,
    SyntaxKind_CaretToken,
    SyntaxKind_PercentToken,
    SyntaxKind_DollarSignToken,
    SyntaxKind_PoundToken,
    SyntaxKind_AtToken,
    SyntaxKind_BangToken,
    SyntaxKind_SlashToken,

    // "keyword" Tokens
    SyntaxKind_ConstKeywordToken,
    SyntaxKind_IfKeywordToken,
    SyntaxKind_ForKeywordToken,
    SyntaxKind_ReturnKeywordToken,
    SyntaxKind_SwitchKeywordToken,
    SyntaxKind_CaseKeywordToken,
    SyntaxKind_ElseKeywordToken,
    SyntaxKind_DefaultKeywordToken,
    SyntaxKind_WhileKeywordToken,
    SyntaxKind_BreakKeywordToken,
    SyntaxKind_ContinueKeywordToken,
    SyntaxKind_TrueKeywordToken,
    SyntaxKind_FalseKeywordToken,
    SyntaxKind_NullKeywordToken,
    SyntaxKind_AutoKeywordToken,
    SyntaxKind_CharKeywordToken,
    SyntaxKind_DoKeywordToken,
    SyntaxKind_DoubleKeywordToken,
    SyntaxKind_EnumKeywordToken,
    SyntaxKind_ExternKeywordToken,
    SyntaxKind_FloatKeywordToken,
    SyntaxKind_GotoKeywordToken,
    SyntaxKind_InlineKeywordToken,
    SyntaxKind_IntKeywordToken,
    SyntaxKind_LongKeywordToken,
    SyntaxKind_RegisterKeywordToken,
    SyntaxKind_RestrictKeywordToken,
    SyntaxKind_ShortKeywordToken,
    SyntaxKind_SignedKeywordToken,
    SyntaxKind_SizeofKeywordToken,
    SyntaxKind_StaticKeywordToken,
    SyntaxKind_StructKeywordToken,
    SyntaxKind_TypedefKeywordToken,
    SyntaxKind_UnionKeywordToken,
    SyntaxKind_UnsignedKeywordToken,
    SyntaxKind_VoidKeywordToken,
    SyntaxKind_VolatileKeywordToken,
    SyntaxKind_BoolKeywordToken,

/*
Google AI:

<
...
What Is Missing for a Complete C Keyword List?

If you want full standard C coverage alongside the valid ones you already have, you are only missing:
• C99/C11: _Bool, _Complex, _Imaginary, _Alignas, _Alignof, _Atomic, _Generic, _Noreturn, _Static_assert, _Thread_local
• C23: alignas, alignof, constexpr, nullptr, static_assert, thread_local, typeof, typeof_unqual, _BitInt, _Decimal32, _Decimal64, _Decimal128
...

========

<
...
Edge Cases & C23 Notes

Depending on which C standard your lexer targets, keep these four tokens in mind:
• SyntaxKind_NullKeywordToken (null): Lowercase null is not a keyword in C. Standard C uses the uppercase macro NULL from <stddef.h> (which is an identifier, not a keyword), though C23 introduced lowercase nullptr as an actual keyword.
• SyntaxKind_TrueKeywordToken & SyntaxKind_FalseKeywordToken (true / false): In C99/C11/C17, these are macros defined in <stdbool.h>. Starting in C23, true and false became true built-in keywords.
• SyntaxKind_BoolKeywordToken (bool): Like true and false, lowercase bool was a macro in <stdbool.h> (wrapping _Bool) until C23 promoted bool to a native keyword.
*/

    // Nodes
    SyntaxKind_ClassDeclarationNode,
    SyntaxKind_GlobalNode,
    SyntaxKind_FunctionDeclarationNode,
    SyntaxKind_VariableDeclarationNode,
    SyntaxKind_VariableReferenceNode,
    SyntaxKind_IfStatementNode,
    SyntaxKind_ForStatementNode,
    SyntaxKind_BlockNode,
} SyntaxKind;

//typedef struct {
//    SyntaxKind syntaxKind;
//    void** childList;
//    int childListCapacity;
//    int childListCount;
//} GlobalNode;

typedef struct SyntaxToken {
    int positionIndex;
    int length;
    SyntaxKind syntaxKind;
} SyntaxToken;

// 1. Forward-declare the struct tag so `SyntaxNode*` is valid
typedef struct SyntaxNode SyntaxNode;

PTR_DECLARE_LIST_TYPE(SyntaxNode, SyntaxNodeList);

struct SyntaxNode {
    SyntaxKind syntaxKind;
    int position;
    int identifierHash;
    /// @brief Don't worry about it I'm just bridging the features or something. TODO: probably don't give each node a list of children?
    SyntaxNodeList children;
    SyntaxNode* declarationNode;
    SyntaxNode* parent;
};

PTR_DEFINE_LIST_FUNCS(SyntaxNode, SyntaxNodeList);

typedef struct {
    int hash;      // DJB2 hash of the identifier name
    SyntaxNode* node;   // Pointer to the declaration SyntaxNode
} EnvVarEntry;

DEFINE_LIST(EnvVarEntry, EnvVarList)

//DEFINE_LIST(SyntaxNode, SyntaxNodeList)

void parse(void);

int parser_calc_DJB2_arbitrary_span(uint8_t* source, uint32_t start, uint32_t end);
SyntaxNode* PUBLIC_EnvVarList_Get(int identifierHash);
SyntaxNode* DeserializeContent_Definition(int positionIndex, int identifierHash);
