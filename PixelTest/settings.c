#include "settings.h"
#include "string.h"

Settings settings = {0}; // Zero-initializes all fields and pointers to 0/NULL

uint32_t EDI_tokenColors_dark[9] = {
    0x00D4D4D4, // Token 0: standardText
    0x00CE9178, // Token 1: string
    0x006A9955, // Token 2: comment
    0x00569CD6, // Token 3: keyword
    0x00C586C0, // Token 4: keywordControl
    0x009CDCFE, // Token 5: identifier
    0x004EC9B0, // Token 6: type
    0x004FC1FF, // Token 7: member
    0x00CECE84, // Token 8: function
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
};

static const AppColors APP_colors_light = {
    .standardText                    = 0x00000000, // 'black'
    .commentText                     = 0x00008000,
    .cursor_hasFocus_backgroundColor = 0x0098D6F1,
    .gutterBackgroundColor           = 0x00FFF6DC, // rgb(255, 246, 220)
    .gutterForegroundColor           = 0x00000000, // 'black'
    .editorBackgroundColor           = 0x00FFFFFF, // 'white'
};

void SET_app_isDark(void)
{
    settings.isDark = !settings.isDark;

    const uint32_t *tokenSource = settings.isDark ? EDI_tokenColors_dark : EDI_tokenColors_light;
    memcpy(settings.tokenColors, tokenSource, sizeof(settings.tokenColors));

    /// Google AI: (Tip: You can also simplify your SET_app_isDark function by copying the whole AppColors struct in one line: settings.appColors = settings.isDark ? APP_colors_dark : APP_colors_light; instead of copying each field manually.)
    const AppColors *appColorsSource = settings.isDark ? &APP_colors_dark : &APP_colors_light;
    settings.appColors.commentText = appColorsSource->commentText;
    settings.appColors.cursor_hasFocus_backgroundColor = appColorsSource->cursor_hasFocus_backgroundColor;
    settings.appColors.editorBackgroundColor = appColorsSource->editorBackgroundColor;
    settings.appColors.gutterBackgroundColor = appColorsSource->gutterBackgroundColor;
    settings.appColors.gutterForegroundColor = appColorsSource->gutterForegroundColor;
    settings.appColors.standardText = appColorsSource->standardText;
}
