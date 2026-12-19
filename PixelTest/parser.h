#pragma once

typedef enum {
    None = 0,
    IdentifierToken,
    NumberToken,
    EndOfFileToken,
    FunctionKeywordToken,
    ClassKeywordToken,
    WhitespaceToken,
    StringToken,
    SingleLineCommentToken,
    MultiLineCommentToken,
    ClassDeclarationNode,
    GlobalNode,
    FunctionDeclarationNode,
    OpenParenthesisToken,
    CloseParenthesisToken,
    OpenBraceToken,
    CloseBraceToken,
    ImportKeywordToken,
    //LetKeywordContextualToken,
    ConstKeywordToken,
    VarKeywordToken,
    VariableDeclarationNode,
    VariableReferenceNode,
    LetKeywordToken,
    IfKeywordToken,
    TryKeywordToken,
    ForKeywordToken,
    CatchKeywordToken,
    ReturnKeywordToken,
    SwitchKeywordToken,
    CaseKeywordToken,
    AsyncKeywordToken,
    ElseKeywordToken,
    DefaultKeywordToken,
    ThrowKeywordToken,
    NewKeywordToken,
    AwaitKeywordToken,
    ConstructorKeywordToken,
    FromKeywordToken,
    ExportKeywordToken,
    ThisKeywordToken,
    WhileKeywordToken,
    BreakKeywordToken,
    ContinueKeywordToken,
    TrueKeywordToken,
    FalseKeywordToken,
    NullKeywordToken,
    IfStatementNode,
    ForStatementNode,
    BlockNode,
    CommaToken,
    SemicolonToken,
    OpenSquareToken,
    CloseSquareToken,
    EqualsToken,
    OpenAngleToken,
    CloseAngleToken,
    AmpersandToken,
    PeriodToken,
    PipeToken,
    ColonToken,
    QuestionMarkToken,
    PlusToken,
    MinusToken,
    ArrowToken,
    StarToken,
    CaretToken,
    PercentToken,
    DollarSignToken,
    PoundToken,
    AtToken,
    BangToken,
    SlashToken,
} SyntaxKind;

//typedef struct {
//    SyntaxKind syntaxKind;
//    void** childList;
//    int childListCapacity;
//    int childListCount;
//} GlobalNode;

typedef struct {
    int positionIndex;
    int length;
    SyntaxKind syntaxKind;
} SyntaxToken;

void parse(void);
