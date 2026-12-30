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
    0x008B949E, // Token 0: standardText   (cool slate gray: high contrast vs #1E1E1E, recedes next to code)
    0x00CE9F84, // Token 1: string         (warm peach/tan: clear data literals without competing with logic)
    0x006A8A6A, // Token 2: comment        (muted sage green: low visual noise, matches your APP comment feel)
    0x008B94FB, // Token 3: keyword        (periwinkle blue: non-branching storage/modifiers like const, static)
    0x00B66161, // Token 4: keywordControl (muted crimson red: Tier 2 branching/flow like if, for, return)
    0x00B8C4D0, // Token 5: identifier     (soft cool silver: calm baseline for standalone/root variables)
    0x004D876B, // Token 6: type           (teal green: distinct structural types without stealing focus)
    0x00E8F1F8, // Token 7: member         (crisp ice white: steps up in contrast for .bar.baz chains)
    0x00BEBE89, // Token 8: function       (warm gold: Tier 1 highest visual priority for any invocation)
    // 9 is hardcoded throughout the app to force write if you add another you need to start using 10 instead of 9 or etc...
};

//// light-light
//uint32_t EDI_tokenColors_light[9] = {
//    0x00656D76, // Token 0: standardText   (cool medium slate: legible vs #F6F8FA, recedes next to code)
//    0x00954E2A, // Token 1: string         (warm russet/terracotta: rich data literals without overpowering logic)
//    0x004F7D38, // Token 2: comment        (your muted forest green: calm, readable annotations)
//    0x003B4CCA, // Token 3: keyword        (deep cobalt blue: non-branching storage/modifiers like const, static)
//    0x00A62929, // Token 4: keywordControl (deep crimson red: Tier 2 branching/flow like if, for, return)
//    0x00323B46, // Token 5: identifier     (medium-dark slate: calm baseline for standalone/root variables)
//    0x00246347, // Token 6: type           (deep teal green: distinct structural types without stealing focus)
//    0x000D1117, // Token 7: member         (deep ink black-blue: steps up in contrast for .bar.baz chains)
//    0x007A5901, // Token 8: function       (rich ochre-gold: Tier 1 highest visual priority for any invocation)
//};

// light-gray
uint32_t EDI_tokenColors_light[9] = {
    0x00575E66, // Token 0: standardText   (slightly darker slate to preserve ~5:1 contrast on #E4E7EB)
    0x008A4420, // Token 1: string         (deepened russet/terracotta)
    0x0041692D, // Token 2: comment        (slightly darker forest green)
    0x002F40B8, // Token 3: keyword        (deep cobalt blue)
    0x00992222, // Token 4: keywordControl (deep crimson red: Tier 2 branching)
    0x002B333D, // Token 5: identifier     (dark slate: calm root identifier)
    0x001D543B, // Token 6: type           (deep teal green)
    0x000A0D12, // Token 7: member         (near-black ink: steps up in contrast for .bar.baz)
    0x006B4D00, // Token 8: function       (deep ochre-gold: Tier 1 priority)
};

/// @brief  In C, placing static on a file-scope variable gives it internal linkage—meaning APP_colors_dark is private to settings.c and invisible to every other .c file in your project.
static const AppColors APP_colors_dark = {
    .standardText                    = 0x008B949E,
    .commentText                     = 0x006A8A6A,
    .cursor_hasFocus_backgroundColor = 0x00528BFF,
    .gutterBackgroundColor           = 0x001E2D2D, // rgb(30, 45, 45)
    .gutterForegroundColor           = 0x00858585,
    .editorBackgroundColor           = 0x001E1E1E, // rgb(30, 30, 30)
    .selectionColor                  = 0x00264F78
};

//// light-light
//static const AppColors APP_colors_light = {
//    .standardText                    = 0x00656D76,
//    .commentText                     = 0x004F7D38,
//    .cursor_hasFocus_backgroundColor = 0x000969DA,
//    .gutterBackgroundColor           = 0x00EBEEF2, // subtle cool light gray gutter
//    .gutterForegroundColor           = 0x008C959F,
//    .editorBackgroundColor           = 0x00F6F8FA, // soft off-white (low eye strain)
//    .selectionColor                  = 0x00ADD6FF
//};

// light-gray
static const AppColors APP_colors_light = {
    .standardText                    = 0x00575E66,
    .commentText                     = 0x0041692D,
    .cursor_hasFocus_backgroundColor = 0x000969DA,
    .gutterBackgroundColor           = 0x00D8DCE2, // slightly darker than editor canvas
    .gutterForegroundColor           = 0x006E7681,
    .editorBackgroundColor           = 0x00E4E7EB, // soft cool gray (low glare)
    .selectionColor                  = 0x009ECBFF  // slightly deeper blue so selection stays visible on gray
};

void SET_app_isDark(void)
{
    settings.isDark = !settings.isDark;
    settings.isDark = false;

    const uint32_t *tokenSource = settings.isDark ? EDI_tokenColors_dark : EDI_tokenColors_light;
    memcpy(settings.tokenColors, tokenSource, sizeof(settings.tokenColors));

    settings.appColors = settings.isDark ? APP_colors_dark : APP_colors_light;
}
