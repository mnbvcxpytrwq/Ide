#include <stdint.h>
#include <stdbool.h>
#include <string.h> // Required for memcmp
#include "editor.h"
#include "util.h"
#include "parser.h"

// Helper to verify the exact bytes after a hash match (handles hash collisions safely)
static inline bool span_equals(const uint8_t* ptr, size_t len, const char* literal, size_t literal_len) {
    return (len == literal_len) && (memcmp(ptr, literal, literal_len) == 0);
}

static const uint8_t isIdentifierChar[256] = {
    // 0x00 - 0x1F (Control characters)
    0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    // 0x20 - 0x2F (Space, !"#$%&'()*+,-./) -> '$' is 0x24
    0,0,0,0,1,0,0,0, 0,0,0,0,0,0,0,0,
    // 0x30 - 0x3F ('0'-'9' are 0x30-0x39)
    1,1,1,1,1,1,1,1, 1,1,0,0,0,0,0,0,
    // 0x40 - 0x4F ('@', 'A'-'O')
    0,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    // 0x50 - 0x5F ('P'-'Z', [\]^_) -> '_' is 0x5F
    1,1,1,1,1,1,1,1, 1,1,1,0,0,0,0,1,
    // 0x60 - 0x6F ('`', 'a'-'o')
    0,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    // 0x70 - 0x7F ('p'-'z', {|}~ DEL)
    1,1,1,1,1,1,1,1, 1,1,1,0,0,0,0,0,
    // 0x80 - 0xFF (UTF-8 continuation/leading bytes)
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1
};

// If I think about what is needed to get any semblence of goto definition working.
// What comes to mind is that:
// - `Dictionary_int_SyntaxNode* _environmentVariables;` is pretty much guaranteed.
// 
// and for the first version you can just ignore shadowing.
// 
// Somehow upon hitting F12 you need to find the "reference node".
// But I can do that by having the first version store every "reference node"
// as just a list.
//
// And then I walk the list to see if the cursor position is among any of the known "reference nodes".
// And everything is just kinda flat.

typedef struct Dictionary_int_SyntaxNode {
    int aaa;
} Dictionary_int_SyntaxNode;

typedef struct Scope {
    int aaa;
} Scope;

//typedef struct GlobalNode {
//    int aaa;
//} GlobalNode;

typedef struct Dictionary_int_VariableDeclarationNode {
    int aaa;
} Dictionary_int_VariableDeclarationNode;

typedef struct List_VariableDeclarationNode {
    int aaa;
} List_VariableDeclarationNode;

//Stack<StructDeclarationNode> _classDeclarationContextStack = new();

size_t _pos = 0;
//size_t _pos;
int _posOfPreviousNode = 0;

//Dictionary_int_SyntaxNode* _environmentVariables;

/// @brief
/// These are not cleared between lex invocations, if you lex an identifier token then a number token you'll still have the hash of the identifier token in here.
/// 
/// Additionally if you lex a keyword you'll get the keyword's hash in this variable.
/// Since you already have to track whether it was your Lex invocation that wrote to this the idea that a keyword writes to it
/// feels sensible because blind reading of this is already known to be unreliable.
int _identifierHash;

/// @brief
/// These are not cleared between lex invocations, if you lex an identifier token then a number token you'll still have the hash of the identifier token in here.
/// 
/// Additionally if you lex a keyword you'll get the keyword's hash in this variable.
/// Since you already have to track whether it was your Lex invocation that wrote to this the idea that a keyword writes to it
/// feels sensible because blind reading of this is already known to be unreliable.
int _peekIdentifierHash;

//Scope* _globalScope;// => ref _globalNode.GetScope();

//GlobalNode* _globalNode;

/// <summary>
/// null! => the parse function is immediately constructed.
/// </summary>


/// <summary>
/// Order matters thus <see cref="_pendingVariableDeclarationNodeList"/>
/// </summary>
Dictionary_int_VariableDeclarationNode _pendingVariableDeclarationNodeDictionary;// = new();

/// <summary>
/// Order of the pending variables matters (and all must be accounted for) thus this exists in addition to the <see cref="_pendingVariableDeclarationNodeDictionary"/>
/// </summary>
List_VariableDeclarationNode _pendingVariableDeclarationNodeList;// = new();

bool _peekTokenExists;
SyntaxToken _peekToken;

int parser_calc_DJB2_arbitrary_span(uint8_t* source, uint32_t start, uint32_t end) {
    size_t pos = start;
    //size_t tokenStartPos = pos;
    uint32_t hash = 5381; // DJB2 hash

    while (pos < end) {
        uint8_t b = source[pos];
        if (isIdentifierChar[b] != 0) {
            hash = ((hash << 5) + hash) + b;
            pos++;
        }
        else {
            break;
        }
    }

    return hash;
}

