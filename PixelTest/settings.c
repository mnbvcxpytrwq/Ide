#include "settings.h"
#include "string.h"

/*
"editor.semanticTokenColorCustomizations": {
        "[Dark+]": {
        "rules": {
            "macro:c": {
            "foreground": "#4f7d38"
            }
        }
        }
    },
    "editor.tokenColorCustomizations": {
        "[Dark+]": {
            "comments": "#a398a8",
            "keywords": "#4f7d38",
            "numbers": "#9779a5",
            "strings": "#b66161",
            "types": "#8b94fb",
            "variables": "#bebe89",
            "functions": "#ce9f84",
            "textMateRules": [
                {
                    "scope": "keyword.control",
                    "settings": {
                        "foreground": "#ae77ac"
                    }
                },
                {
                    "scope": "storage.modifier",
                    "settings": {
                        "foreground": "#4f7d38"
                    }
                },
                {
                    "scope": "storage.type",
                    "settings": {
                        "foreground": "#4f7d38"
                    }
                },
                {
                    "scope": "storage.type.built-in.primitive.c",
                    "settings": {
                        "foreground": "#4f7d38"
                    }
                },
                {
                    "scope": "keyword.other.typedef.c",
                    "settings": {
                        "foreground": "#4f7d38"
                    }
                }
            ]
            //"textMateRules": [
            //    {
            //        "name": "give functions a slightly more distinct shade of the default",
            //        "scope": [
            //            "entity.name.function.js",
            //            "meta.function-call.js",
            //            "entity.name.function.js",
            //            "meta.function-call.js",
            //            "support.function",
            //            "entity.name.function.member"
            //        ],
            //        "settings": {
            //            "foreground": "#cece84"
            //        }
            //    }
            //]
        },
*/

// TODO: you don't need a member syntax highlighting if the identifier contrast vs the standardText is high enough!

Settings settings = {0}; // Zero-initializes all fields and pointers to 0/NULL

uint32_t EDI_tokenColors_dark[9] = {
    0x00D4D4D4, // Token 0: standardText
    0x00B66161, // Token 1: string
    0x00A398A8, // Token 2: comment
    0x004F7D38, // Token 3: keyword
    0x00AE77AC, // Token 4: keywordControl
    0x00CE9F84, // Token 5: identifier
    0x004D876B, // Token 6: type
    0x00CE9F84, // Token 7: member
    0x00BEBE89, // Token 8: function
    // 9 is hardcoded throughout the app to force write if you add another you need to start using 10 instead of 9 or etc...
};

uint32_t EDI_tokenColors_light[9] = {
    0x00000000, // Token 0: standardText ('black')
    0x00A31515, // Token 1: string
    0x00008000, // Token 2: comment
    0x000000FF, // Token 3: keyword
    0x00AF00DB, // Token 4: keywordControl
    0x00001080, // Token 5: identifier
    0x00267F99, // Token 6: type
    0x000070C1, // Token 7: member
    0x00CD8900, // Token 8: function
    // 9 is hardcoded throughout the app to force write if you add another you need to start using 10 instead of 9 or etc...
};

/// @brief  In C, placing static on a file-scope variable gives it internal linkage—meaning APP_colors_dark is private to settings.c and invisible to every other .c file in your project.
static const AppColors APP_colors_dark = {
    .standardText                    = 0x00D4D4D4,
    .commentText                     = 0x006A9955,
    .cursor_hasFocus_backgroundColor = 0x00528BFF,
    .gutterBackgroundColor           = 0x001E2D2D, // rgb(30, 45, 45)
    .gutterForegroundColor           = 0x00858585,
    .editorBackgroundColor           = 0x001E1E1E, // rgb(30, 30, 30)
    .selectionColor                  = 0x00264F78
};

static const AppColors APP_colors_light = {
    .standardText                    = 0x00000000, // 'black'
    .commentText                     = 0x00008000,
    .cursor_hasFocus_backgroundColor = 0x0098D6F1,
    .gutterBackgroundColor           = 0x00FFF6DC, // rgb(255, 246, 220)
    .gutterForegroundColor           = 0x00000000, // 'black'
    .editorBackgroundColor           = 0x00FFFFFF, // 'white'
    .selectionColor                  = 0x00ADD6FF
};

void SET_app_isDark(void)
{
    settings.isDark = !settings.isDark;

    const uint32_t *tokenSource = settings.isDark ? EDI_tokenColors_dark : EDI_tokenColors_light;
    memcpy(settings.tokenColors, tokenSource, sizeof(settings.tokenColors));

    settings.appColors = settings.isDark ? APP_colors_dark : APP_colors_light;
}
