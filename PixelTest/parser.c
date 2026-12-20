#include <stdint.h>
#include <stdbool.h>
#include <string.h> // Required for memcmp
#include "editor.h"
#include "util.h"
#include "parser.h"

// Helper to verify the exact bytes after a hash match (handles hash collisions safely)
static inline bool span_equals(const uint8_t* ptr, size_t len, const char* literal, size_t literal_len)
{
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

SyntaxToken Lex_IdentifierOrKeyword(size_t* position)
{
    size_t pos = *position;
    size_t tokenStartPos = pos;
    uint32_t hash = 5381;

    while (pos < editor.text_buffer_count)
    {
        uint8_t b = editor.text_buffer[pos];
        if (isIdentifierChar[b] != 0)
        {
            hash = ((hash << 5) + hash) + b;
            pos++;
        }
        else
        {
            break;
        }
    }

    size_t length = pos - tokenStartPos;
    const uint8_t* tokenPtr = &editor.text_buffer[tokenStartPos];

    uint8_t styleId = TokenColorKind_Identifier;
    bool flagControlKeyword = false;

    SyntaxKind syntaxKind = SyntaxKind_IdentifierToken;

    switch (hash)
    {
        case 255671116U: // "const"
            if (span_equals(tokenPtr, length, "const", 5))
            {
                styleId = TokenColorKind_Keyword; // e.g., 1
                syntaxKind = SyntaxKind_ConstKeywordToken;
            }
            break;
        case 193498058: // let
            if (span_equals(tokenPtr, length, "let", 3))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_LetKeywordToken;
                break;
            }
            break;
        case -735823797: // function
            if (span_equals(tokenPtr, length, "function", 8))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_FunctionKeywordToken;
                break;
            }
            break;
        case 5863476: // if
            if (span_equals(tokenPtr, length, "if", 2))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_IfKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 193507204: // try
            if (span_equals(tokenPtr, length, "try", 3))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_TryKeywordToken;
                break;
            }
            break;
        case 193491852: // for
            if (span_equals(tokenPtr, length, "for", 3))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ForKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 193508814: // var
            if (span_equals(tokenPtr, length, "var", 3))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_VarKeywordToken;
                break;
            }
            break;
        case 255173992: // catch
            if (span_equals(tokenPtr, length, "catch", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_CatchKeywordToken;
                break;
            }
            break;
        case 422601765: // return
            if (span_equals(tokenPtr, length, "return", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ReturnKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 482686839: // switch
            if (span_equals(tokenPtr, length, "switch", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_SwitchKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 2090140897: // case
            if (span_equals(tokenPtr, length, "case", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_CaseKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 253454819: // async
            if (span_equals(tokenPtr, length, "async", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_AsyncKeywordToken;
                break;
            }
            break;
        case 2090224750: // else
            if (span_equals(tokenPtr, length, "else", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ElseKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 142955658: // default
            if (span_equals(tokenPtr, length, "default", 7))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_DefaultKeywordToken;
                break;
            }
            break;
        case 275584441: // throw
            if (span_equals(tokenPtr, length, "throw", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ThrowKeywordToken;
                break;
            }
            break;
        case 193500239: // new
            if (span_equals(tokenPtr, length, "new", 3))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_NewKeywordToken;
                break;
            }
            break;
        case 253572283: // await
            if (span_equals(tokenPtr, length, "await", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_AwaitKeywordToken;
                break;
            }
            break;
        case 255549147: // class
            if (span_equals(tokenPtr, length, "class", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ClassKeywordToken;
                break;
            }
            break;
        case 1638995115: // constructor
            if (span_equals(tokenPtr, length, "constructor", 11))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ConstructorKeywordToken;
                break;
            }
            break;
        case 79720320: // import
            if (span_equals(tokenPtr, length, "import", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ImportKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 2090267097: // from
            if (span_equals(tokenPtr, length, "from", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_FromKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case -63776121: // export
            if (span_equals(tokenPtr, length, "export", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ExportKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 2090759133: // this
            if (span_equals(tokenPtr, length, "this", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ThisKeywordToken;
                break;
            }
            break;
        case 279132286: // while
            if (span_equals(tokenPtr, length, "while", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_WhileKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 254582602: // break
            if (span_equals(tokenPtr, length, "break", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_BreakKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 1118763914: // continue
            if (span_equals(tokenPtr, length, "continue", 8))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ContinueKeywordToken;
                flagControlKeyword = true;
                break;
            }
            break;
        case 2090770405: // true
            if (span_equals(tokenPtr, length, "true", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_TrueKeywordToken;
                break;
            }
            break;
        case 258723568: // false
            if (span_equals(tokenPtr, length, "false", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_FalseKeywordToken;
                break;
            }
            break;
        case 2090557760: // null
            if (span_equals(tokenPtr, length, "null", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_NullKeywordToken;
                break;
            }
            break;
        case 2090090846U: // "auto"
            if (span_equals(tokenPtr, length, "auto", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_AutoKeywordToken;
            }
            break;
        case 2090147939U: // "char"
            if (span_equals(tokenPtr, length, "char", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_CharKeywordToken;
            }
            break;
        case 5863320U: // "do"
            if (span_equals(tokenPtr, length, "do", 2))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_DoKeywordToken;
                flagControlKeyword = true;
            }
            break;
        case 4181547808U: // "double"
            if (span_equals(tokenPtr, length, "double", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_DoubleKeywordToken;
            }
            break;
        case 2090227002U: // "enum"
            if (span_equals(tokenPtr, length, "enum", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_EnumKeywordToken;
            }
            break;
        case 4231324027U: // "extern"
            if (span_equals(tokenPtr, length, "extern", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ExternKeywordToken;
            }
            break;
        case 259121563U: // "float"
            if (span_equals(tokenPtr, length, "float", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_FloatKeywordToken;
            }
            break;
        case 2090299934U: // "goto"
            if (span_equals(tokenPtr, length, "goto", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_GotoKeywordToken;
                flagControlKeyword = true;
            }
            break;
        case 80755812U: // "inline"
            if (span_equals(tokenPtr, length, "inline", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_InlineKeywordToken;
            }
            break;
        case 193495088U: // "int"
            if (span_equals(tokenPtr, length, "int", 3))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_IntKeywordToken;
            }
            break;
        case 2090479413U: // "long"
            if (span_equals(tokenPtr, length, "long", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_LongKeywordToken;
            }
            break;
        case 128876170U: // "register"
            if (span_equals(tokenPtr, length, "register", 8))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_RegisterKeywordToken;
            }
            break;
        case 611498037U: // "restrict"
            if (span_equals(tokenPtr, length, "restrict", 8))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_RestrictKeywordToken;
            }
            break;
        case 274395349U: // "short"
            if (span_equals(tokenPtr, length, "short", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_ShortKeywordToken;
            }
            break;
        case 466005599U: // "signed"
            if (span_equals(tokenPtr, length, "signed", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_SignedKeywordToken;
            }
            break;

        case 466678933U: // "sizeof"
            if (span_equals(tokenPtr, length, "sizeof", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_SizeofKeywordToken;
            }
            break;
        case 478841773U: // "static"
            if (span_equals(tokenPtr, length, "static", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_StaticKeywordToken;
            }
            break;
        case 479453610U: // "struct"
            if (span_equals(tokenPtr, length, "struct", 6))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_StructKeywordToken;
            }
            break;
        case 126298742U: // "typedef"
            if (span_equals(tokenPtr, length, "typedef", 7))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_TypedefKeywordToken;
            }
            break;
        case 276976174U: // "union"
            if (span_equals(tokenPtr, length, "union", 5))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_UnionKeywordToken;
            }
            break;
        case 2637650274U: // "unsigned"
            if (span_equals(tokenPtr, length, "unsigned", 8))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_UnsignedKeywordToken;
            }
            break;
        case 2090838615U: // "void"
            if (span_equals(tokenPtr, length, "void", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_VoidKeywordToken;
            }
            break;
        case 3314915109U: // "volatile"
            if (span_equals(tokenPtr, length, "volatile", 8))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_VolatileKeywordToken;
            }
            break;
        case 2090120081U: // "bool"
            if (span_equals(tokenPtr, length, "bool", 4))
            {
                styleId = TokenColorKind_Keyword;
                syntaxKind = SyntaxKind_BoolKeywordToken;
            }
            break;
        default:
            break;
    }

    // Write the chosen styleId across the entire token in style_buffer
    if (length > 0)
    {
        if (flagControlKeyword)
        {
            styleId = TokenColorKind_KeywordControl;
        }
        memset(&editor.style_buffer[tokenStartPos], styleId, length);
    }

    // Write the updated position back to the caller
    *position = pos;
    
    return (SyntaxToken){ .syntaxKind = syntaxKind, .length = length, .positionIndex = tokenStartPos };
}
/*
static const uint8_t isIdentifierStart[256] = {
    // 0x00 - 0x1F (Control characters)
    0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    // 0x20 - 0x2F (Space, !"#$%&'()*+,-./) -> '$' is 0x24
    0,0,0,0,1,0,0,0, 0,0,0,0,0,0,0,0,
    // 0x30 - 0x3F ('0'-'9' are 0x30-0x39 -> 0 so numbers don't trigger identifiers)
    0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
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

static const SyntaxKind s_singleCharTokenKinds[256] = {
    ['('] = OpenParenthesisToken,
    [')'] = CloseParenthesisToken,
    ['{'] = OpenBraceToken,
    ['}'] = CloseBraceToken,
    ['['] = OpenSquareToken,
    [']'] = CloseSquareToken,
    ['='] = EqualsToken,
    [','] = CommaToken,
    [';'] = SemicolonToken,
    ['<'] = OpenAngleToken,
    ['>'] = CloseAngleToken,
    ['&'] = AmpersandToken,
    ['.'] = PeriodToken,
    ['|'] = PipeToken,
    [':'] = ColonToken,
    ['+'] = PlusToken,
    ['-'] = MinusToken,
    ['*'] = StarToken,
    ['^'] = CaretToken,
    ['%'] = PercentToken,
    ['$'] = DollarSignToken,
    ['#'] = PoundToken,
    ['@'] = AtToken,
    ['!'] = BangToken,
};
*/

size_t _pos;

SyntaxToken Lex_SingleLineComment(void)
{
    int originalPos = _pos;
    _pos++; // infinite loop otherwise?
    while (_pos < editor.text_buffer_count)
    {
        char c = editor.text_buffer[_pos];
        if (c == '\r' || c == '\n')
        {
            break;
        }
        _pos++;
    }
    
    memset(&editor.style_buffer[originalPos], TokenColorKind_Comment, _pos - originalPos);
    return (SyntaxToken){ .syntaxKind = SyntaxKind_SingleLineCommentToken };
}

/// 'Lex_MultiLineComment' is completely Google AI generated at the moment.
SyntaxToken Lex_MultiLineComment(void)
{
    int originalPos = _pos;
    _pos += 2; // Skip opening "/*" (assuming _pos is currently at '/')

    while (_pos + 1 < editor.text_buffer_count)
    {
        if (editor.text_buffer[_pos] == '*' && editor.text_buffer[_pos + 1] == '/')
        {
            _pos += 2; // Consume closing "*/"
            memset(&editor.style_buffer[originalPos], TokenColorKind_Comment, _pos - originalPos);
            return (SyntaxToken){ .syntaxKind = SyntaxKind_MultiLineCommentToken };
        }
        _pos++;
    }

    // Unterminated comment: color through the very end of the file
    _pos = editor.text_buffer_count;
    memset(&editor.style_buffer[originalPos], TokenColorKind_Comment, _pos - originalPos);
    return (SyntaxToken){ .syntaxKind = SyntaxKind_MultiLineCommentToken };
}

/// completely Google AI generated at the moment
SyntaxToken Lex_String(char terminator)
{
    int originalPos = _pos;
    _pos++; // Skip opening quote (' or ")

    while (_pos < editor.text_buffer_count)
    {
        char c = editor.text_buffer[_pos];

        if (c == '\\')
        {
            // Skip backslash and the escaped character (e.g. \" or \\)
            _pos += 2;
            continue;
        }

        if (c == terminator)
        {
            _pos++; // Consume closing quote
            break;
        }

        if (c == '\r' || c == '\n')
        {
            // Unterminated single-line string: stop before newline
            break;
        }

        _pos++;
    }

    // Clamp _pos in case a trailing '\' at EOF pushed _pos past text_buffer_count
    if (_pos > editor.text_buffer_count)
    {
        _pos = editor.text_buffer_count;
    }

    memset(&editor.style_buffer[originalPos], TokenColorKind_String, _pos - originalPos);
    return (SyntaxToken){ .syntaxKind = SyntaxKind_StringToken };
}

SyntaxToken Lex(void)
{
    while (_pos < editor.text_buffer_count)
    {
        char c = editor.text_buffer[_pos];

        switch (c)
        {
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
                if (_pos + 1 < editor.text_buffer_count)
                {
                    byte next = editor.text_buffer[_pos + 1];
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
                if (_pos + 1 < editor.text_buffer_count && editor.text_buffer[_pos + 1] == '>')
                {
                    _pos+=2;
                    return (SyntaxToken){.syntaxKind=SyntaxKind_ArrowToken};
                }
                else
                {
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

void Parse(void)
{
    /*
    // TODO: Lexical scope might need to be set to null after the parse idk. It's gonna hold the global definitions.

    _globalNode = new GlobalNode(0, 0);
    OpenScope(_globalNode, 0);
    _lexicalScope = new();

    _syntaxHighlightByteList = new byte[_doc.Count];

    _doc.HasBeenParsedAtLeastOnce = true;

    while (_pos < _doc.Count)
    {
        SyntaxToken token;
        if (_peekTokenExists)
        {
            token = ConsumePeekToken();
        }
        else
        {
            token = NextToken();
        }
        switch (token.SyntaxKind)
        {
            case SyntaxKind.EndOfFileToken:
                goto exitOuterWhileLoop;
            case SyntaxKind.FunctionKeywordToken:
                ParseFunctionDefinitionNode(default, false);
                break;
            case SyntaxKind.ClassKeywordToken:
                ParseClassDefinitionNode();
                break;
            case SyntaxKind.ConstructorKeywordToken:
                ParseConstructorDefinitionNode(token);
                break;
            case SyntaxKind.ImportKeywordToken:
                ParseImportNode();
                break;
            case SyntaxKind.IdentifierToken:
                if (_currentScope.Type == BodyKind.ClassBody &&
                    PeekToken().SyntaxKind == SyntaxKind.OpenParenthesisToken)
                {
                    ParseFunctionDefinitionNode(token, true);
                }
                else
                {
                    ParseAssumedReference(token);
                }
                // TODO: 'this' keyword.
                break;
            case SyntaxKind.StringToken:
                if (_seenLineEnd_flagForStringsAndComments)
                {
                }
                break;
            case SyntaxKind.CloseBraceToken:
                var distanceFromPreviousNode = (_pos - 1/*tokenLength*//*) - _posOfPreviousNode;
                if (_currentScope.AttemptEndScope(distanceFromPreviousNode, token.SyntaxKind) && _currentScope.ParentScopeProvider is not null)
                {
                    _posOfPreviousNode = (_pos - 1/*tokenLength*//*);
                    CloseScope();
                }
                break;
            case SyntaxKind.IfKeywordToken:
                ParseIfStatement();
                break;
            case SyntaxKind.ElseKeywordToken:
                // TODO: Don't just eat these without connecting the entire flow of the if/elseif/else
                if (PeekToken().SyntaxKind == SyntaxKind.IfKeywordToken)
                {
                    // 'else if'
                    ConsumePeekToken();
                    ParseIfStatement();
                    break;
                }
                // 'else' hit this
                ParseElseStatement();
                break;
            case SyntaxKind.ForKeywordToken:
                ParseForStatement();
                break;
            case SyntaxKind.OpenBraceToken:
                ParseBlockNode(token);
                break;
            case SyntaxKind.LetKeywordToken:
            case SyntaxKind.ConstKeywordToken:
            case SyntaxKind.VarKeywordToken:
                ParseVariableDeclaration(token);
                break;
            case SyntaxKind.ThisKeywordToken:
                ParseThisKeyword(token);
                break;
            case SyntaxKind.WhitespaceToken:
                break;
        }
        _previousPreviousTokenSyntaxKind = _previousTokenSyntaxKind;
        _previousTokenSyntaxKind = token.SyntaxKind;
    }

    exitOuterWhileLoop:
    Program._activeParser = null;
    return new JavaScriptCompilationUnit(_functionDefinitionStartPositionList, _globalNode, _lexicalScope);
    */
}

void parse(void)
{
    _pos = 0;

    editor.style_buffer_count = 0;
    ensure_capacity_uint8_t_buffer(
        0,
        editor.text_buffer_count,
        &editor.style_buffer_count,
        &editor.style_buffer_capacity,
        &editor.style_buffer
    );

    // Zero out the entire style buffer so non-keywords default to 0 (not garbage!)
    if (editor.text_buffer_count > 0) {
        memset(editor.style_buffer, 0, editor.text_buffer_count);
    }
    editor.style_buffer_count = editor.text_buffer_count;

    SyntaxToken previousToken = (SyntaxToken){0};

    SyntaxToken token = (SyntaxToken){0};
    while (token.syntaxKind != SyntaxKind_EndOfFileToken)
    {
        while (true)
        {
            token = Lex();
            if (token.syntaxKind == SyntaxKind_WhitespaceToken || token.syntaxKind == SyntaxKind_SingleLineCommentToken || token.syntaxKind == SyntaxKind_MultiLineCommentToken)
            {
                continue;
            }
            else
            {
                break;
            }
        }

        switch (token.syntaxKind)
        {
            case SyntaxKind_OpenParenthesisToken:
                if (previousToken.syntaxKind == SyntaxKind_IdentifierToken)
                {
                    memset(&editor.style_buffer[previousToken.positionIndex], TokenColorKind_Function, previousToken.length);
                }
                break;
            case SyntaxKind_ColonToken:
                if (previousToken.syntaxKind == SyntaxKind_IdentifierToken)
                {
                    memset(&editor.style_buffer[previousToken.positionIndex], TokenColorKind_Member, previousToken.length);
                }
                break;
            case SyntaxKind_IdentifierToken:
                if (previousToken.syntaxKind == SyntaxKind_IdentifierToken)
                {
                    memset(&editor.style_buffer[previousToken.positionIndex], TokenColorKind_Type, previousToken.length);
                }
                else if (previousToken.syntaxKind == SyntaxKind_PeriodToken || previousToken.syntaxKind == SyntaxKind_ArrowToken)
                {
                    memset(&editor.style_buffer[token.positionIndex], TokenColorKind_Member, token.length);
                }
                break;
            default:
                break;
        }
        previousToken = token;
    }
}