SyntaxToken Lex_IdentifierOrKeyword(size_t* position) {
    size_t pos = *position;
    size_t tokenStartPos = pos;
    uint32_t hash = 5381; // DJB2 hash

    while (pos < editor.textCount) {
        uint8_t b = editor.text[pos];
        if (isIdentifierChar[b] != 0) {
            hash = ((hash << 5) + hash) + b;
            pos++;
        }
        else {
            break;
        }
    }

    size_t length = pos - tokenStartPos;
    const uint8_t* tokenPtr = &editor.text[tokenStartPos];

    uint8_t styleId = TokenColorKind_Identifier;

    SyntaxKind syntaxKind = SyntaxKind_IdentifierToken;

    switch (hash) {
        case 255671116U: // "const"
            if (span_equals(tokenPtr, length, "const", 5)) {
                styleId = TokenColorKind_Keyword; // e.g., 1
                syntaxKind = SyntaxKind_ConstKeywordToken;
            }
            break;
        case 5863476: // if
            if (span_equals(tokenPtr, length, "if", 2)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_IfKeywordToken;
                break;
            }
            break;
        case 193491852: // for
            if (span_equals(tokenPtr, length, "for", 3)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_ForKeywordToken;
                break;
            }
            break;
        case 422601765: // return
            if (span_equals(tokenPtr, length, "return", 6)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_ReturnKeywordToken;
                break;
            }
            break;
        case 482686839: // switch
            if (span_equals(tokenPtr, length, "switch", 6)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_SwitchKeywordToken;
                break;
            }
            break;
        case 2090140897: // case
            if (span_equals(tokenPtr, length, "case", 4)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_CaseKeywordToken;
                break;
            }
            break;
        case 2090224750: // else
            if (span_equals(tokenPtr, length, "else", 4)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_ElseKeywordToken;
                break;
            }
            break;
        case 142955658: // default
            if (span_equals(tokenPtr, length, "default", 7)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_DefaultKeywordToken;
                break;
            }
            break;
        case 279132286: // while
            if (span_equals(tokenPtr, length, "while", 5)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_WhileKeywordToken;
                break;
            }
            break;
        case 254582602: // break
            if (span_equals(tokenPtr, length, "break", 5)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_BreakKeywordToken;
                break;
            }
            break;
        case 1118763914: // continue
            if (span_equals(tokenPtr, length, "continue", 8)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_ContinueKeywordToken;
                break;
            }
            break;
        case 2090770405: // true
            if (span_equals(tokenPtr, length, "true", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_TrueKeywordToken;
                break;
            }
            break;
        case 258723568: // false
            if (span_equals(tokenPtr, length, "false", 5)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_FalseKeywordToken;
                break;
            }
            break;
        case 2090557760: // null
            if (span_equals(tokenPtr, length, "null", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_NullKeywordToken;
                break;
            }
            break;
        case 2090090846U: // "auto"
            if (span_equals(tokenPtr, length, "auto", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_AutoKeywordToken;
            }
            break;
        case 2090147939U: // "char"
            if (span_equals(tokenPtr, length, "char", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_CharKeywordToken;
            }
            break;
        case 5863320U: // "do"
            if (span_equals(tokenPtr, length, "do", 2)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_DoKeywordToken;
            }
            break;
        case 4181547808U: // "double"
            if (span_equals(tokenPtr, length, "double", 6)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_DoubleKeywordToken;
            }
            break;
        case 2090227002U: // "enum"
            if (span_equals(tokenPtr, length, "enum", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_EnumKeywordToken;
            }
            break;
        case 4231324027U: // "extern"
            if (span_equals(tokenPtr, length, "extern", 6)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ExternKeywordToken;
            }
            break;
        case 259121563U: // "float"
            if (span_equals(tokenPtr, length, "float", 5)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_FloatKeywordToken;
            }
            break;
        case 2090299934U: // "goto"
            if (span_equals(tokenPtr, length, "goto", 4)) {
                styleId = TokenColorKind_KeywordControl;
                syntaxKind = SyntaxKind_GotoKeywordToken;
            }
            break;
        case 80755812U: // "inline"
            if (span_equals(tokenPtr, length, "inline", 6)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_InlineKeywordToken;
            }
            break;
        case 193495088U: // "int"
            if (span_equals(tokenPtr, length, "int", 3)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_IntKeywordToken;
            }
            break;
        case 2090479413U: // "long"
            if (span_equals(tokenPtr, length, "long", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_LongKeywordToken;
            }
            break;
        case 128876170U: // "register"
            if (span_equals(tokenPtr, length, "register", 8)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_RegisterKeywordToken;
            }
            break;
        case 611498037U: // "restrict"
            if (span_equals(tokenPtr, length, "restrict", 8)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_RestrictKeywordToken;
            }
            break;
        case 274395349U: // "short"
            if (span_equals(tokenPtr, length, "short", 5)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ShortKeywordToken;
            }
            break;
        case 466005599U: // "signed"
            if (span_equals(tokenPtr, length, "signed", 6)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_SignedKeywordToken;
            }
            break;

        case 466678933U: // "sizeof"
            if (span_equals(tokenPtr, length, "sizeof", 6)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_SizeofKeywordToken;
            }
            break;
        case 478841773U: // "static"
            if (span_equals(tokenPtr, length, "static", 6)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_StaticKeywordToken;
            }
            break;
        case 479453610U: // "struct"
            if (span_equals(tokenPtr, length, "struct", 6)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_StructKeywordToken;
            }
            break;
        case 126298742U: // "typedef"
            if (span_equals(tokenPtr, length, "typedef", 7)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_TypedefKeywordToken;
            }
            break;
        case 276976174U: // "union"
            if (span_equals(tokenPtr, length, "union", 5)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_UnionKeywordToken;
            }
            break;
        case 2637650274U: // "unsigned"
            if (span_equals(tokenPtr, length, "unsigned", 8)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_UnsignedKeywordToken;
            }
            break;
        case 2090838615U: // "void"
            if (span_equals(tokenPtr, length, "void", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_VoidKeywordToken;
            }
            break;
        case 3314915109U: // "volatile"
            if (span_equals(tokenPtr, length, "volatile", 8)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_VolatileKeywordToken;
            }
            break;
        case 2090120081U: // "bool"
            if (span_equals(tokenPtr, length, "bool", 4)) {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_BoolKeywordToken;
            }
            break;
        default:
            break;
    }

    // Write the chosen styleId across the entire token in style
    if (length > 0) {
        memset(&editor.style[tokenStartPos], styleId, length);
    }

    // Write the updated position back to the caller
    *position = pos;

    if (_peekTokenExists) {
        _peekIdentifierHash = hash;
    }
    else {
        _identifierHash = hash;
    }
    
    return (SyntaxToken){ .syntaxKind = syntaxKind, .length = length, .positionIndex = tokenStartPos };
}

SyntaxToken Lex_SingleLineComment(void) {
    int originalPos = _pos;
    _pos++; // infinite loop otherwise?
    while (_pos < editor.textCount) {
        char c = editor.text[_pos];
        if (c == '\r' || c == '\n') {
            break;
        }
        _pos++;
    }
    
    memset(&editor.style[originalPos], TokenColorKind_Comment, _pos - originalPos);
    return (SyntaxToken){ .syntaxKind = SyntaxKind_SingleLineCommentToken };
}

/// 'Lex_MultiLineComment' is completely Google AI generated at the moment.
SyntaxToken Lex_MultiLineComment(void) {
    int originalPos = _pos;
    _pos += 2; // Skip opening "/*" (assuming _pos is currently at '/')

    while (_pos + 1 < editor.textCount) {
        if (editor.text[_pos] == '*' && editor.text[_pos + 1] == '/') {
            _pos += 2; // Consume closing "*/"
            memset(&editor.style[originalPos], TokenColorKind_Comment, _pos - originalPos);
            return (SyntaxToken){ .syntaxKind = SyntaxKind_MultiLineCommentToken };
        }
        _pos++;
    }

    // Unterminated comment: color through the very end of the file
    _pos = editor.textCount;
    memset(&editor.style[originalPos], TokenColorKind_Comment, _pos - originalPos);
    return (SyntaxToken){ .syntaxKind = SyntaxKind_MultiLineCommentToken };
}

/// completely Google AI generated at the moment
SyntaxToken Lex_String(char terminator) {
    int originalPos = _pos;
    _pos++; // Skip opening quote (' or ")

    while (_pos < editor.textCount) {
        char c = editor.text[_pos];

        if (c == '\\') {
            // Skip backslash and the escaped character (e.g. \" or \\)
            _pos += 2;
            continue;
        }

        if (c == terminator) {
            _pos++; // Consume closing quote
            break;
        }

        if (c == '\r' || c == '\n') {
            // Unterminated single-line string: stop before newline
            break;
        }

        _pos++;
    }

    // Clamp _pos in case a trailing '\' at EOF pushed _pos past textCount
    if (_pos > editor.textCount) {
        _pos = editor.textCount;
    }

    memset(&editor.style[originalPos], TokenColorKind_String, _pos - originalPos);
    return (SyntaxToken){ .syntaxKind = SyntaxKind_StringToken };
}

SyntaxToken Lex(void) {
    while (_pos < editor.textCount) {
        char c = editor.text[_pos];

        switch (c) {
            case 'a':
            case 'b':
            case 'c':
            case 'd':
            case 'e':
            case 'f':
            case 'g':
            case 'h':
            case 'i':
            case 'j':
            case 'k':
            case 'l':
            case 'm':
            case 'n':
            case 'o':
            case 'p':
            case 'q':
            case 'r':
            case 's':
            case 't':
            case 'u':
            case 'v':
            case 'w':
            case 'x':
            case 'y':
            case 'z':
            case 'A':
            case 'B':
            case 'C':
            case 'D':
            case 'E':
            case 'F':
            case 'G':
            case 'H':
            case 'I':
            case 'J':
            case 'K':
            case 'L':
            case 'M':
            case 'N':
            case 'O':
            case 'P':
            case 'Q':
            case 'R':
            case 'S':
            case 'T':
            case 'U':
            case 'V':
            case 'W':
            case 'X':
            case 'Y':
            case 'Z':
            case '_':
                return Lex_IdentifierOrKeyword(&_pos);
            case '0':
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
            case '9':
                _pos++;
                return (SyntaxToken){ .syntaxKind = SyntaxKind_NumberToken };
            case ' ':
            case '\t':
            case '\r':
            case '\n':
                _pos++;
                return (SyntaxToken){ .syntaxKind = SyntaxKind_WhitespaceToken };
            case '/':
                if (_pos + 1 < editor.textCount) {
                    byte next = editor.text[_pos + 1];
                    if (next == (byte)'/')
                        return Lex_SingleLineComment();
                    if (next == (byte)'*')
                        return Lex_MultiLineComment();
                }
                _pos++;
                return (SyntaxToken){ .syntaxKind = SyntaxKind_SlashToken };
            case (byte)'"':
                return Lex_String('"');
            case (byte)'\'':
                return Lex_String('\'');
            case (byte)'`':
                return Lex_String('`');
            case '(': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_OpenParenthesisToken};
            case ')': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_CloseParenthesisToken};
            case '{': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_OpenBraceToken};
            case '}': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_CloseBraceToken};
            case '[': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_OpenSquareToken};
            case ']': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_CloseSquareToken};
            case '=': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_EqualsToken};
            case ',': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_CommaToken};
            case ';': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_SemicolonToken};
            case '<': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_OpenAngleToken};
            case '>': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_CloseAngleToken};
            case '&': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_AmpersandToken};
            case '.': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_PeriodToken};
            case '|': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_PipeToken};
            case ':': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_ColonToken};
            case '+': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_PlusToken};
            case '-':
                if (_pos + 1 < editor.textCount && editor.text[_pos + 1] == '>') {
                    _pos+=2;
                    return (SyntaxToken){.syntaxKind=SyntaxKind_ArrowToken};
                }
                else {
                    _pos++;
                    return (SyntaxToken){.syntaxKind=SyntaxKind_MinusToken};
                }
            case '*': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_StarToken};
            case '^': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_CaretToken};
            case '%': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_PercentToken};
            case '$': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_DollarSignToken};
            case '#': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_PoundToken};
            case '@': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_AtToken};
            case '!': _pos++; return (SyntaxToken){.syntaxKind=SyntaxKind_BangToken};
            default:
                // Unknown or multi-byte UTF-8 character
                _pos++;
                break;
        }
    }

    return (SyntaxToken){ .positionIndex = _pos, .syntaxKind = SyntaxKind_EndOfFileToken };
}

