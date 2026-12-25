#pragma once

#include <stdint.h>
#include <stdbool.h> // Required for bool, true, false

typedef struct AppColors {
    uint32_t standardText;
    uint32_t commentText;
    uint32_t cursor_hasFocus_backgroundColor;
    uint32_t gutterBackgroundColor;
    uint32_t gutterForegroundColor;
    uint32_t editorBackgroundColor;
    // uint32_t editorForegroundColor;
    uint32_t selectionColor;
} AppColors;

typedef struct Settings {
    bool isDark;
    /// @brief You don't have to cache a local copy if you keep this as a value than a pointer since the address will be fixed.
    uint32_t tokenColors[9];
    AppColors appColors;
} Settings;

/// @brief initialized to 0, somewhere in the app you need to invoke the first 'SET_app_isDark' to have color
extern Settings settings;

void SET_app_isDark(void);

/*
/**
 * This value ought to be an int (no decimal places) due to its high frequency usage in drawing UI,
 * and visually this having decimal places being of little to no value to the user when you could just ceil whatever height measurement you get.
 * 
 * TODO: (speculation) I've never liked saying "line height" I believe that deals with the vertical alignment of text within some container is "line height" a good wording.
 * *//*
export let app_lineHeight = 0;

export let app_lineHeightWithPx = '';

const EDI_tokenColors_dark = Object.freeze([
    '#d4d4d4', // Token 0: standardText
    '#CE9178', // Token 1: string
    '#6A9955', // Token 2: comment
    '#569CD6', // Token 3: keyword
    '#C586C0', // Token 4: keywordControl
    '#9CDCFE', // Token 5: identifier
    '#4EC9B0', // Token 6: type
    '#4FC1FF', // Token 7: member
    '#CECE84', // Token 8: function
    // 9 is hardcoded throughout the app to force write if you add another you need to start using 10 instead of 9 or etc...
]);

// Quick index token to color assignment map
const EDI_tokenColors_light = Object.freeze([
    'black', // Token 0: standardText
    '#A31515', // Token 1: string
    '#008000', // Token 2: comment
    '#0000FF', // Token 3: keyword
    '#AF00DB', // Token 4: keywordControl
    '#001080', // Token 5: identifier
    '#267f99', // Token 6: type
    '#0070C1', // Token 7: member
    '#cd8900', // Token 8: function
    // 9 is hardcoded throughout the app to force write if you add another you need to start using 10 instead of 9 or etc...
]);

// Quick index token to color assignment map
export let tokenColors = EDI_tokenColors_dark;

const APP_colors_dark = {
    standardText: '#d4d4d4',
    commentText: '#6A9955',
    cursor_hasFocus_backgroundColor: '#528bff',
    gutterBackgroundColor: 'rgb(30, 45, 45)',
    gutterForegroundColor: '#858585',
    editorBackgroundColor: 'rgb(30, 30, 30)',
    //editorForegroundColor: 'rgb(212, 212, 212)',
};

const APP_colors_light = Object.freeze({
    standardText: 'black',
    commentText: '#008000',
    cursor_hasFocus_backgroundColor: '#98d6f1',
    gutterBackgroundColor: 'rgb(255, 246, 220)',
    gutterForegroundColor: 'black',
    editorBackgroundColor: 'white',
    //editorForegroundColor: 'black',
});

/** 'APP_colors.gutterBackgroundColor' and 'APP_colors.editorBackgroundColor' must not be transparent. *//*
export let APP_colors = APP_colors_dark;

export function set_colors_to_dark() {
    APP_colors = APP_colors_dark;
    tokenColors = EDI_tokenColors_dark;
    notifyThemeChange();
}

export function set_colors_to_light() {
    APP_colors = APP_colors_light;
    tokenColors = EDI_tokenColors_light;
    notifyThemeChange();
}

let themeChangeCallbacks = [];

export function onThemeChange(callback) {
    themeChangeCallbacks.push(callback);
}

function notifyThemeChange() {
    for (let i = 0; i < themeChangeCallbacks.length; i++) {
        themeChangeCallbacks[i](APP_colors, tokenColors);
    }
}

export function APP_measureLineHeightAndCharacterWidth() {
    const measureElement = document.getElementById('EDI_debug');
    let rect = measureElement.getBoundingClientRect();
    app_lineHeight = Math.ceil(rect.height);
    app_lineHeightWithPx = app_lineHeight + 'px';
}
*/