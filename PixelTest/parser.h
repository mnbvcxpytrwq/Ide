#pragma once

typedef enum {
    SyntaxKind_None = 0,
    SyntaxKind_IdentifierToken,
    SyntaxKind_NumberToken,
    SyntaxKind_EndOfFileToken,
    SyntaxKind_FunctionKeywordToken,
    SyntaxKind_ClassKeywordToken,
    SyntaxKind_WhitespaceToken,
    SyntaxKind_StringToken,
    SyntaxKind_SingleLineCommentToken,
    SyntaxKind_MultiLineCommentToken,
    SyntaxKind_ClassDeclarationNode,
    SyntaxKind_GlobalNode,
    SyntaxKind_FunctionDeclarationNode,
    SyntaxKind_OpenParenthesisToken,
    SyntaxKind_CloseParenthesisToken,
    SyntaxKind_OpenBraceToken,
    SyntaxKind_CloseBraceToken,
    SyntaxKind_ImportKeywordToken,
    //SyntaxKind_LetKeywordContextualToken,
    SyntaxKind_ConstKeywordToken,
    SyntaxKind_VarKeywordToken,
    SyntaxKind_VariableDeclarationNode,
    SyntaxKind_VariableReferenceNode,
    SyntaxKind_LetKeywordToken,
    SyntaxKind_IfKeywordToken,
    SyntaxKind_TryKeywordToken,
    SyntaxKind_ForKeywordToken,
    SyntaxKind_CatchKeywordToken,
    SyntaxKind_ReturnKeywordToken,
    SyntaxKind_SwitchKeywordToken,
    SyntaxKind_CaseKeywordToken,
    SyntaxKind_AsyncKeywordToken,
    SyntaxKind_ElseKeywordToken,
    SyntaxKind_DefaultKeywordToken,
    SyntaxKind_ThrowKeywordToken,
    SyntaxKind_NewKeywordToken,
    SyntaxKind_AwaitKeywordToken,
    SyntaxKind_ConstructorKeywordToken,
    SyntaxKind_FromKeywordToken,
    SyntaxKind_ExportKeywordToken,
    SyntaxKind_ThisKeywordToken,
    SyntaxKind_WhileKeywordToken,
    SyntaxKind_BreakKeywordToken,
    SyntaxKind_ContinueKeywordToken,
    SyntaxKind_TrueKeywordToken,
    SyntaxKind_FalseKeywordToken,
    SyntaxKind_NullKeywordToken,
    SyntaxKind_IfStatementNode,
    SyntaxKind_ForStatementNode,
    SyntaxKind_BlockNode,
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

void parse(void);