SyntaxToken PeekToken() {
    if (_peekTokenExists)
    {
        return _peekToken;
    }
    _peekTokenExists = true; // This comes first so the Lexer knows to set the _peekIdentifierHash;
    while ((_peekToken = Lex()).syntaxKind == SyntaxKind_WhitespaceToken || _peekToken.syntaxKind == SyntaxKind_MultiLineCommentToken || _peekToken.syntaxKind == SyntaxKind_SingleLineCommentToken);
    return _peekToken;
}

SyntaxToken ConsumePeekToken() {
    _peekTokenExists = false;
    _identifierHash = _peekIdentifierHash;
    return _peekToken;
}

SyntaxToken NextToken() {
    _peekTokenExists = false;
    // Using _peekToken for temporary storage, the boolean '_peekTokenExists' is still false.
    while ((_peekToken = Lex()).syntaxKind == SyntaxKind_WhitespaceToken || _peekToken.syntaxKind == SyntaxKind_MultiLineCommentToken || _peekToken.syntaxKind == SyntaxKind_SingleLineCommentToken);
    return _peekToken;
}

SyntaxToken Defensive_SkipUntil_LexFor_OrEof(SyntaxKind syntaxKind) {
    _peekTokenExists = false;
    // Using _peekToken for temporary storage, the boolean '_peekTokenExists' is still false.
    while ((_peekToken = Lex()).syntaxKind != syntaxKind)
    {
        if (_peekToken.syntaxKind == SyntaxKind_EndOfFileToken)
            break;
    }
    return _peekToken;
}

SyntaxNode* _currentScopeProvider;
SyntaxNodeList* _currentScope;

SyntaxNode _globalNode;

// State declaration (embedded by value—no extra pointer indirection needed):
EnvVarList _environmentVariables = {0};

// Called when the parser/binder sees a declaration (e.g., `let foo = ...`)
static inline void EnvVarList_Set(EnvVarList* map, int hash, SyntaxNode* declNode) {
    for (uint32_t i = 0; i < map->count; i++) {
        if (map->items[i].hash == hash) {
            map->items[i].node = declNode; // Update if already present
            return;
        }
    }
    EnvVarList_Add(map, (EnvVarEntry){ .hash = hash, .node = declNode });
}

// Called on F12 after finding the reference node under the cursor
static inline SyntaxNode* EnvVarList_Get(const EnvVarList* map, int hash) {
    for (uint32_t i = 0; i < map->count; i++) {
        if (map->items[i].hash == hash) {
            return map->items[i].node;
        }
    }
    return NULL;
}

typedef struct ScopeUndoEntry {
    int IdentifierHash;
    bool ExistedBefore;
    /// @brief Null if ExistedBefore is false
    SyntaxNode* PreviousNode;
} ScopeUndoEntry;

typedef struct List_ScopeUndoEntry {
    int count;
    int capacity;
    ScopeUndoEntry* items;
} List_ScopeUndoEntry;

void List_ScopeUndoEntry_add(List_ScopeUndoEntry* list_ScopeUndoEntry, ScopeUndoEntry scopeUndoEntry) {
    if (list_ScopeUndoEntry->count == list_ScopeUndoEntry->capacity) {
        uint32_t new_cap = (list_ScopeUndoEntry->capacity == 0) ? 8 : (list_ScopeUndoEntry->capacity * 2);
        ScopeUndoEntry* new_items = realloc(list_ScopeUndoEntry->items, sizeof(ScopeUndoEntry) * (size_t)new_cap);
        if (new_items == NULL) {
            FATAL();
        }
        list_ScopeUndoEntry->capacity = new_cap;
        list_ScopeUndoEntry->items = new_items;
    }

    list_ScopeUndoEntry->items[list_ScopeUndoEntry->count] = scopeUndoEntry;
    list_ScopeUndoEntry->count++;
}

typedef struct Stack_List_ScopeUndoEntry {
    int count;
    int capacity;
    /// @brief if you had to reallocate them it'd be a pain I imagine so I'm gonna just double pointer it for now.
    /// ^no you're wrong cause you're reallocating the list but you're leaving the list as a pointer.
    List_ScopeUndoEntry* items;
} Stack_List_ScopeUndoEntry;

Stack_List_ScopeUndoEntry _undoStack = {0};

void Stack_List_ScopeUndoEntry_push(List_ScopeUndoEntry scopeUndoEntry) {
    if (_undoStack.count == _undoStack.capacity) {
        uint32_t new_cap = (_undoStack.capacity == 0) ? 8 : (_undoStack.capacity * 2);
        List_ScopeUndoEntry* new_items = realloc(_undoStack.items, sizeof(List_ScopeUndoEntry) * (size_t)new_cap);
        if (new_items == NULL) {
            FATAL();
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
    FATAL();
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
    FATAL();
}

char* debug_syntaxKind(SyntaxKind syntaxKind) {
    switch (syntaxKind) {
        case SyntaxKind_GlobalNode:
            return "SyntaxKind_GlobalNode";
        case SyntaxKind_BlockNode:
            return "SyntaxKind_BlockNode";
        case SyntaxKind_FunctionDeclarationNode:
            return "SyntaxKind_FunctionDeclarationNode";
        default:
            return "undefined syntaxKind in debug_syntaxKind";
    }
}

char* debug_syntaxKind_simpleName(SyntaxKind syntaxKind) {
    switch (syntaxKind) {
        case SyntaxKind_GlobalNode:
            return "GlobalNode";
        case SyntaxKind_BlockNode:
            return "BlockNode";
        case SyntaxKind_FunctionDeclarationNode:
            return "FunctionDeclarationNode";
        default:
            return "undefined syntaxKind in debug_syntaxKind_simpleName";
    }
}

int scopeDepth_indentationPerDepth = 4;

typedef struct parser_debug_indentation {
    int scopeDepth;
    int lenIndentation;
    char* indentation;
} parser_debug_indentation;

parser_debug_indentation variable_parser_debug_indentation = {0};

void OpenScope_DEBUG_MESSAGE(SyntaxNode* scopeProviderNode);
void CloseScope_DEBUG_MESSAGE(void);
void parseVariableDeclaration_DEBUG_MESSAGE(void);
void parse_DEBUG_MESSAGE(void);
void parseFunctionDeclaration_DEBUG_MESSAGE(void);

void OpenScope(SyntaxNode* scopeProviderNode, int tokenLength) {
    OpenScope_DEBUG_MESSAGE(scopeProviderNode);

    uint32_t distanceFromPreviousNode = (_pos - tokenLength) - _posOfPreviousNode;
    //SetStart_ofScope(scope, distanceFromPreviousNode);
    _posOfPreviousNode = (_pos - tokenLength);

    scopeProviderNode->parent = _currentScopeProvider;

    _currentScopeProvider = scopeProviderNode;
    _currentScope = &scopeProviderNode->children;
    scopeProviderNode->children.capacity = 2;
    scopeProviderNode->children.count = 0; // TODO: necessary?
    scopeProviderNode->children.items = malloc(sizeof(SyntaxNode) * scopeProviderNode->children.capacity);

    Stack_List_ScopeUndoEntry_push((List_ScopeUndoEntry){0});
}

void CloseScope() {
    CloseScope_DEBUG_MESSAGE();

    if (_undoStack.count == 0) return; // GlobalScope doesn't make a ScopeUndoEntry

    //if (_currentScopeProvider.SyntaxKind == SyntaxKind_ClassDeclarationNode)
    //{
    //    _classDeclarationContextStack.Pop();
    //}

    //if (_currentScope.ParentScopeProvider is not null) // GlobalScope has a null Parent
    //{
    //    _currentScopeProvider = _currentScope.ParentScopeProvider;
    //}

    // Pop the undo log for the scope we are leaving
    List_ScopeUndoEntry undoList = Stack_List_ScopeUndoEntry_pop();

    // Roll back the changes in reverse order
    for (int i = undoList.count - 1; i >= 0; i--)
    {
        ScopeUndoEntry* entry = &undoList.items[i];
        // TODO: make a decision 'free(entry->PreviousNode);'
        //entry.
        if (entry->ExistedBefore)
        {
            // Restore the shadowed variable from the parent scope
            
            EnvVarList_Set(&_environmentVariables, entry->IdentifierHash, entry->PreviousNode);
            //_environmentVariables[entry->IdentifierHash] = entry->PreviousNode;
        }
        else
        {
            // TODO: This without question causes holes in the _environmentVariables memory.
            // TODO: make a decision 'free(...);' the node that is already there
            EnvVarList_Set(&_environmentVariables, entry->IdentifierHash, NULL);
            //_lexicalScope.Remove(entry.IdentifierHash);
        }
    }

    _currentScopeProvider = _currentScopeProvider->parent;
}

// it's a stack of lists... not what I'm doing

void DeclareVariable(int identifierHash, SyntaxNode* node) {


    // 1. Record the current state before we overwrite/shadow anything
    ScopeUndoEntry entry = (ScopeUndoEntry){ .IdentifierHash = identifierHash };

    //SyntaxNode* oldNode;

    SyntaxNode* oldNode = EnvVarList_Get(&_environmentVariables, identifierHash);

    if (oldNode != NULL)
    {
        entry.ExistedBefore = true;
        entry.PreviousNode = oldNode; // Capture the shadowed node
    }
    else
    {
        entry.ExistedBefore = false;
    }

    // Log this change to the current scope's undo list
    if (_undoStack.count > 0)
    {
        //List_ScopeUndoEntry* list_scopeUndoEntry = Stack_List_ScopeUndoEntry_peek();
        List_ScopeUndoEntry_add(Stack_List_ScopeUndoEntry_peek(), entry);
    }
//
    //// 2. Perform the actual declaration/shadowing
    //_lexicalScope[identifierHash] = node;
    EnvVarList_Set(&_environmentVariables, entry.IdentifierHash, node);
//
    //_currentScope.CountOfChildrenThatAreDefinitions++;
}

void parseVariableDeclaration(SyntaxToken currentToken, SyntaxToken previousToken, int currentTokenHash) {

    parseVariableDeclaration_DEBUG_MESSAGE();

    // Needs downstream free if clearing '_environmentVariables' or replacing the node in an entry.
    SyntaxNode* syntaxNode = malloc(sizeof(SyntaxNode));
    syntaxNode->identifierHash = currentTokenHash;
    syntaxNode->position = _pos;
    syntaxNode->syntaxKind = SyntaxKind_VariableDeclarationNode;

    DeclareVariable(currentTokenHash, syntaxNode);

    //// It happened to work by chance due to me adding the malloc without having to change the node I passed in lol.
    //// Anyways I'm super hungry I'm trying to just finish this up but my mind is on food.
    //EnvVarList_Set(&_environmentVariables, currentTokenHash, syntaxNode);
}

SyntaxNode* PUBLIC_EnvVarList_Get(int identifierHash) {
    return EnvVarList_Get(&_environmentVariables, identifierHash);
}

void parseReference() {
    SyntaxNode* node = EnvVarList_Get(&_environmentVariables, _identifierHash);
    int aaa = 2;
}

bool SyntaxKindIsTypeAlias(SyntaxKind syntaxKind) {
    switch (syntaxKind) {
        case SyntaxKind_VoidKeywordToken:
        case SyntaxKind_CharKeywordToken:
        case SyntaxKind_ShortKeywordToken:
        case SyntaxKind_IntKeywordToken:
        case SyntaxKind_LongKeywordToken:
        case SyntaxKind_FloatKeywordToken:
        case SyntaxKind_DoubleKeywordToken:
        case SyntaxKind_SignedKeywordToken:
        case SyntaxKind_UnsignedKeywordToken:
        case SyntaxKind_BoolKeywordToken:
        case SyntaxKind_AutoKeywordToken:
            return true;
        default:
            return false;
    }
}

/*
I think I want to implement types as:

TypeClause (requires two identifiers back to back, it implies that in the tree the next node is related to this type and that they together form something): int aaa;

TypeDefinition: struct Apple { };

TypeReference (the type is standalone): (Apple){ .field=foo }

When incrementally parsing you can then use whether it is a TypeClause or TypeReference to determine
which adjacent nodes are directly related?
*/

void parseBlockNode(SyntaxToken token) {
    //var blockNode = new BlockNode((_pos - openBraceToken.Length) - _posOfPreviousNode, 0);
    //_posOfPreviousNode = _pos - openBraceToken.Length;
    SyntaxNode* blockNode = malloc(sizeof(SyntaxNode));
    blockNode->syntaxKind = SyntaxKind_BlockNode;
    blockNode->position = _pos;
    SyntaxNodeList_push(_currentScope, blockNode);
    OpenScope(blockNode, 1);
}

void parseFunctionDeclaration(void) {

    // Entered function by peeking a '(' and then consuming that peeked token.




    
    SyntaxToken token = (SyntaxToken){0};
    
    // function arguments
    while ((token = Lex()).syntaxKind != SyntaxKind_EndOfFileToken) {
        if (token.syntaxKind == SyntaxKind_CloseParenthesisToken) {
            break;
        }
    }
    if (token.syntaxKind != SyntaxKind_CloseParenthesisToken) {
        return;
    }

    // open body/scope
    if (PeekToken().syntaxKind != SyntaxKind_OpenBraceToken) {
        return;
    }
    token = ConsumePeekToken();
    SyntaxNode* functionNode = malloc(sizeof(SyntaxNode));
    functionNode->syntaxKind = SyntaxKind_FunctionDeclarationNode;
    functionNode->position = _pos;
    SyntaxNodeList_push(_currentScope, functionNode);
    OpenScope(functionNode, 1);
    //OpenScope();

    //parseFunctionDeclaration_DEBUG_MESSAGE();
}

void lex_non_trivia() {
    SyntaxToken token = (SyntaxToken){0};

    while (true) {
        if (_peekTokenExists) {
            token = ConsumePeekToken();
        }
        else {
            token = Lex();
        }

        if (token.syntaxKind == SyntaxKind_WhitespaceToken || token.syntaxKind == SyntaxKind_SingleLineCommentToken || token.syntaxKind == SyntaxKind_MultiLineCommentToken) {
            continue;
        }
        else {
            break;
        }
    }
}

void parse(void) {

    parse_DEBUG_MESSAGE();


    _pos = 0;

    editor.styleCount = 0;
    ensure_capacity_uint8_t_buffer(
        0,
        editor.textCount,
        &editor.styleCount,
        &editor.styleCapacity,
        &editor.style);

    // Zero out the entire style buffer so non-keywords default to 0 (not garbage!)
    if (editor.textCount > 0) {
        memset(editor.style, 0, editor.textCount);
    }
    editor.styleCount = editor.textCount;

    _globalNode = (SyntaxNode){.syntaxKind=SyntaxKind_GlobalNode};

    OpenScope(&_globalNode, 0);

    SyntaxToken previousToken = (SyntaxToken){0};

    SyntaxToken token = (SyntaxToken){0};
    while (token.syntaxKind != SyntaxKind_EndOfFileToken) {
        while (true) {
            if (_peekTokenExists) {
                token = ConsumePeekToken();
            }
            else {
                token = Lex();
            }

            if (token.syntaxKind == SyntaxKind_WhitespaceToken || token.syntaxKind == SyntaxKind_SingleLineCommentToken || token.syntaxKind == SyntaxKind_MultiLineCommentToken) {
                continue;
            }
            else {
                break;
            }
        }

        // This is awkwardly located Syntax highlighting logic. It's just kinda shoved in here. It should probably naturally hit each case within parse specific functions.
        switch (token.syntaxKind) {
            case SyntaxKind_OpenParenthesisToken:
                if (previousToken.syntaxKind == SyntaxKind_IdentifierToken) {
                    memset(&editor.style[previousToken.positionIndex], TokenColorKind_Function, previousToken.length);
                }
                break;
            case SyntaxKind_ColonToken:
                if (previousToken.syntaxKind == SyntaxKind_IdentifierToken) {
                    memset(&editor.style[previousToken.positionIndex], TokenColorKind_Member, previousToken.length);
                }
                break;
            case SyntaxKind_IdentifierToken:
                if (previousToken.syntaxKind == SyntaxKind_IdentifierToken) {
                    memset(&editor.style[previousToken.positionIndex], TokenColorKind_Type, previousToken.length);
                }
                else if (previousToken.syntaxKind == SyntaxKind_PeriodToken || previousToken.syntaxKind == SyntaxKind_ArrowToken) {
                    memset(&editor.style[token.positionIndex], TokenColorKind_Member, token.length);
                }
                break;
            default:
                break;
        }

        switch (token.syntaxKind) {
            case SyntaxKind_IdentifierToken:
                if (previousToken.syntaxKind == SyntaxKind_IdentifierToken || SyntaxKindIsTypeAlias(previousToken.syntaxKind)) {
                    if (PeekToken().syntaxKind == SyntaxKind_OpenParenthesisToken) {
                        ConsumePeekToken();
                        parseFunctionDeclaration();
                    }
                    else {
                        parseVariableDeclaration(token, previousToken, _identifierHash);
                    }
                }
                else {
                    parseReference();
                }
                break;
            case SyntaxKind_OpenBraceToken:
                parseBlockNode(token);
                break;
            case SyntaxKind_CloseBraceToken:
                //var distanceFromPreviousNode = (_pos - 1/*tokenLength*/) - _posOfPreviousNode;
                //if (_currentScope.AttemptEndScope(distanceFromPreviousNode, token.SyntaxKind) && _currentScope.ParentScopeProvider is not null)
                //{
                //    _posOfPreviousNode = (_pos - 1/*tokenLength*/);
                //    CloseScope();
                //}

                //_posOfPreviousNode = (_pos - 1/*tokenLength*/);
                CloseScope();
                break;
        }

        previousToken = token;
    }

    CloseScope();
}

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

RecursiveSearch_Args variable_RecursiveSearch_Args = {0};

void for_loop_over_SyntaxNodeList_to_see_each_item_in_debugger(SyntaxNodeList* list) {

/**
 * GlobalNode:
*/

    for (int i = 0; i < list->count; i++) {
        SyntaxNode* node = list->items[i];
        int aaa = 2;
    }
}

void RecursiveSearch_Args_reset(int targetIndexPosition) {
    Stack_ValueTuple_SyntaxNode_int_bool_clear(&variable_RecursiveSearch_Args.ReturnStack);
    Stack_SyntaxNode_clear(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);

    variable_RecursiveSearch_Args.CurrentIndexPosition = 0;

    variable_RecursiveSearch_Args.ScopeProvider = &_globalNode;
    for_loop_over_SyntaxNodeList_to_see_each_item_in_debugger(&_globalNode.children);

    variable_RecursiveSearch_Args.TargetIndexPosition = targetIndexPosition;
}

int SyntaxNodeList_IndexOf(SyntaxNodeList* list, SyntaxNode* item) {
    for (int i = 0; i < list->count; i++) {
        if (list->items[i] == item) {
            return i;
        }
    }
    return -1;
}

void RecursiveSearch();

/// @brief Walk the "AST" until you reach 'positionIndex', and then 'return EnvVarList_Get(&_environmentVariables, identifierHash);'.
SyntaxNode* DeserializeContent_Definition(int positionIndex, int identifierHash) {
    // Oh geez, I have to implement some kinda list of children.
    // So I can retrace my steps from positionIndex 0

    //var args = new RecursiveSearch_Args(javaScriptDocument, positionIndex, _inclusiveFinalNodeToConsiderAtEachDepth, _returnStack);
    RecursiveSearch_Args_reset(positionIndex);

    RecursiveSearch();
    SyntaxNode* result_node = variable_RecursiveSearch_Args.TargetNode;

    Stack_ValueTuple_SyntaxNode_int_bool_clear(&variable_RecursiveSearch_Args.ReturnStack);
    Stack_SyntaxNode_clear(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);

    if (result_node != NULL && result_node->syntaxKind == SyntaxKind_VariableReferenceNode)
    {
        SyntaxNode* referenceNode = result_node;
        if (referenceNode->declarationNode->syntaxKind == SyntaxKind_VariableDeclarationNode)
        {
            SyntaxNode* declarationNode = referenceNode->declarationNode;
            if (declarationNode->parent != NULL)
            {
                int indexOf = SyntaxNodeList_IndexOf(&declarationNode->parent->children, declarationNode);
                if (indexOf != -1)
                {
                    SyntaxNode* targetScopeProvider = declarationNode->parent;

                    bool isFirstLoop = true;

                    while (targetScopeProvider != NULL)
                    {
                        if (isFirstLoop)
                        {
                            isFirstLoop = false;
                            Stack_SyntaxNode_push(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth, declarationNode);
                            if (targetScopeProvider != &_globalNode)
                            {
                                Stack_SyntaxNode_push(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth, targetScopeProvider);
                            }
                        }
                        else
                        {
                            if (targetScopeProvider != &_globalNode)
                            {
                                Stack_SyntaxNode_push(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth, targetScopeProvider);
                            }
                        }
                        targetScopeProvider = targetScopeProvider->parent;
                    }

                    targetScopeProvider = &_globalNode;
                    SyntaxNode* finalNodeToConsider = Stack_SyntaxNode_pop(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);

                    variable_RecursiveSearch_Args.CurrentIndexPosition = 0;

                    // TODO: This should probably start as false (it was required to start as false in a similar but not exactly the same scenario)
                    bool isNaturalHandOff = true;

                    SyntaxNodeList* scope = &targetScopeProvider->children;
                    // args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheOnePriorToTheScope; // 0 for global node

                    int i = 0;
                    while (targetScopeProvider != NULL)
                    {
                        for (; i < scope->count; i++)
                        {
                            SyntaxNode* childNode = scope->items[i];
                            variable_RecursiveSearch_Args.CurrentIndexPosition += childNode->position/*DistanceFromPreviousNode*/;
                            if (childNode->children.items != NULL)
                            {
                                if (childNode != finalNodeToConsider)
                                {
                                    Stack_ValueTuple_SyntaxNode_int_bool_push(&variable_RecursiveSearch_Args.ReturnStack, (ValueTuple_SyntaxNode_int_bool){.ScopeProvider=targetScopeProvider, .ChildIndexOfScopeProviderAmongItsSiblings=i, .IsAtAnAfter=false});
                                }
                                else
                                {
                                    finalNodeToConsider = Stack_SyntaxNode_pop(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);
                                }
                                targetScopeProvider = childNode;
                                scope = &targetScopeProvider->children;
                                //variable_RecursiveSearch_Args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheOnePriorToTheScope;
                                isNaturalHandOff = true;
                                break;
                            }
                            else
                            {
                                if (childNode == finalNodeToConsider)
                                {
                                    Stack_ValueTuple_SyntaxNode_int_bool_clear(&variable_RecursiveSearch_Args.ReturnStack);
                                    //args.ReturnStack.Clear(); // TODO: Don't do this just anxiety I have no reason for this line to exist?
                                    targetScopeProvider = NULL;
                                    break;
                                }
                            }
                        }
                        if (isNaturalHandOff)
                        {
                            isNaturalHandOff = false;
                            i = 0;
                        }
                        else
                        {
                            if (variable_RecursiveSearch_Args.ReturnStack.count > 0)
                            {
                                //variable_RecursiveSearch_Args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheLastOnePriorToScopeEnding;
                                ValueTuple_SyntaxNode_int_bool returnEntry = Stack_ValueTuple_SyntaxNode_int_bool_pop(&variable_RecursiveSearch_Args.ReturnStack);
                                targetScopeProvider = returnEntry.ScopeProvider;
                                scope = &targetScopeProvider->children;
                                i = returnEntry.ChildIndexOfScopeProviderAmongItsSiblings + 1;
                            }
                            else
                            {
                                targetScopeProvider = NULL;
                            }
                        }
                    }

                    Stack_ValueTuple_SyntaxNode_int_bool_clear(&variable_RecursiveSearch_Args.ReturnStack);
                    Stack_SyntaxNode_clear(&variable_RecursiveSearch_Args.InclusiveFinalNodeToConsiderAtEachDepth);

                    return variable_RecursiveSearch_Args.TargetNode;
                }
            }
        }
    }

    return NULL;
}

/// @brief Internally is implemented as a 'while' loop.
void RecursiveSearch() {
    SyntaxNodeList* scope = &variable_RecursiveSearch_Args.ScopeProvider->children;
    int i = 0;

    while (true)
    {
        bool descended = false;

        //try
        //{

            for (; i < scope->count; i++)
            {
                SyntaxNode* child_node = scope->items[i];
                //args.CurrentIndexPosition += child_node->DistanceFromPreviousNode;

                if (variable_RecursiveSearch_Args.TargetIndexPosition >= variable_RecursiveSearch_Args.CurrentIndexPosition && variable_RecursiveSearch_Args.TargetIndexPosition <= variable_RecursiveSearch_Args.CurrentIndexPosition /*+ child_node->Length*/)
                {
                    variable_RecursiveSearch_Args.TargetNode = child_node;
                    return;
                }
                else if (variable_RecursiveSearch_Args.TargetIndexPosition < variable_RecursiveSearch_Args.CurrentIndexPosition)
                {
                    return;
                }
                else if (variable_RecursiveSearch_Args.TargetIndexPosition > variable_RecursiveSearch_Args.CurrentIndexPosition)
                {
                    if (child_node->children.items != NULL)
                    {
                        Stack_ValueTuple_SyntaxNode_int_bool_push(&variable_RecursiveSearch_Args.ReturnStack, (ValueTuple_SyntaxNode_int_bool){.ScopeProvider=variable_RecursiveSearch_Args.ScopeProvider, .ChildIndexOfScopeProviderAmongItsSiblings=i+1, .IsAtAnAfter=false});
                        variable_RecursiveSearch_Args.ScopeProvider = child_node;
                        scope = &variable_RecursiveSearch_Args.ScopeProvider->children;
                        //args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheOnePriorToTheScope;
                        i = 0;
                        descended = true;
                        break;
                    }
                }
            }
        //}
        //catch (Exception e)
        //{
        //    throw;
        //}

        if (!descended)
        {
            if (variable_RecursiveSearch_Args.ReturnStack.count > 0)
            {
                //variable_RecursiveSearch_Args.CurrentIndexPosition += scope.DistanceFromPreviousNode_TheLastOnePriorToScopeEnding;
                ValueTuple_SyntaxNode_int_bool parentContext = Stack_ValueTuple_SyntaxNode_int_bool_pop(&variable_RecursiveSearch_Args.ReturnStack);
                variable_RecursiveSearch_Args.ScopeProvider = parentContext.ScopeProvider;
                scope = &variable_RecursiveSearch_Args.ScopeProvider->children;
                i = parentContext.ChildIndexOfScopeProviderAmongItsSiblings;
            }
            else
            {
                return;
            }
        }
    }
}

/*Scope* GetScope_fromProvider(SyntaxNode* scopeProviderNode) {
    return scopeProviderNode->scope;
}

void SetStart_ofScope(Scope* scope, uint32_t value) {
    scope->start = value;
}

bool TryGetValue_fromEnvironmentVariables(int identifierHash, SyntaxNode** outSyntaxNode) {
    (*outSyntaxNode) = &(SyntaxNode){0}; // TODO: leaks from the stack?
}
*/

void OpenScope_DEBUG_MESSAGE(SyntaxNode* scopeProviderNode) {
    // DEBUG MESSAGE COMMENT THIS
    
    //printf(indentation);
    printf("\n%s%s(%d){\n", variable_parser_debug_indentation.indentation, debug_syntaxKind_simpleName(scopeProviderNode->syntaxKind), scopeProviderNode);
    //free(indentation);

    variable_parser_debug_indentation.scopeDepth++;
    variable_parser_debug_indentation.lenIndentation = sizeof(uint8_t) * (variable_parser_debug_indentation.scopeDepth * scopeDepth_indentationPerDepth);
    if (variable_parser_debug_indentation.indentation != NULL) {
        free(variable_parser_debug_indentation.indentation);
    }
    variable_parser_debug_indentation.indentation = malloc(variable_parser_debug_indentation.lenIndentation + 1);
    variable_parser_debug_indentation.indentation[variable_parser_debug_indentation.lenIndentation] = '\0';
    memset(variable_parser_debug_indentation.indentation, ' ', variable_parser_debug_indentation.lenIndentation);
}

void CloseScope_DEBUG_MESSAGE(void) {
    // DEBUG MESSAGE COMMENT THIS
    //printf("CloseScope: %s\n", debug_syntaxKind(_currentScopeProvider->syntaxKind));
    //variable_parser_debug_indentation.scopeDepth_indentationPerDepth = 4;
    variable_parser_debug_indentation.scopeDepth--;
    variable_parser_debug_indentation.lenIndentation = sizeof(uint8_t) * (variable_parser_debug_indentation.scopeDepth * scopeDepth_indentationPerDepth);
    if (variable_parser_debug_indentation.indentation != NULL) {
        free(variable_parser_debug_indentation.indentation);
    }
    variable_parser_debug_indentation.indentation = malloc(variable_parser_debug_indentation.lenIndentation + 1);
    variable_parser_debug_indentation.indentation[variable_parser_debug_indentation.lenIndentation] = '\0';
    memset(variable_parser_debug_indentation.indentation, ' ', variable_parser_debug_indentation.lenIndentation);
    //printf(indentation);
    printf("%s}%s(%d)\n\n", variable_parser_debug_indentation.indentation, debug_syntaxKind_simpleName(_currentScopeProvider->syntaxKind), _currentScopeProvider, variable_parser_debug_indentation.indentation);
    //free(indentation);
    
}

void parseVariableDeclaration_DEBUG_MESSAGE(void) {
    printf("%sparseVariableDeclaration_DEBUG_MESSAGE\n", variable_parser_debug_indentation.indentation);
}

void parseFunctionDeclaration_DEBUG_MESSAGE(void) {
    printf("%sparseFunctionDeclaration_DEBUG_MESSAGE\n", variable_parser_debug_indentation.indentation);
}

void parse_DEBUG_MESSAGE(void) {
    // DEBUG MESSAGE COMMENT THIS
    if (variable_parser_debug_indentation.indentation != NULL) {
        free(variable_parser_debug_indentation.indentation);
    }
    variable_parser_debug_indentation.scopeDepth = 0;
    variable_parser_debug_indentation.lenIndentation = sizeof(uint8_t) * (variable_parser_debug_indentation.scopeDepth * scopeDepth_indentationPerDepth);
    if (variable_parser_debug_indentation.indentation != NULL) {
        free(variable_parser_debug_indentation.indentation);
    }
    variable_parser_debug_indentation.indentation = malloc(variable_parser_debug_indentation.lenIndentation + 1);
    variable_parser_debug_indentation.indentation[variable_parser_debug_indentation.lenIndentation] = '\0';
}
