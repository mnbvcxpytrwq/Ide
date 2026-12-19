import {TrackingUint32MaxHeap} from './editorMaxHeap.js'
import {sendTransaction_MessageKind_custom_edit_InsertLtr, sendTransaction_MessageKind_custom_edit_Remove, sendTransaction_MessageKind_textDocument_definition, sendTransaction_MessageKind_custom_autocomplete} from './ipcTransactions.js'
import {tooltipExists} from './tooltipGlobal.js'

let ac_isOpen = null;
let ac_show = null;
let ac_hide = null;
let ac_update = null;
export function EDI_registerAutocompleteHooks(isOpenFn, showFn, hideFn, updateFn) {
  ac_isOpen = isOpenFn;
  ac_show = showFn;
  ac_hide = hideFn;
  ac_update = updateFn;
}

let APP_colors = null;
let tokenColors = null;

const CHAR_KIND_TABLE = new Uint8Array(256); // 1 = Whitespace, 2 = Punctuation, 3 = LetterOrDigit
CHAR_KIND_TABLE.fill(2); // Default everything to 2 (Punctuation)
CHAR_KIND_TABLE[9] = 1; // Whitespace: '\t' (9)
CHAR_KIND_TABLE[10] = 1; // Whitespace: '\n' (10)
CHAR_KIND_TABLE[13] = 1; // Whitespace: '\r' (13)
CHAR_KIND_TABLE[32] = 1; // Whitespace: ' ' (32)
for (let i = 48; i <= 57; i++) { CHAR_KIND_TABLE[i] = 3; } // Digits: '0'-'9' (48-57)
for (let i = 65; i <= 90; i++) { CHAR_KIND_TABLE[i] = 3; } // Uppercase: 'A'-'Z' (65-90)
CHAR_KIND_TABLE[95] = 3; // Underscore: '_' (95)
for (let i = 97; i <= 122; i++) { CHAR_KIND_TABLE[i] = 3; } // Lowercase: 'a'-'z' (97-122)

// TODO: Can you create an instance of a module in order to have the internals of said module all be module level scope rather than having to pass through a class field?

let detailRank = 0;
let recentBoundingClientRect_isNull = true;
let editorHasFocus = false;
let fileStartsWithBom = false;

export let FindAll_options_matchWord = false;
export function Set_FindAll_options_matchWord(value) {
    FindAll_options_matchWord = value;
}

let settings_trueTabs_falseSpaces = true;
let settings_editorDebugShowAdjacentCharacters = false;

let extensionKind = 0;

let mousemove_eventListener_isActive = false;

let lineHeight = 20;

/** The first line of text that you should see shown in the UI given the current scrollTop */
let virtualIndexLine = 0;
let virtualCount = 0;

// And this -1
let ringBuffer_indexZero = 0;

let queueHead = 0;
let queueTail = 0;
let isRenderPending = false;

let cursorBlinkingTrailingEdgeTimeoutId = 0;

let drawn_count_of_digits_longest_line_number = 0;

let detail_smallPosition = 0;
let detail_largePosition = 0;
let detailRank3OriginLine = 0;

/**
 * This is the sum of the (characterWidth * ) in addition to padding
 */
let gutterWidthTotal = 32;

let longestLine_indexLine = 0;
let longestLine_length = 0;
/**
 * The fEDI_contentWidth() is calculated via Math.ceil(someVar * otherVar) so this is faster to check whether content width will change rather than the multiplication and ceil.
 */
let longestLine_length_PreviousValueWhenLastDrewHorizontalScrollbar = 0;

let contentWidth = 0;

let indent_SMALL_lineAndColumnIndices_indexLine = 0;
let indent_startingIndex = 0;

let indent_smallSelectionOffset = 0;
let indent_largeSelectionOffset = 0;

let recentBoundingClientRect_left = 0;
let recentBoundingClientRect_top = 0;

// I'm not sure how large I want this, what matters is that I just have a size of anything for the time being, then can change this constant later.
// 32 /*CONST_cursor_GAP_BUFFER_CAPACITY*/

/**
 * When this is cleared the information is not removed, only 'gapBufferCount' is set to 0.
 */
const cursor_textInsertionBuffer = new Uint8Array(32 /*CONST_cursor_GAP_BUFFER_CAPACITY*/);

/**
 * I'm gonna store this in the int32 array so that the editor scroll render function can access it from the already existing local reference of INTS.
 */
let cursor_editKind = 0;

let cursor_enterKeyEventKind = 0;

let cursor_indexLine = 0;
let cursor_indexColumn = 0;

/**
 * When moving cursor vertically, if the current column index cannot be matched due to the upcoming line being too short,
 * then this will allow a later vertical movement to a line that is long enough to match the original column rather than the minimized one.
 */
let cursor_STORED_visualWidth = 0;

let cursor_selectionAnchor = 0;
let cursor_selectionEnd = 0;

let cursor_selectionIndexAnchorLine = 0;
let cursor_selectionIndexAnchorColumn = 0;

let cursor_selectionIndexEndLine = 0;
let cursor_selectionIndexEndColumn = 0;

/**
 * Not every edit makes use of an editLength. Because some edits are more computationally expensive than others.
 * These computationally expensive edits only know the editLength at time of finalization.
 * This only ever should be the count of characters inserted or 0 if not applicable for the EditKind.
 */
let cursor_editLength_characters = 0;
// TODO: move 'export const fEDI_cursor_editLength_bytes = 104;' closer numerically and text position
let cursor_editPosition = 0;
let cursor_editIndexLine = 0;
let cursor_editIndexColumn = 0;
//TODO: move 'export const fEDI_cursor_edit_eventCount_occurred = 63;' closer (numerically and text position)
let cursor_edit_eventCount_drawn = 0;
/**
 * I'm changing the code in relation to this and some other variables but,
 * I'm more concerned with 'fEDI_cursor_edit_eventCount_occurred' and 'fEDI_cursor_edit_eventCount_drawn'
 * on the first go-around.
 * 
 * Specifically the idea that every edit's render function checks fEDI_cursor_edit_eventCount_drawn < fEDI_cursor_edit_eventCount_occurred
 * although this isn't even correct. It depends on the edit still.
 * 
 * Okay if you have a more optimized render function you set drawn to occurred.
 * If you have an unoptimized render function that is just a while loop you increment.
 */
let cursor_edit_eventCount_drawingStateContinuationValue = 0;
let cursor_END_editIndexLine = 0;
let cursor_END_editIndexColumn = 0;
let cursor_textInsertionBufferCount = 0;

/**
 * TODO: probably is sensible to use this for the enter key too but I'm firstly adding it for the sake of backspace so
 * I don't have to waste time looping over the removed text to find the line end positions that are being removed.
 * (I could do some kind of other tracking but I chose not to for no particular reason, well I think I chose this one out of laziness and that the other solutions long term like a
 *  list at the editor level 1 of them that is shared among all cursors is probably better or something.)
 * 
 * ========
 * 
 * TODO: Cursor should store this as -1 to signify false,
 * and then it is a number 0 to ... the offset in the pending line end position list
 * and then you have another number too separately that says the length of line endings that this cursor contributed to modifying.
 */
let cursor_editLineFeedCount = 0;

/**
 * This purposefully avoids the wording "edit length" in order to avoid accident / confusing / hard to read code
 * but in simplest terms this variable is the resulting 'editLength' that existed after a delete or backspace removed a line end.
 * 
 * This way you can always just check whether the "sub length" which is relative to the edit_flagLineChanged has removed all the
 * text that other line that you landed on without having yet finalized.
 */
let cursor_edit_flagLineChanged = 0;

let cursor_edit_eventCount_occurred = 0;

let cursor_selectionIndexAnchorColumnVISUAL = 0;
let cursor_selectionIndexEndColumnVISUAL = 0;

let cursor_cached_indentation_string_visualWidth = 0;

let cursor_editLengthVisual = 0;

let cursor_editLength_bytes = 0;

let cursor_cursorTranslateXValue = 0;

/**
 * Depending on 'cursor_enterKeyEventKind' this may either start OR end with '\n'.
 * 
 * Upon an enter keystroke this is inserted onto the newly added line.
 * 
 * The value is stored here to avoid high overhead from indentation matching when holding down the Enter key.
 * 
 * TODO: ^ that being said, you preferably wouldn't store this string allocation long term. If a more "localized" caching can be implemented, that would be preferable. (or the timing upon which this is set to null)
 * 
 * TODO: Don't null this just change the count to 0 and use a separate bool to indicate "nullness". UNLESS if clearing cache and this is for some reason MASSIVE idk maybe > 256 then maybe clear it idk
 * 
 * TODO: clear these when setting text, if not already? My code isn't working so I can't give a better TODO than this
 * 
 * @type {ByteList | null}
 */
let cursor_enterKey_newLinePlusIndentation_byteList = null;

/**
 * (TODO: This doesn't contain the linefeed at all right? I removed the assumedly copy and pasted comment that said it contained a linefeed)
 * 
 * The UI needs this with the tabs changed to spaces equal to the respective tab's tabWidth
 * i.e.: it isn't the same as the bytes.
 */
let cursor_cached_indentation_string = null;

/** When reading the clipboard use 'await read_clipboard();' and then read the result from this variable. */
let clipboard_may_have_changed = true;
let cursor_paste_clipboardContent_string = null;
let cursor_paste_clipboardContent_bytes = null;
/**
 * editPosition + this[i]
 */
let cursor_paste_clipboardContent_totalLineEndCount = 0;
/**
 * editPosition + this[i]
 * EOF style
 */
let cursor_paste_clipboardContent_arrayLinePositions_OFFSETS = null;
/**
 * EOF style
 * TODO: !!!! The first index of this has to be visual lengthed relative to the column index that you insert at as it cannot be known ahead of time, after the first tab or upon hitting a tab stop.
 */
let cursor_paste_clipboardContent_arrayLineVisualLengths = null;

let duplication_may_have_changed = true;
let cursor_duplication_bytes = null;
/**
 * editPosition + this[i]
 */
let cursor_duplication_totalLineEndCount = 0;
/**
 * editPosition + this[i]
 * EOF style
 */
let cursor_duplication_arrayLinePositions_OFFSETS = null;
/**
 * EOF style
 */
let cursor_duplication_arrayLineVisualLengths = null;
/** EOF style */
let cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = null;

// just floor these on init / resize and set the style so if they want resize they have to explicit and it is non decimal?
let lastReadNumber_offsetHeight = 0;
let lastReadNumber_offsetWidth = 0;

let lastReadNumber_scroll_viewport_clientHeight = 0;
let lastReadNumber_scroll_viewport_clientWidth = 0;

let mouseOver_event_clientY = 0;
let mouseOver_event_clientX = 0;

let onResize_timer = 0;

// ====
/** 'ret_' will overwrite one another do not mix the function invocations without having read the values first */
let ret_getLineAndColumnIndices_indexLine = 0;
/** 'ret_' will overwrite one another do not mix the function invocations without having read the values first */
let ret_getLineBoundaryPositions_start = 0;
/** 'ret_' will overwrite one another do not mix the function invocations without having read the values first */
let ret_getIndexFromX_indexColumn = 0;

/** 'ret_' will overwrite one another do not mix the function invocations without having read the values first */
let ret_getLineAndColumnIndices_indexColumn = 0;
/** 'ret_' will overwrite one another do not mix the function invocations without having read the values first */
let ret_getLineBoundaryPositions_end = 0;
/** 'ret_' will overwrite one another do not mix the function invocations without having read the values first */
let ret_getIndexFromX_visualColumns = 0;
// ====

let cursorVisualColumnIndex = 0;

export let ontab_visualWidth_perCharacter = 0;

let detail_smallColumnVisual = 0;
let detail_largeColumnVisual = 0;

// ====
/** 'editret_' will overwrite one another do not mix the function invocations without having read the values first */
let editret_cursor_duplicate_small = 0;
/** 'editret_' will overwrite one another do not mix the function invocations without having read the values first */
let editret_RemoveSelection_smallPosition = 0;
/** 'editret_' will overwrite one another do not mix the function invocations without having read the values first */
let editret_indentLess_startingLinePos_end = 0;

/** 'editret_' will overwrite one another do not mix the function invocations without having read the values first */
let editret_cursor_duplicate_length = 0;
/** 'editret_' will overwrite one another do not mix the function invocations without having read the values first */
let editret_RemoveSelection_largePosition = 0;

/** 'editret_' will overwrite one another do not mix the function invocations without having read the values first */
let editret_RemoveSelection_smallLineAndColumnIndices_small_indexLine = 0;

/** 'editret_' will overwrite one another do not mix the function invocations without having read the values first */
let editret_RemoveSelection_smallLineAndColumnIndices_small_indexColumn = 0;
// ====

let priorToLastJump_indexLine = 0;
let priorToLastJump_indexColumn = 0;

const baseElement = document.getElementById('EDITOR_inner_container');

const scroll_viewport = baseElement.children[0];
const virtualization_horizontal = baseElement.children[0].children[0];

const viewport = baseElement.children[1];

const gutter = baseElement.children[1].children[0];
const gutter_canvas = baseElement.children[1].children[0].children[0];
const text = baseElement.children[1].children[1];
const imeInput = baseElement.children[1].children[1].children[0];
const text_canvas = baseElement.children[1].children[1].children[1];
const cursor_canvas = baseElement.children[1].children[1].children[2];

let isComposing = false;

let indent_less_remember_column_indices = null; // array of numbers

let gutter_canvasCtx = null;
let text_canvasCtx = null;
let cursor_canvasCtx = null;

/**
 * TODO: long term 'getEntireLineVisualWidth' should be replaced by a lookup within 'trackingUint32MaxHeap'...
 * ...but currently there are some cases that are inaccurately updating this map.
 * As of writing this comment this is used to draw the horizontal width of the content relative to the longest line.
 */
let trackingUint32MaxHeap = new TrackingUint32MaxHeap();

let findOverlay_searchResultPositionList = null;

let textByteList_count = 0;
let textByteList_capacity = 0;
let textByteList_bytes = new Uint8Array(textByteList_capacity);

/**
 * @type {Span[]}
 * 
 * Each entry needs to have at least 1 "span" with a text value of at least an empty string (i.e.: length must be at least 1).
 */
let mapRingBufferIndex_toFlatOrderedSpans = [];
/**
 * @see {tokenColors}
 * 
 * - mapRingBufferIndex_toMapTokenColorStyleId[ringBufferIndex] => Array that contains every possible syntax highlighting color (and is scoped specifically to that line of text only).
 * - mapRingBufferIndex_toMapTokenColorStyleId[ringBufferIndex][0] => Array that contains every Span on that line of text that has syntax highlighting color of "default text"
 * - mapRingBufferIndex_toMapTokenColorStyleId[ringBufferIndex][1] => Array that contains every Span on that line of text that has syntax highlighting color of "string"
 * 
 * @type {Array<Array<Array<Span>>>}
 * 
 * The scroll logic draws via a nested loop that is essentially:
 * 
 * @example
 * // The tokenColor id is its index
 * for (let tokenColorsIndex = 0; tokenColorsIndex < tokenColors.length; tokenColorsIndex++) {
 *     setTheTextColor(tokenColors[tokenColorsIndex]);
 *     for (let ringBufferIndex = ringBuffer_indexZero - 1;;) {
 *         // ringBufferIndex incrementation logic
 *         let mapTokenColorStyleId_toArrayOfSpansOnThisLineThatShareTheColor = mapRingBufferIndex_toMapTokenColorStyleId[ringBufferIndex];
 *         let spansOnThisLineThatShareThisSameColor = mapTokenColorStyleId_toArrayOfSpansOnThisLineThatShareTheColor[tokenColorsIndex];
 *         for (let spanIndex = 0; spanIndex < spansOnThisLineThatShareThisSameColor.length; spanIndex++) {
 *             let span = spansOnThisLineThatShareThisSameColor[spanIndex];
 *             drawTheText(span);
 *         }
 *     }
 * }
 */
let mapRingBufferIndex_toMapTokenColorStyleId = [];//ringBuffer[slot][styleId];

/**
 * @type {string[]}
 */
let mapRingBufferIndex_toLineNumberString = [];

/**
 * TODO: This used to be const so make sure you check all the references that they weren't relying on that for either behavior or optimization.
 * TODO: Prior to this changing you need to finalize the edits
 */
let on_tab_bytes = new Uint8Array(1);
on_tab_bytes[0] = 9 /*CONST_ASCII_TAB*/;
ontab_visualWidth_perCharacter = 4;

let PENDING_lineEndPositionList_PENDING_count = 0;
let PENDING_lineEndPositionList_PENDING_capacity = 0;
/**
 * When a cursor removes a line end the position of the line end is stored in this list until the edit is finalized.
 */
let PENDING_lineEndPositionList_PENDING_data = new Uint32Array(128);

let lineEndPositionList_count = 0;
let lineEndPositionList_capacity = 0;
/** Be wary to the possibility of pending edits causing this to not be up to date. */
let lineEndPositionList_data = new Uint32Array(lineEndPositionList_capacity);

export let textSourceIdentifier = '';
let FORMATTED_textSourceIdentifier = '';

let lineEndString = null;

// Pre-allocate a typed array to prevent memory allocation during runtime
/**
 * TODO: If you queue more than 32 renderKinds in a single frame you're gonna lose information. (remedy this?) see 'f.BUFFER_SIZE = 32'
 */
const renderKindBuffer = new Uint8Array(32 /*BUFFER_SIZE*/);

let styleBuffer_count = 0;
let styleBuffer_capacity = 0;
let styleBuffer = new Uint8Array(0);
export function set_styleBuffer(view) {
    styleBuffer = view;
    styleBuffer_count = view.length;
    styleBuffer_capacity = view.length;
}

/** decimal */
let lastReadNumber_scrollLeft = 0;

/** decimal */
let lastReadNumber_scrollTop = 0;

export let EDI_characterWidth = 8;

let findOverlay_isShown = false;
let findOverlay_total = 0;
let findOverlay_activeIndex = 0;
// Reusable buffer to store match start byte offsets without reallocating
let findOverlay_matchOffsets = new Uint32Array(1024);
let findOverlay_matchCount = 0;
let findOverlay_currentQueryByteLength = 0;

/**
 * TODO: Make "chunkSize" the amount of characters that can fit from viewport_0_pixel to viewport_whateverTheTotalPixelWidthOrWhatever_pixel but in character units of the monospace form...
 * ...just make sure you add a minimum so a small width screen doesn't thrash tokens...
 * ...actually... can you put a minimum cause then single character identifiers are gonna break...
 * ...but you probably have a minimumDueToScreenWidth and that has a minimum of its own and you can still separately have 1 character identifiers.
 */
const charBuffer = new Uint16Array(2048 /*chunkSize*/);

/**
 * When reclaiming spans (returning them to the pool) one should have `[spanPoolCount++]` in the code that does such reclaiming
 * as to easily permit find all "[spanPoolCount++]"
 * 
 * @type {Span[]}
 * 
 * i.e.:
 * @example
 * const currentLineSpans_colorMap = mapRingBufferIndex_toMapTokenColorStyleId[current_ringBufferIndex];
 * for (let colorsMapIndex = 0; colorsMapIndex < 9; colorsMapIndex++) {
 *     const bucket = currentLineSpans_colorMap[colorsMapIndex];
 *     const bucketLen = bucket.length;
 *     for (let b = 0; b < bucketLen; b++) {
 *         const span = bucket[b];
 *         span.text = '';
 *         spanPool[spanPoolCount++] = span;
 *     }
 *     bucket.length = 0;
 * }
 */
const spanPool = [];
let spanPoolCount = 0;

class Span {
  constructor(text, xCoord, color) {
    this.text = text;
    this.xCoord = xCoord;
    this.color = color;
  }
}

/**
 * Google AI: "I want to make a Custom TextDecoder" (oops, I broke everything I shoulda ran it first lol hold on)
 */
class CustomDecoder {
    constructor() {
    }

    /**
     * Decodes an entire line's tokens, processes tabs, and populates lineSpans in a single method invocation.
     * 
     * @param {number} start - new_lineStart
     * @param {number} lineEnd - new_lineEnd
     * @param {Array} lineSpans - Cache array for this line's spans
     * @param {Array} tokenColors - tokenColors array/map
     * @param {object} tokenResult - Persistent state holder (for .bytes and .styles references)
     * @returns {number} The updated spanIndex count for the line
     */
    decodeLineTokens(start, lineEnd, lineSpans, tokenColors, bytesParam, stylesParam, stylesParam_COUNT) {

        /** @type {number} spanIndex - The span index to write to */
        let spanIndex = 0;

        const sharedBytes = bytesParam;
        const styles = stylesParam;
        const local_styles_count = stylesParam_COUNT;
        const local_charBuffer = charBuffer;

        let i = start;
        let col = 0; // Completely local counter now, no object tracking property needed!

        while (i < lineEnd) {
            let bufIdx = 0;

            // TODO: This version is not bounds safe. Because it doesn't have a guarantee that the edit was finalized and thus that the styleBuffer was resized if too small...
            // ...but it doesn't matter because this is only used for edits, versus the far hotter path of scrolling.
            const initialStyleId = i < local_styles_count ? styles[i] : 0;

            // Inner token consumption loop: stops on style change OR when charBuffer reaches 2044
            // (2044 leaves 4 slots of headroom for a 4-space tab or 2-unit surrogate pair without inner bounds checks)
            while (i < lineEnd && bufIdx < 2044) {
                if ((i < local_styles_count ? styles[i] : 0) !== initialStyleId) {
                    break; // Hit a token boundary, drop out to push this span
                }

                let codePoint = sharedBytes[i++];

                // FAST PATH: Horizontal tab (ASCII 9)
                if (codePoint === 0x09) {
                    const spacesNeeded = 4 - (col & 3);
                    col += spacesNeeded;

                    for (let s = 0; s < spacesNeeded; s++) {
                        local_charBuffer[bufIdx++] = 32;
                    }
                    continue;
                }

                // Multi-byte UTF-8 parsing
                if ((codePoint & 0x80) !== 0) {
                    if ((codePoint & 0xE0) === 0xC0) {
                        if (i < lineEnd) {
                            codePoint = ((codePoint & 0x1F) << 6) | (sharedBytes[i++] & 0x3F);
                        }
                    }
                    else if ((codePoint & 0xF0) === 0xE0) {
                        if (i + 1 < lineEnd) {
                            codePoint = ((codePoint & 0x0F) << 12) |
                                ((sharedBytes[i++] & 0x3F) << 6) |
                                (sharedBytes[i++] & 0x3F);
                        }
                    }
                    else if ((codePoint & 0xF8) === 0xF0) {
                        if (i + 2 < lineEnd) {
                            codePoint = ((codePoint & 0x07) << 18) |
                                ((sharedBytes[i++] & 0x3F) << 12) |
                                ((sharedBytes[i++] & 0x3F) << 6) |
                                (sharedBytes[i++] & 0x3F);
                        }
                    }
                }

                col++;

                if (codePoint <= 0xFFFF) {
                    local_charBuffer[bufIdx++] = codePoint;
                } else {
                    codePoint -= 0x10000;
                    local_charBuffer[bufIdx++] = (codePoint >> 10) + 0xD800;
                    local_charBuffer[bufIdx++] = (codePoint & 0x3FF) + 0xDC00;
                }
            }

            // Single flush per span: zero-allocation loop for short tokens, .apply() for large chunks
            let outStr;
            if (bufIdx === 1) {
                outStr = String.fromCharCode(local_charBuffer[0]);
            }
            else if (bufIdx < 64) {
                outStr = '';
                for (let k = 0; k < bufIdx; k++) {
                    outStr += String.fromCharCode(local_charBuffer[k]);
                }
            }
            else {
                outStr = String.fromCharCode.apply(null, local_charBuffer.subarray(0, bufIdx));
            }

            // Write token output directly into your line spans array record
            if (spanIndex < lineSpans.length) {
                const existingSpan = lineSpans[spanIndex++];
                existingSpan.text = outStr;
                existingSpan.color = tokenColors[initialStyleId];
            } else {
                lineSpans.push(new Span(outStr, /*xCoord*/ 0, tokenColors[initialStyleId]));
                spanIndex++;
            }
        }

        lineSpans.length = spanIndex;
    }

    /**
     * Google AI: 'I need this custom decoding logic in another place within my app. But this is specifically just so I can when handling paste events cache each line of text...'
     * 
     * Decodes a slice of UTF-8 bytes into a single string with tabs expanded to tab stops.
     *
     * @param {Uint8Array} bytes - The source byte array
     * @param {number} start - Starting byte index (inclusive)
     * @param {number} end - Ending byte index (exclusive)
     * @param {number} [tabWidth=4] - Number of spaces per tab stop
     * @param {number} [startCol=0] - Starting visual column (useful if pasting mid-line)
     * @returns {string} The decoded, tab-expanded string
     */
    decodeLineWithTabs(bytes, start, end, startCol = 0) {
        const local_charBuffer = charBuffer;

        let i = start;
        let col = startCol;
        let outStr = '';

        while (i < end) {

            let bufIdx = 0;

            // Inner token consumption loop: stops on style change OR when charBuffer reaches 2044
            // (2044 leaves 4 slots of headroom for a 4-space tab or 2-unit surrogate pair without inner bounds checks)
            while (i < end && bufIdx < 2044) {
                let codePoint = bytes[i++];

                // FAST PATH: Horizontal tab (ASCII 9)
                if (codePoint === 0x09) {
                    const spacesNeeded = 4 - (col & 3);
                    col += spacesNeeded;

                    for (let s = 0; s < spacesNeeded; s++) {
                        local_charBuffer[bufIdx++] = 32; // ASCII space
                    }
                    continue;
                }

                // Multi-byte UTF-8 parsing
                if ((codePoint & 0x80) !== 0) {
                    if ((codePoint & 0xE0) === 0xC0) {
                        if (i < end) {
                            codePoint = ((codePoint & 0x1F) << 6) | (bytes[i++] & 0x3F);
                        }
                    } else if ((codePoint & 0xF0) === 0xE0) {
                        if (i + 1 < end) {
                            codePoint = ((codePoint & 0x0F) << 12) |
                                ((bytes[i++] & 0x3F) << 6) |
                                (bytes[i++] & 0x3F);
                        }
                    } else if ((codePoint & 0xF8) === 0xF0) {
                        if (i + 2 < end) {
                            codePoint = ((codePoint & 0x07) << 18) |
                                ((bytes[i++] & 0x3F) << 12) |
                                ((bytes[i++] & 0x3F) << 6) |
                                (bytes[i++] & 0x3F);
                        }
                    }
                }

                col++;

                // Write UTF-16 code units to buffer
                if (codePoint <= 0xFFFF) {
                    local_charBuffer[bufIdx++] = codePoint;
                } else {
                    codePoint -= 0x10000;
                    local_charBuffer[bufIdx++] = (codePoint >> 10) + 0xD800;
                    local_charBuffer[bufIdx++] = (codePoint & 0x3FF) + 0xDC00;
                }
            }

            // Single flush per span: zero-allocation loop for short tokens, .apply() for large chunks
            if (bufIdx === 1) {
                outStr += String.fromCharCode(local_charBuffer[0]);
            }
            else if (bufIdx < 64) {
                let concatenationString = '';
                for (let k = 0; k < bufIdx; k++) {
                    concatenationString += String.fromCharCode(local_charBuffer[k]);
                }
                outStr += concatenationString;
            }
            else {
                outStr += String.fromCharCode.apply(null, local_charBuffer.subarray(0, bufIdx));
            }
        }

        return outStr;
    }

    /**
     * Computes exact UTF-8 byte length of a JS string with zero heap allocations.
     */
    getUtf8ByteLength(str) {
        let bytes = 0;
        for (let i = 0; i < str.length; i++) {
            const code = str.charCodeAt(i);
            if (code <= 0x7F) {
                bytes += 1;
            } else if (code <= 0x7FF) {
                bytes += 2;
            } else if (code >= 0xD800 && code <= 0xDBFF) {
                // Surrogate pair (4 UTF-8 bytes across 2 UTF-16 code units)
                bytes += 4;
                i++;
            } else {
                bytes += 3;
            }
        }
        return bytes;
    }

    /**
     * Writes a non-negative integer as ASCII digits directly into `buf` at `offset`.
     * Returns the new offset after writing.
     */
    writeAsciiUint(buf, offset, value) {
        if (value === 0) {
            buf[offset] = 48; // '0'
            return offset + 1;
        }

        // Find digit count without allocating a string
        let temp = value;
        let digits = 0;
        while (temp > 0) {
            digits++;
            temp = (temp / 10) | 0;
        }

        let writePos = offset + digits - 1;
        temp = value;
        while (temp > 0) {
            buf[writePos--] = 48 + (temp % 10); // '0' + digit
            temp = (temp / 10) | 0;
        }

        return offset + digits;
    }

    /**
     * Encodes a JS string as UTF-8 directly into `buf` at `offset`.
     * Returns the new offset after writing.
     */
    writeUtf8String(buf, offset, str) {
        for (let i = 0; i < str.length; i++) {
            let code = str.charCodeAt(i);

            if (code <= 0x7F) {
                buf[offset++] = code;
            } else if (code <= 0x7FF) {
                buf[offset++] = 0xC0 | (code >> 6);
                buf[offset++] = 0x80 | (code & 0x3F);
            } else if (code >= 0xD800 && code <= 0xDBFF) {
                // Combine surrogate pair into full Unicode code point
                const low = str.charCodeAt(++i);
                code = 0x10000 + (((code & 0x3FF) << 10) | (low & 0x3FF));
                buf[offset++] = 0xF0 | (code >> 18);
                buf[offset++] = 0x80 | ((code >> 12) & 0x3F);
                buf[offset++] = 0x80 | ((code >> 6) & 0x3F);
                buf[offset++] = 0x80 | (code & 0x3F);
            } else {
                buf[offset++] = 0xE0 | (code >> 12);
                buf[offset++] = 0x80 | ((code >> 6) & 0x3F);
                buf[offset++] = 0x80 | (code & 0x3F);
            }
        }
        return offset;
    }
}

export const encoder = new TextEncoder();
const decoder = new TextDecoder();
export const decoder_CUSTOM = new CustomDecoder();

/** If an event needs more data than what is currently here, add an initial value so the hidden class doesn't change suddenly. */
const common_event_data = {
    key: '',
    ctrlKey: false,
    shiftKey: false,
};

//// Find-All for "EDI_debug_optimization" to find all the commented out logic that was related to this.
// let EDI_debug_optimization_has_logged_disassembleFunction = false;
// let EDI_debug_optimization_last_seen_code = -1;
// let EDI_debug_optimization_delay_heavy_logging = 4;
// let EDI_debug_optimization_run_count = 0;

/** invoked from requestAnimationFrame */
export function EDI_init() {
    EDI_state_setText_byteArray(new Uint8Array(16), /*textByteLength*/ 0, /*fileStartsWithBom*/ false, /*textSourceIdentifier*/ null, /*FORMATTED_textSourceIdentifier*/ null, /*extensionKind*/ 0, /*lineEndString*/ '\n', /*lineEndCount*/ 0);
    registerHandlers();
    render_do_Resize();

    draw_cursor_debug();

    document.getElementById('EDITOR_forceRefreshDraw').addEventListener('click', forceRefreshDraw_onclick);
}

function forceRefreshDraw_onclick() {
    if (cursor_editKind != 0 /*EditKind.None*/) {
        finalizeEdit();
    }

    update_verticalVirtualizationBoundary();
    drawGutter_Width(lineEndPositionList_count);

    render_force_fullscreen_redraw();
}

function render_do() {
    isRenderPending = false; // TODO: Set this to false immediately incase of an error so you don't get softlocked?

    while (queueHead !== queueTail) {
        const renderKind = renderKindBuffer[queueHead & 31 /*BUFFER_MASK*/];
        queueHead++;

        switch (renderKind) {
            case 1 /*RenderKind.Scroll*/:
                render_do_Scroll();
                break;
            case 2 /*RenderKind.Resize*/:
                render_do_Resize();
                break;
            case 3 /*RenderKind.InsertLtr*/:
                render_do_InsertLtr();
                break;
            case 4 /*RenderKind.TabKey*/:
                render_do_TabKey();
                break;
            case 5 /*RenderKind.IndentMore*/:
                render_do_IndentMore();
                break;
            case 6 /*RenderKind.IndentLess*/:
                render_do_IndentLess();
                break;
            case 7 /*RenderKind.BackspaceRtl*/:
                render_do_Backspace();
                break;
            case 8 /*RenderKind.DeleteLtr*/:
                render_do_Delete();
                break;
            case 9 /*RenderKind.RemoveSelection*/:
                render_do_RemoveSelection();
                break;
            case 10 /*RenderKind.Enter*/:
                render_do_EnterKey();
                break;
            case 11 /*RenderKind.DuplicateOrPaste*/:
                render_do_DuplicateOrPaste();
                break;
            case 12 /*RenderKind.Clear*/:
                render_do_Clear();
                break;
            case 13 /*RenderKind.SetText*/:
                render_do_SetText();
                break;
            case 15 /*RenderKind.SyntaxHighlighting*/:
                render_do_ResetSyntaxHighlighting();
                break;
            case 16 /*RenderKind.Cursor_flag_scrollIntoViewExplicit*/:
                render_do_cursor_flag_scrollIntoViewExplicit();
                break;
            case 17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/:
                drawCursor(/*NOTscrollCursorIntoView*/ true);
                break;
            case 18 /*RenderKind.Cursor_n*/:
                drawCursor(/*NOTscrollCursorIntoView*/ false);
                break;
        }
    }
}

export function EDI_render_request(renderKind) {
    if (queueHead !== queueTail) {
        const lastIndex = (queueTail - 1) & 31 /*BUFFER_MASK*/;
        if (renderKindBuffer[lastIndex] === renderKind) { // De-duplicate: if it's the same renderKind, skip adding it
            return;
        }
    }

    renderKindBuffer[queueTail & 31 /*BUFFER_MASK*/] = renderKind;
    queueTail++;
    
    if (!isRenderPending) {
        isRenderPending = true;
        requestAnimationFrame(render_do);
    }
}

function state_clear(trackingUint32MaxHeap_initialCapacity) {
    if (trackingUint32MaxHeap_initialCapacity === 0) {
        // 0 will break the capacity of the heap
        trackingUint32MaxHeap_initialCapacity = undefined;
    }

    finalizeEdit();
    cursor_clear();
    recentBoundingClientRect_isNull = true;
    textSourceIdentifier = '';
    FORMATTED_textSourceIdentifier = '';
    extensionKind = 0 /*ExtensionKind.None: 0*/;
    fileStartsWithBom = false;
    lineEndString = null;
    // TODO: Maybe re-use the 'TrackingUint32MaxHeap' rather than making a new one everytime
    trackingUint32MaxHeap = new TrackingUint32MaxHeap(trackingUint32MaxHeap_initialCapacity);
    lineEndPositionList_count = 0;
    textByteList_count = 0;
    longestLine_indexLine = 0;
    longestLine_length = 0;

    // TODO: This placement is slightly odd because the styleBuffer is made asynchronously and whether there could be a race condition that clears the styleBuffer you just received is uncertain (I just have not checked recently maybe I did when I first wrote it, it just looks odd though, need to check this).
    styleBuffer_count = 0;
}

function clear() {
    state_clear();
    EDI_render_request(12 /*RenderKind.Clear*/);
}

/**
 * TODO: assert that the function parameters fit the requirements as described in the respective param documentation.
 * @param {*} paddedUint8Array all line endings replaced by '\n' regardless of the desired line ending when saving the file (or copying text, etc...). 'paddedUint8Array.length' is not necessarily equal to 'textLength'. If you want to avoid reallocating when you type a single character. You can pad the uint8array, a padding of 1 gives a textLength of 'paddedUint8Array.length - 1'.
 * @param {*} lineEndString this is the desired line ending when saving the file (or copying text, etc...)
 */
export function EDI_state_setText_byteArray(paddedUint8Array, textByteLength, fileStartsWithBom, textSourceIdentifier, FORMATTED_textSourceIdentifier, extensionKind, lineEndString, lineEndCount) {
    spanPool_reclaimAllBeforeSetText();
    
    scroll_viewport.scrollTop = 0;
    scroll_viewport.scrollLeft = 0;
    lastReadNumber_scrollTop = 0;
    lastReadNumber_scrollLeft = 0;

    let necessaryCapacity = lineEndCount + 1; // +1 for EOF
    if (lineEndCount === 0) {
        // TODO: Move this inside of 'lineEndPositionList_ensureCapacityForInsertion'?
        necessaryCapacity = 16;
    }

    state_clear(necessaryCapacity);
    fileStartsWithBom = fileStartsWithBom;
    textSourceIdentifier = textSourceIdentifier;
    FORMATTED_textSourceIdentifier = FORMATTED_textSourceIdentifier;
    extensionKind = extensionKind;
    lineEndString = lineEndString;
    if (!lineEndString) {
        lineEndString = '\n';
    }

    textByteList_bytes = paddedUint8Array;
    textByteList_capacity = paddedUint8Array.length;
    const local_textByteList_bytes = textByteList_bytes;
    textByteList_count = textByteLength;
    const local_textByteList_count = textByteList_count;

    lineEndPositionList_ensureCapacityForInsertion(0, necessaryCapacity);
    const local_lineEndPositionList_data = lineEndPositionList_data;

    const local_trackingUint32MaxHeap = trackingUint32MaxHeap;
    const local_trackingUint32MaxHeap_heap = local_trackingUint32MaxHeap.heap;
    const local_trackingUint32MaxHeap_lineIndexToHeapIndex = local_trackingUint32MaxHeap.lineIndexToHeapIndex;

    let lineLengthVisual = 0; /** TODO: Track the linePosition last seen when making a line or something you don't have to increment this per character, you just need the difference of the last line drawn to the current or something. */
    let local_lineEndPositionList_count = lineEndPositionList_count;

    for (let sourceI = 0; sourceI < local_textByteList_count; ++sourceI) {
        ++lineLengthVisual; // avoid branching by eager counting the lineLengthVisual and then excluding the lineEnding later
        if (local_textByteList_bytes[sourceI] === 9 /*CONST_ASCII_TAB*/) {
            lineLengthVisual += ((4 - ((lineLengthVisual - 1) % 4)) - 1); // (tab logic): avoid branching by eager counting... 'lineLengthVisual - 1... % 4)) - 1)'
        }
        else if (local_textByteList_bytes[sourceI] === 10 /*CONST_ASCII_LINE_FEED*/) {
            local_lineEndPositionList_data[local_lineEndPositionList_count] = sourceI;
            // Directly stream data sequentially into the heap buffer without sorting yet
            const bufferIndex = local_lineEndPositionList_count * 2;
            local_trackingUint32MaxHeap_heap[bufferIndex] = lineLengthVisual - 1;     // length
            local_trackingUint32MaxHeap_heap[bufferIndex + 1] = local_lineEndPositionList_count; // lineIndex
            local_trackingUint32MaxHeap_lineIndexToHeapIndex[local_lineEndPositionList_count] = local_lineEndPositionList_count;
            //
            ++local_lineEndPositionList_count;
            lineLengthVisual = 0;
        }
    }

    local_lineEndPositionList_data[local_lineEndPositionList_count] = local_textByteList_count;

    // Directly stream data sequentially into the heap buffer without sorting yet
    const bufferIndex = local_lineEndPositionList_count * 2;
    local_trackingUint32MaxHeap_heap[bufferIndex] = lineLengthVisual;     // length
    local_trackingUint32MaxHeap_heap[bufferIndex + 1] = local_lineEndPositionList_count; // lineIndex
    local_trackingUint32MaxHeap_lineIndexToHeapIndex[local_lineEndPositionList_count] = local_lineEndPositionList_count;

    ++local_lineEndPositionList_count;
    lineEndPositionList_count = local_lineEndPositionList_count;

    local_trackingUint32MaxHeap.heapify(local_lineEndPositionList_count);
    local_trackingUint32MaxHeap.tryPooledPeek();
    longestLine_indexLine = local_trackingUint32MaxHeap.unpack_pool_lineIndex;
    longestLine_length = local_trackingUint32MaxHeap.unpack_pool_length;

    EDI_render_request(13 /*RenderKind.SetText*/);
}

/**
 * @param {string} text 
 * @param {string} textSourceIdentifier I intend to have this be an absolute path. Then when the app saves a file, it can verify against the database that this absolute path is "safe" and then write to the file.
 * @param {string} lineEndString pass null (or do not include the parameter) to have line endings set to the first encountered kind in the text. Otherwise specify here. The string is used EXACTLY AS PROVIDED if non-falsey.
 */
function state_setText(text, fileStartsWithBom, textSourceIdentifier, FORMATTED_textSourceIdentifier, extensionKind, lineEndString) {
    if (!lineEndString) {
        const firstNewlineMatch = text.match(/\r?\n/);
        lineEndString = firstNewlineMatch ? firstNewlineMatch[0] : '\n';
    }

    const normalizedText = text.replaceAll('\r\n', '\n');
    const uint8Array = encoder.encode(normalizedText); /** how do I 'encodeInto' when a character might actually be multi-byte thus I don't ever truly know the size ahead of time? */
    let lineEndCount = countNewlines(text); // TODO: This using 'text' rather the 'normalizedText' feels upsetting at a glance.

    // TODO: add padding to this function's uint8Array.
    EDI_state_setText_byteArray(uint8Array, /*textByteLength*/ 0, fileStartsWithBom, textSourceIdentifier, FORMATTED_textSourceIdentifier, extensionKind, lineEndString, lineEndCount);
}

function countNewlines(sourceString) {
    let count = 0;
    let pos = sourceString.indexOf('\n');
    while (pos !== -1) {
        count++;
        pos = sourceString.indexOf('\n', pos + 1);
    }
    return count;
}

function indentMore() {
    let SMALL_pos;
    let LARGE_pos;
    if (cursor_selectionAnchor < cursor_selectionEnd) {
        SMALL_pos = cursor_selectionAnchor;
        LARGE_pos = cursor_selectionEnd;
    }
    else {
        SMALL_pos = cursor_selectionEnd;
        LARGE_pos = cursor_selectionAnchor;
    }

    ret_getLineAndColumnIndices_raw(SMALL_pos);
    let SMALL_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    ret_getLineAndColumnIndices_raw(LARGE_pos);
    let LARGE_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    // start at the LARGE position
    let startingIndex = LARGE_lineAndColumnIndices_indexLine;
    ret_getLineBoundaryPositions_raw(startingIndex);
    let startingLinePos_start = ret_getLineBoundaryPositions_start;
    let startingLinePos_end = ret_getLineBoundaryPositions_end;
    if (startingLinePos_start === LARGE_pos) {
        startingIndex -= 1;
        if (startingIndex >= 0) {
            ret_getLineBoundaryPositions_raw(startingIndex);
            startingLinePos_start = ret_getLineBoundaryPositions_start; // TODO: This updated start value isn't actually used. Keep it for symmetry with 'startingLinePos_end'?
            startingLinePos_end = ret_getLineBoundaryPositions_end; // TODO: Well actually this end value is used but you could move the if statement for 'cursor_editLength_characters === 0' and just immediately set 'editret_indentLess_startingLinePos_end' here...
            // ...This would avoid the symmetry issue because you updated a different value than the "end" so both values are still outdated rather than just 1.
        }
    }
    if (startingIndex < SMALL_lineAndColumnIndices_indexLine) {
        return;
    }

    indent_SMALL_lineAndColumnIndices_indexLine = SMALL_lineAndColumnIndices_indexLine;
    indent_startingIndex = startingIndex;

    if (cursor_edit_eventCount_occurred === 0) {
        editret_indentLess_startingLinePos_end = startingLinePos_end;
    }

    // # Update the cursor's indexColumn to reflect the inserted text
    cursor_indexColumn += on_tab_bytes.length;
    cursorVisualColumnIndex += 4;

    indent_smallSelectionOffset += 4;
    indent_largeSelectionOffset += 4;

    cursor_edit_eventCount_occurred++;
    EDI_render_request(5 /*RenderKind.IndentMore*/);
}

function indentLess() {
    // selection positions
    let SMALL_pos;
    let LARGE_pos;
    if (cursor_selectionAnchor < cursor_selectionEnd) {
        SMALL_pos = cursor_selectionAnchor;
        LARGE_pos = cursor_selectionEnd;
    }
    else {
        SMALL_pos = cursor_selectionEnd;
        LARGE_pos = cursor_selectionAnchor;
    }

    ret_getLineAndColumnIndices_raw(SMALL_pos);
    let SMALL_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    ret_getLineAndColumnIndices_raw(LARGE_pos);
    let LARGE_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    // starting index
    let startingIndex = LARGE_lineAndColumnIndices_indexLine;
    ret_getLineBoundaryPositions_raw(startingIndex);
    let startingLinePos_start = ret_getLineBoundaryPositions_start;
    let startingLinePos_end = ret_getLineBoundaryPositions_end;
    if (startingLinePos_start === LARGE_pos) {
        startingIndex -= 1;
        if (startingIndex >= 0) {
            ret_getLineBoundaryPositions_raw(startingIndex);
            startingLinePos_start = ret_getLineBoundaryPositions_start; // TODO: This updated start value isn't actually used. Keep it for symmetry with 'startingLinePos_end'?
            startingLinePos_end = ret_getLineBoundaryPositions_end; // TODO: Well actually this end value is used but you could move the if statement for 'cursor_editLength_characters === 0' and just immediately set 'editret_indentLess_startingLinePos_end' here...
            // ...This would avoid the symmetry issue because you updated a different value than the "end" so both values are still outdated rather than just 1.
        }
    }
    if (startingIndex < SMALL_lineAndColumnIndices_indexLine) {
        return;
    }

    indent_SMALL_lineAndColumnIndices_indexLine = SMALL_lineAndColumnIndices_indexLine;
    indent_startingIndex = startingIndex;

    if (cursor_edit_eventCount_occurred === 0) {
        editret_indentLess_startingLinePos_end = startingLinePos_end;
    }

    cursor_edit_eventCount_occurred++;
    EDI_render_request(6 /*RenderKind.IndentLess*/);
}

/**
 * Invoking 'finalizeEdit()' is a good idea prior to invoking this. Long term perhaps this won't be so important.
 */
async function copySelection() {
    if (!EDI_cursor_hasSelection()) {
        onMouseDownDetailRankThree(0, false, cursor_indexLine, cursor_indexColumn);
    }
    let selectionAnchor = cursor_selectionAnchor;
    let selectionEnd = cursor_selectionEnd;
    let small;
    let large;
    if (selectionAnchor < selectionEnd) {
        small = selectionAnchor;
        large = selectionEnd;
    }
    else {
        small = selectionEnd;
        large = selectionAnchor;
    }
    await window.myAPI.editorSetClipboard(textByteList_bytes, small, large - small, lineEndString);
    clipboard_may_have_changed = true;
}

/**
 * Invoking 'finalizeEdit()' is a good idea prior to invoking this. Long term perhaps this won't be so important.
 */
async function duplicateSelection() {
    if (!EDI_cursor_hasSelection()) {
        onMouseDownDetailRankThree(0, false, cursor_indexLine, cursor_indexColumn);
    }

    let selectionAnchor = cursor_selectionAnchor;
    let selectionEnd = cursor_selectionEnd;
    let small;
    let large;
    if (selectionAnchor < selectionEnd) {
        small = selectionAnchor;
        large = selectionEnd;
    }
    else {
        small = selectionEnd;
        large = selectionAnchor;
    }

    let length = large - small;

    cursor_editPosition = large;
    ret_getLineAndColumnIndices_raw(large);
    let large_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
    let large_lineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    cursor_editIndexLine = large_lineAndColumnIndices_indexLine;
    cursor_editIndexColumn = large_lineAndColumnIndices_indexColumn;
    cursor_editLength_characters = length;
    cursor_edit_eventCount_occurred++;

    cursor_indexLine = large_lineAndColumnIndices_indexLine;
    cursor_indexColumn = large_lineAndColumnIndices_indexColumn;
    cursorVisualColumnIndex = large_lineAndColumnIndices_indexColumn;

    editret_cursor_duplicate_small = small;
    editret_cursor_duplicate_length = length;

    cursor_selectionAnchor = large;
    cursor_selectionIndexAnchorColumnVISUAL = cursorVisualColumnIndex;
    cursor_selectionEnd = large + length;
    cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

    read_duplication();

    // TODO: The previous render logic was actually moving the cursor as well. Just something to keep in mind, you might see a bug related to this.
    EDI_render_request(11 /*RenderKind.DuplicateOrPaste*/);
}

function paste() {
    cursor_editPosition = EDI_getPositionIndex_cursor_raw();
    cursor_editIndexLine = cursor_indexLine;
    cursor_editIndexColumn = cursor_indexColumn;
    cursor_edit_eventCount_occurred++;
    cursor_editLength_characters = cursor_paste_clipboardContent_bytes.length;

    // TODO: The previous render logic was actually moving the cursor as well. Just something to keep in mind, you might see a bug related to this.
    // TODO: ^Moving the cursor would be done here.
    EDI_render_request(11 /*RenderKind.DuplicateOrPaste*/);
}

function tabKey() {
    if (cursor_edit_eventCount_occurred === 0) {
        cursor_editPosition = EDI_getPositionIndex_cursor_raw();
        cursor_editIndexLine = cursor_indexLine;
        cursor_editIndexColumn = cursor_indexColumn;
    }

    cursor_edit_eventCount_occurred++;

    // TODO: I probably don't want these if else statements in here long term.
    if (on_tab_bytes.length === 4) {
        // 4 space characters are being inserted.
        cursorVisualColumnIndex += on_tab_bytes.length;
        cursor_editLength_characters += on_tab_bytes.length;
    }
    else {
        // 1 tab character ('\t') is being inserted
        // thus match visual width of the insertion to the next tab-stop.

        // Tab Length (L) = 4 - (col (mod 4));
        let tabLengthL = 4 - (cursorVisualColumnIndex % 4);
        cursorVisualColumnIndex += tabLengthL;
        cursor_editLength_characters += on_tab_bytes.length;
        if (cursor_edit_eventCount_occurred === 1) {
            //
            // TODO: Don't do this...
            // ...but the first tab might not be a tab-width of 4.
            // Since this code exists already that gets the tabLength,
            // and cursor_edit_eventCount_occurred was just incremented,
            // then if 'cursor_edit_eventCount_occurred === 1' then this is the tab being typed
            // of this edit batch.
            //
            // The 'cursor_editLengthVisual' isn't currently being used for
            // the tab key.
            // Thus I can store the first tab key's tabWidth in there.
            //
            // Then when finalizing the tab edit
            // I know every tab being inserted after the first is indeed a tabWidth of 4
            // so I just multiple 4 by editLength (amount of tabs to insert)
            // then I subtract 4 and then add 'cursor_editLengthVisual'.
            // or something like that.
            //
            cursor_editLengthVisual = tabLengthL;
        }
    }

    cursor_indexColumn += on_tab_bytes.length;

    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(4 /*RenderKind.TabKey*/);
}

/**
 * @param {boolean} ctrlKey 
 * @param {boolean} shiftKey 
 */
function EnterKey(ctrlKey, originalIndexLine, originalIndexColumn) {
    const lastValidIndexColumn = getLastValidIndexColumn_raw(cursor_indexLine);

    if (cursor_edit_eventCount_occurred === 0) {
        cursor_enterKeyEventKind = 0 /*EnterKeyEventKind.None: 0*/;
        cursor_editPosition = EDI_getPositionIndex_cursor_raw();
        cursor_editIndexLine = cursor_indexLine;
        cursor_editIndexColumn = cursor_indexColumn;
    }

    if (cursor_enterKeyEventKind === 0) {
        if (cursor_indexColumn === 0 && lastValidIndexColumn !== 0) {
            cursor_enterKeyEventKind = 1 /*EnterKeyEventKind.StartOfLine: 1*/;
        }
        else {
            if (lastValidIndexColumn === cursor_indexColumn) {
                if (cursor_editPosition === textByteList_count) {
                    cursor_enterKeyEventKind = 6 /*EnterKeyEventKind.EndOfFile: 6*/;
                }
                else {
                    cursor_enterKeyEventKind = 4 /*EnterKeyEventKind.EndOfLine: 4*/;
                }
            }
            else {
                cursor_enterKeyEventKind = 3 /*EnterKeyEventKind.AmongALine: 3*/;
            }
        }
    }

    if (!ctrlKey)
        cursor_indexLine++;

    if (!cursor_enterKey_newLinePlusIndentation_byteList)
        cacheIndentation(originalIndexLine, originalIndexColumn, lastValidIndexColumn);

    const insertionCount = cursor_enterKey_newLinePlusIndentation_byteList.length;

    cursor_indexColumn = insertionCount - 1; // minus the newline
    cursorVisualColumnIndex = cursor_cached_indentation_string_visualWidth; // the indentation_string doesn't include the newline
    cursor_editLength_characters += insertionCount;
    cursor_editLineFeedCount++;
    cursor_edit_eventCount_occurred++;

    cursor_END_editIndexLine = cursor_indexLine;
    cursor_END_editIndexColumn = cursor_indexColumn;

    EDI_render_request(10 /*RenderKind.Enter*/);
}

/**
 * @returns 
 */
function removeSelection() {
    if (cursor_editKind != 0 /*EditKind.None*/) {
        finalizeEdit();
    }

    let smallPosition;
    let largePosition;
    if (cursor_selectionAnchor < cursor_selectionEnd) {
        smallPosition = cursor_selectionAnchor;
        largePosition = cursor_selectionEnd;
    }
    else {
        smallPosition = cursor_selectionEnd;
        largePosition = cursor_selectionAnchor;
    }

    editret_RemoveSelection_smallPosition = smallPosition;
    editret_RemoveSelection_largePosition = largePosition;

    cursor_selectionAnchor = 0;
    cursor_selectionIndexAnchorColumnVISUAL = 0;
    cursor_selectionEnd = 0;
    cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

    let editLength = largePosition - smallPosition;
    // editLength is 0 in this ...startEdit invocation intentionally, you cannot set the editLength until the end (TODO: remember what the exact reason was and put it here... I think it was because 'EDI_readLineEndPositionList' function is used rather than reading directly)
    startEdit(4 /*EditKind.RemoveTextNoBatching*/, smallPosition, /*editLength*/ 0);

    ret_getLineAndColumnIndices_raw(smallPosition);
    let smallLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
    let smallLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    editret_RemoveSelection_smallLineAndColumnIndices_small_indexLine = smallLineAndColumnIndices_indexLine;
    editret_RemoveSelection_smallLineAndColumnIndices_small_indexColumn = smallLineAndColumnIndices_indexColumn;
    // TODO: Why is this set twice (seemingly redundantly) #removeSelection() (1 of 2)
    cursor_indexLine = smallLineAndColumnIndices_indexLine;
    cursor_indexColumn = smallLineAndColumnIndices_indexColumn;
    cursorVisualColumnIndex = smallLineAndColumnIndices_indexColumn;
    cursor_editIndexLine = smallLineAndColumnIndices_indexLine;
    cursor_editIndexColumn = smallLineAndColumnIndices_indexColumn;

    ret_getLineAndColumnIndices_raw(largePosition);
    let largeLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
    let largeLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    cursor_END_editIndexLine = largeLineAndColumnIndices_indexLine;
    cursor_END_editIndexColumn = largeLineAndColumnIndices_indexColumn;

    // TODO: Why is this set twice (seemingly redundantly) #removeSelection() (2 of 2)
    cursor_indexLine = smallLineAndColumnIndices_indexLine;
    cursor_indexColumn = smallLineAndColumnIndices_indexColumn;
    cursorVisualColumnIndex = smallLineAndColumnIndices_indexColumn;

    cursor_editLength_characters = editLength;
    cursor_edit_eventCount_occurred++;

    cursor_STORED_visualWidth = cursorVisualColumnIndex;

    EDI_render_request(9 /*RenderKind.RemoveSelection*/);
}

function state_do_Delete(eventCommonData) {
    if (EDI_cursor_hasSelection()) {
        removeSelection();
        return;
    }

    let virtual_cursorIndexLine = cursor_indexLine + cursor_editLineFeedCount;

    let virtual_cursorIndexColumn = cursor_editLength_characters - cursor_edit_flagLineChanged;

    let lineEnd = getLineEnd_pos_raw(virtual_cursorIndexLine);
    let lastValidIndexColumn = getLastValidIndexColumn_raw(virtual_cursorIndexLine);

    if (virtual_cursorIndexColumn === lastValidIndexColumn) {
        if (virtual_cursorIndexLine < lineEndPositionList_count - 1) {
            // flag the current editlength whenever u change lines so you can check the editlength relative to the line
            cursor_editLength_characters++;
            cursor_editLineFeedCount++;
            PENDING_lineEndPositionList_PENDING_insert(PENDING_lineEndPositionList_PENDING_count, lineEnd);
            cursor_edit_flagLineChanged = cursor_editLength_characters;
        }
        else { // End of file
            return;
        }
    }
    else {

        // TODO: All in all I think you should just use the "visual corruption" logic that you have somewhere else in this file...
        // ...delete as if everything is a width of 1
        // ...if you see a tab you set a boolean
        // ...when done deleting everything if you check the boolean and it says you saw a tab you throw away the visual measurements and just "RESET" calculate it.
        //
        // TODO: no that isn't correct...
        // The problem with tabs is movement from right to left.
        // Delete key is left to right
        // You gotta look into every detail of this cause you don't fully remember all the details.
        // I do think there is something problematic with delete key but maybe you can solve it without a "RESET" due to the movement being left to right.

        if (eventCommonData.ctrlKey) {
            // cursor_editPosition is intended to be equal due to the batch requirements / a new edit would also be equal.
            let tempIndexColumn = cursor_indexColumn;
            let tempPosition = cursor_editPosition;

            let originalCharacterKind;
            if (tempIndexColumn < lineEnd) {
                originalCharacterKind = CHAR_KIND_TABLE[textByteList_bytes[tempPosition]];
            }
            else {
                originalCharacterKind = 0 /*CharacterKind.None: 0*/;
            }

            let thisCharacterKind = 0 /*CharacterKind.None: 0*/;

            tempIndexColumn++;
            tempPosition++;
            cursor_editLength_characters++;

            while (cursor_indexColumn < lastValidIndexColumn) {
                if (tempIndexColumn < lineEnd) {
                    thisCharacterKind = CHAR_KIND_TABLE[textByteList_bytes[tempPosition]];
                }
                else {
                    thisCharacterKind = 0 /*CharacterKind.None: 0*/;
                }
                if (thisCharacterKind !== originalCharacterKind) {
                    break;
                }
                tempIndexColumn++;
                tempPosition++;
                cursor_editLength_characters++;
            }

            ret_getLineAndColumnIndices_raw(cursor_editPosition);
            ret_getLineBoundaryPositions_raw(ret_getLineAndColumnIndices_indexLine);
            ret_getIndexFromColumn_sameLine_newRxIsLarger(
                tempIndexColumn, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end, cursor_indexColumn, cursorVisualColumnIndex);
            let columnVisual = ret_getIndexFromX_visualColumns;
            cursor_editLengthVisual += columnVisual - cursorVisualColumnIndex;
        }
        else {
            // TODO: When a single delete key (non ctrl) causes a tab of length <4 to fall into a slot of 4 your (visual length of a line tracking) code breaks.
            //
            // subTODO: I wrote an example of the above TODO but it actually is describing something else.
            //          it is saying "a\t\t" delete 'a'
            // Example of the above TODO:
            // 3widthTab 4widthTab
            // delete event for 3widthTab
            // 4widthTab becomes a 3widthTab
            // delete event for the tab that became a 3widthTab
            //
            // erroneous: (delete 3widthTab) + (delete 3widthTab) => visual width edit of 6
            // reality:   (delete 3widthTab) + (delete 4widthTab) => visual width edit of 7
            //
            // Further explanation: consider if instead of pressing two distinct delete key events, you had pressed Ctrl + Delete.
            // 
            // TODO: You can fix this by doing some sort of reset-ish calculation for consecutive delete key presses that batch you recalculate the entire visual length instead of appending to a previous.

            cursor_editLength_characters++;
            cursor_editLengthVisual++;
            if (textByteList_bytes[cursor_editPosition] === 9 /*CONST_ASCII_TAB*/) {
                let tabLength = 4 - (cursorVisualColumnIndex % 4);
                cursor_editLengthVisual += (tabLength - 1);
            }
        }
    }

    cursor_edit_eventCount_occurred++;
    EDI_render_request(8 /*RenderKind.DeleteLtr*/);
}

/**
 * @param {*} eventCommonData 
 * @returns 
 */
function deleteDo(eventCommonData) {
    state_do_Delete(eventCommonData);
}

function state_do_Backspace(eventCommonData) {
    if (EDI_cursor_hasSelection()) {
        removeSelection();
        return;
    }

    if (cursor_indexColumn === 0) {
        if (cursor_indexLine > 0) {

            // TODO: this logic is extremely suspect given editIndexLine and editIndexColumn...
            // ...as well if you move the cursor during a pending edit then finalize does it edit the correct positions?
            //
            // wrap to previous line
            cursor_indexLine--;
            cursor_indexColumn = getLastValidIndexColumn_raw(cursor_indexLine);
            cursorVisualColumnIndex = cursor_indexColumn;
            cursor_editPosition--;
            cursor_editLength_characters++;
            cursor_editIndexLine = cursor_indexLine;
            cursor_editIndexColumn = cursor_indexColumn;

            cursor_editLineFeedCount++;
            PENDING_lineEndPositionList_PENDING_insert(0, cursor_editPosition);
        }
        else {
            return;
        }
    }
    else {
        if (eventCommonData.ctrlKey) {
            // cursor_editPosition is intended to be equal due to the batch requirements / a new edit would also be equal.
            let originalCharacterKind = CHAR_KIND_TABLE[textByteList_bytes[cursor_editPosition - 1]];
            cursor_editPosition--;
            cursor_editIndexColumn--;
            cursor_editLength_characters++;
            cursor_indexColumn--;

            while (cursor_indexColumn > 0) {
                if (CHAR_KIND_TABLE[textByteList_bytes[cursor_editPosition - 1]] !== originalCharacterKind) {
                    break;
                }
                cursor_editPosition--;
                cursor_editIndexColumn--;
                cursor_editLength_characters++;
                cursor_indexColumn--;
            }

            ret_getLineAndColumnIndices_raw(cursor_editPosition);
            ret_getLineBoundaryPositions_raw(ret_getLineAndColumnIndices_indexLine);
            ret_getIndexFromColumn_RESET(cursor_indexColumn, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
            let columnVisual = ret_getIndexFromX_visualColumns;

            cursor_editLengthVisual += (cursorVisualColumnIndex - columnVisual);
            cursorVisualColumnIndex = columnVisual;
        }
        else {

            // TODO: I'm getting the sense that all visual updates should just be done immediately?...
            // ...but maybe it is sufficient to say that any multiline edits
            // the first and last line are the only ones that need to be updated
            // so doing a full reset for their visual length isn't the end of the world
            // no matter how many lines you selected it only is the first and last cause
            // any line between doesn't exist any more.

            cursor_editPosition -= 1;
            cursor_editIndexColumn -= 1;
            cursor_editLength_characters++;
            cursor_editLengthVisual++;
            cursor_indexColumn -= 1;
            cursorVisualColumnIndex--;
            if (textByteList_bytes[cursor_editPosition] === 9 /*CONST_ASCII_TAB*/) {
                // Undo the default path to avoid branching on default path
                cursor_editLengthVisual--;
                cursorVisualColumnIndex++;

                // Now actually get the correct answer for tabs
                ret_getLineAndColumnIndices_raw(cursor_editPosition);
                ret_getLineBoundaryPositions_raw(ret_getLineAndColumnIndices_indexLine);
                ret_getIndexFromColumn_RESET(cursor_indexColumn, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
                let columnVisual = ret_getIndexFromX_visualColumns;

                cursor_editLengthVisual += (cursorVisualColumnIndex - columnVisual);
                cursorVisualColumnIndex = columnVisual;
            }
        }
    }

    cursor_edit_eventCount_occurred++;
    EDI_render_request(7 /*RenderKind.BackspaceRtl*/);
}

/**
 * @param {*} eventCommonData 
 * @returns 
 */
function backspaceDo(eventCommonData) {
    state_do_Backspace(eventCommonData);

    // EDI_render_request(RenderKind.BackspaceRtl);
    //
    // This is too confusing for me to read given my current mood / energy levels. (I tell myself it is just my current mood / energy levels to cope with my incompetence)
    // I'm just gonna isolate the code that doesn't remove a lineEnd and get that part working with 'EDI_render_request(RenderKind.BackspaceRtl);'
    // first.

    // I'm exhausted I'll probably do non-lineEnd delete key then be done
}

/**
 * @param {string} character 
 */
function insertDo(character) {
    cursor_textInsertionBuffer[cursor_textInsertionBufferCount] = character.charCodeAt(0);
    cursor_textInsertionBufferCount++;

    cursor_edit_eventCount_occurred++;
    cursor_editLength_characters++;
    cursor_indexColumn++;
    cursorVisualColumnIndex++;
}

function editEvent(editKind, eventCommonData) {
    // check for pending => selection
    // if so then finalize all current pending
    // ...this actually is checking for selection, then presuming at least 1 cursor has a pending...
    let shouldFinalizeAllCursors = false;
    let atLeastOneCursorHasASelection = false;
    if (EDI_cursor_hasSelection()) {
        shouldFinalizeAllCursors = true;
        atLeastOneCursorHasASelection = true;
    }
    if (shouldFinalizeAllCursors) {

        shouldFinalizeAllCursors = false;

        if ((editKind === 5 /*EditKind.Tab*/ && cursor_editKind === 6 /*EditKind.IndentMore*/) ||
            (editKind === 5 /*EditKind.Tab*/ && cursor_editKind === 7 /*EditKind.IndentLess*/ && eventCommonData.shiftKey)) {

            // TODO: IndentLess when no selection however shiftTab then it does indentLess even still but I haven't gone out of the way to handle that hack...
            // ...maybe it'll be covered maybe it won't.

            // TODO: Rewrite this if statement (it is a hack for the moment while I get indent more of a single cursor to batch)
        }
        else {
            finalizeEdit();
        }
    }

    // If you have delete/backspace you need to ONLY remove the selection if it exists not remove selection then delete/backspace
    // but insert needs to remove selection AND insert.
    if (editKind === 1 /*EditKind.InsertLtr*/ || editKind === 8 /*EditKind.Enter*/ || editKind === 9 /*EditKind.Paste*/) {
        // check for EditKind.None => selection
        // if so then attempt to remove selection foreach cursor
        // then finalize all those newly made selection removal edits
        if (atLeastOneCursorHasASelection) {
            shouldFinalizeAllCursors = true;
            if (EDI_cursor_hasSelection()) {
                removeSelection();
            }
        }
        if (shouldFinalizeAllCursors) {
            shouldFinalizeAllCursors = false;
            finalizeEdit();
        }
    }

    // check for NOTcanBatch... I don't want the switch in the for loop... if you have a selection then you have a not can batch?
    //
    // NOTcanBatch is bothersome to read, canBatch is a possibility?
    // 
    // The perspective of "NOTcanBatch" is confusing.
    // I thought this switch was over the current editKind.
    //
    // And the current editKind was checking whether the incoming event could batch with it.
    //
    // what this actually says is something like "the incoming event is checking whether the current editKind could batch with it"
    //
    // "current editKind"/"pending editKind"/"previous_and_not_yet_finalized editKind"
    //
    // TODO: this switch is missing RemoveTextNoBatching, I guess it makes sense cause 'NoBatching' but idk
    //
    switch (editKind) {
        case 1 /*EditKind.InsertLtr*/:
            shouldFinalizeAllCursors = NOTcanBatch_insert();
            break;
        case 2 /*EditKind.DeleteLtr*/:
            shouldFinalizeAllCursors = NOTcanBatch_delete();
            break;
        case 3 /*EditKind.BackspaceRtl*/:
            shouldFinalizeAllCursors = NOTcanBatch_backspace();
            break;
        case 5 /*EditKind.Tab*/:
            shouldFinalizeAllCursors = editEvent_checkFor_NOTcanBatch_Tab(eventCommonData);
            break;
        case 6 /*EditKind.IndentMore*/:
            shouldFinalizeAllCursors = editEvent_checkFor_NOTcanBatch_IndentMore();
            break;
        case 7 /*EditKind.IndentLess*/:
            shouldFinalizeAllCursors = editEvent_checkFor_NOTcanBatch_IndentLess();
            break;
        case 8 /*EditKind.Enter*/:
            shouldFinalizeAllCursors = NOTcanBatch_enter();
            break;
        case 9 /*EditKind.Paste*/:
            shouldFinalizeAllCursors = true;
            break;
        case 10 /*EditKind.Duplicate*/:
            shouldFinalizeAllCursors = true;
            break;
        default:
            throw new Error(`The EditKind:${editKind} was not recognized.`);
    }
    if (shouldFinalizeAllCursors) {
        shouldFinalizeAllCursors = false;
        finalizeEdit();
    }

    // start/continue edit... I don't want the switch in the for loop
    switch (editKind) {
        case 1 /*EditKind.InsertLtr*/:
            editEvent_theEditIself_InsertLtr(eventCommonData);
            break;
        case 2 /*EditKind.DeleteLtr*/:
            editEvent_theEditIself_DeleteLtr(eventCommonData);
            break;
        case 3 /*EditKind.BackspaceRtl*/:
            editEvent_theEditIself_BackspaceRtl(eventCommonData);
            break;
        case 5 /*EditKind.Tab*/:
            editEvent_theEditIself_Tab(eventCommonData);
            break;
        case 8 /*EditKind.Enter*/:
            editEvent_theEditIself_Enter(eventCommonData);
            break;
        case 9 /*EditKind.Paste*/:
            editEvent_theEditIself_Paste();
            break;
        case 10 /*EditKind.Duplicate*/:
            editEvent_theEditIself_Duplicate();
            break;
        default:
            throw new Error(`The EditKind:${editKind} was not recognized.`);
    }
}

function editEvent_theEditIself_InsertLtr(eventCommonData) {
    // You can do this because the function 'NOTcanBatch_insert' was already checked for all the cursors, if it is possible to batch, the editKind will stay InsertLtr otherwise it is finalized and set to None.
    // TODO: Use if === EditKind.None for copy and paste safety / it might just even be more readable
    if (cursor_editKind !== 1 /*EditKind.InsertLtr*/) {
        startEdit(1 /*EditKind.InsertLtr*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
    }
    insertDo(eventCommonData.key);
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
    EDI_render_request(3 /*RenderKind.InsertLtr*/);
}

function editEvent_theEditIself_DeleteLtr(eventCommonData) {
    if (EDI_cursor_hasSelection()) {
        removeSelection();
    }
    else {
        if (cursor_editKind !== 2 /*EditKind.DeleteLtr*/) {
            startEdit(2 /*EditKind.DeleteLtr*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
        }
        deleteDo(eventCommonData);
    }
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

function editEvent_theEditIself_BackspaceRtl(eventCommonData) {
    if (EDI_cursor_hasSelection()) {
        removeSelection();
    }
    else {
        if (cursor_editKind !== 3 /*EditKind.BackspaceRtl*/) {
            startEdit(3 /*EditKind.BackspaceRtl*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
        }
        backspaceDo(eventCommonData);
        cursor_STORED_visualWidth = cursorVisualColumnIndex;
    }
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

function editEvent_theEditIself_Tab(eventCommonData) {
    if (EDI_cursor_hasSelection()) {
        if (eventCommonData.shiftKey) {
            if (cursor_editKind !== 7 /*EditKind.IndentLess*/) {
                startEdit(7 /*EditKind.IndentLess*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
            }
            indentLess();
        }
        else {
            if (cursor_editKind !== 6 /*EditKind.IndentMore*/) {
                startEdit(6 /*EditKind.IndentMore*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
            }
            indentMore();
        }
    }
    else {
        if (eventCommonData.shiftKey) {
            onMouseDownDetailRankThree(0, false, cursor_indexLine, cursor_indexColumn);
            if (cursor_editKind !== 7 /*EditKind.IndentLess*/) {
                startEdit(7 /*EditKind.IndentLess*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
            }
            indentLess();
        }
        else {
            if (cursor_editKind !== 5 /*EditKind.Tab*/) {
                startEdit(5 /*EditKind.Tab*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
            }
            tabKey();
        }
    }
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

function editEvent_theEditIself_Enter(eventCommonData) {
    const originalIndexLine = cursor_indexLine;
    const originalIndexColumn = cursor_indexColumn;

    if (cursor_editKind !== 8 /*EditKind.Enter*/) {
        if (eventCommonData.ctrlKey) {
            if (cursor_indexColumn !== 0) {
                cursor_indexColumn = 0;
            }
        }
        else if (eventCommonData.shiftKey) {
            const lastValidIndexColumn = getLastValidIndexColumn_raw(cursor_indexLine);
            if (cursor_indexColumn !== lastValidIndexColumn) {
                cursor_indexColumn = lastValidIndexColumn;
            }
        }
        startEdit(8 /*EditKind.Enter*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
    }

    EnterKey(eventCommonData.ctrlKey, originalIndexLine, originalIndexColumn);
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

function editEvent_theEditIself_Paste() {
    if (cursor_editKind !== 8 /*EditKind.Enter*/) {
        startEdit(9 /*EditKind.Paste*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
    }
    paste();
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

function editEvent_theEditIself_Duplicate() {
    if (cursor_editKind !== 10 /*EditKind.Duplicate*/) {
        startEdit(10 /*EditKind.Duplicate*/, EDI_getPositionIndex_cursor_raw(), /*editLength*/ 0);
    }
    duplicateSelection();
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

/**
 * @returns 
 */
function NOTcanBatch_insert() {
    return cursor_editKind != 1 /*EditKind.InsertLtr*/ ||
        cursor_indexLine !== cursor_editIndexLine ||
        cursor_indexColumn !== cursor_editIndexColumn + cursor_editLength_characters ||
        cursor_editLength_characters >= 32 /*CONST_cursor_GAP_BUFFER_CAPACITY*/ ||
        EDI_cursor_hasSelection();
}

/**
 * @returns 
 */
function NOTcanBatch_enter() {
    return cursor_enterKeyEventKind === 0 /*EnterKeyEventKind.None: 0*/ ||
        cursor_editKind !== 8 /*EditKind.Enter*/ ||
        cursor_indexLine !== cursor_END_editIndexLine ||
        cursor_indexColumn !== cursor_END_editIndexColumn ||
        cursor_editLength_characters >= 32 /*CONST_cursor_GAP_BUFFER_CAPACITY*/ ||
        !cursor_enterKey_newLinePlusIndentation_byteList ||
        EDI_cursor_hasSelection();
}

/**
 * @returns 
 */
function NOTcanBatch_backspace() {
    return cursor_editKind != 3 /*EditKind.BackspaceRtl*/ ||
        cursor_indexLine !== cursor_editIndexLine ||
        cursor_indexColumn !== cursor_editIndexColumn ||
        EDI_cursor_hasSelection();
}

/**
 * @returns 
 */
function NOTcanBatch_delete() {
    return cursor_editKind != 2 /*EditKind.DeleteLtr*/ ||
        cursor_indexLine !== cursor_editIndexLine ||
        cursor_indexColumn !== cursor_editIndexColumn ||
        EDI_cursor_hasSelection();
}

/** @returns {boolean} 'shouldFinalizeAllCursors' */
function editEvent_checkFor_NOTcanBatch_Tab(eventCommonData) {
    if (EDI_cursor_hasSelection() && !eventCommonData.shiftKey) {
        return editEvent_checkFor_NOTcanBatch_IndentMore();
    }
    else if (EDI_cursor_hasSelection() && eventCommonData.shiftKey) {
        // TODO: write 'if (EDI_cursor_hasSelection())' then nest these in the same wrapping if statement.
        return editEvent_checkFor_NOTcanBatch_IndentLess();
    }
    else if (!EDI_cursor_hasSelection()) {
        if (eventCommonData.shiftKey) {
            return editEvent_checkFor_NOTcanBatch_IndentLess();
        }
        else {
            if (cursor_editKind === 5 /*EditKind.Tab*/ &&
                cursor_editIndexLine === cursor_indexLine &&
                cursor_editIndexColumn + cursor_editLength_characters === cursor_indexColumn &&
                cursor_editLength_characters < 32 /*CONST_cursor_GAP_BUFFER_CAPACITY*/) {
                return false;
            }
        }
    }

    return true;
}

/**
 * @returns {boolean} 'shouldFinalizeAllCursors'
 * 
 * TODO: This function never is "naturally" invoked because all tab keypresses start with a 'Tab' edit event and only convert to indentMore downstream
 * 
 */
function editEvent_checkFor_NOTcanBatch_IndentMore() {
    if (cursor_editKind !== 6 /*EditKind.IndentMore*/) {
        return true;
    }

    let SMALL_pos;
    let LARGE_pos;
    if (cursor_selectionAnchor < cursor_selectionEnd) {
        SMALL_pos = cursor_selectionAnchor;
        LARGE_pos = cursor_selectionEnd;
    }
    else {
        SMALL_pos = cursor_selectionEnd;
        LARGE_pos = cursor_selectionAnchor;
    }

    ret_getLineAndColumnIndices_raw(SMALL_pos);
    let SMALL_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    ret_getLineAndColumnIndices_raw(LARGE_pos);
    let LARGE_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    // start at the LARGE position
    let startingIndex = LARGE_lineAndColumnIndices_indexLine;
    ret_getLineBoundaryPositions_raw(startingIndex);
    let startingLinePos_start = ret_getLineBoundaryPositions_start;
    if (startingLinePos_start === LARGE_pos) {
        startingIndex -= 1;
        if (startingIndex >= 0) { // TODO: This if statement is NOT used in this specific case. It was copy and pasted from somewhere that it IS used, i.e.: TODO: remove it from this function?
            ret_getLineBoundaryPositions_raw(startingIndex);
            startingLinePos_start = ret_getLineBoundaryPositions_start
        }
    }
    if (startingIndex < SMALL_lineAndColumnIndices_indexLine) {
        return true;
    }

    if (indent_SMALL_lineAndColumnIndices_indexLine === SMALL_lineAndColumnIndices_indexLine &&
        indent_startingIndex === startingIndex) {
        return false;
    }

    // TODO: if "cursor_editLength_characters" > "..." then finalize the edit? or no limit on edit length per batch for indent more?...
    // ...maybe there already is one idk

    return true;
}

/**
 * @returns {boolean} 'shouldFinalizeAllCursors'
 * 
 * TODO: This function never is "naturally" invoked because all tab keypresses start with a 'Tab' edit event and only convert to indentLess downstream
 * 
 */
function editEvent_checkFor_NOTcanBatch_IndentLess() {
    if (cursor_editKind !== 7 /*EditKind.IndentLess*/) {
        return true;
    }

    let SMALL_pos;
    let LARGE_pos;
    if (cursor_selectionAnchor < cursor_selectionEnd) {
        SMALL_pos = cursor_selectionAnchor;
        LARGE_pos = cursor_selectionEnd;
    }
    else {
        SMALL_pos = cursor_selectionEnd;
        LARGE_pos = cursor_selectionAnchor;
    }

    // TODO: You could probably have cache for these things too, like if the batch is "complex" to calculate you cache some of the repeated computation.
    ret_getLineAndColumnIndices_raw(SMALL_pos);
    let SMALL_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    ret_getLineAndColumnIndices_raw(LARGE_pos);
    let LARGE_lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;

    // start at the LARGE position
    let startingIndex = LARGE_lineAndColumnIndices_indexLine;
    ret_getLineBoundaryPositions_raw(startingIndex);
    let startingLinePos_start = ret_getLineBoundaryPositions_start;
    if (startingLinePos_start === LARGE_pos) {
        startingIndex -= 1;
        if (startingIndex >= 0) { // TODO: This if statement is NOT used in this specific case. It was copy and pasted from somewhere that it IS used, i.e.: TODO: remove it from this function?
            ret_getLineBoundaryPositions_raw(startingIndex);
            startingLinePos_start = ret_getLineBoundaryPositions_start;
        }
    }
    if (startingIndex < SMALL_lineAndColumnIndices_indexLine) {
        return;
    }

    if (indent_SMALL_lineAndColumnIndices_indexLine === SMALL_lineAndColumnIndices_indexLine &&
        indent_startingIndex === startingIndex) {
        return false;
    }

    // TODO: if "cursor_editLength_characters" > "..." then finalize the edit? or no limit on edit length per batch for indent less?...
    // ...maybe there already is one idk

    return true;
}

/**
 * TODO: Exception during finalize softlocks the editor because you can't even clear to reset the state: 'Uncaught (in promise) Error: removeAt(...): index > this.count'
 * 
 * Retrospectively I'd say... I imagine there'd be more than one scenario of this I have a lot of 'critical booleans'.
 * i.e.: if you enter the 'critical boolean guarded code path' then throw an exception in the middle of that code path with bad state for the 'critical boolean guarded code path' you might never be able to enter it again.
 * i.e.: I don't see this happen myself unless I'm messing with new code and running the code that I am in progress of writing. But I don't have a try catch so if an error were to occur it'd completely softlock things.
 */
function finalizeEdit() {
    /**
     * Later code needs to know the line index that the removal occurred on.
     * In a naive approach, presume every edit only spans a single line.
     * Then reversing backwards gets you the first line index that "fits" the edit and thus the line index the edit occurred on.
     * 
     * If for whatever reason the first time around this loop fails, then you never decremented so you wouldn't increment to restore
     * the iteration variable to the previous loop's state.
     */
    let indexLine_editOccurredOn = -1;

    switch (cursor_editKind) {
        case 1 /*EditKind.InsertLtr*/:
            indexLine_editOccurredOn = finalizeEdit_InsertLtr(indexLine_editOccurredOn);
            break;
        case 8 /*EditKind.Enter*/:
            indexLine_editOccurredOn = finalizeEdit_Enter(indexLine_editOccurredOn);
            break;
        case 5 /*EditKind.Tab*/:
            indexLine_editOccurredOn = finalizeEdit_Tab(indexLine_editOccurredOn);
            break;
        case 6 /*EditKind.IndentMore*/:
            indexLine_editOccurredOn = finalizeEdit_IndentMore(indexLine_editOccurredOn);
            break;
        case 7 /*EditKind.IndentLess*/:
            indexLine_editOccurredOn = finalizeEdit_IndentLess(indexLine_editOccurredOn);
            break;
        case 9 /*EditKind.Paste*/:
            indexLine_editOccurredOn = finalizeEdit_Paste(indexLine_editOccurredOn);
            break;
        case 10 /*EditKind.Duplicate*/:
            indexLine_editOccurredOn = finalizeEdit_Duplicate(indexLine_editOccurredOn);
            break;
        case 2 /*EditKind.DeleteLtr*/:
        case 3 /*EditKind.BackspaceRtl*/:
        case 4 /*EditKind.RemoveTextNoBatching*/:
            indexLine_editOccurredOn = finalizeEdit_DeleteLtr_BackspaceRtl_RemoveTextNoBatching(indexLine_editOccurredOn);
            break;
    }

    if (styleBuffer_capacity < textByteList_count) {
        styleBuffer_ensureCapacityForInsertion(0, textByteList_count);
    }
}

function finalizeEdit_InsertLtr(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        render_do_InsertLtr();
    }

    // given the current state of the following for loop, you do indeed need this set to 0 otherwise the 0th line will not track visual length properly cause it'll try to update a line index of '-1' in the heap.
    indexLine_editOccurredOn = 0;
    for (let i = lineEndPositionList_count - 1; i >= 0; i--) {
        if (cursor_editPosition <= lineEndPositionList_data[i]) {
            lineEndPositionList_data[i] += cursor_editLength_characters;
        }
        else {
            if (i === lineEndPositionList_count - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }
    textByteList_insertBytes(cursor_editPosition, cursor_textInsertionBuffer, /*offset*/ 0, /*length*/ cursor_textInsertionBufferCount);
    // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
    if (styleBuffer_count !== 0) {
        styleBuffer_insertBytes(cursor_editPosition, new Uint8Array(cursor_textInsertionBufferCount), 0, cursor_textInsertionBufferCount);
    }

    sendTransaction_MessageKind_custom_edit_InsertLtr(cursor_editPosition, cursor_textInsertionBuffer.subarray(0, cursor_textInsertionBufferCount));

    trackingUint32MaxHeap.updateLength_diff(indexLine_editOccurredOn, cursor_editLength_characters);
    if (trackingUint32MaxHeap.tryPooledPeek() &&
        (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
        longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
        longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
        requestAnimationFrame(drawHorizontalScrollbar);
    }

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

function finalizeEdit_Enter(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        render_do_EnterKey();
    }

    // throws an exception if 'EnterKeyEventKind.None' (...or falsey).
    if (!cursor_enterKeyEventKind || cursor_enterKeyEventKind === 0 /*EnterKeyEventKind.None: 0*/) { finalizeEdit_ClearEditState(); throw new Error('if (!enterKeyEventKind...)'); }

    const per_edit_insertionCount = cursor_enterKey_newLinePlusIndentation_byteList.length;

    let actualEditPosition = cursor_editPosition;
    let actualLineFeedPosition = actualEditPosition;
    let actualIndexLine = cursor_editIndexLine;
    let actualNewLineVisualWidth = cursor_cached_indentation_string_visualWidth;

    let specialCase_number = 0;
    let specialCase_firstLineIndexInserted = 0; // TODO: This is probably the lineIndex you end up on after the loop minus some number, maybe 'cursor_editLineFeedCount'.

    if (cursor_enterKeyEventKind === 4 /*EnterKeyEventKind.EndOfLine: 4*/) {
        actualEditPosition++; // Move past the current line's '\n'
        actualLineFeedPosition = actualEditPosition;
        actualLineFeedPosition += per_edit_insertionCount - 1;
        actualIndexLine++;
    }
    else if (cursor_enterKeyEventKind === 6 /*EnterKeyEventKind.EndOfFile: 6*/) {
        specialCase_firstLineIndexInserted = actualIndexLine;
        const lastLineIndex = lineEndPositionList_count - 1;
        specialCase_number = trackingUint32MaxHeap.getLength(lastLineIndex);
        trackingUint32MaxHeap.updateLength(lastLineIndex, actualNewLineVisualWidth);
    }
    else if (cursor_enterKeyEventKind === 1 /*EnterKeyEventKind.StartOfLine: 1*/) {
        // Contrary to 'EnterKeyEventKind.EndOfLine' this case actually does NOT have to move past the "current line's '\n'"
        // NOTE: Ctrl + Enter keybind is a known case for why this line of code is needed, perhaps there are more that will come later I have no idea.
        actualLineFeedPosition += per_edit_insertionCount - 1;
    }
    else if (cursor_enterKeyEventKind === 3 /*EnterKeyEventKind.AmongALine: 3*/) {
        ret_getLineBoundaryPositions_raw(cursor_editIndexLine);
        const lineStart = ret_getLineBoundaryPositions_start;
        const lineEnd = ret_getLineBoundaryPositions_end;
        ret_getIndexFromColumn_RESET(cursor_editIndexColumn, lineStart, lineEnd);
        let firstSplitVisualWidth = ret_getIndexFromX_visualColumns;
        let lastValidIndexColumn = lineEnd - lineStart;
        ret_getIndexFromColumn_sameLine_newRxIsLarger(
            lastValidIndexColumn,
            lineStart,
            lineEnd,
            cursor_editIndexColumn,
            firstSplitVisualWidth);
        let lastSplitVisualWidth = ret_getIndexFromX_visualColumns - firstSplitVisualWidth;
        trackingUint32MaxHeap.updateLength(cursor_editIndexLine, actualNewLineVisualWidth + lastSplitVisualWidth);
        specialCase_firstLineIndexInserted = actualIndexLine;
        specialCase_number = firstSplitVisualWidth;
    }

    for (var i = actualIndexLine; i < lineEndPositionList_count; i++) {
        lineEndPositionList_data[i] += cursor_editLength_characters;
    }

    let bytes = cursor_enterKey_newLinePlusIndentation_byteList;
    const per_edit_length = bytes.length;
    let length = per_edit_length;

    if (cursor_editLineFeedCount > 1) {
        length *= cursor_editLineFeedCount;
        const src_bytes = bytes;
        bytes = new Uint8Array(length);
        // TODO: typed array function usage
        for (let i = 0; i < length; i += per_edit_length) {
            // TODO: Why is this not using 'bytes.set(src_bytes, i)'?
            for (let k = 0; k < per_edit_length; k++) {
                bytes[i + k] = src_bytes[k];
            }
        }
    }

    textByteList_insertBytes(actualEditPosition, bytes, /*offset*/ 0, length);
    // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
    if (styleBuffer_count !== 0) {
        styleBuffer_insertBytes(actualEditPosition, new Uint8Array(bytes.length), 0, bytes.length);
    }

    sendTransaction_MessageKind_custom_edit_InsertLtr(actualEditPosition, bytes);

    // TODO: bulk insertion of lines
    for (let i = 0; i < cursor_editLineFeedCount; i++) {
        lineEndPositionList_insert(actualIndexLine, actualLineFeedPosition, actualNewLineVisualWidth);
        actualIndexLine++;
        actualLineFeedPosition += per_edit_insertionCount;
    }

    if (cursor_enterKeyEventKind === 6 /*EnterKeyEventKind.EndOfFile: 6*/) {
        trackingUint32MaxHeap.updateLength(specialCase_firstLineIndexInserted, specialCase_number);
        if (trackingUint32MaxHeap.tryPooledPeek() &&
            (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
            // "aaa\n" => 'lineEndPositionList_insert' causes a temporary longest line index is 1 and the longest line length is 0
            // that needs to be overwritten.
            // The example is "as you type it" so the '\n' gets finalized and that's when you see the wrong answer it is only temporary due to 'lineEndPositionList_insert'.
            //
            // TODO: This should be looked into a bit more?
            //
            // Of course this is happening updateLength doesn't draw the UI?
            // 
            // yeah cause you lost the longest line temporarily you moved it into the specialCase variables.
            // Then updated the EOF to have the length of the indentation.
            // So then lineEndPositionList_insert(...) internally updates the UI and it doesn't see the "specialCase variable's visual length existing in the heap" anymore
            // and it took the line you just added like if both end up 0 it's just w/e the algorithm picked one or the other due to some tiebreaker cause you only had the 2 lines
            //
            longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
            longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
            requestAnimationFrame(drawHorizontalScrollbar);
        }
    }
    else if (cursor_enterKeyEventKind === 3 /*EnterKeyEventKind.AmongALine: 3*/) {
        trackingUint32MaxHeap.updateLength(specialCase_firstLineIndexInserted, specialCase_number);
        if (trackingUint32MaxHeap.tryPooledPeek() &&
            (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
            // "gets finalized and that's when you see the wrong answer it is only temporary due to 'lineEndPositionList_insert'."
            // is happening again for this case too...
            //
            // TODO: This should be looked into a bit more?
            //
            // The "debug" UI that showed the line index with longest visual length and its value was correct.
            // But for some reason the horizontal scrollbar was slightly longer than it should've been and then I inserted 1 character and finalized to cause it to redraw
            // and then it drew properly then ?
            // 
            longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
            longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
            requestAnimationFrame(drawHorizontalScrollbar);
        }
    }

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

function finalizeEdit_Tab(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        render_do_TabKey();
    }

    let bytes = on_tab_bytes;
    const per_edit_length = bytes.length;
    let length = per_edit_length;

    if (cursor_edit_eventCount_occurred > 1) {
        length *= cursor_edit_eventCount_occurred;
        const src_bytes = bytes;
        bytes = new Uint8Array(length);
        // TODO: typed array function usage
        for (let i = 0; i < length; i += per_edit_length) {
            for (let k = 0; k < per_edit_length; k++) {
                bytes[i + k] = src_bytes[k];
            }
        }
    }

    textByteList_insertBytes(cursor_editPosition, bytes, /*offset*/ 0, /*length*/ length);
    // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
    if (styleBuffer_count !== 0) {
        styleBuffer_insertBytes(cursor_editPosition, new Uint8Array(bytes.length), 0, bytes.length);
    }

    for (var i = cursor_editIndexLine; i < lineEndPositionList_count; i++) {
        lineEndPositionList_data[i] += length;
    }

    sendTransaction_MessageKind_custom_edit_InsertLtr(cursor_editPosition, bytes);

    let editLengthVisual = length * ontab_visualWidth_perCharacter;
    if (ontab_visualWidth_perCharacter === 4) {
        editLengthVisual -= 4;
        let tabWidthOfFirstTab = cursor_editLengthVisual;
        editLengthVisual += tabWidthOfFirstTab;
    }

    trackingUint32MaxHeap.updateLength_diff(cursor_editIndexLine, editLengthVisual);
    if (trackingUint32MaxHeap.tryPooledPeek() &&
        (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
        longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
        longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
        requestAnimationFrame(drawHorizontalScrollbar);
    }

    indexLine_editOccurredOn = cursor_editIndexLine;

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

function finalizeEdit_IndentMore(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        render_do_IndentMore();
    }

    let startingIndex = indent_startingIndex;
    indent_startingIndex = 0;
    let SMALL_lineAndColumnIndices_indexLine = indent_SMALL_lineAndColumnIndices_indexLine;
    indent_SMALL_lineAndColumnIndices_indexLine = 0;

    let bytes = on_tab_bytes;
    const per_edit_length = bytes.length;

    let ORIGINAL_incrementBy = (startingIndex + 1 - SMALL_lineAndColumnIndices_indexLine) * per_edit_length;
    let incrementBy = ORIGINAL_incrementBy;

    let bytesLength = per_edit_length;

    if (cursor_edit_eventCount_occurred > 1) {
        ORIGINAL_incrementBy *= cursor_edit_eventCount_occurred;
        incrementBy *= cursor_edit_eventCount_occurred;
        bytesLength *= cursor_edit_eventCount_occurred;
        const src_bytes = bytes;
        bytes = new Uint8Array(bytesLength);
        // TODO: typed array function usage
        for (let i = 0; i < bytesLength; i += per_edit_length) {
            for (let k = 0; k < per_edit_length; k++) {
                bytes[i + k] = src_bytes[k];
            }
        }
    }

    let startingLinePos_end = editret_indentLess_startingLinePos_end;
    editret_indentLess_startingLinePos_end = 0;

    // # Determine the total count of text that will be inserted, prior to actually beginning the edit.
    // ...

    const perEdit_styleBuffer_changes = new Uint8Array(bytesLength);

    // # Descending indexLine loop:
    //     # Insert the text on the respective line.
    //     # Increment the entry in 'EDI_lineEndPositionList' for the respective line
    //     # There's a second (relative to this entire function) modification to the start positions of the tracked syntax list
    //     # Then, you immediately know the trackedSyntax that encompasses the insertion (if it exists), so you increment its length by the text inserted on that respective line.
    //     # Each loop you reduce incrementBy, because you're initial starting the loop knowing you will eventually insert 4 characters on every line.
    //         # thus, the first iteration of the loop you're increasing that line's end position by the length of text inserted per line by the amount of lines.
    //         # The next iteration is a smaller indexLine so you decrement because you have the insertion of one less line to consider.
    for (var lineI = startingIndex; lineI >= SMALL_lineAndColumnIndices_indexLine; lineI--) {
        ret_getLineBoundaryPositions_raw(lineI);
        const line_start = ret_getLineBoundaryPositions_start;

        // # Insert the text on the respective line.
        textByteList_insertBytes(line_start, bytes, 0 /*offset*/, bytesLength /*length*/);
        // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
        if (styleBuffer_count !== 0) {
            styleBuffer_insertBytes(line_start, perEdit_styleBuffer_changes, 0, bytesLength);
        }

        sendTransaction_MessageKind_custom_edit_InsertLtr(line_start, bytes);

        // # Increment the entry in 'EDI_lineEndPositionList' for the respective line
        lineEndPositionList_data[lineI] += incrementBy;

        // # Each loop you reduce incrementBy, because you're initial starting the loop knowing you will eventually insert 4 characters on every line.
        //     # thus, the first iteration of the loop you're increasing that line's end position by the length of text inserted per line by the amount of lines.
        //     # The next iteration is a smaller indexLine so you decrement because you have the insertion of one less line to consider.
        incrementBy -= bytesLength;
    }

    // # Any line that is not part of the selected set of lines, and is at a greater indexLine, needs to have their line end position entry updated.
    for (var lineI = startingIndex + 1; lineI < lineEndPositionList_count; lineI++) {
        lineEndPositionList_data[lineI] += ORIGINAL_incrementBy;
    }

    // Change large
    if (cursor_selectionEnd > cursor_selectionAnchor) {
        cursor_selectionEnd += ORIGINAL_incrementBy;
        cursor_selectionIndexEndColumn += bytesLength;
        cursor_selectionIndexEndColumnVISUAL += (4 * cursor_edit_eventCount_occurred);
    }
    else if (cursor_selectionAnchor > cursor_selectionEnd) {
        cursor_selectionAnchor += ORIGINAL_incrementBy;
        cursor_selectionIndexAnchorColumn += bytesLength;
        cursor_selectionIndexAnchorColumnVISUAL += (4 * cursor_edit_eventCount_occurred);
    }

    // Change small
    if (cursor_selectionEnd < cursor_selectionAnchor) {
        cursor_selectionEnd += bytesLength;
        cursor_selectionIndexEndColumn += bytesLength;
        cursor_selectionIndexEndColumnVISUAL += (4 * cursor_edit_eventCount_occurred);
    }
    else if (cursor_selectionAnchor < cursor_selectionEnd) {
        cursor_selectionAnchor += bytesLength;
        cursor_selectionIndexAnchorColumn += bytesLength;
        cursor_selectionIndexAnchorColumnVISUAL += (4 * cursor_edit_eventCount_occurred);
    }

    // 'startingIndex' is the larger index, the loop that this variable comes from goes in reverse.
    // This information doesn't matter much here but I'm ensuring an understanding incase the future necessitates it.
    //
    if (startingIndex === SMALL_lineAndColumnIndices_indexLine) {
        trackingUint32MaxHeap.updateLength_diff(cursor_editIndexLine, bytesLength * ontab_visualWidth_perCharacter);
        if (trackingUint32MaxHeap.tryPooledPeek() &&
            (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
            longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
            longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
            requestAnimationFrame(drawHorizontalScrollbar);
        }
    }

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

function finalizeEdit_IndentLess(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        render_do_IndentLess();
    }

    let startingIndex = indent_startingIndex;
    indent_startingIndex = 0;
    let SMALL_lineAndColumnIndices_indexLine = indent_SMALL_lineAndColumnIndices_indexLine;
    indent_SMALL_lineAndColumnIndices_indexLine = 0;

    // !!!!!! watch out for the big breaks when hitting a tab presuming that_four is 4
    let maxVirtualColumnIndex = 4;
    maxVirtualColumnIndex *= cursor_edit_eventCount_occurred;
    let largestRank = cursor_edit_eventCount_occurred;

    // loop over the lines to sum the "amount" of whitespace being removed
    let DETERMINE_decrementBy = 0;
    for (var lineI = SMALL_lineAndColumnIndices_indexLine; lineI <= startingIndex; lineI++) {
        ret_getLineBoundaryPositions_raw(lineI);
        const line_start = ret_getLineBoundaryPositions_start;
        let lastValidIndexColumn = getLastValidIndexColumn_raw(lineI);
        let upperLimitIndexColumn;
        if (lastValidIndexColumn > maxVirtualColumnIndex) {
            upperLimitIndexColumn = maxVirtualColumnIndex;
        }
        else {
            upperLimitIndexColumn = lastValidIndexColumn;
        }
        let seenSpaceCount = 0;
        let rank = 0;
        outer: for (var i = 0; i < upperLimitIndexColumn; i++) {

            if (rank >= largestRank) break outer; // "case '\t':" has this as well.

            // if you walked the text without hitting the maximum rank it isn't an issue.
            // rank is just a means of short circuiting any weird combinations of spaces and tabs.
            // (TODO: maybe I should believe in tab stops.)

            // TODO: Why are you getting the text from the bytes here rather than using the bytes?
            const byte = textByteList_bytes[line_start + i];
            switch (byte) {
                case 32 /*CONST_EDI_ASCII_SPACE*/:
                    seenSpaceCount++;
                    DETERMINE_decrementBy++;
                    if (seenSpaceCount % 4 === 0) {
                        // avoid a number that could approach infinity because I don't understand how machines compute division/modulo
                        // and I assume that it is easier to keep 'seenSpaceCount' at [0, 4] than compute division/modulo on very large numbers.
                        seenSpaceCount = 0;
                        rank++;
                    }
                    break;
                case 9 /*CONST_ASCII_TAB*/:
                    if (seenSpaceCount > 0) {
                        rank++;
                        seenSpaceCount = 0;
                    }
                    if (rank >= largestRank) break outer;
                    DETERMINE_decrementBy++;
                    rank++;
                    break;
                default:
                    break outer;
            }
        }
    }

    // Remember the total whitespace removed
    let ORIGINAL_decrementBy = DETERMINE_decrementBy;
    let decrementBy = ORIGINAL_decrementBy;

    let mostRecent_decrementedVisualWidthAbsolute = 0;
    
    let largeLineByteDiff = 0;
    let largeLineByteDiffVisual = 0;

    let smallLineByteDiff = 0;
    let smallLineByteDiffVisual = 0;

    for (var lineI = startingIndex; lineI >= SMALL_lineAndColumnIndices_indexLine; lineI--) {
        mostRecent_decrementedVisualWidthAbsolute = 0;
        let innerRemoveCount = 0;
        ret_getLineBoundaryPositions_raw(lineI);
        const line_start = ret_getLineBoundaryPositions_start;
        let lastValidIndexColumn = getLastValidIndexColumn_raw(lineI);
        let upperLimitIndexColumn;
        if (lastValidIndexColumn > maxVirtualColumnIndex) {
            upperLimitIndexColumn = maxVirtualColumnIndex;
        }
        else {
            upperLimitIndexColumn = lastValidIndexColumn;
        }

        let seenSpaceCount = 0;
        let rank = 0;
        outer: for (var i = 0; i < upperLimitIndexColumn; i++) {

            if (rank >= largestRank) break outer; // "case '\t':" has this as well.

            // if you walked the text without hitting the maximum rank it isn't an issue.
            // rank is just a means of short circuiting any weird combinations of spaces and tabs.
            // (TODO: maybe I should believe in tab stops.)

            const byte = textByteList_bytes[line_start + i];
            switch (byte) {
                case 32 /*CONST_EDI_ASCII_SPACE*/:
                    seenSpaceCount++;
                    innerRemoveCount++;
                    mostRecent_decrementedVisualWidthAbsolute++;
                    if (seenSpaceCount % 4 === 0) {
                        // avoid a number that could approach infinity because I don't understand how machines compute division/modulo
                        // and I assume that it is easier to keep 'seenSpaceCount' at [0, 4] than compute division/modulo on very large numbers.
                        seenSpaceCount = 0;
                        rank++;
                    }
                    break;
                case 9 /*CONST_ASCII_TAB*/:
                    if (seenSpaceCount > 0) {
                        rank++;
                        seenSpaceCount = 0;
                    }
                    if (rank >= largestRank) break outer;
                    innerRemoveCount++;
                    mostRecent_decrementedVisualWidthAbsolute += 4 - (mostRecent_decrementedVisualWidthAbsolute % 4);
                    rank++;
                    break;
                default:
                    break outer;
            }
        }

        textByteList_removeAt(line_start, innerRemoveCount);
        // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
        if (styleBuffer_count !== 0) {
            styleBuffer_removeAt(line_start, innerRemoveCount);
        }

        sendTransaction_MessageKind_custom_edit_Remove(line_start, innerRemoveCount);

        lineEndPositionList_data[lineI] -= decrementBy;

        decrementBy -= innerRemoveCount;

        if (lineI === startingIndex) {
            largeLineByteDiff = innerRemoveCount;
            largeLineByteDiffVisual = mostRecent_decrementedVisualWidthAbsolute;
        } // is an if if
        if (lineI === SMALL_lineAndColumnIndices_indexLine) {
            smallLineByteDiff = innerRemoveCount;
            smallLineByteDiffVisual = mostRecent_decrementedVisualWidthAbsolute;
        }
    }

    for (var lineI = startingIndex + 1; lineI < lineEndPositionList_count; lineI++) {
        lineEndPositionList_data[lineI] -= ORIGINAL_decrementBy;
    }

    // Change large
    if (cursor_selectionEnd > cursor_selectionAnchor) {
        cursor_selectionEnd -= ORIGINAL_decrementBy;
        cursor_selectionIndexEndColumn -= largeLineByteDiff;
        cursor_selectionIndexEndColumnVISUAL -= largeLineByteDiffVisual;
    }
    else if (cursor_selectionAnchor > cursor_selectionEnd) {
        cursor_selectionAnchor -= ORIGINAL_decrementBy;
        cursor_selectionIndexAnchorColumn -= largeLineByteDiff;
        cursor_selectionIndexAnchorColumnVISUAL -= largeLineByteDiffVisual;
    }

    // Change small
    if (cursor_selectionEnd < cursor_selectionAnchor) {
        cursor_selectionEnd -= smallLineByteDiff;
        cursor_selectionIndexEndColumn -= smallLineByteDiff;
        cursor_selectionIndexEndColumnVISUAL -= smallLineByteDiffVisual;
    }
    else if (cursor_selectionAnchor < cursor_selectionEnd) {
        cursor_selectionAnchor -= smallLineByteDiff;
        cursor_selectionIndexAnchorColumn -= smallLineByteDiff;
        cursor_selectionIndexAnchorColumnVISUAL -= smallLineByteDiffVisual;
    }

    // 'startingIndex' is the larger index, the loop that this variable comes from goes in reverse.
    // This information doesn't matter much here but I'm ensuring an understanding incase the future necessitates it.
    //
    if (startingIndex === SMALL_lineAndColumnIndices_indexLine) {
        trackingUint32MaxHeap.updateLength_diff(cursor_editIndexLine, -1 * mostRecent_decrementedVisualWidthAbsolute);
        if (trackingUint32MaxHeap.tryPooledPeek() &&
            (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
            longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
            longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
            requestAnimationFrame(drawHorizontalScrollbar);
        }
    }

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

/** TODO: the finalize for paste is also very bad, not just the event/render */
function finalizeEdit_Paste(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        render_do_DuplicateOrPaste();
    }

    let content = cursor_paste_clipboardContent_string;

    let linesInsertedCount = cursor_paste_clipboardContent_totalLineEndCount;
    let insertionLength = cursor_paste_clipboardContent_string.length;

    let editLengthVisual = 0;

    ret_getLineAndColumnIndices_raw(cursor_editPosition);
    ret_getLineBoundaryPositions_raw(ret_getLineAndColumnIndices_indexLine);
    ret_getIndexFromColumn_RESET(cursor_editIndexColumn, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
    let columnVisual = ret_getIndexFromX_visualColumns;

    textByteList_insertBytes(cursor_editPosition, cursor_paste_clipboardContent_bytes, 0, cursor_paste_clipboardContent_bytes.length);
    // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
    if (styleBuffer_count !== 0) {
        styleBuffer_insertBytes(cursor_editPosition, cursor_paste_clipboardContent_bytes, 0, cursor_paste_clipboardContent_bytes.length);
    }

    for (var i = cursor_editIndexLine /*+ linesInsertedCount*/; i < lineEndPositionList_count; i++) {
        lineEndPositionList_data[i] += insertionLength;
    }

    sendTransaction_MessageKind_custom_edit_InsertLtr(cursor_editPosition, cursor_paste_clipboardContent_bytes);

    indexLine_editOccurredOn = cursor_editIndexLine;
    // TODO: 'cursor_paste_clipboardContent_arrayLineVisualLengths[0]' is wrong
    trackingUint32MaxHeap.updateLength_diff(indexLine_editOccurredOn, cursor_paste_clipboardContent_arrayLineVisualLengths[0]);
    if (trackingUint32MaxHeap.tryPooledPeek() &&
        (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
        longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
        longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
        requestAnimationFrame(drawHorizontalScrollbar);
    }

    // it's the same logic as the enter key
    // I need to get there in phases though
    //
    for (let i = 0; i < cursor_paste_clipboardContent_arrayLinePositions_OFFSETS.length - 1; i++) {
        let linePosition = cursor_editPosition + cursor_paste_clipboardContent_arrayLinePositions_OFFSETS[i];
        let lineVisualLength = cursor_paste_clipboardContent_arrayLineVisualLengths[i + 1]; // TODO: 'cursor_paste_clipboardContent_arrayLineVisualLengths[0]' is wrong
        lineEndPositionList_insert(cursor_editIndexLine + i, linePosition, lineVisualLength);
    }

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

function finalizeEdit_Duplicate(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        render_do_DuplicateOrPaste();
    }

    let small = editret_cursor_duplicate_small;
    let length = editret_cursor_duplicate_length;

    editret_cursor_duplicate_small = 0;
    editret_cursor_duplicate_length = 0;

    let linesInsertedCount = cursor_duplication_totalLineEndCount;
    let insertionLength = cursor_duplication_bytes.length;

    let editLengthVisual = 0;

    // it's stored at +1

    // TODO: The state that is retrieved via this paragraph of code I think already exists in this function somewhere. i.e.: needs optimization (remove redundancy)
    ret_getLineAndColumnIndices_raw(cursor_editPosition);
    ret_getLineBoundaryPositions_raw(ret_getLineAndColumnIndices_indexLine);
    ret_getIndexFromColumn_RESET(cursor_editIndexColumn, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
    let columnVisual = ret_getIndexFromX_visualColumns;

    textByteList_duplicateWithin(small, cursor_editPosition, length);
    // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
    if (styleBuffer_count !== 0) {
        styleBuffer_insertBytes(cursor_editPosition, new Uint8Array(length), 0, length);
    }

    for (var i = cursor_editIndexLine /*+ linesInsertedCount*/; i < lineEndPositionList_count; i++) {
        lineEndPositionList_data[i] += insertionLength;
    }

    sendTransaction_MessageKind_custom_edit_InsertLtr(cursor_editPosition, cursor_duplication_bytes);

    indexLine_editOccurredOn = cursor_editIndexLine;
    // TODO: 'cursor_duplication_arrayLineVisualLengths[0]' is wrong
    trackingUint32MaxHeap.updateLength_diff(indexLine_editOccurredOn, cursor_duplication_arrayLineVisualLengths[0]);
    if (trackingUint32MaxHeap.tryPooledPeek() &&
        (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
        longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
        longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
        requestAnimationFrame(drawHorizontalScrollbar);
    }

    // it's the same logic as the enter key
    // I need to get there in phases though
    //
    for (let i = 0; i < cursor_duplication_arrayLinePositions_OFFSETS.length - 1; i++) {
        let linePosition = cursor_editPosition + cursor_duplication_arrayLinePositions_OFFSETS[i];
        let lineVisualLength = cursor_duplication_arrayLineVisualLengths[i + 1]; // TODO: 'cursor_duplication_arrayLineVisualLengths[0]' is wrong
        lineEndPositionList_insert(cursor_editIndexLine + i, linePosition, lineVisualLength);
    }

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

function finalizeEdit_DeleteLtr_BackspaceRtl_RemoveTextNoBatching(indexLine_editOccurredOn) {
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        if (cursor_editKind === 4 /*EditKind.RemoveTextNoBatching*/) {
            render_do_RemoveSelection();
        }
        else if (cursor_editKind === 2 /*EditKind.DeleteLtr*/) {
            render_do_Delete();
        }
        else if (cursor_editKind === 3 /*EditKind.BackspaceRtl*/) {
            render_do_Backspace();
        }
    }

    // TODO: surely u'd get this before doing the edit?
    let startLineAndColumnIndices_indexLine;
    let startLineAndColumnIndices_indexColumn;
    if (cursor_editKind === 4 /*EditKind.RemoveTextNoBatching*/) {
        startLineAndColumnIndices_indexLine = cursor_editIndexLine;
        startLineAndColumnIndices_indexColumn = cursor_editIndexColumn;
    }
    else {
        ret_getLineAndColumnIndices_raw(cursor_editPosition);
        startLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
        startLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    }
    let endLineAndColumnIndices_indexLine;
    let endLineAndColumnIndices_indexColumn;
    if (cursor_editKind === 4 /*EditKind.RemoveTextNoBatching*/) {
        endLineAndColumnIndices_indexLine = cursor_END_editIndexLine;
        endLineAndColumnIndices_indexColumn = cursor_END_editIndexColumn;
    }
    else {
        ret_getLineAndColumnIndices_raw(cursor_editPosition + cursor_editLength_characters);
        endLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
        endLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    }

    if (cursor_editLineFeedCount > 0) {
        let count = 0;
        let lastMatchedIndexLine = 0;
        for (let i = PENDING_lineEndPositionList_PENDING_count - 1; i >= 0; i--) {
            let lineEndPos = PENDING_lineEndPositionList_PENDING_data[i];
            if (cursor_editPosition <= lineEndPos && cursor_editPosition + cursor_editLength_characters > lineEndPos) {
                ret_getLineAndColumnIndices_raw(lineEndPos);
                lastMatchedIndexLine = ret_getLineAndColumnIndices_indexLine;
                count++;
                PENDING_lineEndPositionList_PENDING_removeAt(i, 1);
            }
            else if (cursor_editPosition > lineEndPos) {
                break;
            }
        }
        if (count > 0) {
            lineEndPositionList_removeAt(lastMatchedIndexLine, count);
        }
    }
    for (let i = lineEndPositionList_count - 1; i >= 0; i--) {
        if (cursor_editPosition < lineEndPositionList_data[i]) {
            lineEndPositionList_data[i] -= cursor_editLength_characters;
        }
        else {
            if (i === lineEndPositionList_count - 1) {
                indexLine_editOccurredOn = i;
            }
            else {
                indexLine_editOccurredOn = i + 1;
            }
            break;
        }
    }

    textByteList_removeAt(cursor_editPosition, cursor_editLength_characters);
    // TODO: ensure 'styleBuffer' count has 'cursor_editPosition' in range / ensure it is equal with 'textByteList' count/capacity?
    if (styleBuffer_count !== 0) {
        styleBuffer_removeAt(cursor_editPosition, cursor_editLength_characters);
    }

    sendTransaction_MessageKind_custom_edit_Remove(cursor_editPosition, cursor_editLength_characters);

    if (startLineAndColumnIndices_indexLine === endLineAndColumnIndices_indexLine) {
        trackingUint32MaxHeap.updateLength_diff(cursor_editIndexLine, -1 * cursor_editLengthVisual);
        if (trackingUint32MaxHeap.tryPooledPeek() &&
            (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
            longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
            longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
            requestAnimationFrame(drawHorizontalScrollbar);
        }
    }

    finalizeEdit_ClearEditState();

    return indexLine_editOccurredOn;
}

/** This function needs the 'cursor_editKind' that was finalized, and will set it to 'EditKind.None' internally, so don't do it yourself within a specific finalizeEdit function. */
function finalizeEdit_ClearEditState() {

    if (cursor_editKind !== 9 /*EditKind.Paste*/) {
        // TODO: You can over time have this be a longer living cache but for now just get accuracy while still allowing me to paste, move cursor, paste, move cursor, etc...
        cursor_paste_clipboardContent_string = null;
        cursor_paste_clipboardContent_bytes = null;
        cursor_paste_clipboardContent_arrayLinePositions_OFFSETS = null;
        cursor_paste_clipboardContent_arrayLineVisualLengths = null;
        clipboard_may_have_changed = true;
        cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = null;
    }

    if (true) { // if true to explicitly point out the pattern matching of the above and that this one intentionally will always clear.
        duplication_may_have_changed = 1;
        //EDI_cursor_EDI_duplication_string = null;
        cursor_duplication_bytes = null;
        cursor_duplication_totalLineEndCount = 0;
        cursor_duplication_arrayLinePositions_OFFSETS = null;
        cursor_duplication_arrayLineVisualLengths = null;
        //cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = null;
    }

    if (cursor_editKind === 6 /*EditKind.IndentMore*/) {
        indent_largeSelectionOffset = 0;
        indent_smallSelectionOffset = 0;
    }
    
    if (cursor_editKind === 7 /*EditKind.IndentLess*/) {
        indent_less_remember_column_indices = null;
        indent_largeSelectionOffset = 0;
        indent_smallSelectionOffset = 0;
    }

    cursor_editKind = 0 /*EditKind.None*/;
    cursor_editLength_characters = 0;
    cursor_editLengthVisual = 0;
    cursor_editPosition = 0;
    cursor_editIndexLine = 0;
    cursor_editIndexColumn = 0;

    cursor_edit_eventCount_occurred = 0;
    cursor_edit_eventCount_drawn = 0;
    cursor_edit_eventCount_drawingStateContinuationValue = 0;

    cursor_END_editIndexLine = 0;
    cursor_END_editIndexColumn = 0;
    cursor_textInsertionBufferCount = 0;
    cursor_editLineFeedCount = 0;
    PENDING_lineEndPositionList_PENDING_count = 0;

    // TODO: You do indeed have to clear this because of ctrl or shift cases of enter.
    cursor_enterKeyEventKind = 0 /*EnterKeyEventKind.None: 0*/;

    // TODO: I want to put these in the paste case directly and above the 'finalizeEdit_ClearEditState' invocation...
    // ...but 'cursor_clear' needs to "clear an unfinalized edit" (I think that would be the sensible behavior at least)...
    // ...and I'm not currently doing this, but maybe you could simplify that by invoking 'finalizeEdit_ClearEditState' rather...
    // ...than duplicating the logic?
    cursor_enterKey_newLinePlusIndentation_byteList = null;
    cursor_cached_indentation_string = null;

    cursor_edit_flagLineChanged = 0;
}

/** modification of Google AI Overview "javascript count of digits" */
function positiveNumbersOnly_countDigitsLoop(number) {
    if (number <= 0) return 1;
    let count = 0;

    while (number > 0) {
        number = Math.floor(number / 10); // Remove the last digit
        count++;
    }

    return count;
}

function getCharacterPrevious_KIND(indexColumn, positionIndex) {
    if (indexColumn !== 0) {
        return CHAR_KIND_TABLE[textByteList_bytes[positionIndex - 1]];
    }
    else {
        return 0 /*CharacterKind.None: 0*/;
    }
}

function getCharacterCurrent_KIND(indexColumn, positionIndex, lineEnd) {
    if (indexColumn < lineEnd) {
        return CHAR_KIND_TABLE[textByteList_bytes[positionIndex]];
    }
    else {
        return 0 /*CharacterKind.None: 0*/;
    }
}

/**
 * 'ret_' will overwrite one another do not mix the function invocations without having read the values first
 * 
 * Returns 'true' if success otherwise 'false' the "return" values are indexLine, and indexColumn; which are stored in 'fieldBuffer.js'
 * as 'ret_getLineAndColumnIndices_indexLine = indexLine;' and 'ret_getLineAndColumnIndices_indexColumn = indexColumn;'.
 * 
 * TODO: Local variables for this looping logic?
 */
function ret_getLineAndColumnIndices_raw(positionIndex) {
    let left = 0;
    let right = lineEndPositionList_count - 1;

    let indexLine = -1;
    let indexColumn = -1;

    const local_lineEndPositionList_data = lineEndPositionList_data;

    while (left <= right) {
        const mid = Math.floor((left + right) / 2);

        if (local_lineEndPositionList_data[mid] >= positionIndex) {
            indexLine = mid;

            if (local_lineEndPositionList_data[mid] === positionIndex) {
                break;
            }

            right = mid - 1;
        }
        else if (local_lineEndPositionList_data[mid] < positionIndex) {
            left = mid + 1;
        }
        else {
            return false; // NaN
        }
    }

    if (indexLine === -1) {
        return false;
        //return {
        //  indexLine: 0,
        //  indexColumn: 0,  
        //};
    }

    if (indexLine === 0) {
        indexColumn = positionIndex;
    }
    else {
        indexColumn = positionIndex - (local_lineEndPositionList_data[indexLine - 1] + 1);
    }

    ret_getLineAndColumnIndices_indexLine = indexLine;
    ret_getLineAndColumnIndices_indexColumn = indexColumn;
    return true;
}

function getLastValidIndexColumn_raw(indexLine) {
    if (indexLine < lineEndPositionList_count) {
        if (indexLine === 0) {
            return lineEndPositionList_data[indexLine] - 0;
        }
        else {
            return lineEndPositionList_data[indexLine] - (lineEndPositionList_data[indexLine - 1] + 1);
        }
    }
    return 0;
}

/**
 * 'ret_' will overwrite one another do not mix the function invocations without having read the values first
 * 
 * 'ret_getLineBoundaryPositions_start' is the position of the first character on that line.
 * 
 * 'ret_getLineBoundaryPositions_end' is the position of the "line end" (i.e.: ascii code for '\n' or EOF).
 * 
 * The inclusivity/exclusivity is in reference to whether the position
 * points to non-line-end-text that exists on the line
 * 
 * NOTE: In performance critical sections this code is explicitly inlined and modified to be as performant as it seemingly can get for that specific section of code.
 * 
 * @returns nothing: the results are stored in 'ret_getLineBoundaryPositions_start' inclusive and 'ret_getLineBoundaryPositions_end' exclusive.
 */
function ret_getLineBoundaryPositions_raw(indexLine) {
    if (indexLine < lineEndPositionList_count) {
        if (indexLine === 0) {
            ret_getLineBoundaryPositions_start = 0;
            ret_getLineBoundaryPositions_end = lineEndPositionList_data[indexLine] - 0;
            return;
        }
        else {
            ret_getLineBoundaryPositions_start = lineEndPositionList_data[indexLine - 1] + 1;
            ret_getLineBoundaryPositions_end = lineEndPositionList_data[indexLine];
            return;
        }
    }
    ret_getLineBoundaryPositions_start = 0;
    ret_getLineBoundaryPositions_end = 0;
}

function getLineStart_pos_raw(indexLine) {
    if (indexLine < lineEndPositionList_count) {
        if (indexLine === 0) {
            return 0;
        }
        else {
            return (lineEndPositionList_data[indexLine - 1] + 1);
        }
    }
    return 0;
}

function getLineEnd_pos_raw(indexLine) {
    if (indexLine < lineEndPositionList_count) {
        if (indexLine === 0) {
            return lineEndPositionList_data[indexLine] - 0;
        }
        else {
            return lineEndPositionList_data[indexLine];
        }
    }
    return 0;
}

function getPositionIndex_Overload(indexLine, indexColumn) {
    return getLineStart_pos_raw(indexLine) + indexColumn;
}

/**
 * @returns 
 */
export function EDI_getPositionIndex_cursor_raw() {
    return getLineStart_pos_raw(cursor_indexLine) + cursor_indexColumn;
}

/**
 * TODO: Reduce the amount of redundant drawing of lines that haven't changed in the selection logic.
*/
function getEntireLineVisualWidth(lineStart, lineEnd) {
    let indexColumn = 0;
    let visualColumns = 0;
    let positionIndex = lineStart;

    while (positionIndex < lineEnd) {
        let charLength = 1;

        if (textByteList_bytes[positionIndex] === 9 /*CONST_ASCII_TAB*/) {
            charLength = 4 - (visualColumns % 4);
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    return visualColumns;
}

function set_indexColumn_and_visualColumn_relativeTo_storedVisualWidth(lineStart, lineEnd) {
    let indexColumn = 0;
    let visualColumns = 0;
    let positionIndex = lineStart;
    let charWidth = EDI_characterWidth;
    let rx = cursor_STORED_visualWidth * charWidth;

    while (positionIndex < lineEnd) {
        let charLength = 1;

        if (textByteList_bytes[positionIndex] === 9 /*CONST_ASCII_TAB*/) {
            charLength = 4 - (visualColumns % 4);
        }

        // Calculate pixel boundaries for the current character
        const charLeftX = visualColumns * charWidth;
        const charRightX = (visualColumns + charLength) * charWidth;
        const charMidpointX = charLeftX + (charRightX - charLeftX) / 2;

        // If the click is before the midpoint of this character/tab, target this index
        if (rx < charMidpointX) {
            cursor_indexColumn = indexColumn;
            cursorVisualColumnIndex = visualColumns;
            return;
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    // If clicked past the end of the line text
    cursor_indexColumn = indexColumn;
    cursorVisualColumnIndex = visualColumns;
}

/**
 * 'ret_' will overwrite one another do not mix the function invocations without having read the values first
 * 
 * 'ret_getIndexFromX_indexColumn'
 * 
 * 'ret_getIndexFromX_visualColumns'
 * 
 * @returns nothing: the results are stored in 'ret_getIndexFromX_indexColumn' and 'ret_getIndexFromX_visualColumns'.
 */
function ret_getIndexFromColumn_sameLine_newRxIsLarger(targetColumn, lineStart, lineEnd, startColumn, startVisualColumns) {
    let indexColumn = startColumn;
    let visualColumns = startVisualColumns;
    let positionIndex = lineStart + startColumn;
    let charWidth = EDI_characterWidth;

    while (positionIndex < lineEnd) {
        let charLength = 1;

        if (textByteList_bytes[positionIndex] === 9 /*CONST_ASCII_TAB*/) {
            charLength = 4 - (visualColumns % 4);
        }

        // Calculate pixel boundaries for the current character
        const charLeftX = visualColumns * charWidth;
        const charRightX = (visualColumns + charLength) * charWidth;

        // If the click is before the midpoint of this character/tab, target this index
        if (targetColumn === indexColumn) {
            ret_getIndexFromX_indexColumn = indexColumn;
            ret_getIndexFromX_visualColumns = visualColumns;
            return;
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    // If clicked past the end of the line text
    ret_getIndexFromX_indexColumn = indexColumn;
    ret_getIndexFromX_visualColumns = visualColumns;
}

/**
 * 'ret_' will overwrite one another do not mix the function invocations without having read the values first
 * 
 * 'ret_getIndexFromX_indexColumn'
 * 
 * 'ret_getIndexFromX_visualColumns'
 * 
 * @returns nothing: the results are stored in 'ret_getIndexFromX_indexColumn' and 'ret_getIndexFromX_visualColumns'.
 */
function ret_getIndexFromColumn_RESET(targetColumn, lineStart, lineEnd) {
    let indexColumn = 0;
    let visualColumns = 0;
    let positionIndex = lineStart;

    while (positionIndex < lineEnd) {
        let charLength = 1;

        if (textByteList_bytes[positionIndex] === 9 /*CONST_ASCII_TAB*/) {
            charLength = 4 - (visualColumns % 4);
        }

        // If the click is before the midpoint of this character/tab, target this index
        if (targetColumn === indexColumn) {
            ret_getIndexFromX_indexColumn = indexColumn;
            ret_getIndexFromX_visualColumns = visualColumns;
            return;
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    // If clicked past the end of the line text
    ret_getIndexFromX_indexColumn = indexColumn;
    ret_getIndexFromX_visualColumns = visualColumns;
}

/**
 * 'ret_' will overwrite one another do not mix the function invocations without having read the values first
 * 
 * 'ret_getIndexFromX_indexColumn'
 * 
 * 'ret_getIndexFromX_visualColumns'
 * 
 * @returns nothing: the results are stored in 'ret_getIndexFromX_indexColumn' and 'ret_getIndexFromX_visualColumns'.
 */
function ret_getIndexFromX_RESET(rx, lineStart, lineEnd) {
    let indexColumn = 0;
    let visualColumns = 0;
    let positionIndex = lineStart;
    let charWidth = EDI_characterWidth;

    while (positionIndex < lineEnd) {
        let charLength = 1;

        if (textByteList_bytes[positionIndex] === 9 /*CONST_ASCII_TAB*/) {
            charLength = 4 - (visualColumns % 4);
        }

        // Calculate pixel boundaries for the current character
        const charLeftX = visualColumns * charWidth;
        const charRightX = (visualColumns + charLength) * charWidth;
        const charMidpointX = charLeftX + (charRightX - charLeftX) / 2;

        // If the click is before the midpoint of this character/tab, target this index
        if (rx < charMidpointX) {
            ret_getIndexFromX_indexColumn = indexColumn;
            ret_getIndexFromX_visualColumns = visualColumns;
            return;
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    // If clicked past the end of the line text
    ret_getIndexFromX_indexColumn = indexColumn;
    ret_getIndexFromX_visualColumns = visualColumns;
}

/** 'ret_' will overwrite one another do not mix the function invocations without having read the values first */
function ret_getIndexFromX_sameLine_newRxIsLarger(goalRx, lineStart, lineEnd, startColumn, startVisualColumns) {
    let indexColumn = startColumn;
    let visualColumns = startVisualColumns;
    let positionIndex = lineStart + startColumn;
    let charWidth = EDI_characterWidth;

    while (positionIndex < lineEnd) {
        let charLength = 1;

        if (textByteList_bytes[positionIndex] === 9 /*CONST_ASCII_TAB*/) {
            charLength = 4 - (visualColumns % 4);
        }

        // Calculate pixel boundaries for the current character
        const charLeftX = visualColumns * charWidth;
        const charRightX = (visualColumns + charLength) * charWidth;
        const charMidpointX = charLeftX + (charRightX - charLeftX) / 2;

        // If the click is before the midpoint of this character/tab, target this index
        if (goalRx < charMidpointX) {
            ret_getIndexFromX_indexColumn = indexColumn;
            ret_getIndexFromX_visualColumns = visualColumns;
            return;
        }

        visualColumns += charLength;
        positionIndex++;
        indexColumn++;
    }

    // If clicked past the end of the line text
    ret_getIndexFromX_indexColumn = indexColumn;
    ret_getIndexFromX_visualColumns = visualColumns;
}

/**
 * 'ret_' will overwrite one another do not mix the function invocations without having read the values first
 * 
 * 'ret_getIndexFromX_indexColumn'
 * 
 * 'ret_getIndexFromX_visualColumns'
 * 
 * @returns nothing: the results are stored in 'ret_getIndexFromX_indexColumn' and 'ret_getIndexFromX_visualColumns'.
 */
function ret_getIndexFromX_sameLine_newRxIsSmaller(goalRx, lineStart, startColumn, startVisualColumns) {
    let indexColumn = startColumn;
    let visualColumns = startVisualColumns;
    let positionIndex = lineStart + startColumn;
    let charWidth = EDI_characterWidth;

    while (positionIndex >= lineStart && positionIndex > 0) {
        let charLength = 1;

        if (textByteList_bytes[positionIndex - 1] === 9 /*CONST_ASCII_TAB*/) {
            charLength = 4 - (visualColumns % 4);
        }

        // Calculate pixel boundaries for the current character
        const charLeftX = (visualColumns - charLength) * charWidth;
        const charRightX = (visualColumns) * charWidth;
        const charMidpointX = charLeftX + (charRightX - charLeftX) / 2;

        // If the click is before the midpoint of this character/tab, target this index
        if (goalRx >= charMidpointX) {
            ret_getIndexFromX_indexColumn = indexColumn;
            ret_getIndexFromX_visualColumns = visualColumns;
            return;
        }

        visualColumns -= charLength;
        positionIndex--;
        indexColumn--;
    }

    // If clicked past the end of the line text
    ret_getIndexFromX_indexColumn = indexColumn;
    ret_getIndexFromX_visualColumns = visualColumns;
}

/**
 * This clears the cursor's selection.
 */
export function EDI_moveCursor_position(intValue) {
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        // TODO: Timing issue, someone typing while they scroll
        finalizeEdit();
    }
    ret_getLineAndColumnIndices_raw(intValue);
    let lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
    let lineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    moveCursor_indexLine_indexColumn(lineAndColumnIndices_indexLine, lineAndColumnIndices_indexColumn);
}

/**
 * This clears the cursor's selection.
 */
function moveCursor_indexLine_indexColumn(indexLine, indexColumn) {
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        // TODO: Timing issue, someone typing while they scroll
        finalizeEdit();
    }

    if (indexLine > lineEndPositionList_count) {
        indexLine = lineEndPositionList_count - 1;
    }

    let lastValidIndexColumn = getLastValidIndexColumn_raw(indexLine);

    if (indexColumn > lastValidIndexColumn) {
        cursor_indexColumn = lastValidIndexColumn;
    }
    else {
        cursor_indexColumn = indexColumn;
    }

    cursor_indexLine = indexLine;

    ret_getLineBoundaryPositions_raw(cursor_indexLine);
    const lineStart = ret_getLineBoundaryPositions_start;
    const lineEnd = ret_getLineBoundaryPositions_end;
    ret_getIndexFromColumn_RESET(cursor_indexColumn, lineStart, lineEnd);
    cursorVisualColumnIndex = ret_getIndexFromX_visualColumns;

    // TODO: selectionAnchor = selectionEnd; drawCursor(/*NOTscrollCursorIntoView*/ false); # being the way to clear a selection should be documented / wrapped by a method for ease of use / readability?
    cursor_selectionAnchor = cursor_selectionEnd;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

/**
 * It will read the entire indentation regardless of cursor column position.
 * 
 * Returns the 'endExclusiveIndentationIndexColumn' of the indentation i.e.: "the column index that exclusively ends the indentation.".
 * Sets the state for:
 * - cursor_cached_indentation_string
 */
function measureEndExclusiveIndentationIndexColumn() {
    let upperLimitIndexColumn = getLastValidIndexColumn_raw(cursor_indexLine);
    ret_getLineBoundaryPositions_raw(cursor_indexLine);
    const line_start = ret_getLineBoundaryPositions_start;

    let count = 0;
    let indentation_string_visualWidth = 0;

    // Currently an enter key press only batches with other enter key presses so either the edit is finalized or the indentation was already cached and thus this code wouldn't run,
    // i.e.: you can read directly from the byte array without worrying about a pending edit.
    outer: for (var i = 0; i < upperLimitIndexColumn; i++) {
        switch (textByteList_bytes[line_start + i]) {
            case 32 /*CONST_EDI_ASCII_SPACE*/:
                indentation_string_visualWidth++;
                count++;
                break;
            case 9 /*CONST_ASCII_TAB*/:
                indentation_string_visualWidth += 4;
                count++;
                break;
            default:
                break outer;
        }
    }

    cursor_cached_indentation_string_visualWidth = indentation_string_visualWidth;

    return count;
}

function lineWasInsertedValidateGutter(lineCount) {
    if (drawGutter_Width(lineCount)) {
        // If true then you need to also draw the dependent UI
        EDI_render_request(18 /*RenderKind.Cursor_n*/);
        drawHorizontalScrollbar();
    }
}

/**
 * TODO: repeated duplications of the same extremely large selection might benefit from temporary caching of this functions result.
 * 
 * textonly is in reference to conversion of the raw storage of the text editor such that all line feeds get returned as as lineEndString rather than the internal representation of '\n'.
 * 
 * @returns {string}
 */
function decode_textonly(start, length) {
    if (length <= 0) {
        return '';
    }

    let end = start + length;

    let decodedText = decoder.decode(textByteList_bytes.subarray(start, end));
    if (!lineEndString) {
        lineEndString = '\n';
    }
    if (lineEndString !== '\n') {
        decodedText = decodedText.replaceAll('\n', lineEndString);
    }

    return decodedText;
}

/**
 * @param {*} editKind 
 * @param {*} editPosition 
 * @param {*} editLength 
 */
function startEdit(editKind, editPosition, editLength) {
    cursor_editKind = editKind;
    cursor_editPosition = editPosition;
    cursor_editIndexLine = cursor_indexLine;
    cursor_editIndexColumn = cursor_indexColumn;
    cursor_editLength_characters = editLength;
}

function autocomplete_get_filter() {
    let wordToLeftOfCursor = '';
    if (cursor_editKind === 0 /*EditKind.None*/ || cursor_editKind === 1 /*EditKind.InsertLtr*/) {
        // TODO: this is just to say 'cursor_editIndexColumn'? (in the case of 'EditKind.InsertLtr')
        let columnNoEdit = cursor_indexColumn - cursor_editLength_characters;
        if (columnNoEdit > 0) {
            let position = EDI_getPositionIndex_cursor_raw() - cursor_editLength_characters;
            let typeOfLeftCharacter = getCharacterPrevious_KIND(columnNoEdit, position);
            if (typeOfLeftCharacter === 3 /*CharacterKind.LetterOrDigit: 3*/) {
                let another_column = columnNoEdit - 1;
                let another_position = position - 1;
                // TODO: checks it twice...
                while (another_column > 0) {
                    let another_charKind = getCharacterPrevious_KIND(another_column, another_position);
                    if (another_charKind !== 3 /*CharacterKind.LetterOrDigit: 3*/) {
                        //another_column++;
                        //another_position++;
                        break;
                    }
                    another_column--;
                    another_position--;
                }
                let text = decode_textonly(another_position, position - another_position);
                wordToLeftOfCursor = text;
            }
        }
    }
    return wordToLeftOfCursor + decoder.decode(cursor_textInsertionBuffer.subarray(0, cursor_textInsertionBufferCount));
}

/** obsolete-ish */
function render_do_cursor_flag_scrollIntoViewExplicit() {
    let notShouldScrollIntoView = false;
    let flag_scrollIntoViewExplicit = false;

    flag_scrollIntoViewExplicit = true;

    if (flag_scrollIntoViewExplicit) {
        // TODO: consider setting 'notShouldScrollIntoView' to false to avoid two scroll into views redundantly?
        scrollCursorIntoView();
    }
    drawCursor(notShouldScrollIntoView);
}

/**
 * TODO: I'm going to use `if (cursor_selectionAnchor != cursor_selectionEnd)` in the scroll logic. I think `cursor_selectionAnchor >= 0 && cursor_selectionEnd >= 0 && ...` was for safety incase the number ever went negative? Can it go negative?
 * @returns 
 */
export function EDI_cursor_hasSelection() {
    return cursor_selectionAnchor >= 0 &&
        cursor_selectionEnd >= 0 &&
        cursor_selectionAnchor != cursor_selectionEnd;
}

/**
 * TODO: move this closer to 'finalizeEdit_ClearEditState'
 * 
 * !!!! You need to be careful. You might think "I can tie state clearing solely to the respective edit's finalize"...
 * ...but it feels sensible that if I wanted to just reset everything I'd be allowed to just invoke 'cursor_clear()'...
 * ...without having to worry about finalizing any pending edits...
 * ...(I think this is unfortunate I'd prefer it weren't the case but I can't help but think it is a very important thing to get right.)...
 * ...so all the edit finalize logic needs to correctly clear its state here as well.
 * 
 * Somewhat duplicated code: This messes with the language features if I invoke clear() in the constructor, it puts "| undefined" on all the types.
 * 
 * TODO: What does this old comment mean: "The code that clears the editor is dependent on this method NOT clearing 'cursor_selectionDivExists'"
 */
function cursor_clear() {
    cursor_indexLine = 0;
    cursor_indexColumn = 0;
    cursorVisualColumnIndex = 0;
    cursor_STORED_visualWidth = 0;
    // TODO: You can't include 'cursor_cursorTranslateYValue' or 'cursor_cursorTranslateXValue' here. Otherwise changing a file won't redraw the cursor at 0,0
    //cursor_cursorTranslateYValue = 0;
    //cursor_cursorTranslateXValue = 0;
    cursor_selectionAnchor = 0;
    cursor_selectionEnd = 0;
    cursor_selectionIndexAnchorColumnVISUAL = 0;
    cursor_selectionIndexEndColumnVISUAL = 0;
    cursor_editKind = 0 /*EditKind.None*/;
    cursor_editLength_characters = 0;
    cursor_editPosition = 0;
    cursor_editIndexLine = 0;
    cursor_editIndexColumn = 0;
    cursor_edit_eventCount_occurred = 0;
    cursor_edit_eventCount_drawn = 0;
    cursor_edit_eventCount_drawingStateContinuationValue = 0;
    cursor_END_editIndexLine = 0;
    cursor_END_editIndexColumn = 0;

    cursor_textInsertionBufferCount = 0;

    cursor_enterKey_newLinePlusIndentation_byteList = null;
    cursor_cached_indentation_string = null;
    cursor_enterKeyEventKind = 0 /*EnterKeyEventKind.None: 0*/;

    cursor_editLineFeedCount = 0;
    cursor_edit_flagLineChanged = 0;

    cursor_paste_clipboardContent_string = null;
    cursor_paste_clipboardContent_bytes = null;
    cursor_paste_clipboardContent_arrayLinePositions_OFFSETS = null;
    cursor_paste_clipboardContent_arrayLineVisualLengths = null;
    cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = null;
    clipboard_may_have_changed = true;

    duplication_may_have_changed = 1;
    //EDI_cursor_EDI_duplication_string = null;
    cursor_duplication_bytes = null;
    cursor_duplication_totalLineEndCount = 0;
    cursor_duplication_arrayLinePositions_OFFSETS = null;
    cursor_duplication_arrayLineVisualLengths = null;
    // cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = null;

    editret_cursor_duplicate_small = 0;
    editret_cursor_duplicate_length = 0;
}

function cursorBlinkingTrailingEdge() {
    draw_cursor_debug();
}

async function MenuOnClick(isCancelled, menuOption, request) {
    if (isCancelled || !menuOption) { return; }

    const commandKind = menuOption.commandKind;
    if (!commandKind) { return; }

    switch (commandKind) {
        case 4 /*CommandKind.Cut: 4*/:
            finalizeEdit();
            await copySelection();
            removeSelection();
            EDI_render_request(18 /*RenderKind.Cursor_n*/);
            return;
        case 2 /*CommandKind.Copy: 2*/:
            finalizeEdit();
            return copySelection();
        case 5 /*CommandKind.Paste: 5*/:
            finalizeEdit();
            await read_clipboard();
            paste();
            EDI_render_request(18 /*RenderKind.Cursor_n*/);
            return;
        case 12 /*CommandKind.Find: 12*/:
            //findOverlay_showSetter(!findOverlay_show);
            return;
    }
}

async function read_clipboard() {
    if (clipboard_may_have_changed) {
        clipboard_may_have_changed = false;
        if (cursor_editKind !== 0 /*EditKind.None*/) { // TODO: probably want all 'finalizeEdit();' invocations to be wrapped like this.
            finalizeEdit();
        }
        cursor_paste_clipboardContent_string = await window.myAPI.readClipboard();
        // TODO: what are the possible returned values of 'await window.myAPI.readClipboard();'? Is it nullable?
        cursor_paste_clipboardContent_string = cursor_paste_clipboardContent_string.replaceAll('\r\n', '\n');
        cursor_paste_clipboardContent_bytes = encoder.encode(cursor_paste_clipboardContent_string);
        cursor_paste_clipboardContent_totalLineEndCount = countNewlines(cursor_paste_clipboardContent_string);
        cursor_paste_clipboardContent_arrayLinePositions_OFFSETS = new Array(1 + cursor_paste_clipboardContent_totalLineEndCount);
        cursor_paste_clipboardContent_arrayLineVisualLengths = new Array(1 + cursor_paste_clipboardContent_totalLineEndCount);
        cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = null;

        let lineEndIndex = 0;
        let visualLength = 0;

        // TODO: multibyte logic
        const byteLength = cursor_paste_clipboardContent_bytes.length;
        let i = 0;
        for (; i < byteLength; i++) {
            switch (cursor_paste_clipboardContent_bytes[i]) {
                case 10:
                    cursor_paste_clipboardContent_arrayLinePositions_OFFSETS[lineEndIndex] = i;
                    cursor_paste_clipboardContent_arrayLineVisualLengths[lineEndIndex] = visualLength;
                    lineEndIndex++;
                    visualLength = 0;
                    break;
                case 9:
                    visualLength += 4 - (visualLength % 4);
                    break;
                default:
                    visualLength++;
                    break;
            }
        }

        cursor_paste_clipboardContent_arrayLinePositions_OFFSETS[lineEndIndex] = i;
        cursor_paste_clipboardContent_arrayLineVisualLengths[lineEndIndex] = visualLength;
    }
}

function read_duplication() {
    if (duplication_may_have_changed === 1) {
        duplication_may_have_changed = 0;

        // Timing don't do this like u did in the other
        //finalizeEdit();

        const large = editret_cursor_duplicate_small + editret_cursor_duplicate_length;
        cursor_duplication_bytes = textByteList_bytes.subarray(editret_cursor_duplicate_small, large);

        cursor_duplication_totalLineEndCount = countNewlines(decoder.decode(cursor_duplication_bytes));
        cursor_duplication_arrayLinePositions_OFFSETS = new Array(1 + cursor_duplication_totalLineEndCount);
        cursor_duplication_arrayLineVisualLengths = new Array(1 + cursor_duplication_totalLineEndCount);
        cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = null;

        let lineEndIndex = 0;
        let visualLength = 0;

        // TODO: multibyte logic
        const byteLength = cursor_duplication_bytes.length;
        let i = 0;
        for (; i < byteLength; i++) {
            switch (cursor_duplication_bytes[i]) {
                case 10:
                    cursor_duplication_arrayLinePositions_OFFSETS[lineEndIndex] = i;
                    cursor_duplication_arrayLineVisualLengths[lineEndIndex] = visualLength;
                    lineEndIndex++;
                    visualLength = 0;
                    break;
                case 9:
                    visualLength += 4 - (visualLength % 4);
                    break;
                default:
                    visualLength++;
                    break;
            }
        }

        cursor_duplication_arrayLinePositions_OFFSETS[lineEndIndex] = i;
        cursor_duplication_arrayLineVisualLengths[lineEndIndex] = visualLength;
    }
}

function requestLspComplete() {
    // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
    //if (cursor_editKind !== 0 /*EditKind.None*/) {
    //    finalizeEdit();
    //}
    //window.myAPI.editorCompletionRequest(cursor_indexLine, cursor_indexColumn);
    ac_show();
    sendTransaction_MessageKind_custom_autocomplete(EDI_getPositionIndex_cursor_raw());
}

/**
 * TODO: You have 'onKeyDown_keyLengthEqualsOne_ctrlKey' this completely breaks that pattern to pass ctrlKey here so you can do this debug dialog
 * Also the F12 just does 'doEditorGoToDefinitionRequest' so having this internally do some entirely separate thing is confusing and the process feels hidden cause you threw it all in this function
 */
function doEditorGoToDefinitionRequest(ctrlKey) {
    if (!ctrlKey) {
        // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
        if (cursor_editKind !== 0 /*EditKind.None*/) {
            finalizeEdit();
        }
        sendTransaction_MessageKind_textDocument_definition(EDI_getPositionIndex_cursor_raw());
    }
    else {
        DIALOG_show(4 /*DialogKind.Debug: 4*/, /*onResizeAction*/ null, /*elementToFocusOnDialogHideInitiated*/ null);
    }
}

function requestLspHover() {
    // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        finalizeEdit();
    }
    let event_clientY = mouseOver_event_clientY;
    let event_clientX = mouseOver_event_clientX;

    ///////////
    ///////////
    // # GET INDICES
    ///////////
    ///////////
    if (recentBoundingClientRect_isNull) {
        let boundingClientRect = baseElement.getBoundingClientRect();
        recentBoundingClientRect_left = boundingClientRect.left;
        recentBoundingClientRect_top = boundingClientRect.top;
        recentBoundingClientRect_isNull = false;
    }

    let rY = event_clientY - recentBoundingClientRect_top + lastReadNumber_scrollTop;
    let rX = event_clientX - recentBoundingClientRect_left - gutterWidthTotal + lastReadNumber_scrollLeft;

    let indexLine = Math.floor(rY / lineHeight);
    let indexColumn = Math.round(rX / EDI_characterWidth);

    if (indexLine < 0) return;
    if (indexColumn < 0) return;
    if (indexLine >= lineEndPositionList_count) return;
    // ----
    let lastValidIndexColumn = getLastValidIndexColumn_raw(indexLine);
    if (indexColumn > lastValidIndexColumn) return;

    ///////////
    ///////////
    // # GET INDICES
    ///////////
    ///////////

    // Indices are wrong... they're likely outdated
    if (mousemove_eventListener_isActive === 0) {
        //window.myAPI.editorHoverRequest(indexLine, indexColumn);
    }
}

function hideTooltip() {
    TOOLTIP_hide();
}

function onfocus() {
    editorHasFocus = true;
    clipboard_may_have_changed = true;
}

function onblur() {
    editorHasFocus = false;
    clipboard_may_have_changed = true;

    // TODO: Consider: onblur => `baseElement.removeEventListener('mousemove', onMouseMove_WRAPIT);`?
    // TODO: Consider: `baseElement.removeEventListener('mousemove', onMouseMove_WRAPIT);` be put on window?
    // TODO: Google AI: "Are you attaching your drag-selection mousemove and mouseup listeners to window or document so selection keeps working smoothly if the user drags outside the editor boundaries?"
    //       ^is this to say that mouseup listeners on window might solve the issue of having to check whether they mouseup off of the Editor UI? If so does this always work? Are there any edge cases where it still gets missed?
}

/**
 * Returns the underlying uint8array that contains the encoded characters for the text.
 * The uint8array's capacity (i.e.: length) is not what should be saved out.
 * Instead only save the countOfBytesInUse.
 * 
 * The editor stores all line endings as '\n'.
 * When saving the bytes, swap out any '\n' for the 'lineEndString' which may or may not be '\n' (i.e.: it could be '\r\n' or '\r').
 * 
 * A '\0' character does NOT terminate the subarray's bytes that are in use.
 * You need to iterate specifically for 'countOfBytesInUse'.
 * 
 * @param {*} NOTfinalizePendingEdits if there is a pending edit, it needs to be finalized in order to see the updated text. The default behavior is to finalize the pending edits. To use default behavior, do NOT provide the parameter, or provide a falsey expression like 'null'.
 * @returns
 */
export function EDI_getFinalizedEditsAndRawSaveFileData(NOTfinalizePendingEdits) {
    if (!NOTfinalizePendingEdits) {
        finalizeEdit();
    }
    return {
        uint8arrayTextBytes: textByteList_bytes,
        countOfBytesInUse: textByteList_count,
        lineEndString: lineEndString,
        fileStartsWithBom: Boolean(fileStartsWithBom)
    };
}
//#endregion

//#region mousemove
//#endregion

export function EDI_toExtensionKind(extensionWithPeriod) {
    switch (extensionWithPeriod) {
        case '.js':
        case '.cjs':
            return 1 /*ExtensionKind.JavaScript: 1*/;
        default:
            return 0 /*ExtensionKind.None: 0*/;
    }
}

/**
 * Google AI:
 * "call e.preventDefault() so the browser doesn't also dump the pasted text into imeInput.value and trigger a duplicate input event."
 * 
 * You also I think can read `e.clipboardData.getData('text')` but I want to keep the current code as is for now.
 * And then I'll think about using this event (rather than listening for ctrl+v keydown) some other time.
 */
function onpaste_doPreventDefault(event) {
    event.preventDefault();
}

function registerHandlers() {
    scroll_viewport.addEventListener('scroll', scrollViewport_scroll, { passive: true });
    // TODO: text area to capture all the languages
    imeInput.addEventListener('input', onInput);
    imeInput.addEventListener('keydown', onKeyDown);
    imeInput.addEventListener('paste', onpaste_doPreventDefault);
    imeInput.addEventListener('focus', onfocus);
    imeInput.addEventListener('blur', onblur);
    imeInput.addEventListener('compositionstart', onCompositionStart);
    imeInput.addEventListener('compositionupdate', onCompositionUpdate);
    imeInput.addEventListener('compositionend', onCompositionEnd);

    baseElement.addEventListener('mousedown', onMouseDown);

    //baseElement.addEventListener('contextmenu', EDI_onContextMenu);
    //baseElement.addEventListener('mouseover', EDI_mouseOver);
    //baseElement.addEventListener('mouseleave', EDI_mouseLeave);

    window.addEventListener('resize', EDI_onResize);

    // NOTE: This handler is conditionally added and removed on the fly: `baseElement.removeEventListener('mousemove', onMouseMove_WRAPIT);`
}
//#endregion

// Extremely important softlock possibility: see documentation comment for 'finalizeEdit()'.
// Retrospectively I'd say... I imagine there'd be more than one scenario of this I have a lot of 'critical booleans'.
// i.e.: if you enter the 'critical boolean guarded code path' then throw an exception in the middle of that code path with bad state for the 'critical boolean guarded code path' you might never be able to enter it again.
// i.e.: I don't see this happen myself unless I'm messing with new code and running the code that I am in progress of writing. But I don't have a try catch so if an error were to occur it'd completely softlock things.

/*
###################################
# Wording related to "indexLine": #
###################################

- indexLine        // The line number of '1' corresponds to the '0' indexLine; The end position of this line is located at index '0' within 'EDI_lineEndPositionList'.
- virtualIndexLine // If you map the indexLine to an index that exists from virtualIndex to (virtualIndex + virtualCount - 1); both sides are inclusive;
                   // Then you could imagine that the UI has HTML divs available to be rendered into.
                   // And that this 'virtualIndexLine' says: "given my indexLine, is this being shown in the UI?"
                   // BUT there is more to this, you next have to consider the position of the ringBuffer.

Why is it not a 'lineIndex' wording pattern?

It tends to be the case that you are working with an 'index'
so the inclusion of that word is rather unimportant when reading over the code.

I actually think 'lineIndex' "rolls off the tongue" a little easier.
But if you apply the pattern it hides the word 'line'.
And the importance when reading the code lies with the words 'line' and 'column'.

- [ ] When getting the ringBufferIndex of anything that follows this pattern you don't check whether the underlying data has a large enough count, it is solely related to whether the itemHeight and height of the element can fit "that many divs".
    - [ ] TreeView
    - [ ] List
- [ ] When creating divs for the viewport you follow up by drawing the viewport afterwards.
    - [ ] Thus the creation of divs ought to be fully ignoring any excessive calculations because its style is just overriden immediately afterwards.
*/

/*
###################################################################
# Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex': #
###################################################################

// TODO: This is an awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'...
// ...the initial declaration of 'let ringBufferIndex' is assigned what I refer to as the "virtualIndex"
// but 'ringBufferIndex' is the output of the function, and a 'virtualIndex' variable is only needed temporarily
// for the calculation. So by storing the 'virtualIndex' in 'ringBufferIndex' at the start I skip a variable declaration.
|
(retrospective comment): I see what I was doing.
It isn't just the single variable declaration.
You can't do the modulo logic UNLESS the virtual index is valid (that the line of text is actually being drawn in the UI).
BUT I think this was an assumption on my end.
I wonder if the modulo math would work out such that I could...
well I guess I'd need to add an if to verify that the modulo math went correctly
thus the same thing happens but now I can't just re-use that I'm virtual index first then you're safe thus the if else part...
*/

function resizeCanvases(heightIsUnchanged) {
    const dpr = window.devicePixelRatio || 1;

    // 1. Get the real bounding dimensions of your visible viewport frame
    const viewportRect = viewport.getBoundingClientRect();
    const viewWidth = viewportRect.width;
    const viewHeight = viewportRect.height;

    // Define layout widths
    const gutterLayoutWidth = gutterWidthTotal;
    const textLayoutWidth = Math.max(0, viewWidth - gutterLayoutWidth);

    // Sync the HTML wrapper elements so there is no hardcoded 60px gap
    gutter.style.width = gutterLayoutWidth + 'px';
    text.style.left = gutterLayoutWidth + 'px';

    // --- 2. CONFIG DIGEST FOR GUTTER CANVAS ---
    const gutterCanvas = gutter_canvas;
    gutterCanvas.style.width = gutterLayoutWidth + 'px';
    gutterCanvas.width = Math.round(gutterLayoutWidth * dpr);
    if (!heightIsUnchanged) {
        gutterCanvas.style.height = viewHeight + 'px';
        gutterCanvas.height = Math.round(viewHeight * dpr);
    }

    // --- 3. CONFIG DIGEST FOR TEXT CANVAS ---
    const textCanvas = text_canvas;
    textCanvas.style.width = textLayoutWidth + 'px';
    textCanvas.width = Math.round(textLayoutWidth * dpr);
    if (!heightIsUnchanged) {
        textCanvas.style.height = viewHeight + 'px';
        textCanvas.height = Math.round(viewHeight * dpr);
    }

    // --- 4. CONFIG DIGEST FOR CURSOR CANVAS ---
    const cursorCanvas = cursor_canvas;
    cursorCanvas.style.width = textLayoutWidth + 'px';
    cursorCanvas.width = Math.round(textLayoutWidth * dpr);
    if (!heightIsUnchanged) {
        cursorCanvas.style.height = viewHeight + 'px';
        cursorCanvas.height = Math.round(viewHeight * dpr);
    }

    // --- 5. SCALE & RESTORE DRAWING CONTEXTS ---
    // Changing canvas.width resets all context states (scale, font, baseline, fillStyle)
    const ctxGutter = gutterCanvas.getContext('2d', { alpha: false });
    gutter_canvasCtx = ctxGutter;
    ctxGutter.scale(dpr, dpr);
    ctxGutter.font = '14px monospace';
    ctxGutter.textBaseline = 'top';
    ctxGutter.textAlign = 'right';
    ctxGutter.fillStyle = '#007036';
    ctxGutter.fillRect(0, 0, gutterLayoutWidth, viewHeight);
    ctxGutter.fillStyle = '#858585';

    const ctxText = textCanvas.getContext('2d', { alpha: false });
    text_canvasCtx = ctxText;
    ctxText.scale(dpr, dpr);
    ctxText.font = '14px monospace';
    ctxText.textBaseline = 'top';
    ctxText.fillStyle = APP_colors.editorBackgroundColor;
    ctxText.fillRect(0, 0, textCanvas.width, textCanvas.height);
    ctxText.fillStyle = '#ffffff';

    const ctxCursor = cursorCanvas.getContext('2d');
    cursor_canvasCtx = ctxCursor;
    ctxCursor.scale(dpr, dpr);
    //ctxCursor.fillStyle = '#528bff';
    ctxCursor.fillStyle = '#f2a72f'; // Solid cursor accent color

    // --- 6. MEASURE FONT & UPDATE VIEWPORT METRICS ---
    const metrics = ctxGutter.measureText('M');
    const fontHeight = metrics.actualBoundingBoxAscent + metrics.actualBoundingBoxDescent;
    const linePadding = 6;
    lineHeight = fontHeight + linePadding;
    EDI_characterWidth = ctxText.measureText('M').width;

    lastReadNumber_offsetWidth = Math.floor(text.offsetWidth);
    lastReadNumber_offsetHeight = Math.floor(text.offsetHeight);

    lastReadNumber_scroll_viewport_clientWidth = scroll_viewport.clientWidth;
    lastReadNumber_scroll_viewport_clientHeight = scroll_viewport.clientHeight;

    virtualCount = Math.ceil(lastReadNumber_offsetHeight / lineHeight);

    if (!heightIsUnchanged) {
        mapRingBufferIndex_toFlatOrderedSpans = new Array(virtualCount);
        mapRingBufferIndex_toMapTokenColorStyleId = new Array(virtualCount);
        mapRingBufferIndex_toLineNumberString = new Array(virtualCount);

        const local_virtualCount = virtualCount;
        for (let i = 0; i < local_virtualCount; i++) {
            mapRingBufferIndex_toFlatOrderedSpans[i] = undefined;

            const colorsMap = [];
            for (let j = 0; j < 9; j++) {
                colorsMap.push([]);
            }
            mapRingBufferIndex_toMapTokenColorStyleId[i] = colorsMap;
        }
    }

    render_force_fullscreen_redraw();
}

/**
 * TODO: This logic is very unfortunate.
 * ...
 * I want to move essentially all of it to be rAF.
 * 
 * Specifically my concern is with a mouse down event.
 * 
 * If you scroll, the scrollTop immediately is modified of the container.
 * 
 * Then a scroll event is queued.
 * 
 * This function is the resulting code that gets ran from the event.
 * 
 * This code does some things.
 * 
 * Then rAF.
 * 
 * If I scroll, then mouse down.
 * 
 * If the scroll and mouse down events are handled prior to my rAF
 * 
 * and I've moved all the virtualIndexLine logic from here to the rAF
 * then the user will "click the wrong line".
 * 
 * "I don't want to limit the speed of editing to that of the screen's refresh rate"
 * 
 * Thus the event handling code does some things immediately pertaining to the edit.
 * And only afterwards does the rAF to show the changes on the UI.
 * 
 * But if I move all this scroll logic then I've essentially forced myself to do that.
 * Unless I have logic that checks for a pending scroll in the rAF and then forces it to complete or something.
 * 
 * You have to think in two states:
 * - raw layout
 * - paint
 * 
 * I'm not sure what words I want for these states but that's what comes to mind.
 * When you scroll the scrollTop immediately is changed. Mousedown needs the "raw layout" scrolltop.
 * 
 * When you draw the resulting UI of a keypress that inserts a character however you want the "paint"
 * you want the last thing that you drew to the screen whether the text being edited appears on screen if so edit the UI accordingly
 * to reflect the edit.
 */
function scrollViewport_scroll() {
    lastReadNumber_scrollLeft = scroll_viewport.scrollLeft;
    lastReadNumber_scrollTop = scroll_viewport.scrollTop;
    EDI_render_request(1 /*RenderKind.Scroll*/);
}

function render_specific_recache_REMOVAL(recycled_itemIndex, linesRemovedCount, availableRingBufferNodesVisuallyAfterCollapsedOne, recycled_ringBufferIndex, fakeLineIndices) {
    let ringBufferIndex = recycled_ringBufferIndex - 1;
    let lineIndex = recycled_itemIndex + linesRemovedCount;

    const local_virtualCount = virtualCount;
    const cache = mapRingBufferIndex_toFlatOrderedSpans;
    const cacheNUMBERS = mapRingBufferIndex_toLineNumberString;

    const local_lineEndPositionList_data = lineEndPositionList_data;
    const local_lineEndPositionList_count = lineEndPositionList_count;

    const local_bytes = textByteList_bytes;
    const local_styles = styleBuffer; // Your matching parallel array
    const local_styleBuffer_count = styleBuffer_count;
    const local_tokenColors = tokenColors;

    const local_decoder_CUSTOM = decoder_CUSTOM;

    // If you intend to use the variables 'new_lineStart' or 'new_lineEnd': Important detail to consider: the lines that are >= lineEndPositionList_count will continually increment new_lineStart by 1 So if you expect this to accurately represent the EOF position when it is in view, it probably does NOT.
    let new_lineStart = 0;
    let new_lineEnd = -1;
    let new_lowerBound = lineIndex;
    if (new_lowerBound < local_lineEndPositionList_count && new_lowerBound !== 0) {
        new_lineEnd = local_lineEndPositionList_data[new_lowerBound - 1];
    }

    // Render pure line numbers
    const upperLimit = availableRingBufferNodesVisuallyAfterCollapsedOne;
    for (let i = 0; i < upperLimit; i++) {
        // (faster than modulo given this context)
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        const lineSpans = cache[ringBufferIndex];

        // THIS WILL CALCULATE THE TEXT OF THE LINENUMBER AND THE LINE OF TEXT ITSELF
        // AND ONLY DO SO FOR THE NEWLY SCROLLED INTO VIEW LINES
            
        const indexLine = lineIndex + i;
        new_lineStart = new_lineEnd + 1;
        if (indexLine < local_lineEndPositionList_count) {
            if (fakeLineIndices) {
                cacheNUMBERS[ringBufferIndex] = String(indexLine + 1 - linesRemovedCount);
            }
            else {
                cacheNUMBERS[ringBufferIndex] = String(indexLine + 1);
            }
            new_lineEnd = local_lineEndPositionList_data[indexLine];
        } else {
            cacheNUMBERS[ringBufferIndex] = '~';
            new_lineEnd = new_lineStart;
        }
            
        // IF THE LINE CONTAINS CHARACTERS
        if (new_lineStart !== new_lineEnd) {
            // Execute a single loop invocation for the entire line text data
            local_decoder_CUSTOM.decodeLineTokens(
                new_lineStart,
                new_lineEnd,
                lineSpans,
                local_tokenColors,
                local_bytes,
                local_styles,
                local_styleBuffer_count
            );
        }
        // FIXED BOUNDARY: IF THE LINE IS COMPLETELY EMPTY (0 Bytes)
        else {
            const existingSpan = lineSpans[0];
            existingSpan.text = '';
            existingSpan.color = local_tokenColors[0];
            lineSpans.length = 1;
        }
    }
    render_do_RedrawCacheAsIs();
}

function render_specific_recache_INSERTION(recycled_itemIndex, linesRemovedCount, availableRingBufferNodesVisuallyAfterCollapsedOne, recycled_ringBufferIndex, fakeLineIndices) {
    let ringBufferIndex = recycled_ringBufferIndex - 1;
    let lineIndex = recycled_itemIndex + linesRemovedCount;

    const local_virtualCount = virtualCount;
    const cache = mapRingBufferIndex_toFlatOrderedSpans;
    const cacheNUMBERS = mapRingBufferIndex_toLineNumberString;

    const local_lineEndPositionList_data = lineEndPositionList_data;
    const local_lineEndPositionList_count = lineEndPositionList_count;

    const local_bytes = textByteList_bytes;
    const local_styles = styleBuffer; // Your matching parallel array
    const local_styleBuffer_count = styleBuffer_count;
    const local_tokenColors = tokenColors;

    const local_decoder_CUSTOM = decoder_CUSTOM;

    // If you intend to use the variables 'new_lineStart' or 'new_lineEnd': Important detail to consider: the lines that are >= lineEndPositionList_count will continually increment new_lineStart by 1 So if you expect this to accurately represent the EOF position when it is in view, it probably does NOT.
    let new_lineStart = 0;
    let new_lineEnd = -1;
    let new_lowerBound = lineIndex;
    if (new_lowerBound < local_lineEndPositionList_count && new_lowerBound !== 0) {
        new_lineEnd = local_lineEndPositionList_data[new_lowerBound - 1];
    }

    // Render pure line numbers
    const upperLimit = availableRingBufferNodesVisuallyAfterCollapsedOne;
    for (let i = 0; i < upperLimit; i++) {
        // (faster than modulo given this context)
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        const lineSpans = cache[ringBufferIndex];

        // THIS WILL CALCULATE THE TEXT OF THE LINENUMBER AND THE LINE OF TEXT ITSELF
        // AND ONLY DO SO FOR THE NEWLY SCROLLED INTO VIEW LINES
            
        const indexLine = lineIndex + i;
        new_lineStart = new_lineEnd + 1;
        if (indexLine < local_lineEndPositionList_count) {
            if (fakeLineIndices) {
                cacheNUMBERS[ringBufferIndex] = String(indexLine + 1 - linesRemovedCount);
            }
            else {
                cacheNUMBERS[ringBufferIndex] = String(indexLine + 1);
            }
            new_lineEnd = local_lineEndPositionList_data[indexLine];
        } else {
            cacheNUMBERS[ringBufferIndex] = '~';
            new_lineEnd = new_lineStart;
        }
            
        // IF THE LINE CONTAINS CHARACTERS
        if (new_lineStart !== new_lineEnd) {
            // Execute a single loop invocation for the entire line text data
            local_decoder_CUSTOM.decodeLineTokens(
                new_lineStart,
                new_lineEnd,
                lineSpans,
                local_tokenColors,
                local_bytes,
                local_styles,
                local_styleBuffer_count
            );
        }
        // FIXED BOUNDARY: IF THE LINE IS COMPLETELY EMPTY (0 Bytes)
        else {
            const existingSpan = lineSpans[0];
            existingSpan.text = '';
            existingSpan.color = local_tokenColors[0];
            lineSpans.length = 1;
        }
    }
    render_do_RedrawCacheAsIs();
}

/**
 * TODO: I think you can draw the gutter using the same canvas. Although you still need two separate loops because you need to draw the text first...
 * ...Unless you perfectly determine the text to show but that might involve only showing some of a character because it overlaps with the gutter, and that would likely limit everything due to the assumed complexity of achieving such a thing.
 * ...Are you drawing the cursor on a separate canvas? What's the point of these separate canvases?
 * 
 * I understand that the cursor being on a separate canvas lets you move the cursor without redrawing the text.
 * 
 * But, there are inflection points involved.
 * Is it possible that the overhead of maintaining a separate cursor canvas results in enough overhead in scenarios where both the cursor and the text needs to be redrawn
 * that you'd be better off just combining the canvases?
 * 
 * Google AI:
 * ==========
 * ...
 * Your current 3-canvas architecture (gutter, text, cursor) is actually the optimal setup for high-performance rendering, and combining them would likely hurt frame times.
 * While the overhead of managing three canvases feels redundant, browsers composite separate canvas layers on the GPU far cheaper than they re-rasterize text on the CPU.
 * ...
 * 
 * // >
 * // There's two steps in my mind:
 * // - [ ] Goal 1:
 * //     - Draw the text in view immediately after opening a file just so you have something on screen.
 * //     - Then without re-invoking even a single fillText, get that text to move when you scroll down.
 * // - [ ] Goal 2:
 * //     - As you scroll down, start using the ringBuffer logic to determine exactly which lines need to be decoded and "receive" a 'fillText' invocation.
 * 
 * <
 * To shift the existing image by pixelDelta = lastReadNumber_scrollTop - prevScrollTop without a GPU self-copy stall:
 * • Use a second scratch canvas (backBuffer_canvas) of the exact same dimensions as text_canvas.
 * ...
 * 
 * >
 * I'm looking to use CSS translateY to do it
 * 
 * <
 * ...
 * ### Why Two Stacked Canvases + CSS `translate3d` Fits Your Code Best
 * ...
 */
function render_do_Scroll() {

    const local_lineHeight = lineHeight;

    const local_prevVli = virtualIndexLine;
    const local_currVli = lastReadNumber_scrollTop / local_lineHeight | 0;
    virtualIndexLine = local_currVli;

    let diff = local_currVli - local_prevVli;

    const local_virtualCount = virtualCount;
    let new_lowerBound = 0;

    if (diff !== 0) {
        if (cursor_editKind !== 0 /*EditKind.None*/) {
            finalizeEdit();
        }

        if (diff >= local_virtualCount || diff <= -local_virtualCount) {
            new_lowerBound = local_currVli;
            diff = local_virtualCount; // Bound the loop run to the size of your screen viewport
        }
        else if (diff > 0) {
            new_lowerBound = local_prevVli + local_virtualCount;
            ringBuffer_indexZero = (ringBuffer_indexZero + diff) % local_virtualCount;
        }
        else {
            new_lowerBound = local_currVli;
            diff *= -1;
            ringBuffer_indexZero = (ringBuffer_indexZero - diff + local_virtualCount) % local_virtualCount;
        }

        new_decodeLineTokens(new_lowerBound, new_lowerBound + diff, local_currVli, lastReadNumber_scrollLeft, text_canvas.clientWidth);
    }
    else {
        // If diff is 0 (like a pure horizontal scroll), no newly visible lines need decoding
        new_lowerBound = 0;
        diff = 0;
    }

    const ctxText = text_canvasCtx;
    
    const view_upperLineIndexExclusive = local_currVli + local_virtualCount;

    const cache_Line_ColorMap = mapRingBufferIndex_toMapTokenColorStyleId;
    const cacheNUMBERS = mapRingBufferIndex_toLineNumberString;
    
    const original_vertical = -(lastReadNumber_scrollTop % local_lineHeight);
    let vertical = original_vertical;

    const ctxGutter = gutter_canvasCtx;
    ctxGutter.fillStyle = APP_colors.gutterBackgroundColor;
    ctxGutter.fillRect(0, 0, gutter_canvas.width, gutter_canvas.height); 
    ctxGutter.fillStyle = APP_colors.gutterForegroundColor;
    
    const rightEdgeX = gutterWidthTotal - 6 /*EDI_gutterPaddingRight*/;

    let ringBufferIndex = ringBuffer_indexZero - 1;
    for (let i = local_currVli; i < view_upperLineIndexExclusive; i++) {
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        ctxGutter.fillText(cacheNUMBERS[ringBufferIndex], rightEdgeX, vertical + 3 /*textTopPadding*/);
        vertical += local_lineHeight;
    }

    const baseX = -lastReadNumber_scrollLeft;

    const local_characterWidth = EDI_characterWidth;

    const local_tokenColors = tokenColors;

    ctxText.fillStyle = APP_colors.editorBackgroundColor;
    ctxText.fillRect(0, 0, text_canvas.width, text_canvas.height);

    for (let colorMapIndex = 0; colorMapIndex < 9; colorMapIndex++) {
        vertical = original_vertical;
        ringBufferIndex = ringBuffer_indexZero - 1;

        ctxText.fillStyle = local_tokenColors[colorMapIndex];

        for (let i = local_currVli; i < view_upperLineIndexExclusive; i++) {
            ringBufferIndex++;
            if (ringBufferIndex >= local_virtualCount) {
                ringBufferIndex = 0;
            }
            
            const colorMapEntry = cache_Line_ColorMap[ringBufferIndex][colorMapIndex];
            const colorMapEntryLength = colorMapEntry.length;
            
            const yCoord = vertical + 3 /*textTopPadding*/;
    
            for (let j = 0; j < colorMapEntryLength; j++) {
                const span = colorMapEntry[j];
                ctxText.fillText(span.text, baseX + span.xCoord, yCoord);
            }
    
            vertical += local_lineHeight;
        }
    }

    const cursorCanvas = cursor_canvas;
    const ctxCursor = cursor_canvasCtx;
    ctxCursor.clearRect(0, 0, cursorCanvas.width, cursorCanvas.height);

    if (findOverlay_matchCount !== 0) { // this singular check (no &&) is weaker than the one inside of 'findOverlay_drawFindMatches' but you're just guarding from a wasteful invocation here so this will suffice.
        findOverlay_drawFindMatches(
            ctxCursor,
            local_currVli,
            local_currVli + local_virtualCount,
            -baseX, // awkward, but baseX is the - of 'lastReadNumber_scrollLeft'
            lastReadNumber_scrollTop,
            lastReadNumber_scroll_viewport_clientWidth,
            local_lineHeight,
            local_characterWidth
        );
    }

    //if (EDI_cursor_hasSelection()) {
    if (cursor_selectionAnchor != cursor_selectionEnd) {
        // (Note: Make sure your createStyleForSelection utility also takes horizontal scrolling into account when drawing selection backgrounds!)
        createStyleForSelection(ctxCursor, original_vertical, local_lineHeight, local_currVli);
    }

    const cursorLine = cursor_indexLine;
    if (cursorLine >= local_currVli && cursorLine < view_upperLineIndexExclusive) {
        const cursorX = (cursorVisualColumnIndex * local_characterWidth) + baseX;
        const cursorY = original_vertical + ((cursorLine - local_currVli) * local_lineHeight);
        
        cursor_cursorTranslateXValue = cursorX;
        ctxCursor.fillRect(cursorX, cursorY, 2, local_lineHeight);
    }
}

function render_do_Scroll_doNotDecode() {

    const local_lineHeight = lineHeight;

    const local_currVli = lastReadNumber_scrollTop / local_lineHeight | 0;
    virtualIndexLine = local_currVli;

    const local_virtualCount = virtualCount;

    const ctxText = text_canvasCtx;
    
    const view_upperLineIndexExclusive = local_currVli + local_virtualCount;

    //const cache = lineStringCache;
    const cache_Line_ColorMap = mapRingBufferIndex_toMapTokenColorStyleId;
    const cacheNUMBERS = mapRingBufferIndex_toLineNumberString;
    
    const original_vertical = -(lastReadNumber_scrollTop % local_lineHeight);
    let vertical = original_vertical;

    const ctxGutter = gutter_canvasCtx;
    //ctxGutter.clearRect(0, 0, gutter_canvas.width, gutter_canvas.height);
    ctxGutter.fillStyle = APP_colors.gutterBackgroundColor;
    ctxGutter.fillRect(0, 0, gutter_canvas.width, gutter_canvas.height); 
    ctxGutter.fillStyle = APP_colors.gutterForegroundColor;
    
    const rightEdgeX = gutterWidthTotal - 6 /*EDI_gutterPaddingRight*/;
    
    const editorLastReadNumberOffsetWidth = lastReadNumber_offsetWidth;

    let ringBufferIndex = ringBuffer_indexZero - 1;
    for (let i = local_currVli; i < view_upperLineIndexExclusive; i++) {
        // (faster than modulo given this context)
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        ctxGutter.fillText(cacheNUMBERS[ringBufferIndex], rightEdgeX, vertical + 3 /*textTopPadding*/);
        vertical += local_lineHeight;
    }

    //const local_lastReadNumber_scrollLeft = lastReadNumber_scrollLeft;
    const baseX = -lastReadNumber_scrollLeft;

    // If separating the loops to be foreach context does work, it is due to internals of how the canvas API works (i.e.: not "alternating" back and forth between two separate canvas contexts).

    const local_characterWidth = EDI_characterWidth;

    const local_tokenColors = tokenColors;

    ctxText.fillStyle = APP_colors.editorBackgroundColor;
    ctxText.fillRect(0, 0, text_canvas.width, text_canvas.height);

    for (let colorMapIndex = 0; colorMapIndex < 9; colorMapIndex++) {
        vertical = original_vertical;
        ringBufferIndex = ringBuffer_indexZero - 1;

        ctxText.fillStyle = local_tokenColors[colorMapIndex];

        for (let i = local_currVli; i < view_upperLineIndexExclusive; i++) {
            // (faster than modulo given this context)
            ringBufferIndex++;
            if (ringBufferIndex >= local_virtualCount) {
                ringBufferIndex = 0;
            }
            
            const colorMapEntry = cache_Line_ColorMap[ringBufferIndex][colorMapIndex];
            const colorMapEntryLength = colorMapEntry.length;
            
            const yCoord = vertical + 3 /*textTopPadding*/;
    
            for (let j = 0; j < colorMapEntryLength; j++) {
                const span = colorMapEntry[j];
                if (span.xCoord > editorLastReadNumberOffsetWidth) {
                    continue;
                }
                ctxText.fillText(span.text, baseX + span.xCoord, yCoord);
            }
    
            vertical += local_lineHeight;
        }
    }


    const cursorCanvas = cursor_canvas;
    const ctxCursor = cursor_canvasCtx;
    ctxCursor.clearRect(0, 0, cursorCanvas.width, cursorCanvas.height);

    //if (EDI_cursor_hasSelection()) {
    if (cursor_selectionAnchor != cursor_selectionEnd) {
        // (Note: Make sure your createStyleForSelection utility also takes horizontal scrolling into account when drawing selection backgrounds!)
        createStyleForSelection(ctxCursor, original_vertical, local_lineHeight, local_currVli);
    }

    const cursorLine = cursor_indexLine;
    if (cursorLine >= local_currVli && cursorLine < view_upperLineIndexExclusive) {
        const cursorX = (cursorVisualColumnIndex * local_characterWidth) + baseX;
        const cursorY = original_vertical + ((cursorLine - local_currVli) * local_lineHeight);
        
        cursor_cursorTranslateXValue = cursorX;
        ctxCursor.fillRect(cursorX, cursorY, 2, local_lineHeight);
    }
}

function render_do_RedrawLineFromSpanArray(ringBufferIndex, lineSpans) {
    const local_lineHeight = lineHeight;
    const ctxText = text_canvasCtx;

    let viewportVerticalPositionMultiplier = ringBufferIndex - ringBuffer_indexZero;
    if (viewportVerticalPositionMultiplier < 0) {
        viewportVerticalPositionMultiplier += virtualCount;
    }
    
    const original_vertical = -(lastReadNumber_scrollTop % local_lineHeight) + (viewportVerticalPositionMultiplier * local_lineHeight);
    let vertical = original_vertical;

    ctxText.fillStyle = APP_colors.editorBackgroundColor;
    ctxText.fillRect(0, original_vertical, text_canvas.width, local_lineHeight + 3 /*textTopPadding*/);
    
    const editorLastReadNumberOffsetWidth = lastReadNumber_offsetWidth;

    const local_lastReadNumber_scrollLeft = lastReadNumber_scrollLeft;

    vertical = original_vertical;
    
    const lineSpansLength = lineSpans.length;
    
    const yCoord = vertical + 3 /*textTopPadding*/;
    const baseX = -local_lastReadNumber_scrollLeft;

    const l_EDI_characterWidth = EDI_characterWidth;

    let countDrawnCharacters = 0;

    for (let j = 0; j < lineSpansLength; j++) {
        const span = lineSpans[j];
        const xCoord = baseX + countDrawnCharacters * l_EDI_characterWidth;
        span.xCoord = xCoord;
        countDrawnCharacters += span.text.length;
        ctxText.fillStyle = span.color;
        ctxText.fillText(span.text, xCoord, yCoord);
        
        if (xCoord > editorLastReadNumberOffsetWidth) {
            break;
        }
    }
}

function render_do_RedrawCacheAsIs() {
    const local_lineHeight = lineHeight;

    const local_virtualCount = virtualCount;

    const ctxText = text_canvasCtx;
    
    const local_currVli = virtualIndexLine;
    const view_upperLineIndexExclusive = local_currVli + local_virtualCount;

    const cache = mapRingBufferIndex_toFlatOrderedSpans;
    const cacheNUMBERS = mapRingBufferIndex_toLineNumberString;
    
    const original_vertical = -(lastReadNumber_scrollTop % local_lineHeight);
    let vertical = original_vertical;

    const ctxGutter = gutter_canvasCtx;
    //ctxGutter.clearRect(0, 0, gutter_canvas.width, gutter_canvas.height);
    ctxGutter.fillStyle = APP_colors.gutterBackgroundColor;
    ctxGutter.fillRect(0, 0, gutter_canvas.width, gutter_canvas.height); 
    ctxGutter.fillStyle = APP_colors.gutterForegroundColor;

    ctxText.fillStyle = APP_colors.editorBackgroundColor;
    ctxText.fillRect(0, 0, text_canvas.width, text_canvas.height);
    
    const rightEdgeX = gutterWidthTotal - 6 /*EDI_gutterPaddingRight*/;
    
    const editorLastReadNumberOffsetWidth = lastReadNumber_offsetWidth;
    
    //new_decodeLineTokens(new_lowerBound, new_lowerBound + diff, view_startLineIndex);

    let ringBufferIndex = ringBuffer_indexZero - 1;
    for (let i = local_currVli; i < view_upperLineIndexExclusive; i++) {
        // (faster than modulo given this context)
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        ctxGutter.fillText(cacheNUMBERS[ringBufferIndex], rightEdgeX, vertical + 3 /*textTopPadding*/);
        vertical += local_lineHeight;
    }

    const local_lastReadNumber_scrollLeft = lastReadNumber_scrollLeft;

    // If separating the loops to be foreach context does work, it is due to internals of how the canvas API works (i.e.: not "alternating" back and forth between two separate canvas contexts).

    vertical = original_vertical;
    ringBufferIndex = ringBuffer_indexZero - 1;
    for (let i = local_currVli; i < view_upperLineIndexExclusive; i++) {
        // (faster than modulo given this context)
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        const lineSpans = cache[ringBufferIndex];
        const lineSpansLength = lineSpans.length;
        
        const yCoord = vertical + 3 /*textTopPadding*/;
        let currentX = -local_lastReadNumber_scrollLeft;

        for (let j = 0; j < lineSpansLength; j++) {
            const span = lineSpans[j];
            ctxText.fillStyle = span.color;
            ctxText.fillText(span.text, currentX, yCoord);
            currentX += span.text.length * EDI_characterWidth; // TODO: Float Precision Drift

            if (currentX > editorLastReadNumberOffsetWidth) {
                break;
            }
        }

        vertical += local_lineHeight;
    }

    const cursorCanvas = cursor_canvas;
    const ctx = cursor_canvasCtx;
    ctx.clearRect(0, 0, cursorCanvas.width, cursorCanvas.height);

    if (EDI_cursor_hasSelection()) {
        // (Note: Make sure your createStyleForSelection utility also takes horizontal scrolling into account when drawing selection backgrounds!)
        createStyleForSelection(ctx, original_vertical, local_lineHeight, local_currVli);
    }

    const cursorLine = cursor_indexLine;
    if (cursorLine >= local_currVli && cursorLine < view_upperLineIndexExclusive) {
        const cursorX = (cursorVisualColumnIndex * EDI_characterWidth) - local_lastReadNumber_scrollLeft;
        const cursorY = original_vertical + ((cursorLine - local_currVli) * local_lineHeight);
        
        cursor_cursorTranslateXValue = cursorX;
        ctx.fillRect(cursorX, cursorY, 2, local_lineHeight);
    }
}

/**
 * Helper to acquire a span object (or allocate only when the pool is empty)
 * 
 * TODO: explanation
 */
function acquireSpan_scroll(text, xCoord) {
  if (spanPoolCount > 0) {
    const span = spanPool[--spanPoolCount];
    span.text = text;
    span.xCoord = xCoord;
    // The .color field still exists, it is just ignored when scrolling. This lets the edits override what is shown on screen more sensibly.
    return span;
  }
  return new Span(text, xCoord, /*color*/ '');
}

/**
 * TODO: explanation
 */
function acquireSpan_edit(text, xCoord, color) {
  if (spanPoolCount > 0) {
    const span = spanPool[--spanPoolCount];
    span.text = text;
    span.xCoord = xCoord;
    span.color = color;
    return span;
  }
  return new Span(text, xCoord, color);
}

/**
 * Relies on `if (styleBuffer_capacity < textByteList_count) { styleBuffer_ensureCapacityForInsertion(0, textByteList_count); }`
 * from `finalizeEdit` in order to guarantee within bound reads on `styleBuffer` (aka: `local_styles`)
 */
function new_decodeLineTokens(
    new_lowerBound,
    loopLimit_argument,
    view_startLineIndex,
    scrollLeft,
    viewportWidth
) {
    const local_lineEndPositionList_data = lineEndPositionList_data;
    const local_lineEndPositionList_count = lineEndPositionList_count;

    let new_lineStart = 0;
    let new_lineEnd = -1;
    if (new_lowerBound < local_lineEndPositionList_count && new_lowerBound !== 0) {
        new_lineEnd = local_lineEndPositionList_data[new_lowerBound - 1];
    }

    const new_loopLimit = loopLimit_argument;
    const local_virtualCount = virtualCount;
    const l_mapRingBufferIndex_toMapTokenColorStyleId = mapRingBufferIndex_toMapTokenColorStyleId;
    const cacheNUMBERS = mapRingBufferIndex_toLineNumberString;
    const local_bytes = textByteList_bytes;
    const local_styles = styleBuffer;
    const maxStyleLen = local_styles.length;
    const local_charBuffer = charBuffer;

    let ringBufferIndex = (ringBuffer_indexZero - 1) + (new_lowerBound - view_startLineIndex);
    if (ringBufferIndex >= local_virtualCount) {
        ringBufferIndex -= local_virtualCount;
    }

    const local_characterWidth = EDI_characterWidth;

    // 1. Precalculate visible column boundaries (with a 1-column safety margin)
    const firstVisibleCol = Math.max(0, Math.floor(scrollLeft / local_characterWidth) - 1);
    const lastVisibleCol = Math.ceil((scrollLeft + viewportWidth) / local_characterWidth) + 1;

    for (let i = new_lowerBound; i < new_loopLimit; i++) {
        ringBufferIndex++;
        if (ringBufferIndex >= local_virtualCount) {
            ringBufferIndex = 0;
        }

        const mapTokenColorStyleId_toArrayOfSpan = l_mapRingBufferIndex_toMapTokenColorStyleId[ringBufferIndex];

        for (let colorsMapIndex = 0; colorsMapIndex < 9; colorsMapIndex++) {
            const bucket = mapTokenColorStyleId_toArrayOfSpan[colorsMapIndex];
            const bucketLen = bucket.length;

            for (let b = 0; b < bucketLen; b++) {
                const span = bucket[b];
                span.text = '';
                spanPool[spanPoolCount++] = span;
            }

            bucket.length = 0;
        }

        const indexLine = i;
        new_lineStart = new_lineEnd + 1;
        if (indexLine < local_lineEndPositionList_count) {
            cacheNUMBERS[ringBufferIndex] = String(indexLine + 1);
            new_lineEnd = local_lineEndPositionList_data[indexLine];
        } else {
            cacheNUMBERS[ringBufferIndex] = '~';
            new_lineEnd = new_lineStart;
        }

        if (new_lineStart !== new_lineEnd) {
            const safeLineEnd = new_lineEnd < maxStyleLen ? new_lineEnd : maxStyleLen;

            let innerI = new_lineStart;
            let col = 0;

            // 2. Fast-skip leading indentation AND everything left of firstVisibleCol
            while (innerI < safeLineEnd) {
                const byte = local_bytes[innerI];

                if (byte === 0x20) {
                    col++;
                    innerI++;
                } else if (byte === 0x09) {
                    col += 4 - (col & 3);
                    innerI++;
                } else if (col < firstVisibleCol) {
                    // Non-whitespace character that is still off-screen to the left
                    col++;
                    innerI++;
                    // Skip UTF-8 continuation bytes (10xxxxxx) without decoding
                    while (innerI < safeLineEnd && (local_bytes[innerI] & 0xC0) === 0x80) {
                        innerI++;
                    }
                } else {
                    // Reached first visible non-whitespace character
                    break;
                }
            }

            // If the entire line ended before reaching firstVisibleCol, skip decoding
            if (innerI >= safeLineEnd || col >= lastVisibleCol) {
                continue;
            }

            let countDrawnCharacters = col;

            while (innerI < safeLineEnd && col < lastVisibleCol) {
                let bufIdx = 0;
                const initialStyleId = local_styles[innerI];

                // 3. Decode only until bufIdx fills OR we pass lastVisibleCol
                while (innerI < safeLineEnd && bufIdx < 2044 && col < lastVisibleCol) {
                    const byte = local_bytes[innerI];

                    // Bridge inline whitespace: only break on style change for non-whitespace bytes
                    if (local_styles[innerI] !== initialStyleId && byte !== 0x20 && byte !== 0x09) {
                        break;
                    }

                    innerI++;

                    // FAST PATH: ASCII space (0x20)
                    if (byte === 0x20) {
                        col++;
                        local_charBuffer[bufIdx++] = 32;
                        continue;
                    }

                    // FAST PATH: Horizontal tab (0x09)
                    if (byte === 0x09) {
                        const spacesNeeded = 4 - (col & 3);
                        col += spacesNeeded;

                        for (let s = 0; s < spacesNeeded; s++) {
                            local_charBuffer[bufIdx++] = 32;
                        }
                        continue;
                    }

                    let codePoint = byte;

                    // Multi-byte UTF-8 parsing
                    if ((codePoint & 0x80) !== 0) {
                        if ((codePoint & 0xE0) === 0xC0) {
                            if (innerI < safeLineEnd) {
                                codePoint = ((codePoint & 0x1F) << 6) | (local_bytes[innerI++] & 0x3F);
                            }
                        }
                        else if ((codePoint & 0xF0) === 0xE0) {
                            if (innerI + 1 < safeLineEnd) {
                                codePoint = ((codePoint & 0x0F) << 12) |
                                    ((local_bytes[innerI++] & 0x3F) << 6) |
                                    (local_bytes[innerI++] & 0x3F);
                            }
                        }
                        else if ((codePoint & 0xF8) === 0xF0) {
                            if (innerI + 2 < safeLineEnd) {
                                codePoint = ((codePoint & 0x07) << 18) |
                                    ((local_bytes[innerI++] & 0x3F) << 12) |
                                    ((local_bytes[innerI++] & 0x3F) << 6) |
                                    (local_bytes[innerI++] & 0x3F);
                            }
                        }
                    }

                    col++;

                    if (codePoint <= 0xFFFF) {
                        local_charBuffer[bufIdx++] = codePoint;
                    } else {
                        codePoint -= 0x10000;
                        local_charBuffer[bufIdx++] = (codePoint >> 10) + 0xD800;
                        local_charBuffer[bufIdx++] = (codePoint & 0x3FF) + 0xDC00;
                    }
                }

                // Trim trailing spaces so trailing whitespace isn't drawn
                while (bufIdx > 0 && local_charBuffer[bufIdx - 1] === 32) {
                    bufIdx--;
                }

                if (bufIdx > 0) {
                    let outStr;
                    if (bufIdx === 1) {
                        outStr = String.fromCharCode(local_charBuffer[0]);
                    }
                    else if (bufIdx < 64) {
                        outStr = '';
                        for (let k = 0; k < bufIdx; k++) {
                            outStr += String.fromCharCode(local_charBuffer[k]);
                        }
                    }
                    else {
                        outStr = String.fromCharCode.apply(null, local_charBuffer.subarray(0, bufIdx));
                    }

                    mapTokenColorStyleId_toArrayOfSpan[initialStyleId].push(
                        acquireSpan_scroll(
                            outStr,
                            countDrawnCharacters * local_characterWidth
                        )
                    );
                }

                countDrawnCharacters = col;
            }
        }
    }
}


function spanPool_reclaimAllBeforeSetText() {
  const cache_Line_ColorMap = mapRingBufferIndex_toMapTokenColorStyleId;
  const local_virtualCount = virtualCount;

  for (let v = 0; v < local_virtualCount; v++) {
    const colorsMap = cache_Line_ColorMap[v];

    for (let styleIdx = 0; styleIdx < 9; styleIdx++) {
      const bucket = colorsMap[styleIdx];
      const bucketLen = bucket.length;

      for (let b = 0; b < bucketLen; b++) {
        const span = bucket[b];
        span.text = '';
        spanPool[spanPoolCount++] = span;
      }

      bucket.length = 0;
    }
  }
}

/** TODO: shrink any arrays that are massive due to a single line of many tokens of some particular color etc... */
function spanPool_trimSurplusAfterSetText() {
  // Exact trim: keep 0 idle objects (or use e.g. `const headroom = virtualCount * 2;` for scroll buffer)
  const targetIdleCount = virtualCount * 2;

  if (spanPoolCount > targetIdleCount) {
    spanPoolCount = targetIdleCount;
  }

  if (spanPool.length > spanPoolCount) {
    spanPool.length = spanPoolCount;
  }

  const localSpanPool = spanPool;
  const spanPoolLength = localSpanPool.length;
  for (let i = 0; i < spanPoolLength; i++) {
    let span = localSpanPool[i];
    if (span !== null && span !== undefined) { // TODO: can these ever be null / undefined?
        span.text = '';
    }
  }
}

function spanPool_resetForFileChange() {
  const cache_Line_ColorMap = mapRingBufferIndex_toMapTokenColorStyleId;
  const local_virtualCount = virtualCount;

  const MAX_SPAN_POOL_SIZE = virtualCount * 10;

  // 1. Reclaim spans from every slot in the ring buffer up to the cap
  for (let v = 0; v < local_virtualCount; v++) {
    const colorsMap = cache_Line_ColorMap[v];

    for (let styleIdx = 0; styleIdx < 9; styleIdx++) {
      const bucket = colorsMap[styleIdx];
      const bucketLen = bucket.length;

      for (let b = 0; b < bucketLen; b++) {
        if (spanPoolCount < MAX_SPAN_POOL_SIZE) {
          const span = bucket[b];
          span.text = '';
          spanPool[spanPoolCount++] = span;
        }
      }

      bucket.length = 0;
    }
  }

  // 2. Clamp count if the pool was already larger than the new cap (e.g. after window shrink)
  if (spanPoolCount > MAX_SPAN_POOL_SIZE) {
    spanPoolCount = MAX_SPAN_POOL_SIZE;
  }

  // 3. Truncate backing array to drop excess references
  if (spanPool.length > spanPoolCount) {
    spanPool.length = spanPoolCount;
  }
}

/**
 * TODO: verify that this works properly with "Relies on..." this function was copy, pasted, and modified from a function where that was true, but verify it is also true here.
 * TODO: ^Relies on `if (styleBuffer_capacity < textByteList_count) { styleBuffer_ensureCapacityForInsertion(0, textByteList_count); }`
 * from `finalizeEdit` in order to guarantee within bound reads on `styleBuffer` (aka: `local_styles`)
 * 
 * This is guaranteed to return an array with at least an empty span of default color syntax highlighting at xCoord of 0.
 * 
 * (this function is used when editing a line of text, so you need to always have at least one span so you can append text to it.)
 * 
 * (whereas when scrolling, you might not generate even a single span if the line is completely empty.)
 * 
 * (you need to invoke a separate function after this one to write the sorted spans into the scroll logic's that needs the spans grouped by syntax color id...
 *  if you want the edit to continue showing on screen when you scroll by even 1 pixel...
 *  if you scroll the line entirely out of viewport and back into, you'll have the scroll logic generate this itself and your edit will appear correctly due to a prior finalization of the edit having been forcibly performed.)
 */
function Cache_lineSpans(indexLine, ringBufferIndex) {
    const local_lineEndPositionList_data = lineEndPositionList_data;
    const local_lineEndPositionList_count = lineEndPositionList_count;
            
    // If you intend to use the variables 'new_lineStart' or 'new_lineEnd': Important detail to consider: the lines that are >= lineEndPositionList_count will continually increment new_lineStart by 1 So if you expect this to accurately represent the EOF position when it is in view, it probably does NOT.
    let new_lineStart = 0;
    let new_lineEnd = -1;
    if (indexLine < local_lineEndPositionList_count && indexLine !== 0) {
        new_lineEnd = local_lineEndPositionList_data[indexLine - 1];
    }

    const cache = mapRingBufferIndex_toFlatOrderedSpans;
    const cacheNUMBERS = mapRingBufferIndex_toLineNumberString;
    const local_tokenColors = tokenColors;
    const local_bytes = textByteList_bytes;
    const local_styles = styleBuffer; // Your matching parallel array
    const maxStyleLen = local_styles.length; // Gives V8 BCE static proof
    const local_charBuffer = charBuffer;

    const local_characterWidth = EDI_characterWidth;

    let countDrawnCharacters = 0;

    const lineSpans = [];
    cache[ringBufferIndex] = lineSpans;

    // THIS WILL CALCULATE THE TEXT OF THE LINENUMBER AND THE LINE OF TEXT ITSELF AND ONLY DO SO FOR THE NEWLY SCROLLED INTO VIEW LINES

    new_lineStart = new_lineEnd + 1;
    if (indexLine < local_lineEndPositionList_count) {
        cacheNUMBERS[ringBufferIndex] = String(indexLine + 1);
        new_lineEnd = local_lineEndPositionList_data[indexLine];
    } else {
        cacheNUMBERS[ringBufferIndex] = '~';
        new_lineEnd = new_lineStart;
    }

    if (new_lineStart !== new_lineEnd) {

        // remove bound checks
        const safeLineEnd = new_lineEnd < maxStyleLen ? new_lineEnd : maxStyleLen;

        let innerI = new_lineStart;
        let col = 0; // Completely local counter now, no object tracking property needed!

        while (innerI < safeLineEnd) {
            let bufIdx = 0;
            const initialStyleId = local_styles[innerI];

            // Inner token consumption loop: stops on style change OR when local_charBuffer reaches 2044
            // (2044 leaves 4 slots of headroom for a 4-space tab or 2-unit surrogate pair without inner bounds checks)
            while (innerI < safeLineEnd && bufIdx < 2044) {
                if (local_styles[innerI] !== initialStyleId) {
                    break; // Hit a token boundary, drop out to push this span
                }

                let codePoint = local_bytes[innerI++];

                // FAST PATH: Horizontal tab (ASCII 9)
                if (codePoint === 0x09) {
                    const spacesNeeded = 4 - (col & 3);
                    col += spacesNeeded;

                    for (let s = 0; s < spacesNeeded; s++) {
                        local_charBuffer[bufIdx++] = 32;
                    }
                    continue;
                }

                // Multi-byte UTF-8 parsing
                if ((codePoint & 0x80) !== 0) {
                    if ((codePoint & 0xE0) === 0xC0) {
                        if (innerI < safeLineEnd) {
                            codePoint = ((codePoint & 0x1F) << 6) | (local_bytes[innerI++] & 0x3F);
                        }
                    }
                    else if ((codePoint & 0xF0) === 0xE0) {
                        if (innerI + 1 < safeLineEnd) {
                            codePoint = ((codePoint & 0x0F) << 12) |
                                ((local_bytes[innerI++] & 0x3F) << 6) |
                                (local_bytes[innerI++] & 0x3F);
                        }
                    }
                    else if ((codePoint & 0xF8) === 0xF0) {
                        if (innerI + 2 < safeLineEnd) {
                            codePoint = ((codePoint & 0x07) << 18) |
                                ((local_bytes[innerI++] & 0x3F) << 12) |
                                ((local_bytes[innerI++] & 0x3F) << 6) |
                                (local_bytes[innerI++] & 0x3F);
                        }
                    }
                }

                col++;

                if (codePoint <= 0xFFFF) {
                    local_charBuffer[bufIdx++] = codePoint;
                } else {
                    codePoint -= 0x10000;
                    local_charBuffer[bufIdx++] = (codePoint >> 10) + 0xD800;
                    local_charBuffer[bufIdx++] = (codePoint & 0x3FF) + 0xDC00;
                }
            }

            // Single flush per span: zero-allocation loop for short tokens, .apply() for large chunks
            let outStr;
            if (bufIdx === 1) {
                outStr = String.fromCharCode(local_charBuffer[0]);
            }
            else if (bufIdx < 64) {
                outStr = '';
                for (let k = 0; k < bufIdx; k++) {
                    outStr += String.fromCharCode(local_charBuffer[k]);
                }
            }
            else {
                outStr = String.fromCharCode.apply(null, local_charBuffer.subarray(0, bufIdx));
            }

            //// Write token output directly into your line spans array record
            lineSpans.push(acquireSpan_edit(
                outStr,
                countDrawnCharacters * local_characterWidth,
                local_tokenColors[initialStyleId],
            ));
            countDrawnCharacters += outStr.length;
        }
    }
    else { // IF THE LINE IS COMPLETELY EMPTY (0 Bytes)
        lineSpans.push(acquireSpan_edit(
            '',
            countDrawnCharacters * local_characterWidth,
            local_tokenColors[0],
        ));
        // countDrawnCharacters += outStr.length; (this case is 0 so commenting it out, but including comment for pattern's sake)
    }
}

function render_do_Clear() {
    //drawCursor(/*NOTscrollCursorIntoView*/ false);
    //EDI_clearSelectionStyle();
    // TODO: Clear the ring buffer state?
    // TODO: What does the above todo mean? "TODO: Clear the ring buffer state?"
}

function render_do_SetText() {
    render_do_Clear();

    update_verticalVirtualizationBoundary();
    drawGutter_Width(lineEndPositionList_count);
    drawHorizontalScrollbar();
    render_force_fullscreen_redraw();

    spanPool_trimSurplusAfterSetText();
}

function render_do_IndentMore() {
    
    if (cursor_editKind !== 6 /*EditKind.IndentMore*/) {
        return;
    }

    if (cursor_edit_eventCount_drawn >= cursor_edit_eventCount_occurred) {
        return;
    }

    const startingIndex = indent_startingIndex; // startingIndex is the larger index
    const SMALL_lineAndColumnIndices_indexLine = indent_SMALL_lineAndColumnIndices_indexLine;

    // TODO: Consider having this string available rather than making it everytime this function is invoked.
    //let EDI_on_tab_string = decoder.decode(on_tab_bytes);
    let EDI_on_tab_string = '    '; // you need spaces for the UI to render correctly, regardless of if user has tabs or spaces

    let mostRecentRingBufferIndex = -1;
    let mostRecentLineSpans = undefined;

    // TODO: create 'EDI_on_tab_string' based on the amount of remaining eventCount to be drawn.
    while (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        cursor_edit_eventCount_drawn++;
        
        let lineI = virtualIndexLine - 1;
        let ringBufferIndex = ringBuffer_indexZero - 1;
        const ringBufferLength = virtualCount;
        for (let ringBufferCounter = 0; ringBufferCounter < ringBufferLength; ringBufferCounter++) {
            lineI++;
            ringBufferIndex++;
            if (ringBufferIndex >= ringBufferLength) {
                ringBufferIndex = 0;
            }

            if (lineI < SMALL_lineAndColumnIndices_indexLine || lineI > startingIndex) {
                continue;
            }

            let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[ringBufferIndex];
            if (lineSpans === undefined) {
                Cache_lineSpans(lineI, ringBufferIndex);
                lineSpans = mapRingBufferIndex_toFlatOrderedSpans[ringBufferIndex];
            }
            mostRecentRingBufferIndex = ringBufferIndex;
            mostRecentLineSpans = lineSpans;
            lineSpans.unshift(new Span(EDI_on_tab_string, /*xCoord*/ 0, tokenColors[0]));
        }
    }

    // TODO: track the lines that were modified and redraw them all.
    if (mostRecentRingBufferIndex !== -1 && mostRecentLineSpans !== undefined) {
        render_do_RedrawLineFromSpanArray(mostRecentRingBufferIndex, mostRecentLineSpans);
    }
}

function render_do_IndentLess() {
    if (cursor_editKind !== 7 /*EditKind.IndentLess*/) {
        return;
    }

    const startingIndex = indent_startingIndex; // startingIndex is the larger index
    const SMALL_lineAndColumnIndices_indexLine = indent_SMALL_lineAndColumnIndices_indexLine;

    if (cursor_edit_eventCount_drawn === 0) {
        const local_virtualCount = virtualCount;
        const local_indent_less_remember_column_indices = new Array(local_virtualCount);
        for (let i = 0; i < local_virtualCount; i++) {
            local_indent_less_remember_column_indices[i] = 0;
        }
        indent_less_remember_column_indices = local_indent_less_remember_column_indices;
    }

    const local_indent_less_remember_column_indices = indent_less_remember_column_indices;

    let mostRecentRingBufferIndex = -1;
    let mostRecentLineSpans = undefined;

    while (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        cursor_edit_eventCount_drawn++;

        let lineI = virtualIndexLine - 1;
        let ringBufferIndex = ringBuffer_indexZero - 1;
        const ringBufferLength = virtualCount;
        for (let ringBufferCounter = 0; ringBufferCounter < ringBufferLength; ringBufferCounter++) {
            lineI++;
            ringBufferIndex++;
            if (ringBufferIndex >= ringBufferLength) {
                ringBufferIndex = 0;
            }

            if (lineI < SMALL_lineAndColumnIndices_indexLine || lineI > startingIndex) {
                continue;
            }

            //let innerRemoveCount = 0;
            //let seenSpace = false;
            //const firstSpan = lineSpans[0]; // TODO: You should make it so there is always at minimum an empty string in lineSpans.
                                              // TODO: Editing this way makes horizontal virtualization a pain, unless maybe you store the horizontal scroll position at time of caching but then you'd have to constantly recalculate the cache as you scroll horizontally, idk.
                                              // TODO: I'm gonna assume that lineSpans[0] is the only candidate because any contiguous whitespace would be grouped, and this function only cares about whitespace that starts a line.

            //const firstSpanText = firstSpan.text;
            //const firstSpanLength = firstSpanText.length;

            //outer: for (let i = 0; i < firstSpanLength; i++) {
            let visualInnerRemoveCount = 0;
            ret_getLineBoundaryPositions_raw(lineI);
            const line_start = ret_getLineBoundaryPositions_start;
            let lastValidIndexColumn = getLastValidIndexColumn_raw(lineI);
            let upperLimitIndexColumn;
            if (lastValidIndexColumn > 4) {
                upperLimitIndexColumn = 4;
            }
            else {
                upperLimitIndexColumn = lastValidIndexColumn;
            }
            let seenSpace = false;

            let i = local_indent_less_remember_column_indices[ringBufferIndex];
            upperLimitIndexColumn += i;
            if (upperLimitIndexColumn > lastValidIndexColumn) {
                lastValidIndexColumn = upperLimitIndexColumn;
            }

            outer: for (; i < upperLimitIndexColumn; i++) {
                // it only works cause it isn't batching...
                //
                const byte = textByteList_bytes[line_start + i]; // TODO: this should be using the bytes themselves no reason to use 'fromCharCode'
                switch (byte) {
                    case 32 /*CONST_EDI_ASCII_SPACE*/:
                        seenSpace = true;
                        visualInnerRemoveCount++;
                        break;
                    case 9 /*CONST_ASCII_TAB*/:
                        if (!seenSpace) {
                            visualInnerRemoveCount += (4 - (visualInnerRemoveCount % 4));
                            i++; /// the break outer won't increment need to consume this one
                        }
                        else {
                            visualInnerRemoveCount = 0; // This code currently only handles one IndentLess event at a time. So if you ever see spaces not filling out to a tab stop and then a tab comes after the spaces to reach the tab stop, the tab will just expand.
                                                        // TODO: There's other places in the code that you need to handle such an occassion as well^
                        }
                        break outer;
                    default:
                        break outer;
                }
            }
// write code to trigger finalize redraw to test that the finalize sets the selection correctly.
// - [ ] v2 => write code to do above but redetermine the selection drawing from the selection data in and of itself (the selection positions) so you know it doesn't just "look" correct.
            if (lineI === startingIndex) {
                indent_largeSelectionOffset -= visualInnerRemoveCount;
            } // is an if if
            if (lineI === SMALL_lineAndColumnIndices_indexLine) {
                indent_smallSelectionOffset -= visualInnerRemoveCount;
            } // is an if if if
            if (lineI === cursor_indexLine) {
                cursorVisualColumnIndex -= visualInnerRemoveCount;
            }

            local_indent_less_remember_column_indices[ringBufferIndex] = i;

            let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[ringBufferIndex];
            if (lineSpans === undefined) {
                Cache_lineSpans(lineI, ringBufferIndex);
                lineSpans = mapRingBufferIndex_toFlatOrderedSpans[ringBufferIndex];
            }
            mostRecentLineSpans = lineSpans;
            mostRecentRingBufferIndex = ringBufferIndex;
            //const firstSpan = lineSpans[0]; // TODO: You should make it so there is always at minimum an empty string in lineSpans.
                                              // TODO: Editing this way makes horizontal virtualization a pain, unless maybe you store the horizontal scroll position at time of caching but then you'd have to constantly recalculate the cache as you scroll horizontally, idk.
                                              // TODO: I'm gonna assume that lineSpans[0] is the only candidate because any contiguous whitespace would be grouped, and this function only cares about whitespace that starts a line.

            //const firstSpanText = firstSpan.text;
            //const firstSpanLength = firstSpanText.length;

            let targetSpanIndex = 0;
            let runningColumnIdx = 0;
            let targetSpan = null;
            let relativeIndex = 0;
            let remainingCharacterRemovals = visualInnerRemoveCount;

            // 1. Target the specific line row index where the typing is taking place
            const activeLine = lineI;

            // 2. Determine the column position where the *first character of this edit burst* began
            const editStartColumn = 0;

            // Find the precise column location of the characters we are about to remove right now
            const currentEditColumn = 0;
            let isAtEndOfLine = false;

            // 3. Scan the cached spans to find where currentEditColumn lands
            for (let i = 0; i < lineSpans.length; i++) {
                const span = lineSpans[i];
                const spanLength = span.text.length;

                if (currentEditColumn >= runningColumnIdx && currentEditColumn < runningColumnIdx + spanLength) {
                    targetSpanIndex = i;
                    targetSpan = span;
                    relativeIndex = currentEditColumn - runningColumnIdx;
                    
                    // If the cursor hits exactly between two spans, your rule dictates targeting 
                    // the left span at its trailing length index. We break early to lock onto it.
                    break;
                }
                runningColumnIdx += spanLength;
                if (currentEditColumn === runningColumnIdx && i === lineSpans.length - 1) { // TODO: This if statement isn't well understood. I had 'currentEditColumn === runningColumnIdx' alone until I had a case that needed 'i === lineSpans.length - 1'... TODO: look into this (I just don't have the energy right now).
                    isAtEndOfLine = true;
                }
            }

            if (targetSpan === null) {
                if (!isAtEndOfLine) {
                    throw new Error();
                }
                else {
                    targetSpanIndex = lineSpans.length;

                    // NOTE: is undefined until 'if (isAtEndOfLine)' block runs
                    //targetSpan = lineSpans[targetSpanIndex];

                    relativeIndex = 0;
                }
            }

            while (remainingCharacterRemovals > 0) {
                //cursor_edit_eventCount_drawn = cursor_edit_eventCount_occurred;
                // you can't do the cursor_edit_eventCount_drawn immediately cause you need to determine how much of the current span can actually be deleted then move to the next span etc...
                
                if (isAtEndOfLine) {
                    throw new Error();
                }

                // 4. If we successfully isolated the text slice segment inside the cache, modify it
                const possibleCharacterRemovals = targetSpan.text.length - relativeIndex;
                const actualCharacterRemovals = remainingCharacterRemovals <= possibleCharacterRemovals ? remainingCharacterRemovals : possibleCharacterRemovals;

                // TODO: are you missing checks for whether the target span is ''?

                // ...the text inline directly into the string reference inside the cache array frame
                if (actualCharacterRemovals === targetSpan.text.length && lineSpans.length > 1) {
                    lineSpans.splice(targetSpanIndex, 1);
                }
                else {
                    targetSpan.text = targetSpan.text.slice(0, relativeIndex) + targetSpan.text.slice(relativeIndex + actualCharacterRemovals);
                }
                
                remainingCharacterRemovals -= actualCharacterRemovals;

                if (remainingCharacterRemovals > 0) {
                    if (targetSpanIndex < lineSpans.length) {
                        targetSpan = lineSpans[targetSpanIndex];
                        relativeIndex = 0;
                    }
                    else {
                        isAtEndOfLine = true;
                    }
                }
            }
        }
    }

    // TODO: track the lines that were modified and redraw them all.
    if (mostRecentRingBufferIndex !== -1 && mostRecentLineSpans !== undefined) {
        render_do_RedrawLineFromSpanArray(mostRecentRingBufferIndex, mostRecentLineSpans);
    }
    else {
        render_do_RedrawCacheAsIs();
    }
}

function render_do_DuplicateOrPaste() {

    if (cursor_editKind !== 10 /*EditKind.Duplicate*/ && cursor_editKind !== 9 /*EditKind.Paste*/) {
        return;
    }

    let hasSeenNonZeroLinesInsertedCountBoolean = false;
    let mostRecentRingBufferIndex = -1;
    let mostRecentLineSpans = undefined;

    while (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        cursor_edit_eventCount_drawn++;

        let byteArray = null;
        let insert_character_count = 0;
        let linesInsertedCount = 0;

        if (cursor_editKind === 10 /*EditKind.Duplicate*/) {
            cursor_edit_eventCount_drawn++;
            byteArray = cursor_duplication_bytes;
            insert_character_count = byteArray.length;
            linesInsertedCount = cursor_duplication_totalLineEndCount;
            // TODO: for duplicate: (this never would cache too cause finalize clear edit state is if (true) for duplicate to clear state.)
            // cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = new Array(cursor_paste_clipboardContent_arrayLinePositions_OFFSETS.length);
        }
        else if (cursor_editKind === 9 /*EditKind.Paste*/) {
            cursor_edit_eventCount_drawn++;
            byteArray = cursor_paste_clipboardContent_bytes;
            insert_character_count = cursor_paste_clipboardContent_string.length;
            linesInsertedCount = cursor_paste_clipboardContent_totalLineEndCount;
            if (cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray === null) {
                cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = new Array(cursor_paste_clipboardContent_arrayLinePositions_OFFSETS.length);
            }
        }

        // 1. Target the specific line row index where the typing is taking place
        let activeLine = cursor_indexLine;

        // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
        let activeLine_ringBufferIndex = activeLine - virtualIndexLine;
        if (activeLine_ringBufferIndex >= virtualCount || activeLine_ringBufferIndex < 0) activeLine_ringBufferIndex = -1;
        else activeLine_ringBufferIndex = (activeLine_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
        if (activeLine_ringBufferIndex < 0) { return; } // line is not in viewport

        mostRecentRingBufferIndex = activeLine_ringBufferIndex;

        let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
        if (lineSpans === undefined) {
            Cache_lineSpans(activeLine, activeLine_ringBufferIndex);
            lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
        }

        mostRecentLineSpans = lineSpans;

        // 2. Determine the column position where the *first character of this edit burst* began
        // We use indexColumn minus the absolute total length of characters typed in this current edit session
        let editStartColumn = cursorVisualColumnIndex;// - cursor_editLength_characters;
        
        // Find the precise column location of the characters we are about to insert right now
        let currentEditColumn = editStartColumn;// + cursor_edit_eventCount_drawingStateContinuationValue;

        let runningColumnIdx = 0;
        let targetedSpan = null;
        let relativeInsertIndex = 0;

        // 3. Scan the cached spans to find where currentEditColumn lands
        for (let i = 0; i < lineSpans.length; i++) {
            const span = lineSpans[i];
            const spanLength = span.text.length;

            // If the cursor lands completely inside this span, or exactly on its trailing right edge
            if (currentEditColumn >= runningColumnIdx && currentEditColumn <= runningColumnIdx + spanLength) {
                targetedSpan = span;
                relativeInsertIndex = currentEditColumn - runningColumnIdx;
                
                // If the cursor hits exactly between two spans, your rule dictates targeting 
                // the left span at its trailing length index. We break early to lock onto it.
                break;
            }
            runningColumnIdx += spanLength;
        }

        // 5. Commit the continuation value forward so the next frame knows where to pick up
        cursor_edit_eventCount_drawingStateContinuationValue = cursor_editLength_characters;

        if (targetedSpan === null) {
            // TODO: silent error bad
            //alert('// paste TODO: silent error bad');
            return;
        }

        // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
        let ringBufferIndex = activeLine - virtualIndexLine;
        if (ringBufferIndex >= virtualCount || ringBufferIndex < 0) ringBufferIndex = -1;
        else ringBufferIndex = (ringBufferIndex + ringBuffer_indexZero) % virtualCount;
        if (ringBufferIndex < 0) { return; } // line is not in viewport

        const insertionCountOfLines = linesInsertedCount;
        //if (insertionCount === 0) { return; }

        const final_ringBufferIndexItem = get_final_ringBufferIndex();

        // This case doesn't make sense, it means the virtualCount === 0
        // ^ TODO: This case doesn't quite make sense but nevertheless you'd probably still want to lean towards recalculating the cache in edge case scenarios like this but again this one in particular doesn't really matter cause it means nothing is being drawn.
        if (final_ringBufferIndexItem < 0) { render_force_fullscreen_redraw_RedrawCacheAsIs(); return; }
        // you can just "do nothing" so to speak (you need to "update the scrollbar" still / etc...) and you've already "update the scrollbar"ed so you just return.
        if (ringBufferIndex === final_ringBufferIndexItem) { return; }

        if (insertionCountOfLines > 0) {
            // If insertion count completely shifts visible TreeViewNodes that exist under the expanded TreeViewNode off screen you can just redraw every node below the one that was expanded.
            // TODO: determine a more optimized way to calculate this than just looping over and over.
            let availableRingBufferNodesVisuallyAfterExpandedOne = 0;
            for (let n_index = ringBufferIndex;;) {
                availableRingBufferNodesVisuallyAfterExpandedOne++;
                n_index = n_index + 1;
                if (n_index >= virtualCount) {
                    n_index -= virtualCount;
                }
                if (n_index === final_ringBufferIndexItem) {
                    break;
                }
            }
            
            const next_ringBufferIndex = ringBufferIndex + 1;
            if (next_ringBufferIndex >= virtualCount) {
                next_ringBufferIndex -= virtualCount;
            }

            hasSeenNonZeroLinesInsertedCountBoolean = true;
            if (insertionCountOfLines >= availableRingBufferNodesVisuallyAfterExpandedOne) {
                forceRefreshDraw_onclick();
                // finalize edit?
                //throw new Error();
                //EXPLORER_draw_BATCH_request(indexItem + 1, availableRingBufferNodesVisuallyAfterExpandedOne, 3, next_ringBufferIndex);
            }
            else {
                const final_indexItem = activeLine + availableRingBufferNodesVisuallyAfterExpandedOne; // TODO: This is a weird way to get the 'final_indexItem'
                handleRingBufferNodesThatAreOffscreen_DuplicateOrPaste(final_ringBufferIndexItem, final_indexItem, activeLine, ringBufferIndex, insertionCountOfLines);
                let n_ringBufferIndex = next_ringBufferIndex;
                for (let i = 0; i < insertionCountOfLines; i++) {
                    mapRingBufferIndex_toFlatOrderedSpans[n_ringBufferIndex].length = 1;
                    mapRingBufferIndex_toFlatOrderedSpans[n_ringBufferIndex][0].text = '';
                    n_ringBufferIndex = n_ringBufferIndex + 1;
                    if (n_ringBufferIndex >= virtualCount) {
                        n_ringBufferIndex -= virtualCount;
                    }
                }
                render_do_RedrawCacheAsIs();
                //render_specific_recache_INSERTION(activeLine + 1, insertionCount, availableRingBufferNodesVisuallyAfterExpandedOne, next_ringBufferIndex, false);
            }
            //return;
        }

        let insertionLength = 0;

        /** is a 0 based index, inclusive */
        let wordStart = 0;
        let wordLength = 0;

        // No need to consider '\r\n' and etc... only '\n'
        let linefeedLength = 0;

        /** TODO: All this variable needs to be is a boolean for whether you're at the end of the line or not. */
        let last_valid_indexColumn_currentLine_isAt = cursor_indexColumn === getLastValidIndexColumn_raw(cursor_indexLine);

        // TODO: An optimization to check whether you even need to redraw any lines perhaps is possible but it would add too much complexity at the moment and so it isn't being considered...
        // ...i.e.: if you're inserting so many lines that you know you'll scroll or that only a small amount of lines need to be redrawn due to predicting a scroll event.

        let offset = 0;

        /**
         * 0 => None,
         * 1 => '\n',
         * 2 => wordLetterOrDigit
         */
        let characterKindNumber_NEEDS_WRITTEN = 0;

        let lineOffset = 0;

        while (true) {

            characterKindNumber_NEEDS_WRITTEN = 0;

            if (offset >= insert_character_count) {
                if (wordLength > 0) characterKindNumber_NEEDS_WRITTEN = 2/*wordLetterOrDigit*/;
                else if (linefeedLength > 0) characterKindNumber_NEEDS_WRITTEN = 1/*'\n'*/;
            }
            else {
                switch (byteArray[offset]) {
                    case 10:
                        if (wordLength > 0) characterKindNumber_NEEDS_WRITTEN = 2/*wordLetterOrDigit*/;
                        break;
                    default:
                        if (linefeedLength > 0) characterKindNumber_NEEDS_WRITTEN = 1/*'\n'*/;
                        break;
                }
            }
            switch (characterKindNumber_NEEDS_WRITTEN) {
                case 1/*'\n'*/:
                    cursor_indexColumn = 0;
                    cursorVisualColumnIndex = 0;

                    // you're only gonna need the lastSplitText for the final line

                    // 1. Target the specific line row index where the typing is taking place
                    // TODO: Ensure that this isn't used in the finalize, (it shouldn't be but just double check)
                    cursor_indexLine += 1;
                    activeLine = cursor_indexLine;

                    // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
                    let activeLine_ringBufferIndex = activeLine - virtualIndexLine;
                    if (activeLine_ringBufferIndex >= virtualCount || activeLine_ringBufferIndex < 0) activeLine_ringBufferIndex = -1;
                    else activeLine_ringBufferIndex = (activeLine_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
                    if (activeLine_ringBufferIndex < 0) { return; } // line is not in viewport

                    let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];

                    // 2. Determine the column position where the *first character of this edit burst* began
                    // We use indexColumn minus the absolute total length of characters typed in this current edit session
                    editStartColumn = 0;// - cursor_editLength_characters;
                    
                    // Find the precise column location of the characters we are about to insert right now
                    currentEditColumn = 0;// + cursor_edit_eventCount_drawingStateContinuationValue;

                    runningColumnIdx = 0;
                    targetedSpan = null;
                    relativeInsertIndex = 0;

                    // 3. Scan the cached spans to find where currentEditColumn lands
                    for (let i = 0; i < lineSpans.length; i++) {
                        const span = lineSpans[i];
                        const spanLength = span.text.length;

                        // If the cursor lands completely inside this span, or exactly on its trailing right edge
                        if (currentEditColumn >= runningColumnIdx && currentEditColumn <= runningColumnIdx + spanLength) {
                            targetedSpan = span;
                            relativeInsertIndex = currentEditColumn - runningColumnIdx;
                            
                            // If the cursor hits exactly between two spans, your rule dictates targeting 
                            // the left span at its trailing length index. We break early to lock onto it.
                            break;
                        }
                        runningColumnIdx += spanLength;
                    }

                    // 5. Commit the continuation value forward so the next frame knows where to pick up
                    cursor_edit_eventCount_drawingStateContinuationValue = cursor_editLength_characters;

                    if (targetedSpan === null) {
                        // TODO: silent error bad
                        //alert('// paste TODO: silent error bad');
                        return;
                    }

                    //last_valid_indexColumn_currentLine_isAt;

                    linefeedLength = 0;
                    break;
                case 2/*wordLetterOrDigit*/:
                    if (cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray !== null && cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray[lineOffset] === undefined) {
                        cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray[lineOffset] = decoder_CUSTOM.decodeLineWithTabs(byteArray, wordStart, wordStart + wordLength, editStartColumn);
                    }
                    // TODO: for duplicate: (this never would cache too cause finalize clear edit state is if (true) for duplicate to clear state.)
                    // cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray = new Array(cursor_paste_clipboardContent_arrayLinePositions_OFFSETS.length);
                    const word = cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray !== null
                        ? cursor_duplicationORpaste_cacheEachLineSubstringDecodedArray[lineOffset]
                        : decoder_CUSTOM.decodeLineWithTabs(byteArray, wordStart, wordStart + wordLength, editStartColumn);
                    lineOffset++;
                    targetedSpan.text = 
                        targetedSpan.text.slice(0, relativeInsertIndex) + 
                        word + 
                        targetedSpan.text.slice(relativeInsertIndex);
                    cursor_indexColumn += wordLength;
                    cursorVisualColumnIndex += wordLength;

                    wordStart = 0;
                    wordLength = 0;
                    break;
            }

            if (offset >= insert_character_count) {
                break;
            }
            else {
                switch (byteArray[offset]) {
                    case 10:
                        insertionLength++;
                        linefeedLength++;
                        break;
                    default:
                        insertionLength++;
                        if (wordLength === 0) { wordStart = offset; }
                        wordLength++;
                        break;
                }
            }

            ++offset;
        }

        if (linesInsertedCount > 0) {
            update_verticalVirtualizationBoundary(lineEndPositionList_count + linesInsertedCount);
            lineWasInsertedValidateGutter(lineEndPositionList_count + linesInsertedCount);
        }
    }

    cursor_STORED_visualWidth = cursorVisualColumnIndex;

    if (hasSeenNonZeroLinesInsertedCountBoolean || mostRecentRingBufferIndex === -1 || mostRecentLineSpans === undefined) {
        render_do_RedrawCacheAsIs();
    }
    else {
        render_do_RedrawLineFromSpanArray(mostRecentRingBufferIndex, mostRecentLineSpans);
    }
}

function handleRingBufferNodesThatAreOffscreen_DuplicateOrPaste(final_ringBufferIndex, final_indexItem, indexItem_of_expanded_node, ringBufferIndex_of_expanded_node, recycleCount) {
    let displaced_itemIndex = indexItem_of_expanded_node + 1;
    let displaced_ringBufferIndex = ringBufferIndex_of_expanded_node + 1;
    if (displaced_ringBufferIndex >= virtualCount) {
        displaced_ringBufferIndex -= virtualCount;
    }

    // TODO: calculate the earliest recycled node faster than just "looping a minus 1 over and over"
    let recycle_itemIndex = final_indexItem;
    let recycle_ringBufferIndex = final_ringBufferIndex;
    for (let i = 1/* start at 1 so you skip a loop */; i < recycleCount; i++) {
        recycle_itemIndex--;
        recycle_ringBufferIndex--;
        if (recycle_ringBufferIndex < 0) {
            recycle_ringBufferIndex = virtualCount - 1;
        }
    }

    const inclusive_earliest_recycle_ringBufferIndex = recycle_ringBufferIndex;

    // 3. Perform a block rotation via triple-reversal 
    // This repositions all 'displaced(s)' and 'recycle(s)' in O(N) operations total, discarding the nested loops
    const end_of_recycle_block = final_ringBufferIndex;
    
    let endOfDisplacedBlock = inclusive_earliest_recycle_ringBufferIndex - 1;
    if (endOfDisplacedBlock < 0) {
        endOfDisplacedBlock = virtualCount - 1;
    }

    reverseBufferSegment(displaced_ringBufferIndex, endOfDisplacedBlock);                   // Reverse Displaced(s)
    reverseBufferSegment(inclusive_earliest_recycle_ringBufferIndex, end_of_recycle_block); // Reverse Recycle(s)
    reverseBufferSegment(displaced_ringBufferIndex, end_of_recycle_block);                  // Reverse entire window

    // The 'recycles' will be drawn with their text, depth, and translateY immediately after this function so you can skip them.
    // Since everything was reversed in earlier steps this is the way to do exactly that.
    for (let i = 0; i < recycleCount; i++) {
        displaced_ringBufferIndex++;
        if (displaced_ringBufferIndex >= virtualCount) {
            displaced_ringBufferIndex -= virtualCount
        }
        displaced_itemIndex++;
    }

    for (;;) {
        if (displaced_ringBufferIndex === final_ringBufferIndex) {
            break;
        }

        displaced_itemIndex++;

        displaced_ringBufferIndex++;
        if (displaced_ringBufferIndex >= virtualCount) {
            displaced_ringBufferIndex -= virtualCount
        }
    }
}

function render_do_TabKey() {
    if (cursor_editKind !== 5 /*EditKind.Tab*/) {
        return;
    }

    if (cursor_edit_eventCount_drawn >= cursor_edit_eventCount_occurred) {
        return;
    }

    // You need spaces when updating the cache otherwise they won't render correctly.
    const EDI_on_tab_string = '    ';

    while (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        cursor_edit_eventCount_drawn++;

        // 1. Target the specific line row index where the typing is taking place
        const activeLine = cursor_indexLine;

        // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
        let activeLine_ringBufferIndex = activeLine - virtualIndexLine;
        if (activeLine_ringBufferIndex >= virtualCount || activeLine_ringBufferIndex < 0) activeLine_ringBufferIndex = -1;
        else activeLine_ringBufferIndex = (activeLine_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
        if (activeLine_ringBufferIndex < 0) { return; } // line is not in viewport
        
        let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
        if (lineSpans === undefined) {
            Cache_lineSpans(cursor_indexLine, activeLine_ringBufferIndex);
            lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
        }

        // 2. Determine the column position where the *first character of this edit burst* began
        // We use indexColumn minus the absolute total length of characters typed in this current edit session
        //const editStartColumn = cursor_indexColumn - cursor_editLength_characters;
        let editStartColumn = cursorVisualColumnIndex - cursor_editLengthVisual;// - cursor_editLength_characters;

        if (cursor_edit_eventCount_occurred > 1) {
            editStartColumn -= (4 * (cursor_edit_eventCount_occurred - 1));
        }
        
        // Find the precise column location of the characters we are about to insert right now
        const currentEditColumn = editStartColumn;// + cursor_edit_eventCount_drawingStateContinuationValue;

        let runningColumnIdx = 0;
        let targetedSpan = null;
        let relativeInsertIndex = 0;

        // 3. Scan the cached spans to find where currentEditColumn lands
        for (let i = 0; i < lineSpans.length; i++) {
            const span = lineSpans[i];
            const spanLength = span.text.length;

            // If the cursor lands completely inside this span, or exactly on its trailing right edge
            if (currentEditColumn >= runningColumnIdx && currentEditColumn <= runningColumnIdx + spanLength) {
                targetedSpan = span;
                relativeInsertIndex = currentEditColumn - runningColumnIdx;
                
                // If the cursor hits exactly between two spans, your rule dictates targeting 
                // the left span at its trailing length index. We break early to lock onto it.
                break;
            }
            runningColumnIdx += spanLength;
        }

        // 4. If we successfully isolated the text slice segment inside the cache, modify it
        if (targetedSpan !== null) {
            // Decode only the new slice of un-drawn keys typed during this frame frame burst
            const freshlyTypedString = cursor_edit_eventCount_drawn === 1
                ? (cursor_editLengthVisual === 4 ? EDI_on_tab_string : ' '.repeat(cursor_editLengthVisual))
                : EDI_on_tab_string;

            // Splice the text inline directly into the string reference inside the cache array frame
            targetedSpan.text = 
                targetedSpan.text.slice(0, relativeInsertIndex) + 
                freshlyTypedString + 
                targetedSpan.text.slice(relativeInsertIndex);
        }

        // 5. Commit the continuation value forward so the next frame knows where to pick up
        cursor_edit_eventCount_drawingStateContinuationValue = cursor_editLength_characters;

        render_do_RedrawLineFromSpanArray(activeLine_ringBufferIndex, lineSpans);
    }
}

function render_do_EnterKey() {
    // TODO: This is wrong because you haven't inserted the lines yet so you just redraw the exact same height more or less (it does "work somewhat" cause you can miss and then at some point you'll probably hit enter again and see it fix something but that's still wrong.).
    update_verticalVirtualizationBoundary();

    if (cursor_editKind !== 8 /*EditKind.Enter*/) {
        return;
    }

    // TODO: instead of a loop, handle the rendering in a more optimized bulk operation that renders the remaining 'cursor_editLineFeedCount - cursor_edit_eventCount_drawn'
    while (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        cursor_edit_eventCount_drawn++;

        const local_lineEndPositionList_count = lineEndPositionList_count + cursor_edit_eventCount_drawn - 1;
        // See comment "Awkward explicit inlining of 'EXPLORER_indexItemTo_ringBufferIndexItem'" for more information.
        let tilde_ringBufferIndex = local_lineEndPositionList_count - virtualIndexLine;
        if (tilde_ringBufferIndex >= virtualCount || tilde_ringBufferIndex < 0) tilde_ringBufferIndex = -1;
        else tilde_ringBufferIndex = (tilde_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
        if (tilde_ringBufferIndex > 0) {
            mapRingBufferIndex_toLineNumberString[tilde_ringBufferIndex] = '' + (local_lineEndPositionList_count + 1);
        }
        
        // TODO: Rewrite this comment in a way that isn't rambling:
        //
        // Currently this is written in a way that ignores 'cursor_enterKeyEventKind' for the 'render'.
        // This is because consecutive enter key events are not necessarily rendered the same way.
        // For example, if the cursor is among a line. And you render the first enter key event.
        // The cursor is among a line.
        // But that second enter key event may or may not be among a line.
        // If indentation existed on the original line and prior to the cursor position,
        // that indentation is copied to the line that was created by the enter key event.
        // Thus, your cursor on the second enter key event is among a line.
        // But if there wasn't indentation, your cursor is actually at the start of the newly added line.

        //if (!lineIsPartOfTheCurrentVirtualizedContent) { // "!lineIsPartOfTheCurrentVirtualizedContent"
        //    // hmm is incorrect "nothing to draw", you need to actually draw maybe if the next index is in view
        //    // because you've split the line above it that was out of view?
        //    // TODO: I'm not sure.
        //    return;
        //}

        //if (isASingledOutCase) { throw new Error(); } // "isASingledOutCase case"

        // See comment "Awkward explicit inlining of 'EXPLORER_indexItemTo_ringBufferIndexItem'" for more information.
        let current_ringBufferIndex = cursor_editIndexLine - virtualIndexLine;
        if (current_ringBufferIndex >= virtualCount || current_ringBufferIndex < 0) current_ringBufferIndex = -1;
        else current_ringBufferIndex = (current_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
        if (current_ringBufferIndex < 0) { return; } // TODO: line is not in viewport (for enter key it still needs to be handled maybe probably)

        // See comment "Awkward explicit inlining of 'EXPLORER_indexItemTo_ringBufferIndexItem'" for more information.
        let final_ringBufferIndex = virtualCount - 1;
        if (final_ringBufferIndex >= virtualCount || final_ringBufferIndex < 0) final_ringBufferIndex = -1;
        else final_ringBufferIndex = (final_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
        if (final_ringBufferIndex < 0) { return; } // ???

        // TODO: (when holding enter key) Among a line, where you have indentation will recreate the same 'spanText' over and over, very wasteful. This includes the wasteful steps of substringing...
        // ...cache 'spanText'. (I think comment specifically refers to "among line" case. Where one might decide to concatenate the spanText and the split text over and over)
        //
        // TODO: The 'cursor_cached_indentation_string' needs to be changed to be '\t' => the amount of spaces for the given tab width so that the UI renders correctly (given the way it is written).
        //
        // TODO: You forgot 'cursor_cached_indentation_string' for enter key
        let spanText = cursor_cached_indentation_string;

        // TODO: cursor_cached_indentation_string ensure post rewrite that it is in each conditional branch (as of writing this comment I know it isn't)

        if (cursor_editIndexColumn === 0) { // start of line
            render_do_EnterKey_StartOfLine(current_ringBufferIndex, final_ringBufferIndex);
            return;
        }
        else {
            let lastValidIndexColumn = getLastValidIndexColumn_raw(cursor_editIndexLine);

            if (lastValidIndexColumn === cursor_editIndexColumn) { // end of line
                render_do_EnterKey_EndOfLine(current_ringBufferIndex, final_ringBufferIndex);
                return;
            }
            else { // among a line
                render_do_EnterKey_AmongALine(current_ringBufferIndex, final_ringBufferIndex);
                return;
            }
        }
    }

    drawGutter_Width(cursor_edit_eventCount_drawn + lineEndPositionList_count);

    // 6. Request a canvas redraw layout frame pass to force the changes onto the screen
    render_do_RedrawCacheAsIs();
    //EDI_render_TextContent();
    //EDI_render_Cursor();
}

function render_do_EnterKey_StartOfLine(current_ringBufferIndex, final_ringBufferIndex) {
    let loop_ringBufferIndex = final_ringBufferIndex;
    let final_lineSpans = mapRingBufferIndex_toMapTokenColorStyleId[final_ringBufferIndex];

    while (true) {
        let previous_ringBufferIndex = loop_ringBufferIndex - 1;
        if (previous_ringBufferIndex < 0) {
            previous_ringBufferIndex = virtualCount - 1;
        }
        mapRingBufferIndex_toMapTokenColorStyleId[loop_ringBufferIndex] = mapRingBufferIndex_toMapTokenColorStyleId[previous_ringBufferIndex];
        if (previous_ringBufferIndex === current_ringBufferIndex) {
            break;
        }
        loop_ringBufferIndex = previous_ringBufferIndex;
    }

    mapRingBufferIndex_toMapTokenColorStyleId[current_ringBufferIndex] = final_lineSpans;

    const currentLineSpans_colorMap = mapRingBufferIndex_toMapTokenColorStyleId[current_ringBufferIndex];
    for (let colorsMapIndex = 0; colorsMapIndex < 9; colorsMapIndex++) {
        const bucket = currentLineSpans_colorMap[colorsMapIndex];
        const bucketLen = bucket.length;
        for (let b = 0; b < bucketLen; b++) {
            const span = bucket[b];
            span.text = '';
            spanPool[spanPoolCount++] = span;
        }
        bucket.length = 0;
    }
    
    drawGutter_Width(cursor_edit_eventCount_drawn + lineEndPositionList_count);
    render_do_Scroll_doNotDecode();
}

function render_do_EnterKey_EndOfLine(current_ringBufferIndex, final_ringBufferIndex) {
    let loop_ringBufferIndex = final_ringBufferIndex;
    let final_lineSpans = mapRingBufferIndex_toMapTokenColorStyleId[final_ringBufferIndex];

    let next_ringBufferIndex = current_ringBufferIndex + 1;
    if (next_ringBufferIndex >= virtualCount) {
        next_ringBufferIndex -= virtualCount;
    }

    while (loop_ringBufferIndex !== next_ringBufferIndex) {
        let previous_ringBufferIndex = loop_ringBufferIndex - 1;
        if (previous_ringBufferIndex < 0) {
            previous_ringBufferIndex = virtualCount - 1;
        }

        mapRingBufferIndex_toMapTokenColorStyleId[loop_ringBufferIndex] = mapRingBufferIndex_toMapTokenColorStyleId[previous_ringBufferIndex];

        loop_ringBufferIndex = previous_ringBufferIndex;
    }

    mapRingBufferIndex_toMapTokenColorStyleId[next_ringBufferIndex] = final_lineSpans;
    const nextLineSpans = mapRingBufferIndex_toMapTokenColorStyleId[current_ringBufferIndex];
    for (let colorsMapIndex = 0; colorsMapIndex < 9; colorsMapIndex++) {
        const bucket = nextLineSpans[colorsMapIndex];
        const bucketLen = bucket.length;
        for (let b = 0; b < bucketLen; b++) {
            const span = bucket[b];
            span.text = '';
            spanPool[spanPoolCount++] = span;
        }
        bucket.length = 0;
    }

    drawGutter_Width(cursor_edit_eventCount_drawn + lineEndPositionList_count);
    render_do_Scroll_doNotDecode();
}

function render_do_EnterKey_AmongALine(current_ringBufferIndex, final_ringBufferIndex) {
    // among a line uses 'walkLineUntilIndexColumn', this function takes a cursor and accesses the fields: 'indexLine', and 'indexColumn'.
    // This is problematic because one needs to use cursor_editIndexColumn for this renderKind.
    // Since only this case needs the logic I'm going to isolate it to here.
    //
    // Remember 'indexLine', and 'indexColumn'.
    // Set them to the edit respective fields.
    //
    // Prior to returning from this function restore the original 'indexLine', and 'indexColumn'. (1 of 2)
    let remember_cursorIndexLine = cursor_indexLine;
    let remember_cursorIndexColumn = cursor_indexColumn;

    cursor_indexLine = cursor_editIndexLine;
    cursor_indexColumn = cursor_editIndexColumn;

    
    let relativeInsertIndex = 0;

    let targetedSpan = null;
    let targetedSpanIndex = 0;

    // 1. Target the specific line row index where the typing is taking place
    const activeLine = cursor_indexLine;

    let next_ringBufferIndex = current_ringBufferIndex + 1;
    if (next_ringBufferIndex >= virtualCount) {
        next_ringBufferIndex -= virtualCount;
    }

    let final_lineSpans = mapRingBufferIndex_toMapTokenColorStyleId[final_ringBufferIndex];

    let loop_ringBufferIndex = final_ringBufferIndex;

    while (loop_ringBufferIndex !== next_ringBufferIndex) {
        let previous_ringBufferIndex = loop_ringBufferIndex - 1;
        if (previous_ringBufferIndex < 0) {
            previous_ringBufferIndex = virtualCount - 1;
        }

        mapRingBufferIndex_toMapTokenColorStyleId[loop_ringBufferIndex] = mapRingBufferIndex_toMapTokenColorStyleId[previous_ringBufferIndex];

        loop_ringBufferIndex = previous_ringBufferIndex;
    }

    mapRingBufferIndex_toMapTokenColorStyleId[next_ringBufferIndex] = final_lineSpans;
    const nextLineSpans_colorMap = mapRingBufferIndex_toMapTokenColorStyleId[next_ringBufferIndex];
    for (let colorsMapIndex = 0; colorsMapIndex < 9; colorsMapIndex++) {
        const bucket = nextLineSpans_colorMap[colorsMapIndex];
        const bucketLen = bucket.length;
        for (let b = 0; b < bucketLen; b++) {
            const span = bucket[b];
            span.text = '';
            spanPool[spanPoolCount++] = span;
        }
        bucket.length = 0;
    }

    const currentLineSpans_colorMap = mapRingBufferIndex_toMapTokenColorStyleId[current_ringBufferIndex];
    for (let colorsMapIndex = 0; colorsMapIndex < 9; colorsMapIndex++) {
        const bucket = currentLineSpans_colorMap[colorsMapIndex];
        const bucketLen = bucket.length;
        for (let b = 0; b < bucketLen; b++) {
            const span = bucket[b];
            span.text = '';
            spanPool[spanPoolCount++] = span;
        }
        bucket.length = 0;
    }

    let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[current_ringBufferIndex];
    if (lineSpans === undefined) {
        Cache_lineSpans(cursor_indexLine, current_ringBufferIndex);
        lineSpans = mapRingBufferIndex_toFlatOrderedSpans[current_ringBufferIndex];
    }

    {
        if (lineSpans === undefined) {
            return;
        }

        // 2. Determine the column position where the *first character of this edit burst* began
        // We use indexColumn minus the absolute total length of characters typed in this current edit session
        const editStartColumn = cursor_indexColumn;// - cursor_editLength_characters;
        
        // Find the precise column location of the characters we are about to insert right now
        const currentEditColumn = editStartColumn;// + cursor_edit_eventCount_drawingStateContinuationValue;

        let runningColumnIdx = 0;

        // 3. Scan the cached spans to find where currentEditColumn lands
        for (let i = 0; i < lineSpans.length; i++) {
            const span = lineSpans[i];
            const spanLength = span.text.length;

            // If the cursor lands completely inside this span, or exactly on its trailing right edge
            if (currentEditColumn >= runningColumnIdx && currentEditColumn <= runningColumnIdx + spanLength) {
                targetedSpan = span;
                targetedSpanIndex = i;
                relativeInsertIndex = currentEditColumn - runningColumnIdx;
                
                // If the cursor hits exactly between two spans, your rule dictates targeting 
                // the left span at its trailing length index. We break early to lock onto it.
                break;
            }
            runningColumnIdx += spanLength;
        }
    }

    const data = targetedSpan.text;

    let firstText = data.substring(0, relativeInsertIndex);
    let lastText = data.substring(relativeInsertIndex);

    let nextLineSpans = mapRingBufferIndex_toFlatOrderedSpans[next_ringBufferIndex];
    if (nextLineSpans === undefined) {
        Cache_lineSpans(cursor_indexLine + 1, next_ringBufferIndex);
        nextLineSpans = mapRingBufferIndex_toFlatOrderedSpans[next_ringBufferIndex];
    }

    if (nextLineSpans.length > 0) {
        nextLineSpans.length = 1;
        nextLineSpans[0].text = /*spanText + */lastText;
        nextLineSpans[0].color = targetedSpan.color;
    }
    else {
        nextLineSpans.push(new Span(/*text*/ lastText, /*xCoord*/ 0, targetedSpan.color));
    }

    lineSpans[targetedSpanIndex].text = firstText;

    for (let i = targetedSpanIndex + 1; i < lineSpans.length; i++) {
        nextLineSpans.push(lineSpans[i]);
    }
    lineSpans.length = targetedSpanIndex + 1;

    // move tail to head?
    nextLineSpans.unshift(nextLineSpans.pop());

    // Prior to returning from this function restore the original 'indexLine', and 'indexColumn'. (2 of 2)
    cursor_indexLine = remember_cursorIndexLine;
    cursor_indexColumn = remember_cursorIndexColumn;

    drawGutter_Width(cursor_edit_eventCount_drawn + lineEndPositionList_count);

    overwrite_the_colorMap_cache(currentLineSpans_colorMap, lineSpans);
    overwrite_the_colorMap_cache(nextLineSpans_colorMap, nextLineSpans);

    render_do_Scroll_doNotDecode();

    //render_do_RedrawLineFromSpanArray(current_ringBufferIndex, lineSpans);
    //render_do_RedrawLineFromSpanArray(next_ringBufferIndex, nextLineSpans);
}

function clear_the_colorMap_cache(colorsMap) {
    for (let colorsMapIndex = 0; colorsMapIndex < 9; colorsMapIndex++) {
        const bucket = colorsMap[colorsMapIndex];
        const bucketLen = bucket.length;
        for (let b = 0; b < bucketLen; b++) {
            const span = bucket[b];
            span.text = '';
            spanPool[spanPoolCount++] = span;
        }
        bucket.length = 0;
    }
}

function overwrite_the_colorMap_cache(colorsMap, lineSpans) {
    const lineSpansLength = lineSpans.length;
    const local_tokenColors = tokenColors;
    const local_tokenColors_length = local_tokenColors.length;
    for (let i = 0; i < lineSpansLength; i++) {
        const span = lineSpans[i];
        const spanColor = span.color;
        let styleId = 0;
        for (let j = 0; j < local_tokenColors_length; j++) {
            if (local_tokenColors[j] === spanColor) {
                styleId = j;
                break;
            }
        }
        colorsMap[styleId].push(span);
    }
}

function render_do_RemoveSelection() {
    if (cursor_editKind !== 4 /*EditKind.RemoveTextNoBatching*/) {
        return;
    }

    if (cursor_edit_eventCount_drawn >= cursor_edit_eventCount_occurred) {
        return;
    }

    // RemoveSelection doesn't batch at the moment thus the equals rather than incrementing.
    // Although it doesn't "matter" cause they'd only ever be off by 1 but this way makes me feel less anxious nevertheless.
    cursor_edit_eventCount_drawn = cursor_edit_eventCount_occurred;
    
    let smallPosition = editret_RemoveSelection_smallPosition;
    let largePosition = editret_RemoveSelection_largePosition;

    let editLength = largePosition - smallPosition;

    let smallLineAndColumnIndices_indexLine = editret_RemoveSelection_smallLineAndColumnIndices_small_indexLine;
    let smallLineAndColumnIndices_indexColumn = editret_RemoveSelection_smallLineAndColumnIndices_small_indexColumn;

    let original_edit_length = cursor_editLength_characters;
    cursor_editLength_characters = 0;

    let linesRemovedCount = 0;
    // -1 since you can't remove EOF
    for (var iVarDependent = cursor_indexLine; iVarDependent < lineEndPositionList_count - 1; iVarDependent++) {
        let lineEnding = lineEndPositionList_data[iVarDependent];
        if (lineEnding >= cursor_editPosition && lineEnding < cursor_editPosition + editLength) {
            linesRemovedCount++;
            cursor_editLineFeedCount++;
            PENDING_lineEndPositionList_PENDING_insert(PENDING_lineEndPositionList_PENDING_count, lineEnding);
        }
        else {
            break;
        }
    }

    // TODO: two tabs one after another you delete the first one the second one falls into the first one's position...
    // ...and takes the tab-width of the first one which might not be equal to the second one.
    // Count line width after the edit? Probably not?

    if (linesRemovedCount === 0) {
        ret_getLineAndColumnIndices_raw(largePosition);
        let largeLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;

        ret_getLineBoundaryPositions_raw(smallLineAndColumnIndices_indexLine);
        let lineStart = ret_getLineBoundaryPositions_start;
        let lineEnd = ret_getLineBoundaryPositions_end;

        ret_getIndexFromColumn_RESET(smallLineAndColumnIndices_indexColumn, lineStart, lineEnd);
        let small_columnVisual = ret_getIndexFromX_visualColumns;

        // TODO: You don't have to RESET here but... this answer is ultimately going to be scrapped for something more correct so it isn't worth the time.
        ret_getIndexFromColumn_RESET(largeLineAndColumnIndices_indexColumn, lineStart, lineEnd);
        let large_columnVisual = ret_getIndexFromX_visualColumns;

        cursor_editLengthVisual += large_columnVisual - small_columnVisual;
    }

    // 5 stages
    // ========
    // - Remove selection on large position line
    // - Remove selection on small position line
    // - Visually merge the small position line and large position line (if applicable)
    // - Remove middle line(s)
    // - 'Draw lines that came into view' / 'clear text for any lines > text length and use a '~' in the gutter'

    // Remove selection on small position line
    let smallLineSpans = null;
    let smallLineSpans_RINGBUFFERINDEX = 0;
    {
        cursor_indexLine = smallLineAndColumnIndices_indexLine;
        cursor_indexColumn = smallLineAndColumnIndices_indexColumn;
        // TODO: this cursorVisualColumnIndex... logic here seems like it can be skipped here so long as you do it once by the end of the function to the correct indices.
        cursorVisualColumnIndex = smallLineAndColumnIndices_indexColumn;

        ret_getLineBoundaryPositions_raw(cursor_indexLine);
        const line_end = ret_getLineBoundaryPositions_end;

        let targetSpanIndex = 0;
        let runningColumnIdx = 0;
        let targetSpan = null;
        let relativeIndex = 0;
        let remainingCharacterRemovals;
        if (largePosition > line_end) {
            remainingCharacterRemovals = line_end - smallPosition;
        }
        else {
            remainingCharacterRemovals = largePosition - smallPosition;
        }

        // 1. Target the specific line row index where the typing is taking place
        const activeLine = cursor_indexLine;

        // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
        smallLineSpans_RINGBUFFERINDEX = activeLine - virtualIndexLine;
        if (smallLineSpans_RINGBUFFERINDEX >= virtualCount || smallLineSpans_RINGBUFFERINDEX < 0) smallLineSpans_RINGBUFFERINDEX = -1;
        else smallLineSpans_RINGBUFFERINDEX = (smallLineSpans_RINGBUFFERINDEX + ringBuffer_indexZero) % virtualCount;
        //if (activeLine_ringBufferIndex < 0) { return; } // line is not in viewport
        
        if (smallLineSpans_RINGBUFFERINDEX >= 0) { // line IS in viewport

            let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[smallLineSpans_RINGBUFFERINDEX];
            if (lineSpans === undefined) {
                Cache_lineSpans(activeLine, smallLineSpans_RINGBUFFERINDEX);
                lineSpans = mapRingBufferIndex_toFlatOrderedSpans[smallLineSpans_RINGBUFFERINDEX];
            }

            smallLineSpans = lineSpans;

            // 2. Determine the column position where the *first character of this edit burst* began
            const editStartColumn = cursor_indexColumn;

            // Find the precise column location of the characters we are about to remove right now
            const currentEditColumn = editStartColumn;
            let isAtEndOfLine = false;

            // 3. Scan the cached spans to find where currentEditColumn lands
            for (let i = 0; i < lineSpans.length; i++) {
                const span = lineSpans[i];
                const spanLength = span.text.length;

                if (currentEditColumn >= runningColumnIdx && currentEditColumn < runningColumnIdx + spanLength) {
                    targetSpanIndex = i;
                    targetSpan = span;
                    relativeIndex = currentEditColumn - runningColumnIdx;
                    
                    // If the cursor hits exactly between two spans, your rule dictates targeting 
                    // the left span at its trailing length index. We break early to lock onto it.
                    break;
                }
                runningColumnIdx += spanLength;
                if (currentEditColumn === runningColumnIdx && i === lineSpans.length - 1) { // TODO: This if statement isn't well understood. I had 'currentEditColumn === runningColumnIdx' alone until I had a case that needed 'i === lineSpans.length - 1'... TODO: look into this (I just don't have the energy right now).
                    isAtEndOfLine = true;
                }
            }

            if (targetSpan === null) {
                if (!isAtEndOfLine) {
                    throw new Error();
                }
                else {
                    targetSpanIndex = lineSpans.length;

                    // NOTE: is undefined until 'if (isAtEndOfLine)' block runs
                    //targetSpan = lineSpans[targetSpanIndex];

                    relativeIndex = 0;
                }
            }

            while (remainingCharacterRemovals > 0) {
                //cursor_edit_eventCount_drawn = cursor_edit_eventCount_occurred;
                // you can't do the cursor_edit_eventCount_drawn immediately cause you need to determine how much of the current span can actually be deleted then move to the next span etc...
                
                if (isAtEndOfLine) {
                    throw new Error('TODO: hit EOF');
                }

                // 4. If we successfully isolated the text slice segment inside the cache, modify it
                const possibleCharacterRemovals = targetSpan.text.length - relativeIndex;
                const actualCharacterRemovals = remainingCharacterRemovals <= possibleCharacterRemovals ? remainingCharacterRemovals : possibleCharacterRemovals;

                // ...the text inline directly into the string reference inside the cache array frame
                if (actualCharacterRemovals === targetSpan.text.length && lineSpans.length > 1) {
                    lineSpans.splice(targetSpanIndex, 1);
                }
                else {
                    targetSpan.text = targetSpan.text.slice(0, relativeIndex) + targetSpan.text.slice(relativeIndex + actualCharacterRemovals);
                }
                
                // 5. Commit the continuation value forward so the next frame knows where to pick up
                // (this step has a copy in the 'if (isAtEndOfLine)' block, the text is not completely equivalent)
                cursor_edit_eventCount_drawingStateContinuationValue += actualCharacterRemovals;
                cursor_edit_eventCount_drawn += actualCharacterRemovals;
                remainingCharacterRemovals -= actualCharacterRemovals;

                if (remainingCharacterRemovals > 0) {
                    if (targetSpanIndex < lineSpans.length) {
                        targetSpan = lineSpans[targetSpanIndex];
                        relativeIndex = 0;
                    }
                    else {
                        isAtEndOfLine = true;
                    }
                }
            }
        }
    }

    // Remove selection on large position line
    let largeLineSpans = null;
    let largeLineSpans_RINGBUFFERINDEX = 0;
    let whenHandlingSmallAndLargeMerge_shouldSwapLineSpansIfApplicable = false;
    if (linesRemovedCount > 0) {
        cursor_indexLine = cursor_indexLine + linesRemovedCount;
        cursor_indexColumn = 0;
        // TODO: this cursorVisualColumnIndex... logic here seems like it can be skipped here so long as you do it once by the end of the function to the correct indices.
        cursorVisualColumnIndex = 0;

        ret_getLineBoundaryPositions_raw(cursor_indexLine);
        const line_end = ret_getLineBoundaryPositions_end;

        let targetSpanIndex = 0;
        let runningColumnIdx = 0;
        let targetSpan = null;
        let relativeIndex = 0;
        let remainingCharacterRemovals = largePosition - ret_getLineBoundaryPositions_start;

        // 1. Target the specific line row index where the typing is taking place
        const activeLine = cursor_indexLine;

        // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
        largeLineSpans_RINGBUFFERINDEX = activeLine - virtualIndexLine;
        if (largeLineSpans_RINGBUFFERINDEX >= virtualCount || largeLineSpans_RINGBUFFERINDEX < 0) largeLineSpans_RINGBUFFERINDEX = -1;
        else largeLineSpans_RINGBUFFERINDEX = (largeLineSpans_RINGBUFFERINDEX + ringBuffer_indexZero) % virtualCount;
        //if (activeLine_ringBufferIndex < 0) { return; } // line is not in viewport
        
        let lineSpans;

        if (largeLineSpans_RINGBUFFERINDEX >= 0) {
            lineSpans = mapRingBufferIndex_toFlatOrderedSpans[largeLineSpans_RINGBUFFERINDEX];
            largeLineSpans = lineSpans;
            whenHandlingSmallAndLargeMerge_shouldSwapLineSpansIfApplicable = true;
        }
        else {
            //const indexLine = largeLineAndColumnIndices_indexLine;
            ret_getLineBoundaryPositions_raw(cursor_indexLine);
            const lineStart = ret_getLineBoundaryPositions_start;
            const lineEnd = ret_getLineBoundaryPositions_end;

            lineSpans = [];

            // IF THE LINE CONTAINS CHARACTERS
            if (lineStart !== lineEnd) {
                // 'aaaa' and then one 'Z' doesn't work you need to create the largeLineSpans so they can be edited by the earlier step
                // Execute a single loop invocation for the entire line text data
                decoder_CUSTOM.decodeLineTokens(
                    lineStart,
                    lineEnd,
                    lineSpans,
                    tokenColors,
                    textByteList_bytes,
                    styleBuffer,
                    styleBuffer_count
                );
            }
            // FIXED BOUNDARY: IF THE LINE IS COMPLETELY EMPTY (0 Bytes)
            else {
                const existingSpan = lineSpans[0];
                existingSpan.text = '';
                existingSpan.color = tokenColors[0] || '#ffffff'; // Fallback to standard color
                lineSpans.length = 1;
            }

            largeLineSpans = lineSpans;
            whenHandlingSmallAndLargeMerge_shouldSwapLineSpansIfApplicable = false;
        }

        // 2. Determine the column position where the *first character of this edit burst* began
        const editStartColumn = cursor_indexColumn;

        // Find the precise column location of the characters we are about to remove right now
        const currentEditColumn = editStartColumn;
        let isAtEndOfLine = false;

        // 3. Scan the cached spans to find where currentEditColumn lands
        for (let i = 0; i < lineSpans.length; i++) {
            const span = lineSpans[i];
            const spanLength = span.text.length;

            if (currentEditColumn >= runningColumnIdx && currentEditColumn < runningColumnIdx + spanLength) {
                targetSpanIndex = i;
                targetSpan = span;
                relativeIndex = currentEditColumn - runningColumnIdx;
                
                // If the cursor hits exactly between two spans, your rule dictates targeting 
                // the left span at its trailing length index. We break early to lock onto it.
                break;
            }
            runningColumnIdx += spanLength;
            if (currentEditColumn === runningColumnIdx && i === lineSpans.length - 1) { // TODO: This if statement isn't well understood. I had 'currentEditColumn === runningColumnIdx' alone until I had a case that needed 'i === lineSpans.length - 1'... TODO: look into this (I just don't have the energy right now).
                isAtEndOfLine = true;
            }
        }

        if (targetSpan === null) {
            if (!isAtEndOfLine) {
                throw new Error();
            }
            else {
                targetSpanIndex = lineSpans.length;

                // NOTE: is undefined until 'if (isAtEndOfLine)' block runs
                //targetSpan = lineSpans[targetSpanIndex];

                relativeIndex = 0;
            }
        }

        while (remainingCharacterRemovals > 0) {
            //cursor_edit_eventCount_drawn = cursor_edit_eventCount_occurred;
            // you can't do the cursor_edit_eventCount_drawn immediately cause you need to determine how much of the current span can actually be deleted then move to the next span etc...
            
            if (isAtEndOfLine) {
                throw new Error('TODO: hit EOF');
            }

            // 4. If we successfully isolated the text slice segment inside the cache, modify it
            const possibleCharacterRemovals = targetSpan.text.length - relativeIndex;
            const actualCharacterRemovals = remainingCharacterRemovals <= possibleCharacterRemovals ? remainingCharacterRemovals : possibleCharacterRemovals;

            // ...the text inline directly into the string reference inside the cache array frame
            if (actualCharacterRemovals === targetSpan.text.length && lineSpans.length > 1) {
                lineSpans.splice(targetSpanIndex, 1);
            }
            else {
                targetSpan.text = targetSpan.text.slice(0, relativeIndex) + targetSpan.text.slice(relativeIndex + actualCharacterRemovals);
            }
            
            // 5. Commit the continuation value forward so the next frame knows where to pick up
            // (this step has a copy in the 'if (isAtEndOfLine)' block, the text is not completely equivalent)
            cursor_edit_eventCount_drawingStateContinuationValue += actualCharacterRemovals;
            cursor_edit_eventCount_drawn += actualCharacterRemovals;
            remainingCharacterRemovals -= actualCharacterRemovals;

            if (remainingCharacterRemovals > 0) {
                if (targetSpanIndex < lineSpans.length) {
                    targetSpan = lineSpans[targetSpanIndex];
                    relativeIndex = 0;
                }
                else {
                    isAtEndOfLine = true;
                }
            }
        }
    }

    // Merge the first and last lines (if applicable)
    //
    // Four cases of existence (!... implies it does NOT exist, i.e.: it is not rendered on the UI)
    // =======================
    // - [ ] keeping, removing
    // - [ ] keeping, !removing
    // - [ ] !keeping, removing
    // - [ ] !keeping, !removing
    //
    // - [ ] Ensure all 4 cases of existence handle 'EDI_stopTrackingIfTrackedSyntaxMadeToSpanSingleLine(cursor);'
    //

    /*
    This problem can be broken into two steps:
    Step 1: it is the collapse logic from 'EXPLORER_expandCollapseIconWasClicked'
    Step 2: if at least one line was removed, you need to merge the "large line index" onto the end of the "small line index"
            i.e.: a selection that spans multiple lines has 3 parts
            - "the small line"
            - "the lines between"
            - "the large line"
                And then lastly the specific details that pertain to merging the "large line index" onto the end of the "small line index" need to be handled.
                Because you're not just merging them blindly you need to merge only the remaining content after handling:
                - the removal of selected text on the small line
                - the removal of selected text on the large line


    So if you get the entiret of Step 1 to work then you should easily solve this

    One thing that was extremely confusing:
    LanguageServer2 wasn't forgetting the state of the previous websocket connection so to speak.
    So I was getting these "weird" errors but I fixed that just now.

    if (nodeKind === TreeViewNodeKind.isExpandable_isExpanded)
    
    explorerGlobal.js:CollapseAnExpandedNode | editorGlobal_ui.js:RemoveSelection
    -----------------------------------------------------------------------------
    let countChildren = 0;                                                  | ...linesRemovedCount...
    EXPLORER_treeViewNodes.removeAt(indexItem + 1, countChildren);          | this is the finalization step of the edit
    get_final_ringBufferIndexItem()                                         | get_final_ringBufferIndexItem()
    if (final_ringBufferIndexItem < 0)                                      | if (final_ringBufferIndexItem < 0)
    if (ringBufferIndexItem === final_ringBufferIndexItem)                  | if (ringBufferIndexItem === final_ringBufferIndexItem)
    let availableRingBufferNodesVisuallyAfterCollapsedOne = 0;              | 
    if (countChildren >= availableRingBufferNodesVisuallyAfterCollapsedOne) | 
        EXPLORER_draw_BATCH_request(indexItem + 1, availableRingBufferNodesVisuallyAfterCollapsedOne, 3, next_ringBufferIndex); | 
    else {
        handleRingBufferNodesThatAreOffscreen_collapse(final_ringBufferIndexItem, indexItem, ringBufferIndexItem, countChildren, availableRingBufferNodesVisuallyAfterCollapsedOne);
        // calculate the earliest displaced node
        EXPLORER_draw_BATCH_request(recycled_itemIndex, countChildren, 3, recycled_ringBufferIndex);
    }
    */

    // I gotta cook/eat chicken

    let shouldSkipSpecificRecache = false;

    if (linesRemovedCount > 0) {
        cursor_indexLine = smallLineAndColumnIndices_indexLine;
        cursor_indexColumn = smallLineAndColumnIndices_indexColumn;
        // TODO: this cursorVisualColumnIndex... logic here seems like it can be skipped here so long as you do it once by the end of the function to the correct indices.
        cursorVisualColumnIndex = smallLineAndColumnIndices_indexColumn;

        if (smallLineSpans) {

            var recipientLineSpans = smallLineSpans;

            let takeFromLineSpans = null;

            if (largeLineSpans) { // - [x] keeping, removing

                // append 'largeLineSpans' to 'smallLineSpans'
                
                takeFromLineSpans = largeLineSpans;
                whenHandlingSmallAndLargeMerge_shouldSwapLineSpansIfApplicable = true;

                const largeLineSpans_length = largeLineSpans.length;
                const smallLineSpans_length = smallLineSpans.length;

                let isAtEndOfLine = false;
            }

            if (takeFromLineSpans.length === 1 && takeFromLineSpans[0].text.length === 0) {
                // do not takeFromLineSpans anything
            }
            else {

                // Step 1, create a valid base state before swapping
                if (recipientLineSpans.length === 1 && recipientLineSpans[0].text.length === 0) {
                    mapRingBufferIndex_toFlatOrderedSpans[smallLineSpans_RINGBUFFERINDEX] = takeFromLineSpans; // current receives entirety of next's spans.
                    if (whenHandlingSmallAndLargeMerge_shouldSwapLineSpansIfApplicable) {
                        mapRingBufferIndex_toFlatOrderedSpans[largeLineSpans_RINGBUFFERINDEX] = recipientLineSpans; // current receives entirety of next's spans.
                    }
                }
                else {
                    // TODO: This case is made up 4 cases
                    // - [ ] large position
                    //     - [ ] is start of line
                    //     - [ ] is end of line
                    //         - [ ] large position line being empty is always 'start of line' either it began with nothing or due to the large position line text removal that just occurred it became 
                    //     - [ ] 
                    // - [] no I have this one I did this one cause the large position line removal does everything for me.
                    for (let i = takeFromLineSpans.length - 1; i >= 0; i--) {
                        recipientLineSpans.push(takeFromLineSpans[i]);
                        takeFromLineSpans.length = 0;
                        if (whenHandlingSmallAndLargeMerge_shouldSwapLineSpansIfApplicable) {
                            takeFromLineSpans.push(new Span(/*text*/ '', /*xCoord*/ 0, tokenColors[0] || '#ffffff'));
                        }
                    }
                }
            }
        }
        else {
            if (largeLineSpans) { // - [ ] !keeping, removing
                
                /*
                If you can't get both of these today then you're literally a sham

                I think you can determine which one of the middle lines is in view.
                And then start the algorithm inclusively from that index.
                */

                scrollCursorIntoView();
                shouldSkipSpecificRecache = true;

                // TODO: You cannot hit the else because you're always grabbing the largeLineSpans... check whether you have the smallLineSpans before you forceable get the largeLineSpans in the case of them not being in the viewport.
            }
            else { // - [ ] !keeping, !removing
                // if neither are in view the only option is to fully recache the UI cause no surviving lines will exist.
                // furthermore, you're probably gonna get hit with a scroll event to the small line/column

                // you can "synchronously force the scroll cursor into view" so that the last read scrollLeft and scrollTop are updated.
                // I think the scroll event handler in and of itself is async though but I could set that myself and then force a full screen re render
                // and then asynchrononusly when the scroll event handler is handled it will see that nothing has changed and re-render the existing cache
                //
                // I don't think the event handler is async necessarily. maybe the better wording is that it is a different category of the event loop I think.
                scrollCursorIntoView();
                shouldSkipSpecificRecache = true;
                //scrollCursorIntoView();
            }
        }
    }

    // If the largeLine is not fully selected (minus the line ending) then you probably need to do 1 less linesRemovedCount so you can "manually" handle that largeLine case.

    // It makes more sense to remove the middle lines first. (You have to do the thing first because it will be overwritten if you do this step first)
    // And then if you had the largeLine in the viewport then 'largeLineSpans' is not null and you can merge the "large line index" onto the end of the "small line index"
    // Otherwise all you need to do is tell the UI to include the smallLine as part of what needs to be re-cached.
    // There is the case where the smallLine is not in view but I think I want to focus on having that be a given for a moment.
    if (linesRemovedCount > 0 && !shouldSkipSpecificRecache) {

        if (smallLineSpans === null) {
            throw new Error('TODO: handle smallLine is not in view');
        }
        
        const final_ringBufferIndex = get_final_ringBufferIndex();

        // This case doesn't make sense, it means the virtualCount === 0
        if (final_ringBufferIndex < 0) { render_force_fullscreen_redraw(); return; }
        // you can just "do nothing" so to speak (you need to "update the scrollbar" still / etc...) and you've already "update the scrollbar"ed so you just return.
        if (smallLineSpans_RINGBUFFERINDEX === final_ringBufferIndex) { return; }

        let availableRingBufferNodesVisuallyAfterCollapsedOne = 0;
        for (let n_index = smallLineSpans_RINGBUFFERINDEX;;) {
            availableRingBufferNodesVisuallyAfterCollapsedOne++;
            n_index = n_index + 1;
            if (n_index >= virtualCount) {
                n_index -= virtualCount;
            }
            if (n_index === final_ringBufferIndex) {
                break;
            }
        }

        if (linesRemovedCount >= availableRingBufferNodesVisuallyAfterCollapsedOne) {
            const next_ringBufferIndex = smallLineSpans_RINGBUFFERINDEX + 1;
            if (next_ringBufferIndex >= virtualCount) {
                next_ringBufferIndex -= virtualCount;
            }

            // This is going to be slightly different then because you haven't finalized yet whereas the explorer did
            // TODO: 'render_specific_recache_REMOVAL' function does not exist
            // !!!! There is no specific redraw you are just specific recalculating cache
            cursor_editLength_characters = original_edit_length;
            // select end of 'aaaa' line start there then end of 'YYYY' line including line end then scroll 'aaaa' back into view then remove selection it doesn't currently work because you need to offset lines by linesRemovedCount which is not the available etc...
            render_specific_recache_REMOVAL(smallLineAndColumnIndices_indexLine + 1, linesRemovedCount, availableRingBufferNodesVisuallyAfterCollapsedOne, next_ringBufferIndex, /*fakeLineIndices*/ true);
        }
        else {
            handleRingBufferNodesThatAreOffscreen_RemoveSelection(
                final_ringBufferIndex,
                smallLineAndColumnIndices_indexLine,
                smallLineSpans_RINGBUFFERINDEX,
                linesRemovedCount,
                availableRingBufferNodesVisuallyAfterCollapsedOne);

            let recycled_itemIndex = smallLineAndColumnIndices_indexLine;
            let recycled_ringBufferIndex = smallLineSpans_RINGBUFFERINDEX;
            const displaced_count = availableRingBufferNodesVisuallyAfterCollapsedOne - linesRemovedCount;
            // TODO: calculate the earliest displaced node faster than just "looping a minus 1 over and over"
            for (let i = 0; i < (displaced_count + 1); i++) {
                recycled_itemIndex++;
                recycled_ringBufferIndex++;
                if (recycled_ringBufferIndex >= virtualCount) {
                    recycled_ringBufferIndex -= virtualCount;
                }
            }

            // This is going to be slightly different then because you haven't finalized yet whereas the explorer did
            // TODO: 'render_specific_recache_REMOVAL' function does not exist
            // !!!! There is no specific redraw you are just specific recalculating cache
            cursor_editLength_characters = original_edit_length;
            render_specific_recache_REMOVAL(recycled_itemIndex, linesRemovedCount, linesRemovedCount, recycled_ringBufferIndex, /*fakeLineIndices*/ true);

            // So then if you didn't do 'render_specific_recache_REMOVAL' it just wouldn't cache the lines of text that fell into view is all?
            // So this should still bring all the latter and in view lines up 1 line if you remove from end of small to end of large (minus line ending)
            // 
            // it did
            // I gotta flip my laundry
            // k I need to have an example that will bring text into view after the removal and get that to work
            //
            // ^^How odd, I'm actually waiting on my laundry to finish drying right now and the previous comments were written far in the past.
            // I wonder if maybe I just do laundry on a regular basis and that this happening is actually rather likely.
            //
            //render_do_Scroll();
        }
    }

    // Remove middle line(s)
    if (linesRemovedCount > 0) {
        if (drawGutter_Width(lineEndPositionList_count - linesRemovedCount)) {
            // If true then you need to also draw the dependent UI
            EDI_render_request(18 /*RenderKind.Cursor_n*/);
            drawHorizontalScrollbar();
        }
    }

    // TODO: This happens too late for the 'render_specific_recache_REMOVAL' invocations to have it ready it, for now am duplicating this line above the invocations.
    cursor_editLength_characters = original_edit_length;

    if (!shouldSkipSpecificRecache) {
        if (linesRemovedCount === 0) {
            render_do_RedrawLineFromSpanArray(smallLineSpans_RINGBUFFERINDEX, smallLineSpans);
        }
        else {
            render_do_RedrawCacheAsIs();
        }
    }
    else {
        render_force_fullscreen_redraw();
    }
}

// Helper to reverse a segment inside the ring buffer in-place
// This allows us to perform block rotations without element-by-element shifting loops
function reverseBufferSegment(start, end) {
    let left = start;
    let right = end;
    while (left !== right) {
        const temp = mapRingBufferIndex_toFlatOrderedSpans[left];
        mapRingBufferIndex_toFlatOrderedSpans[left] = mapRingBufferIndex_toFlatOrderedSpans[right];
        mapRingBufferIndex_toFlatOrderedSpans[right] = temp;

        if (left === right) break;
        left++;
        if (left >= virtualCount) {
            left -= virtualCount
        }

        if (left === right) break;
        right--;
        if (right < 0) {
            right = virtualCount - 1;
        }
    }
}

function get_final_ringBufferIndex() {
    // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
    let final_ringBufferIndex = virtualCount - 1;
    if (final_ringBufferIndex >= virtualCount || final_ringBufferIndex < 0) final_ringBufferIndex = -1;
    else final_ringBufferIndex = (final_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
    if (final_ringBufferIndex < 0) { return -1; }

    return final_ringBufferIndex;
}

function handleRingBufferNodesThatAreOffscreen_RemoveSelection(final_ringBufferIndex, indexItem_of_collapsed_node, ringBufferIndex_of_collapsed_node, recycleCount, availableRingBufferNodesVisuallyAfterCollapsedOne) {
    let displaced_itemIndex = indexItem_of_collapsed_node;
    let displaced_ringBufferIndex = ringBufferIndex_of_collapsed_node;
    // TODO: calculate the earliest displaced node faster than just "looping a minus 1 over and over"
    for (let i = 0; i < (recycleCount + 1); i++) {
        displaced_itemIndex++;
        displaced_ringBufferIndex++;
        if (displaced_ringBufferIndex >= virtualCount) {
            displaced_ringBufferIndex -= virtualCount;
        }
    }

    let recycle_itemIndex = indexItem_of_collapsed_node + 1;
    let recycle_ringBufferIndex = ringBufferIndex_of_collapsed_node + 1;
    if (recycle_ringBufferIndex >= virtualCount) {
        recycle_ringBufferIndex -= virtualCount
    }

    // 3. Perform a block rotation via triple-reversal 
    // This repositions all 'recycle(s)' and 'displaced(s)' in O(N) operations total, discarding the nested loops
    
    const inclusive_earliest_recycle_ringBufferIndex = recycle_ringBufferIndex;

    let end_of_recycle_block = displaced_ringBufferIndex - 1;
    if (end_of_recycle_block < 0) {
        end_of_recycle_block = virtualCount - 1;
    }

    const endOfDisplacedBlock = final_ringBufferIndex;

    reverseBufferSegment(inclusive_earliest_recycle_ringBufferIndex, end_of_recycle_block); // Reverse Recycle(s)
    reverseBufferSegment(displaced_ringBufferIndex, endOfDisplacedBlock);                   // Reverse Displaced(s)
    reverseBufferSegment(recycle_ringBufferIndex, endOfDisplacedBlock);                     // Reverse entire window

    // The 'recycles' will be drawn with their text, depth, and translateY immediately after this function so you can skip them.
    // Since everything was reversed in earlier steps this is the way to do exactly that.
    displaced_ringBufferIndex = recycle_ringBufferIndex;
    displaced_itemIndex = recycle_itemIndex;

    const displacedCount = availableRingBufferNodesVisuallyAfterCollapsedOne - recycleCount;

    for (let i = 0; i < displacedCount; i++) {
        displaced_itemIndex++;

        displaced_ringBufferIndex++;
        if (displaced_ringBufferIndex >= virtualCount) {
            displaced_ringBufferIndex -= virtualCount
        }
    }
}

/** TODO: this is nearly identical to backspace, the difference is the check 'if (cursor_editKind !== EditKind.DeleteLtr)', thus dedupe the logic or no? */
function render_do_Delete() {
    if (cursor_editKind !== 2 /*EditKind.DeleteLtr*/) {
        return;
    }

    if (cursor_edit_eventCount_drawn >= cursor_edit_eventCount_occurred) {
        return;
    }

    let targetSpanIndex = 0;
    let runningColumnIdx = 0;
    let targetSpan = null;
    let relativeIndex = 0;
    let remainingCharacterRemovals = cursor_editLength_characters - cursor_edit_eventCount_drawingStateContinuationValue;

    // 1. Target the specific line row index where the typing is taking place
    const activeLine = cursor_indexLine;

    // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
    let activeLine_ringBufferIndex = activeLine - virtualIndexLine;
    if (activeLine_ringBufferIndex >= virtualCount || activeLine_ringBufferIndex < 0) activeLine_ringBufferIndex = -1;
    else activeLine_ringBufferIndex = (activeLine_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
    if (activeLine_ringBufferIndex < 0) { return; } // line is not in viewport
    
    let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
    if (lineSpans === undefined) {
        Cache_lineSpans(activeLine, activeLine_ringBufferIndex);
        lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
    }

    let hasSeenLineRemoved = false;

    // 2. Determine the column position where the *first character of this edit burst* began
    const editStartColumn = cursorVisualColumnIndex;

    // Find the precise column location of the characters we are about to remove right now
    const currentEditColumn = editStartColumn;
    let isAtEndOfLine = false;

    // 3. Scan the cached spans to find where currentEditColumn lands
    for (let i = 0; i < lineSpans.length; i++) {
        const span = lineSpans[i];
        const spanLength = span.text.length;

        if (currentEditColumn >= runningColumnIdx && currentEditColumn < runningColumnIdx + spanLength) {
            targetSpanIndex = i;
            targetSpan = span;
            relativeIndex = currentEditColumn - runningColumnIdx;
            
            // If the cursor hits exactly between two spans, your rule dictates targeting 
            // the left span at its trailing length index. We break early to lock onto it.
            break;
        }
        runningColumnIdx += spanLength;
        if (currentEditColumn === runningColumnIdx && i === lineSpans.length - 1) { // TODO: This if statement isn't well understood. I had 'currentEditColumn === runningColumnIdx' alone until I had a case that needed 'i === lineSpans.length - 1'... TODO: look into this (I just don't have the energy right now).
            isAtEndOfLine = true;
        }
    }

    if (targetSpan === null) {
        if (!isAtEndOfLine) {
            throw new Error();
        }
        else {
            targetSpanIndex = lineSpans.length;

            // NOTE: is undefined until 'if (isAtEndOfLine)' block runs
            //targetSpan = lineSpans[targetSpanIndex];

            relativeIndex = 0;
        }
    }

    while (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        //cursor_edit_eventCount_drawn = cursor_edit_eventCount_occurred;
        // you can't do the cursor_edit_eventCount_drawn immediately cause you need to determine how much of the current span can actually be deleted then move to the next span etc...
        
        if (isAtEndOfLine) {
            isAtEndOfLine = false;
            hasSeenLineRemoved = true;
            if (activeLine < lineEndPositionList_count) {
                // append 'next line' to 'current line'
                const NEXT_ringBufferIndex = activeLine_ringBufferIndex + 1;
                if (NEXT_ringBufferIndex >= virtualCount) {
                    NEXT_ringBufferIndex -= virtualCount;
                }

                const NEXT_lineSpans = mapRingBufferIndex_toFlatOrderedSpans[NEXT_ringBufferIndex];
                const NEXT_lineSpans_length = NEXT_lineSpans.length;
                
                if (NEXT_lineSpans_length === 1 && NEXT_lineSpans[0].text.length === 0) { // (do not append if next line is just an empty string)
                    isAtEndOfLine = true;
                }
                else {
                    
                    if (lineSpans.length === 1 && lineSpans[0].text.length === 0) {
                        lineSpans.length = 0; // Remove the empty string from the current
                        mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex] = NEXT_lineSpans; // current receives entirety of next's spans.
                        lineSpans = NEXT_lineSpans // update the local variable
                        targetSpanIndex = 0; // if initial 'if (targetSpan === null)' then 'targetSpanIndex = lineSpans.length;' so you need to set to 0 here.
                    }
                    else {
                        for (let i = 0; i < NEXT_lineSpans_length; i++) {
                            lineSpans.push(NEXT_lineSpans[i]);
                        }
                    }
                    targetSpan = lineSpans[targetSpanIndex];
                }

                // See comment "Awkward explicit inlining of 'EXPLORER_indexItemTo_ringBufferIndexItem'" for more information.
                let final_ringBufferIndexItem = virtualCount - 1;
                if (final_ringBufferIndexItem >= virtualCount || final_ringBufferIndexItem < 0) final_ringBufferIndexItem = -1;
                else final_ringBufferIndexItem = (final_ringBufferIndexItem + ringBuffer_indexZero) % virtualCount;
                if (final_ringBufferIndexItem < 0) { return; }

                let current_ringBufferIndex = NEXT_ringBufferIndex;
                
                while (current_ringBufferIndex !== final_ringBufferIndexItem) {
                    let srcLineSpansRingBufferIndex = current_ringBufferIndex + 1;
                    if (srcLineSpansRingBufferIndex >= virtualCount) {
                        srcLineSpansRingBufferIndex -= virtualCount;
                    }

                    mapRingBufferIndex_toFlatOrderedSpans[current_ringBufferIndex] = mapRingBufferIndex_toFlatOrderedSpans[srcLineSpansRingBufferIndex];

                    current_ringBufferIndex = srcLineSpansRingBufferIndex;
                }

                // TODO: Tell scroll to recalculate cache for final_ringBufferIndexItem, ..., n for times backspace hit a line end in this function.

                // (copy of 5.) Commit the continuation value forward so the next frame knows where to pick up
                cursor_edit_eventCount_drawingStateContinuationValue += 1;
                cursor_edit_eventCount_drawn += 1;
                remainingCharacterRemovals -= 1;
                
                if (isAtEndOfLine) {
                    continue;
                }
            }
            else {
                throw new Error('TODO: hit EOF');
            }
        }

        // 4. If we successfully isolated the text slice segment inside the cache, modify it
        const possibleCharacterRemovals = targetSpan.text.length - relativeIndex;
        const actualCharacterRemovals = remainingCharacterRemovals <= possibleCharacterRemovals ? remainingCharacterRemovals : possibleCharacterRemovals;

        // ...the text inline directly into the string reference inside the cache array frame
        if (actualCharacterRemovals === targetSpan.text.length && lineSpans.length > 1) {
            lineSpans.splice(targetSpanIndex, 1);
        }
        else {
            targetSpan.text = targetSpan.text.slice(0, relativeIndex) + targetSpan.text.slice(relativeIndex + actualCharacterRemovals);
        }
        
        // 5. Commit the continuation value forward so the next frame knows where to pick up
        // (this step has a copy in the 'if (isAtEndOfLine)' block, the text is not completely equivalent)
        cursor_edit_eventCount_drawingStateContinuationValue += actualCharacterRemovals;
        cursor_edit_eventCount_drawn += actualCharacterRemovals;
        remainingCharacterRemovals -= actualCharacterRemovals;

        if (remainingCharacterRemovals > 0) {
            if (targetSpanIndex < lineSpans.length) {
                targetSpan = lineSpans[targetSpanIndex];
                relativeIndex = 0;
            }
            else {
                isAtEndOfLine = true;
            }
        }
    }

    if (hasSeenLineRemoved) {
        render_do_RedrawCacheAsIs();
    }
    else {
        render_do_RedrawLineFromSpanArray(activeLine_ringBufferIndex, lineSpans);
    }
}

function render_do_Backspace() {
    if (cursor_editKind !== 3 /*EditKind.BackspaceRtl*/) {
        return;
    }

    if (cursor_edit_eventCount_drawn >= cursor_edit_eventCount_occurred) {
        return;
    }

    let targetSpanIndex = 0;
    let runningColumnIdx = 0;
    let targetSpan = null;
    let relativeIndex = 0;
    let remainingCharacterRemovals = cursor_editLength_characters - cursor_edit_eventCount_drawingStateContinuationValue;

    // 1. Target the specific line row index where the typing is taking place
    const activeLine = cursor_indexLine;

    // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
    let activeLine_ringBufferIndex = activeLine - virtualIndexLine;
    if (activeLine_ringBufferIndex >= virtualCount || activeLine_ringBufferIndex < 0) activeLine_ringBufferIndex = -1;
    else activeLine_ringBufferIndex = (activeLine_ringBufferIndex + ringBuffer_indexZero) % virtualCount;
    if (activeLine_ringBufferIndex < 0) { return; } // line is not in viewport

    let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
    if (lineSpans === undefined) {
        Cache_lineSpans(activeLine, activeLine_ringBufferIndex);
        lineSpans = mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex];
    }

    let hasSeenLineRemoved = false;

    // 2. Determine the column position where the *first character of this edit burst* began
    const editStartColumn = cursorVisualColumnIndex;

    // Find the precise column location of the characters we are about to remove right now
    const currentEditColumn = editStartColumn;
    let isAtEndOfLine = false;

    // 3. Scan the cached spans to find where currentEditColumn lands
    for (let i = 0; i < lineSpans.length; i++) {
        const span = lineSpans[i];
        const spanLength = span.text.length;

        if (currentEditColumn >= runningColumnIdx && currentEditColumn < runningColumnIdx + spanLength) {
            targetSpanIndex = i;
            targetSpan = span;
            relativeIndex = currentEditColumn - runningColumnIdx;
            
            // If the cursor hits exactly between two spans, your rule dictates targeting 
            // the left span at its trailing length index. We break early to lock onto it.
            break;
        }
        runningColumnIdx += spanLength;
        if (currentEditColumn === runningColumnIdx && i === lineSpans.length - 1) { // TODO: This if statement isn't well understood. I had 'currentEditColumn === runningColumnIdx' alone until I had a case that needed 'i === lineSpans.length - 1'... TODO: look into this (I just don't have the energy right now).
            isAtEndOfLine = true;
        }
    }

    if (targetSpan === null) {
        if (!isAtEndOfLine) {
            throw new Error();
        }
        else {
            targetSpanIndex = lineSpans.length;

            // NOTE: is undefined until 'if (isAtEndOfLine)' block runs
            //targetSpan = lineSpans[targetSpanIndex];

            relativeIndex = 0;
        }
    }

    while (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        //cursor_edit_eventCount_drawn = cursor_edit_eventCount_occurred;
        // you can't do the cursor_edit_eventCount_drawn immediately cause you need to determine how much of the current span can actually be deleted then move to the next span etc...
        
        if (isAtEndOfLine) {
            isAtEndOfLine = false;
            hasSeenLineRemoved = true;
            if (activeLine < lineEndPositionList_count) {
                // append 'next line' to 'current line'
                const NEXT_ringBufferIndex = activeLine_ringBufferIndex + 1;
                if (NEXT_ringBufferIndex >= virtualCount) {
                    NEXT_ringBufferIndex -= virtualCount;
                }

                const NEXT_lineSpans = mapRingBufferIndex_toFlatOrderedSpans[NEXT_ringBufferIndex];
                const NEXT_lineSpans_length = NEXT_lineSpans.length;
                
                if (NEXT_lineSpans_length === 1 && NEXT_lineSpans[0].text.length === 0) { // (do not append if next line is just an empty string)
                    isAtEndOfLine = true;
                }
                else {
                    
                    if (lineSpans.length === 1 && lineSpans[0].text.length === 0) {
                        lineSpans.length = 0; // Remove the empty string from the current
                        mapRingBufferIndex_toFlatOrderedSpans[activeLine_ringBufferIndex] = NEXT_lineSpans; // current receives entirety of next's spans.
                        lineSpans = NEXT_lineSpans // update the local variable
                        targetSpanIndex = 0; // if initial 'if (targetSpan === null)' then 'targetSpanIndex = lineSpans.length;' so you need to set to 0 here.
                    }
                    else {
                        for (let i = 0; i < NEXT_lineSpans_length; i++) {
                            lineSpans.push(NEXT_lineSpans[i]);
                        }
                    }
                    targetSpan = lineSpans[targetSpanIndex];
                }

                // See comment "Awkward explicit inlining of 'EXPLORER_indexItemTo_ringBufferIndexItem'" for more information.
                let final_ringBufferIndexItem = virtualCount - 1;
                if (final_ringBufferIndexItem >= virtualCount || final_ringBufferIndexItem < 0) final_ringBufferIndexItem = -1;
                else final_ringBufferIndexItem = (final_ringBufferIndexItem + ringBuffer_indexZero) % virtualCount;
                if (final_ringBufferIndexItem < 0) { return; }

                let current_ringBufferIndex = NEXT_ringBufferIndex;
                
                while (current_ringBufferIndex !== final_ringBufferIndexItem) {
                    let srcLineSpansRingBufferIndex = current_ringBufferIndex + 1;
                    if (srcLineSpansRingBufferIndex >= virtualCount) {
                        srcLineSpansRingBufferIndex -= virtualCount;
                    }

                    mapRingBufferIndex_toFlatOrderedSpans[current_ringBufferIndex] = mapRingBufferIndex_toFlatOrderedSpans[srcLineSpansRingBufferIndex];

                    current_ringBufferIndex = srcLineSpansRingBufferIndex;
                }

                // TODO: Tell scroll to recalculate cache for final_ringBufferIndexItem, ..., n for times backspace hit a line end in this function.

                // (copy of 5.) Commit the continuation value forward so the next frame knows where to pick up
                cursor_edit_eventCount_drawingStateContinuationValue += 1;
                cursor_edit_eventCount_drawn += 1;
                remainingCharacterRemovals -= 1;
                
                if (isAtEndOfLine) {
                    continue;
                }
            }
            else {
                throw new Error('TODO: hit EOF');
            }
        }

        // 4. If we successfully isolated the text slice segment inside the cache, modify it
        const possibleCharacterRemovals = targetSpan.text.length - relativeIndex;
        const actualCharacterRemovals = remainingCharacterRemovals <= possibleCharacterRemovals ? remainingCharacterRemovals : possibleCharacterRemovals;

        // ...the text inline directly into the string reference inside the cache array frame
        if (actualCharacterRemovals === targetSpan.text.length && lineSpans.length > 1) {
            lineSpans.splice(targetSpanIndex, 1);
        }
        else {
            targetSpan.text = targetSpan.text.slice(0, relativeIndex) + targetSpan.text.slice(relativeIndex + actualCharacterRemovals);
        }
        
        // 5. Commit the continuation value forward so the next frame knows where to pick up
        // (this step has a copy in the 'if (isAtEndOfLine)' block, the text is not completely equivalent)
        cursor_edit_eventCount_drawingStateContinuationValue += actualCharacterRemovals;
        cursor_edit_eventCount_drawn += actualCharacterRemovals;
        remainingCharacterRemovals -= actualCharacterRemovals;

        if (remainingCharacterRemovals > 0) {
            if (targetSpanIndex < lineSpans.length) {
                targetSpan = lineSpans[targetSpanIndex];
                relativeIndex = 0;
            }
            else {
                isAtEndOfLine = true;
            }
        }
    }

    // TODO: Is delete and backspace identical I honestly don't know I don't have the energy/care to check yet...
    // ...this isn't about being cavalier, it is a matter of triage and high level strategy.
    if (hasSeenLineRemoved) {
        render_do_RedrawCacheAsIs();
    }
    else {
        render_do_RedrawLineFromSpanArray(activeLine_ringBufferIndex, lineSpans);
    }
}

function render_do_InsertLtr() {
    if (cursor_editKind !== 1 /*EditKind.InsertLtr*/) {
        return;
    }
    if (cursor_edit_eventCount_drawn < cursor_edit_eventCount_occurred) {
        cursor_edit_eventCount_drawn = cursor_edit_eventCount_occurred;

        // See comment "Awkward explicit inlining of 'EDI_indexLineTo_ringBufferIndex'" for more information.
        let ringBufferIndex = cursor_indexLine - virtualIndexLine;
        if (ringBufferIndex >= virtualCount || ringBufferIndex < 0) ringBufferIndex = -1;
        else ringBufferIndex = (ringBufferIndex + ringBuffer_indexZero) % virtualCount;
        if (ringBufferIndex < 0) { return; } // line is not in viewport

        let lineSpans = mapRingBufferIndex_toFlatOrderedSpans[ringBufferIndex];
        if (lineSpans === undefined) {
            Cache_lineSpans(cursor_indexLine, ringBufferIndex);
            lineSpans = mapRingBufferIndex_toFlatOrderedSpans[ringBufferIndex];
            clear_the_colorMap_cache(mapRingBufferIndex_toMapTokenColorStyleId[ringBufferIndex]);
            overwrite_the_colorMap_cache(mapRingBufferIndex_toMapTokenColorStyleId[ringBufferIndex], lineSpans);
        }

        // 2. Determine the column position where the *first character of this edit burst* began
        // We use indexColumn minus the absolute total length of characters typed in this current edit session
        const editStartColumn = cursorVisualColumnIndex - cursor_editLength_characters;
        
        // Find the precise column location of the characters we are about to insert right now
        const currentEditColumn = editStartColumn + cursor_edit_eventCount_drawingStateContinuationValue;

        let runningColumnIdx = 0;
        let targetedSpan = null;
        let relativeInsertIndex = 0;

        // 3. Scan the cached spans to find where currentEditColumn lands
        for (let i = 0; i < lineSpans.length; i++) {
            const span = lineSpans[i];
            const spanLength = span.text.length;

            // If the cursor lands completely inside this span, or exactly on its trailing right edge
            if (currentEditColumn >= runningColumnIdx && currentEditColumn <= runningColumnIdx + spanLength) {
                targetedSpan = span;
                relativeInsertIndex = currentEditColumn - runningColumnIdx;
                
                // If the cursor hits exactly between two spans, your rule dictates targeting 
                // the left span at its trailing length index. We break early to lock onto it.
                break;
            }
            runningColumnIdx += spanLength;
        }

        // 4. If we successfully isolated the text slice segment inside the cache, modify it
        if (targetedSpan !== null) {
            // Decode only the new slice of un-drawn keys typed during this frame frame burst
            const freshlyTypedString = decoder.decode(
                cursor_textInsertionBuffer.subarray(
                    cursor_edit_eventCount_drawingStateContinuationValue, 
                    cursor_editLength_characters
                )
            );

            // Splice the text inline directly into the string reference inside the cache array frame
            targetedSpan.text = 
                targetedSpan.text.slice(0, relativeInsertIndex) + 
                freshlyTypedString + 
                targetedSpan.text.slice(relativeInsertIndex);
        }

        // 5. Commit the continuation value forward so the next frame knows where to pick up
        cursor_edit_eventCount_drawingStateContinuationValue = cursor_editLength_characters;

        render_do_RedrawLineFromSpanArray(ringBufferIndex, lineSpans);
    }
}

/**
 * You may want to update the vertical virtualization boundary prior to actually updating the EDI_lineEndPositionList_
 * Thus this function takes a 'lineCount' which defaults to lineEndPositionList_count if falsey.
 * @param {number | null | undefined} lineCount In order to permit arbitrarily updating the vertical virtualization boundary, this takes a lineCount. If falsey, then lineEndPositionList_count is used.
 */
function update_verticalVirtualizationBoundary(lineCount) {
    if (!lineCount) lineCount = lineEndPositionList_count;
    virtualization_horizontal.style.height = ((lineCount + virtualCount - 1) * lineHeight) + 'px';
}

/**
 * render_do_Scroll() has this function explicitly inlined (duplicated) within the source code.
 * 
 * This function is sketchy but if you invoke render_do_Scroll immediately-soon after you'll probably be fine.
 * Cause this would mean you changed the virtual index but you never redrew the UI yet. But if you draw the UI in the same frame/etc... you're probably good.
 * This function is good for the sake of forcing a full screen redraw.
 */
function render_force_fullscreen_redraw() {
    virtualIndexLine = (lastReadNumber_scrollTop / lineHeight) | 0; // By bit operator or'ing with 0 you "cast" the number to a signed 32-bit integer (Int32).
    virtualIndexLine = virtualIndexLine + virtualCount;
    render_do_Scroll();
}

function render_force_fullscreen_redraw_RedrawCacheAsIs() {
    render_do_RedrawCacheAsIs();
}

/**
 * If the 'drawn_count_of_digits_longest_line_number === positiveNumbersOnly_countDigitsLoop(lineEndPositionList_count)'
 * then the function does nothing.
 * 
 * TODO: Track the min and max until length changes and then only 2 operations at worst case than while
 * 
 * @returns a bool indicating whether the gutter was drawn (if 'drawn_count_of_digits_longest_line_number' has not changed then false is returned because the gutter didn't need to be "re-" drawn)
 * 
 * Dependent UI: EDI_render_request(RenderKind.Cursor_n); drawHorizontalScrollbar();
 * 
 * You either guarantee the dependent UI to run by invoking them regardless of this function's result 'drawGutter_Width(); EDI_render_request(RenderKind.Cursor_n); drawHorizontalScrollbar();'
 * Or you capture the return value to know whether the gutter was "re-" drawn, because if so, you need to invoke 'EDI_render_request(RenderKind.Cursor_n); drawHorizontalScrollbar();'
 * for the dependent UI.
 * The confusion, if there is any, comes from the dependent UI in some scenarios being required independently of whether drawGutter changes. And at other times they're solely dependent on whether drawGutter changes.
 */
function drawGutter_Width(lineCount) {
    const digitCountOfLargestLineNumber = positiveNumbersOnly_countDigitsLoop(lineCount);
    if (drawn_count_of_digits_longest_line_number === digitCountOfLargestLineNumber) return false;

    drawn_count_of_digits_longest_line_number = digitCountOfLargestLineNumber;
    gutterWidthTotal = Math.ceil(digitCountOfLargestLineNumber * EDI_characterWidth) + 3 /*EDI_gutterPaddingLeft*/ + 6 /*EDI_gutterPaddingRight*/;

    resizeCanvases(true);
    return true;
}

/**
 * You need to change this logic to know the longest line.
 * Then when the longest line changes or some such likely related to finalization of an edit (not pending edits).
 * then at that point you redraw this.
 * 
 * This is not dependent on the gutter width?
 */
function drawHorizontalScrollbar() {
    if (longestLine_length !== longestLine_length_PreviousValueWhenLastDrewHorizontalScrollbar) {
        
        longestLine_length_PreviousValueWhenLastDrewHorizontalScrollbar = longestLine_length;

        contentWidth = Math.ceil((longestLine_length + 6/*characterwidth padding?*/) * EDI_characterWidth);

        if ((contentWidth < (baseElement.clientWidth - gutterWidthTotal)) && (baseElement.clientWidth - gutterWidthTotal > 0)) {
            contentWidth = Math.floor(baseElement.clientWidth - gutterWidthTotal);
        }

        // The scrollViewport currently has a 'left/inset' that places it beyond the gutter. So the gutterWidthTotal being added is not necessary.
        const virtualization_horizontal_style_width_attribute = contentWidth + 'px';

        virtualization_horizontal.style.width = virtualization_horizontal_style_width_attribute;

        //EDI_cursor_caretRow.style.width = virtualization_horizontal_style_width_attribute;
    }
}

function render_SelectionAndCursor() {
    const cursorCanvas = cursor_canvas;
    const ctx = cursor_canvasCtx;
    ctx.clearRect(0, 0, cursorCanvas.width, cursorCanvas.height);

    const local_lineHeight = lineHeight;
    let vertical = -(lastReadNumber_scrollTop % local_lineHeight);
    const startLineIndex = virtualIndexLine;
    const upperLineIndexExclusive = startLineIndex + virtualCount;

    if (findOverlay_matchCount !== 0 && findOverlay_currentQueryByteLength !== 0) {
        findOverlay_drawFindMatches(
            cursor_canvasCtx,
            virtualIndexLine,
            virtualIndexLine + virtualCount,
            lastReadNumber_scrollLeft,
            lastReadNumber_scrollTop,
            lastReadNumber_scroll_viewport_clientWidth,
            lineHeight,
            EDI_characterWidth
        );
    }

    if (EDI_cursor_hasSelection()) {
        createStyleForSelection(ctx, vertical, local_lineHeight, startLineIndex);
    }

    const cursorLine = cursor_indexLine;
    if (cursorLine >= startLineIndex && cursorLine < upperLineIndexExclusive) {
        const cursorX = (cursorVisualColumnIndex * EDI_characterWidth) - lastReadNumber_scrollLeft;
        const cursorY = -(lastReadNumber_scrollTop % local_lineHeight) + ((cursorLine - startLineIndex) * local_lineHeight);
        cursor_cursorTranslateXValue = cursorX;
        ctx.fillRect(cursorX, cursorY, 2, local_lineHeight);
    }

    if (ac_isOpen()) {
        ac_update(cursor_indexLine, lineHeight, cursorVisualColumnIndex, EDI_characterWidth);
    }
}

function createStyleForSelection(ctx, viewportY, local_lineHeight, firstVirtualIndexLine) {

    // > "Draw match highlights before drawing your text spans so the text stays crisp on top." currently my text selection is drawn after the text is this wrong?
    //
    // < It is not wrong—drawing semi-transparent selection highlights after the text works fine and is a valid approach.
    // However, drawing highlights before text is generally preferred for syntax-highlighted code because it prevents the highlight color from washing out your syntax colors.

    // --- STEP 1: RENDER SELECTION BOX BACKGROUND SPANS ---
    // (Assuming you track a selection range from anchorLine/Col to focusLine/Col)
    ctx.fillStyle = 'rgba(197, 198, 140, 0.25)'; // Highlight tint color

    let start = cursor_selectionAnchor;
    ret_getLineAndColumnIndices_raw(start);
    let startLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
    let startLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    let startLine = startLineAndColumnIndices_indexLine;
    let startColumn = startLineAndColumnIndices_indexColumn;
    let start_visualColumnStart = cursor_selectionIndexAnchorColumnVISUAL;

    let end = cursor_selectionEnd;
    ret_getLineAndColumnIndices_raw(end);
    let endLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
    let endLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
    let INCLUSIVEendLine = endLineAndColumnIndices_indexLine;
    let INCLUSIVEendColumn = endLineAndColumnIndices_indexColumn;
    let end_visualColumnStart = cursor_selectionIndexEndColumnVISUAL;

    // # Virtualization
    if (startLine < virtualIndexLine) {
        startLine = virtualIndexLine;
        startColumn = 0;
    }
    let lastIndexLineBeingShown = virtualIndexLine + virtualCount - 1;
    if (INCLUSIVEendLine > lastIndexLineBeingShown) {
        INCLUSIVEendLine = lastIndexLineBeingShown;
        INCLUSIVEendColumn = getLastValidIndexColumn_raw(INCLUSIVEendLine);
    }

    if (start > end) {
        let temp = end;
        let tempLine = INCLUSIVEendLine;
        let tempColumn = INCLUSIVEendColumn;
        let tempVisualColumn;
        end = start;
        INCLUSIVEendLine = startLine;
        INCLUSIVEendColumn = startColumn;
        start = temp;
        startLine = tempLine;
        startColumn = tempColumn;

        tempVisualColumn = start_visualColumnStart;
        start_visualColumnStart = end_visualColumnStart;
        end_visualColumnStart = tempVisualColumn;
    }

    if (startLine > firstVirtualIndexLine) {
        viewportY += (local_lineHeight * (startLine - firstVirtualIndexLine));
    }

    if (startLine === INCLUSIVEendLine) {
        // only line
        let selStartCol = start_visualColumnStart + indent_smallSelectionOffset;
        let selEndCol = end_visualColumnStart + indent_largeSelectionOffset;
        const x = selStartCol * EDI_characterWidth;
        const width = (selEndCol - selStartCol) * EDI_characterWidth;
        ctx.fillRect(x, viewportY, width, local_lineHeight);
        viewportY += local_lineHeight;
    }
    else {
        // start line
        {
            ret_getLineBoundaryPositions_raw(startLine);
            let lineVisualWidth = getEntireLineVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
            const selStartCol = start_visualColumnStart + indent_smallSelectionOffset;
            const selEndCol = lineVisualWidth + indent_smallSelectionOffset;
            const x = selStartCol * EDI_characterWidth;
            const width = (selEndCol - selStartCol + 1) * EDI_characterWidth;
            ctx.fillRect(x, viewportY, width, local_lineHeight);
            viewportY += local_lineHeight;
        }

        // between lines
        for (var lineI = startLine + 1; lineI < INCLUSIVEendLine; lineI++) {
            ret_getLineBoundaryPositions_raw(lineI);
            let lineVisualWidth = getEntireLineVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
            const selStartCol = 0;
            const selEndCol = lineVisualWidth;
            const x = selStartCol * EDI_characterWidth;
            const width = (selEndCol - selStartCol + 1) * EDI_characterWidth;
            ctx.fillRect(x, viewportY, width, local_lineHeight);
            viewportY += local_lineHeight;
        }

        // end line
        {
            let selEndCol = end_visualColumnStart;
            if (end !== ret_getLineBoundaryPositions_start) { // you don't need this cause the offset would just be 0?
                selEndCol += indent_largeSelectionOffset;
            }
            const selStartCol = 0;
            const x = selStartCol * EDI_characterWidth;
            const width = (selEndCol - selStartCol) * EDI_characterWidth;
            ctx.fillRect(x, viewportY, width, local_lineHeight);
            viewportY += local_lineHeight;
        }
    }

    ctx.fillStyle = '#f2a72f'; // cursor color
}

/**
 * This method will NOT "put a cursor on screen". You need to ensure
 * your cursor exists as a child by appendChild'ing to EDTIOR_cursorListElement.
 * This method instead only moves a cursor that ALREADY is being shown on screen.
 * 
 * If the 'cursor' is not EDI_primaryCursor, then the 'NOTscrollCursorIntoView' parameter has no effect.
 * i.e.: only the EDI_primaryCursor will ever be scrolled into view via this method.
 * 
 * This is not dependent on the gutter width?
 * 
 * @param {boolean} NOTscrollCursorIntoView 
 */
function drawCursor(NOTscrollCursorIntoView) {
    if (!NOTscrollCursorIntoView) {
        scrollCursorIntoView();
    }
    render_SelectionAndCursor();
    clearTimeout(cursorBlinkingTrailingEdgeTimeoutId);
    cursorBlinkingTrailingEdgeTimeoutId = setTimeout(cursorBlinkingTrailingEdge, 500);
}

function scrollCursorIntoView() {
    const scrollContainer = scroll_viewport;
    
    // TODO: is this synchronous layouting?
    // 1. Get the viewport's current physical layout dimensions
    const viewportWidth = scrollContainer.clientWidth;
    const viewportHeight = scrollContainer.clientHeight;
    
    // Account for your gutter spacing layout allocation
    const gutterWidth = 60; 
    const usableWidth = viewportWidth - gutterWidth;

    // 2. Fetch your current cursor structural position data
    const cursorLine = cursor_indexLine;
    const cursorCol = cursor_indexColumn;
    const local_lineHeight = lineHeight;

    // 3. Compute the cursor's absolute layout coordinates inside the full document space
    const absoluteX = cursorCol * EDI_characterWidth;
    const absoluteY = cursorLine * local_lineHeight;

    // Fetch where the scroll window is currently positioned
    let newScrollTop = scrollContainer.scrollTop;
    let newScrollLeft = scrollContainer.scrollLeft;

    // --- VERTICAL BOUNDS EVALUATION (Y-Axis) ---
    // If the cursor is above the top visible edge, scroll up to snap it to the top
    if (absoluteY < newScrollTop) {
        newScrollTop = absoluteY;
    } 
    // If the cursor is below the bottom visible edge, scroll down to bring it into view
    else if (absoluteY + local_lineHeight > newScrollTop + viewportHeight) {
        newScrollTop = absoluteY + local_lineHeight - viewportHeight;
    }

    // --- HORIZONTAL BOUNDS EVALUATION (X-Axis) ---
    // If the cursor is hidden behind the left gutter line, shift view left
    if (absoluteX < newScrollLeft) {
        newScrollLeft = absoluteX;
    } 
    // If the cursor is past the right screen border edge, shift view right
    else if (absoluteX + EDI_characterWidth > newScrollLeft + usableWidth) {
        newScrollLeft = absoluteX + EDI_characterWidth - usableWidth;
    }

    // 4. Update the native DOM properties only if a change actually occurred
    if (scrollContainer.scrollTop !== newScrollTop) {
        scrollContainer.scrollTop = newScrollTop;
    }
    if (scrollContainer.scrollLeft !== newScrollLeft) {
        scrollContainer.scrollLeft = newScrollLeft;
    }
}

function draw_cursor_debug() {
    // TODO: This logic has way too much overhead to be in this function.
    let text = '';

    text += '(' + cursor_indexLine + ', ' + cursor_indexColumn + ')';
    
    if (settings_editorDebugShowAdjacentCharacters) {
        //let previous = EDI_getCharacterPrevious(cursor_indexColumn, EDI_getPositionIndex_cursor_raw());
        //if (previous === '\n') previous = '\\n';
        //else if (previous === '\t') previous = '\\t';
        //let current = EDI_getCharacterCurrent(cursor_indexColumn, EDI_getPositionIndex_cursor_raw(), getLineEnd_pos_raw(cursor_indexLine));
        //if (current === '\n') current = '\\n';
        //else if (current === '\t') current = '\\t';
        //text += ' | (' + previous + ', ' + current + ')';
        text += 'settings_editorDebugShowAdjacentCharacters_is_not_implemented';
    }

    text += ' | (' + cursorVisualColumnIndex + ')';
    
    text += ' | (' + cursor_editLength_characters + ')';

    text += ' | (' + longestLine_indexLine + ', ' + longestLine_length + ')';

    const textNode = EDI_debug.firstChild;
    textNode.replaceData(0, textNode.length, text);
}

function render_do_Resize() {
    resizeCanvases(false /*heightIsUnchanged*/);
    recentBoundingClientRect_isNull = true;
}

export function EDI_onResize() {
    if (onResize_timer === 0) {
        // TODO: '109' has no meaning behind it...
        // ...TODO: Figure out how to get this to always trigger faster than the 200ms timeout of the scroll trailing edge...
        // ...lest thou receiveth many object allocation from scroll trailing edge. You see cause you see the syntax highlight happening while resizing.
        onResize_timer = setTimeout(onResize_startThrottleTimeout_aaa, 109);
    }
}

function onResize_startThrottleTimeout_aaa() {
    EDI_render_request(2 /*RenderKind.Resize*/);
    onResize_timer = 0;
}

function onMouseDown(event) {
    event.preventDefault(); // avoid the imeInput losing focus

    // Whenever the user clicks your canvas, redirect focus to the textarea
    // Use preventScroll so the browser doesn't jump if the textarea is off-screen
    imeInput.focus({ preventScroll: true });

    // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        finalizeEdit();
    }

    if (tooltipExists) {
        TOOLTIP_hide();
    }
    
    if (ac_isOpen()) {
        ac_hide();
    }

    if (recentBoundingClientRect_isNull) {
        let boundingClientRect = baseElement.getBoundingClientRect();
        recentBoundingClientRect_left = boundingClientRect.left;
        recentBoundingClientRect_top = boundingClientRect.top;
        recentBoundingClientRect_isNull = false;
    }

    const y = event.clientY - recentBoundingClientRect_top;
    const x = event.clientX - recentBoundingClientRect_left;
    // For right to left text, if the scrollbar is on the opposite side you need to add "x < 0 || y < 0"
    // TODO: This seems to be wrong by like 1 pixel, my cursor icon is changing to represent the scrollbar and I'm pretty sure I was able to click and scroll I'd have to double check. (that is to say: and yet I had my cursor move when mousedowning the scrollbar)
    if (x >= lastReadNumber_scroll_viewport_clientWidth || y >= lastReadNumber_scroll_viewport_clientHeight) {
        return;
    }

    if (event.button === 0) {
        mousemove_eventListener_isActive = 1;
        baseElement.addEventListener('mousemove', onMouseMove_WRAPIT);
    }
    else if (event.button === 3) {
        moveCursor_indexLine_indexColumn(priorToLastJump_indexLine, priorToLastJump_indexColumn);
        return;
    }

    let rY = y + lastReadNumber_scrollTop;
    let rX = x - gutterWidthTotal + lastReadNumber_scrollLeft;
    
    let indexLine = Math.floor(rY / lineHeight);
    let indexColumn = Math.round(rX / EDI_characterWidth);
    let indexColumnVisual = indexColumn;

    if (indexLine < 0) {
        indexLine = 0;
    }

    if (indexColumn < 0) {
        indexColumn = 0;
        indexColumnVisual = indexColumn;
    }

    if (indexLine >= lineEndPositionList_count) {
        indexLine = lineEndPositionList_count - 1;
    }

    ret_getLineBoundaryPositions_raw(indexLine);

    if (cursor_indexLine === indexLine) {
        if (rX >= cursor_cursorTranslateXValue) {
            ret_getIndexFromX_sameLine_newRxIsLarger(rX, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end, cursor_indexColumn, cursorVisualColumnIndex);
        }
        else {
            ret_getIndexFromX_sameLine_newRxIsSmaller(rX, ret_getLineBoundaryPositions_start, cursor_indexColumn, cursorVisualColumnIndex);
        }
    }
    else {
        ret_getIndexFromX_RESET(rX, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
    }
    indexColumn = ret_getIndexFromX_indexColumn;
    indexColumnVisual = ret_getIndexFromX_visualColumns;

    let lastValidIndexColumn = getLastValidIndexColumn_raw(indexLine);
    if (indexColumn > lastValidIndexColumn) {
        indexColumn = lastValidIndexColumn;
        indexColumnVisual = indexColumn;
    }

    if (rX < -1 * 6 /*EDI_gutterPaddingRight*/) {
        detailRank = 3;
        onMouseDownDetailRankThree(event.button, event.shiftKey, indexLine, indexColumn);
        return;
    }

    if (event.detail % 3 === 0) {
        detailRank = 3;
        onMouseDownDetailRankThree(event.button, event.shiftKey, indexLine, indexColumn);
    }
    else if (event.detail % 2 === 0) {
        detailRank = 2;
        onMouseDownDetailRankTwo(event.button, event.shiftKey, indexLine, indexColumn, indexColumnVisual);
    }
    else {
        detailRank = 1;
        onMouseDownDetailRankOne(event.button, event.shiftKey, indexLine, indexColumn, indexColumnVisual);
    }
}

function onMouseDownDetailRankOne(event_button, event_shiftKey, indexLineClicked, indexColumnClicked, indexColumnVisual) {

    let selectionPlusContextMenuCase = event_button === 2 && EDI_cursor_hasSelection();

    if (event_shiftKey && !selectionPlusContextMenuCase) {
        if (!EDI_cursor_hasSelection()) {
            cursor_selectionAnchor = EDI_getPositionIndex_cursor_raw();
            cursor_selectionIndexAnchorColumnVISUAL = indexColumnVisual;
        }
    }

    if (!selectionPlusContextMenuCase) {
        cursor_indexLine = indexLineClicked;
        cursor_indexColumn = indexColumnClicked;
        cursorVisualColumnIndex = indexColumnVisual;
        cursor_STORED_visualWidth = indexColumnVisual;
    
        cursor_selectionEnd = EDI_getPositionIndex_cursor_raw();
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

        if (!event_shiftKey) {
            cursor_selectionAnchor = cursor_selectionEnd;
            cursor_selectionIndexAnchorColumnVISUAL = cursorVisualColumnIndex;
        }
    }

    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

function onMouseDownDetailRankTwo(event_button, event_shiftKey, indexLineClicked, indexColumnClicked, indexColumnVisual) {
    if (event_shiftKey) {
        onMouseDownDetailRankOne(event_button, event_shiftKey, indexLineClicked, indexColumnClicked);
        return;
    }

    cursor_indexLine = indexLineClicked;
    cursor_indexColumn = indexColumnClicked;
    cursorVisualColumnIndex = indexColumnVisual;
    let positionIndex = EDI_getPositionIndex_cursor_raw();
    
    ret_getLineBoundaryPositions_raw(cursor_indexLine);
    const line_start = ret_getLineBoundaryPositions_start;
    const line_end = ret_getLineBoundaryPositions_end;

    let leftCharacterKind = getCharacterPrevious_KIND(cursor_indexColumn, positionIndex);
    let rightCharacterKind = getCharacterCurrent_KIND(cursor_indexColumn, positionIndex, line_end);

    if (leftCharacterKind === rightCharacterKind) {
        let goalCharacterKind = rightCharacterKind;

        let tempIndexColumn = cursor_indexColumn;
        let tempIndexColumnVisual = cursorVisualColumnIndex;
        let tempPositionIndex = getPositionIndex_Overload(cursor_indexLine, tempIndexColumn);
        while (tempIndexColumn > 0) {
            tempIndexColumn--;
            tempIndexColumnVisual--; // TODO: if '\t'
            tempPositionIndex--;
            leftCharacterKind = getCharacterPrevious_KIND(tempIndexColumn, tempPositionIndex);
            if (leftCharacterKind !== goalCharacterKind) {
                cursor_selectionAnchor = tempPositionIndex;
                cursor_selectionIndexAnchorColumnVISUAL = tempIndexColumnVisual;
                break;
            }
        }

        let lineLength = line_end - line_start;
        let rightWasFound = false;
        tempIndexColumn = cursor_indexColumn;
        tempIndexColumnVisual = cursorVisualColumnIndex;
        tempPositionIndex = getPositionIndex_Overload(cursor_indexLine, tempIndexColumn);
        while (tempIndexColumn < lineLength) {
            tempIndexColumn++;
            tempIndexColumnVisual++; // TODO: if '\t'
            tempPositionIndex++;
            rightCharacterKind = getCharacterCurrent_KIND(tempIndexColumn, tempPositionIndex, line_end);
            if (rightCharacterKind !== goalCharacterKind) {
                cursor_indexColumn = tempIndexColumn;
                cursor_selectionEnd = tempPositionIndex;
                cursor_selectionIndexEndColumnVISUAL = tempIndexColumnVisual;
                cursorVisualColumnIndex = tempIndexColumnVisual;
                rightWasFound = true;
                break;
            }
        }

        if (!rightWasFound) {
            // end of line
            cursor_indexColumn = tempIndexColumn;
            cursor_selectionEnd = tempPositionIndex;
            cursor_selectionIndexEndColumnVISUAL = tempIndexColumnVisual;
            cursorVisualColumnIndex = tempIndexColumnVisual;
        }

        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }
    else if (leftCharacterKind > rightCharacterKind) {
        let goalCharacterKind = leftCharacterKind;

        let tempIndexColumn = cursor_indexColumn;
        let tempIndexColumnVisual = cursorVisualColumnIndex;
        let originalPositionIndex = getPositionIndex_Overload(cursor_indexLine, tempIndexColumn);
        let tempPositionIndex = originalPositionIndex;

        while (cursor_indexColumn > 0) {
            tempIndexColumn--;
            tempIndexColumnVisual--; // TODO: if '\t'
            tempPositionIndex--;
            leftCharacterKind = getCharacterPrevious_KIND(tempIndexColumn, tempPositionIndex);
            if (leftCharacterKind !== goalCharacterKind) {
                cursor_selectionAnchor = tempPositionIndex;
                cursor_selectionIndexAnchorColumnVISUAL = tempIndexColumnVisual;
                break;
            }
        }

        cursor_selectionEnd = originalPositionIndex;
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }
    else {
        let goalCharacterKind = rightCharacterKind;

        let positionIndex = getPositionIndex_Overload(cursor_indexLine, cursor_indexColumn);
        cursor_selectionAnchor = positionIndex;
        cursor_selectionIndexAnchorColumnVISUAL = cursorVisualColumnIndex;

        let lineLength = line_end - line_start;
        let rightWasFound = false;

        while (cursor_indexColumn < lineLength) {
            cursor_indexColumn++;
            cursorVisualColumnIndex++;
            positionIndex++;
            rightCharacterKind = getCharacterCurrent_KIND(cursor_indexColumn, positionIndex, line_end);
            if (rightCharacterKind !== goalCharacterKind) {
                cursor_selectionEnd = positionIndex;
                cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
                rightWasFound = true;
                break;
            }
        }

        if (!rightWasFound) {
            // end of line
            cursor_selectionEnd = positionIndex;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
        }

        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }

    if (cursor_selectionAnchor < cursor_selectionEnd) {
        detail_smallPosition = cursor_selectionAnchor;
        detail_largePosition = cursor_selectionEnd;
        detail_smallColumnVisual = cursor_selectionIndexAnchorColumnVISUAL;
        detail_largeColumnVisual = cursor_selectionIndexEndColumnVISUAL;
    }
    else {
        detail_smallPosition = cursor_selectionEnd;
        detail_largePosition = cursor_selectionAnchor;
        detail_smallColumnVisual = cursor_selectionIndexEndColumnVISUAL;
        detail_largeColumnVisual = cursor_selectionIndexAnchorColumnVISUAL;
    }
}

function onMouseDownDetailRankThree(event_button, event_shiftKey, indexLineClicked, indexColumnClicked) {
    if (event_shiftKey) {
        onMouseDownDetailRankOne(event_button, event_shiftKey, indexLineClicked, indexColumnClicked);
        return;
    }

    cursor_indexLine = indexLineClicked;
    cursor_indexColumn = indexColumnClicked;
    cursorVisualColumnIndex = indexColumnClicked;
    
    cursor_selectionAnchor = getPositionIndex_Overload(cursor_indexLine, 0);
    cursor_selectionIndexAnchorColumnVISUAL = 0;
    
    detailRank3OriginLine = cursor_indexLine;

    if (cursor_indexLine === lineEndPositionList_count - 1) {
        ret_getLineBoundaryPositions_raw(cursor_indexLine);
        cursor_selectionEnd = ret_getLineBoundaryPositions_end;
        cursor_selectionIndexEndColumnVISUAL = getEntireLineVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }
    else {
        cursor_indexLine++;
        cursor_indexColumn = 0;
        cursorVisualColumnIndex = 0;
        ret_getLineBoundaryPositions_raw(cursor_indexLine);
        cursor_selectionEnd = ret_getLineBoundaryPositions_start;
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }

    if (cursor_selectionAnchor < cursor_selectionEnd) {
        detail_smallPosition = cursor_selectionAnchor;
        detail_largePosition = cursor_selectionEnd;
        detail_smallColumnVisual = cursor_selectionIndexAnchorColumnVISUAL;
        detail_largeColumnVisual = cursor_selectionIndexEndColumnVISUAL;
    }
    else {
        detail_smallPosition = cursor_selectionEnd;
        detail_largePosition = cursor_selectionAnchor;
        detail_smallColumnVisual = cursor_selectionIndexEndColumnVISUAL;
        detail_largeColumnVisual = cursor_selectionIndexAnchorColumnVISUAL;
    }
}

function onMouseMove_WRAPIT(event) {
    if ((event.buttons & 1) && !recentBoundingClientRect_isNull) {
        // TODO: Consider short circuiting at via event.clientX and clientY by tracking the necessary thresholds for the cursor position to pass rather than the previous and current indices. (you can possibly thereby skip the calculation of the indices entirely for the redundant events).
        // TODO: Is it correct to use the cursor's indexLine and indexColumn directly as a means of determining redundancy? I worry about odd interactions, but I have no proof that such an odd interaction could exist.

        let rX = Math.max(0, event.clientX - recentBoundingClientRect_left - gutterWidthTotal + lastReadNumber_scrollLeft);
        let rY = Math.max(0, event.clientY - recentBoundingClientRect_top + lastReadNumber_scrollTop);

        let indexColumn = Math.round(rX / EDI_characterWidth);
        let indexLine = Math.floor(rY / lineHeight);
        let indexColumnVisual = indexColumn;

        if (indexLine >= lineEndPositionList_count) {
            indexLine = lineEndPositionList_count - 1;
        }

        ret_getLineBoundaryPositions_raw(indexLine);

        if (cursor_indexLine === indexLine) {
            if (rX >= cursor_cursorTranslateXValue) {
                ret_getIndexFromX_sameLine_newRxIsLarger(rX, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end, cursor_indexColumn, cursorVisualColumnIndex);
            }
            else {
                ret_getIndexFromX_sameLine_newRxIsSmaller(rX, ret_getLineBoundaryPositions_start, cursor_indexColumn, cursorVisualColumnIndex);
            }
        }
        else {
            ret_getIndexFromX_RESET(rX, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
        }
        indexColumn = ret_getIndexFromX_indexColumn;
        indexColumnVisual = ret_getIndexFromX_visualColumns;

        let lastValidIndexColumn = getLastValidIndexColumn_raw(indexLine);
        if (indexColumn > lastValidIndexColumn) {
            indexColumn = lastValidIndexColumn;
        }

        if (cursor_indexLine === indexLine && cursor_indexColumn === indexColumn) {
            return;
        }
        
        cursor_indexLine = indexLine;
        cursor_indexColumn = indexColumn;
        cursorVisualColumnIndex = indexColumnVisual;

        if (detailRank === 3) {
            onMouseMoveDetailRankThree(indexLine, indexColumn);
        }
        else if (detailRank === 2) {
            onMouseMoveDetailRankTwo(indexLine, indexColumn, indexColumnVisual);
        }
        else if (detailRank === 1) {
            onMouseMoveDetailRankOne(indexLine, indexColumn, indexColumnVisual);
        }
    }
    else {
        mousemove_eventListener_isActive = 0;
        baseElement.removeEventListener('mousemove', onMouseMove_WRAPIT);
    }
}

function onMouseMoveDetailRankOne(indexLineClicked, indexColumnClicked, indexColumnVisual) {
    // TODO: These two sets the ones to line and column seem redundant weren't these just done by the original onMouseMove_WRAPIT?
    cursor_indexLine = indexLineClicked;
    cursor_indexColumn = indexColumnClicked;
    cursorVisualColumnIndex = indexColumnVisual;

    cursor_selectionEnd = EDI_getPositionIndex_cursor_raw();
    cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

    EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/);
}

function onMouseMoveDetailRankTwo(indexLineClicked, indexColumnClicked, indexColumnVisual) {
    let nextPositionIndex = getPositionIndex_Overload(indexLineClicked, indexColumnClicked);

    if (nextPositionIndex < detail_smallPosition) {
        if (cursor_selectionAnchor < cursor_selectionEnd) {
            cursor_selectionAnchor = detail_largePosition;
            cursor_selectionIndexAnchorColumnVISUAL = detail_largeColumnVisual;
        }

        cursor_indexLine = indexLineClicked;
        cursor_indexColumn = indexColumnClicked;
        cursorVisualColumnIndex = indexColumnClicked;
        let positionIndex = nextPositionIndex;

        cursor_selectionEnd = positionIndex;
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

        let goalCharacterKind = getCharacterCurrent_KIND(cursor_indexColumn, positionIndex, getLineEnd_pos_raw(cursor_indexLine));
        let leftWasFound = false;
        let tempPositionIndex = positionIndex;

        while (cursor_indexColumn > 0) {
            let leftCharacterKind = getCharacterPrevious_KIND(cursor_indexColumn, tempPositionIndex);
            if (leftCharacterKind !== goalCharacterKind) {
                cursor_selectionEnd = tempPositionIndex;
                cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
                leftWasFound = true;
                break;
            }
            tempPositionIndex--;
            cursor_indexColumn--;
            cursorVisualColumnIndex--;
        }

        if (!leftWasFound) {
            cursor_selectionEnd = tempPositionIndex;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
        }
    }
    else if (nextPositionIndex > detail_largePosition) {
        if (cursor_selectionAnchor > cursor_selectionEnd) {
            cursor_selectionAnchor = detail_smallPosition;
            cursor_selectionIndexAnchorColumnVISUAL = detail_smallColumnVisual;
        }

        cursor_indexLine = indexLineClicked;
        cursor_indexColumn = indexColumnClicked;
        cursorVisualColumnIndex = indexColumnVisual;
        let positionIndex = nextPositionIndex;

        cursor_selectionEnd = positionIndex;
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

        let leftCharacterKind = getCharacterPrevious_KIND(cursor_indexColumn, positionIndex);
        let goalCharacterKind = leftCharacterKind;

        ret_getLineBoundaryPositions_raw(cursor_indexLine);
        const line_end = ret_getLineBoundaryPositions_end;
        let lineLength = line_end - ret_getLineBoundaryPositions_start;
        let rightWasFound = false;

        let tempPositionIndex = positionIndex;
        while (cursor_indexColumn < lineLength) {
            let rightCharacterKind = getCharacterCurrent_KIND(cursor_indexColumn, tempPositionIndex, line_end);
            if (rightCharacterKind !== goalCharacterKind) {
                cursor_selectionEnd = tempPositionIndex;
                //cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
                rightWasFound = true;
                break;
            }
            tempPositionIndex++;
            cursor_indexColumn++;
            cursorVisualColumnIndex++;
            cursor_selectionIndexEndColumnVISUAL++; // TODO: '\t'
        }

        if (!rightWasFound) {
            // end of line
            cursor_selectionEnd = tempPositionIndex;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
        }
    }
    else {
        if (cursor_selectionAnchor > cursor_selectionEnd) {
            cursor_selectionAnchor = detail_smallPosition;
            cursor_selectionIndexAnchorColumnVISUAL = detail_smallColumnVisual;
        }

        ret_getLineAndColumnIndices_raw(detail_largePosition);
        let largeLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
        let largeLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
        cursor_indexLine = largeLineAndColumnIndices_indexLine;
        cursor_indexColumn = largeLineAndColumnIndices_indexColumn;
        cursorVisualColumnIndex = detail_largeColumnVisual;
        cursor_selectionEnd = detail_largePosition;
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
    }

    EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/);
}

function onMouseMoveDetailRankThree(indexLineClicked, indexColumnClicked) {
    // TODO: I remember this being bugged I think it makes sense why. You're checking if the cursor is exactly at the threshold rather than determining if the distance from previous event to this one puts you past the threshold.
    if (indexLineClicked === detailRank3OriginLine) {
        // TODO: 'cursor.positionIndex' is incorrect there is no such field, but was this referring to the clicked position or the position that the cursor currently is at...
        // ...it is presumed to be the position that the cursor is currently at because it would explain the bug where if you move the cursor somewhere that the mouse move events don't get
        // sent then bring your mouse back into a place where they do you'll snap ahead by some indices and skip the threshold and it visually bugs.
        // You could attach to I think it is window? but then I'm wondering if a race condition could ever occur.
        // so you'd probably want to do both attach to window and protect against large movements that skip the exact threshold when transitioning.
        //
        if (EDI_getPositionIndex_cursor_raw() !== detail_smallPosition) {
            ret_getLineAndColumnIndices_raw(detail_smallPosition);
            let smallLineAndColumnPositionIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
            let smallLineAndColumnPositionIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
            cursor_indexLine = smallLineAndColumnPositionIndices_indexLine;
            cursor_indexColumn = smallLineAndColumnPositionIndices_indexColumn;
            cursorVisualColumnIndex = smallLineAndColumnPositionIndices_indexColumn;
        }

        if (cursor_selectionEnd !== detail_smallPosition) {
            cursor_selectionEnd = detail_smallPosition;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
        }

        if (cursor_selectionAnchor !== detail_largePosition) {
            cursor_selectionAnchor = detail_largePosition;
            cursor_selectionIndexAnchorColumnVISUAL = cursorVisualColumnIndex;
        }

        EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/);
    }
    else if (indexLineClicked < detailRank3OriginLine) {
        if (cursor_selectionAnchor < cursor_selectionEnd) {
            ret_getLineAndColumnIndices_raw(detail_smallPosition);
            let smallLineAndColumnPositionIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
            let smallLineAndColumnPositionIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;

            cursor_indexLine = smallLineAndColumnPositionIndices_indexLine;
            cursor_indexColumn = smallLineAndColumnPositionIndices_indexColumn;
            cursorVisualColumnIndex = smallLineAndColumnPositionIndices_indexColumn;

            cursor_selectionEnd = detail_smallPosition;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

            EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/);
        }

        cursor_indexLine = indexLineClicked;
        cursor_indexColumn = 0;
        cursorVisualColumnIndex = 0;

        cursor_selectionEnd = getPositionIndex_Overload(indexLineClicked, 0);
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;

        EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/);
    }
    else if (indexLineClicked > detailRank3OriginLine) {

        if (cursor_selectionAnchor !== detail_smallPosition) {
            cursor_selectionAnchor = detail_smallPosition;
            cursor_selectionIndexAnchorColumnVISUAL = cursorVisualColumnIndex;
        }

        cursor_indexLine = indexLineClicked;
        cursor_indexColumn = indexColumnClicked;
        cursorVisualColumnIndex = indexColumnClicked;
        let positionIndex = getPositionIndex_Overload(indexLineClicked, indexColumnClicked);

        // move to end of line...
        ret_getLineBoundaryPositions_raw(cursor_indexLine);
        let lineLength = ret_getLineBoundaryPositions_end - ret_getLineBoundaryPositions_start;
        positionIndex += lineLength - cursor_indexColumn;

        if (cursor_indexLine === lineEndPositionList_count - 1) {
            cursor_indexColumn = lineLength;
            cursorVisualColumnIndex = lineLength;
            cursor_selectionEnd = positionIndex;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
        }
        else {
            // wrap to the next line
            cursor_indexLine++;
            cursor_indexColumn = 0;
            cursorVisualColumnIndex = 0;
            positionIndex++;

            cursor_selectionEnd = positionIndex;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
        }

        EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/);
    }
}

/**
 * If a line has an indentation of 4 space characters, but the user's cursor is positioned after the second space character,
 * then only the first 2 space characters will be used as indentation.
 * 
 * This is intentional, it seems like the more expected behavior in my mind.
 * 
 * Returns the 'endExclusiveIndentationIndexColumn' of the indentation i.e.: "the column index that exclusively ends the indentation.".
 * Sets the state for:
 * - cursor_cached_indentation_string_visualWidth
 * - cursor_enterKey_newLinePlusIndentation_byteList
 * - cursor_cached_indentation_string
 * 
 * Internally uses 'cursor_enterKeyEventKind'.
 */
function cacheIndentation(originalIndexLine, originalIndexColumn, lastValidIndexColumn) {
    ret_getLineBoundaryPositions_raw(originalIndexLine);
    const line_start = ret_getLineBoundaryPositions_start;

    let upperLimitIndexColumn = lastValidIndexColumn;
    if (originalIndexColumn < lastValidIndexColumn) {
        upperLimitIndexColumn = originalIndexColumn;
    }

    let count = 0;
    let indentation_string_visualWidth = 0;

    // Currently an enter key press only batches with other enter key presses so either the edit is finalized or the indentation was already cached and thus this code wouldn't run,
    // i.e.: you can read directly from the byte array without worrying about a pending edit.
    outer: for (var i = 0; i < upperLimitIndexColumn; i++) {
        switch (textByteList_bytes[line_start + i]) {
            case 32 /*CONST_EDI_ASCII_SPACE*/:
                indentation_string_visualWidth++;
                count++;
                break;
            case 9 /*CONST_ASCII_TAB*/:
                indentation_string_visualWidth += 4 - (indentation_string_visualWidth % 4);
                count++;
                break;
            default:
                break outer;
        }
    }

    cursor_cached_indentation_string_visualWidth = indentation_string_visualWidth;

    const uint8Array_length = 1 + count; // '1 +' for the '\n'. This might not always exist in the byte array for example if pressing enter key on the 0th index line there is no existing '\n' to copy from the byte array so just always make it.
    cursor_enterKey_newLinePlusIndentation_byteList = new Uint8Array(uint8Array_length);

    let setOffset = 1;

    switch (cursor_enterKeyEventKind) {
        case 1 /*EnterKeyEventKind.StartOfLine: 1*/:
        case 4 /*EnterKeyEventKind.EndOfLine: 4*/:
            setOffset = 0;
            cursor_enterKey_newLinePlusIndentation_byteList[uint8Array_length - 1] = 10 /*CONST_ASCII_LINE_FEED*/;
            break;
        case 3 /*EnterKeyEventKind.AmongALine: 3*/:
        case 6 /*EnterKeyEventKind.EndOfFile: 6*/:
            cursor_enterKey_newLinePlusIndentation_byteList[0] = 10 /*CONST_ASCII_LINE_FEED*/;
            break;
        default:
            throw new Error();
    }

    if (count > 0) {
        let subarray = textByteList_bytes.subarray(line_start, line_start + count);
        cursor_enterKey_newLinePlusIndentation_byteList.set(subarray, setOffset);
        cursor_cached_indentation_string = ' '.repeat(indentation_string_visualWidth);
    }
    else {
        cursor_cached_indentation_string = '';
    }
}

/**
 * @param {*} shiftKey 
 */
function preKeyboardMovementSelectionLogic(shiftKey) {
    if (shiftKey) {
        if (!EDI_cursor_hasSelection()) {
            cursor_selectionAnchor = EDI_getPositionIndex_cursor_raw();
            cursor_selectionIndexAnchorLine = cursor_indexLine;
            cursor_selectionIndexAnchorColumn = cursor_indexColumn;
            cursor_selectionIndexAnchorColumnVISUAL = cursorVisualColumnIndex;
        }
    }
    else {
        if (EDI_cursor_hasSelection()) {
            cursor_selectionAnchor = cursor_selectionEnd;
            cursor_selectionIndexAnchorLine = cursor_selectionIndexEndLine;
            cursor_selectionIndexAnchorColumn = cursor_selectionIndexEndColumn;
            cursor_selectionIndexAnchorColumnVISUAL = cursorVisualColumnIndex;
        }
    }
}

/**
 * @param {*} shiftKey 
 */
function postKeyboardMovementSelectionLogic(shiftKey) {
    if (shiftKey) {
        cursor_selectionEnd = EDI_getPositionIndex_cursor_raw();
        cursor_selectionIndexEndLine = cursor_indexLine;
        cursor_selectionIndexEndColumn = cursor_indexColumn;
        cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
    }
}

function onCompositionStart(event) {
    let aaa = 2;
}

function onCompositionUpdate(event) {
    let aaa = 2;
}

function onCompositionEnd(event) {
    let aaa = 2;
}

function onInput(event) {
    // 1. Wait until the user finishes picking characters if an IME is active
    if (isComposing || event.isComposing) {
        return;
    }

    // 2. Grab whatever text just arrived (single char, fast typing burst, or paste)
    const text = imeInput.value;
    // 4. Immediately wipe the textarea so nothing ever accumulates
    imeInput.value = '';

    // TODO: Insert chunks of text rather than 1 character at a time. Maybe more specifically I'm saying "rather than one UTF8 character at a time" or "rather than one byte at a time". (I'm not sure)
    if (text.length > 0) {
        // 3. Insert into your own editor buffer
        //insertTextIntoBuffer(text);

        const textLength = text.length;

        common_event_data.ctrlKey = false;
        common_event_data.shiftKey = false;

        for (let i = 0; i < textLength; i++) {
            const character = text[i];
            if (character !== '\r' && character !== '\n') {
                common_event_data.key = character;
                editEvent(1 /*EditKind.InsertLtr*/, common_event_data);
            }
            else if (character === '\n') { // From what I'm reading this is possible i.e.: like text dictation / etc...?
                common_event_data.key = character;
                editEvent(8 /*EditKind.Enter*/, common_event_data);
            }
            else if (character === '\t') {
                common_event_data.key = character;
                editEvent(5 /*EditKind.Tab*/, common_event_data);
            }
            else if (character === '\r') { // I'm not sure if this possible
                if (i + 1 < textLength && text[i + 1] === '\n') {
                    i++;
                }
                common_event_data.key = '\n';
                editEvent(8 /*EditKind.Enter*/, common_event_data);
            }
        }
    }
}

/**
 * < The browser's event listener engine ignores the return value of event handlers.
 * < If you return a Promise, the browser treats it exactly like returning undefined, true, or a string. It drops the return value on the floor.
 * 
 * TODO: timing issue of async paste and copy
 */
function onKeyDown(event) {
    // 1. Let the IME handle Enter if the user is actively composing
    if (isComposing || event.isComposing || event.keyCode === 229) {
        return;
    }

    switch (event.key) {
        case 'ArrowLeft':
            onKeyDown_ArrowLeft(event);
            break;
        case 'ArrowDown':
            if (onKeyDown_ArrowDown(event)) {
                return; // 'onKeyDown_ArrowDown' returns {boolean} whether invoking function ought to return
            }
            break;
        case 'ArrowUp':
            if (onKeyDown_ArrowUp(event)) {
                return; // 'onKeyDown_ArrowUp' returns {boolean} whether invoking function ought to return
            }
            break;
        case 'ArrowRight':
            onKeyDown_ArrowRight(event);
            break;
        case 'Home':
            if (onKeyDown_Home(event)) {
                return; // 'onKeyDown_Home' returns {boolean} whether invoking function ought to return
            }
            break;
        case 'End':
            if (onKeyDown_End(event)) {
                return; // 'onKeyDown_End' returns {boolean} whether invoking function ought to return
            }
            break;
        case 'PageDown':
            onKeyDown_PageDown(event);
            break;
        case 'PageUp':
            onKeyDown_PageUp(event);
            break;
        case 'Delete':
            common_event_data.ctrlKey = event.ctrlKey;
            common_event_data.shiftKey = event.shiftKey;
            common_event_data.key = 'Delete';
            editEvent(2 /*EditKind.DeleteLtr*/, common_event_data);
            break;
        case 'Backspace':
            common_event_data.ctrlKey = event.ctrlKey;
            common_event_data.shiftKey = event.shiftKey;
            common_event_data.key = 'Backspace';
            editEvent(3 /*EditKind.BackspaceRtl*/, common_event_data);
            break;
        case 'Escape':
            finalizeEdit();
            if (ac_isOpen()) { ac_hide(); }
            break;
        case 'Tab':
            event.preventDefault();
            common_event_data.ctrlKey = event.ctrlKey;
            common_event_data.shiftKey = event.shiftKey;
            common_event_data.key = 'Tab';
            editEvent(5 /*EditKind.Tab*/, common_event_data);
            break;
        case 'Enter':
            // Enter key relies on cached data that would be cleared, pattern doesn't match on purpose
            event.preventDefault(); // Stops '\n' from entering imeInput.value or firing 'input'
            common_event_data.ctrlKey = event.ctrlKey;
            common_event_data.shiftKey = event.shiftKey;
            common_event_data.key = 'Enter';
            editEvent(8 /*EditKind.Enter*/, common_event_data); // Your line-ending and line-array splitting logic
            break;
        case 'F12':
            doEditorGoToDefinitionRequest(event.ctrlKey);
            break;
        default:
            // TODO: Checking for a length of 1 is probably wrong but it'll let me start writing some code
            if (event.key.length === 1) {
                if (event.ctrlKey) {
                    return onKeyDown_keyLengthEqualsOne_ctrlKey(event);
                }
                else if (event.altKey) {
                    onKeyDown_keyLengthEqualsOne_altKey(event);
                }
                //else { // OBSOLETE: imeInput now is being used, delete this commented out code
                //    event.preventDefault();
                //    editEvent(1 /*EditKind.InsertLtr*/, event);
                //}
            }
            break;
    }
}

function onKeyDown_ArrowLeft(event) {
    event.preventDefault();
    event.stopPropagation();

    // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        finalizeEdit();
    }

    if (ac_isOpen()) { ac_hide(); }

    if (EDI_cursor_hasSelection() && !event.shiftKey) {
        let small;
        if (cursor_selectionAnchor < cursor_selectionEnd) {
            small = cursor_selectionAnchor;
        }
        else {
            small = cursor_selectionEnd;
        }
        ret_getLineAndColumnIndices_raw(small); // TODO: Check all of these whether they can be inlined (remove the single stage middle-man variable)
        let lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
        let lineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
        cursor_indexLine = lineAndColumnIndices_indexLine;
        cursor_indexColumn = lineAndColumnIndices_indexColumn;
        cursorVisualColumnIndex = lineAndColumnIndices_indexColumn;
        cursor_selectionAnchor = cursor_selectionEnd;
        cursor_selectionIndexAnchorLine = cursor_selectionIndexEndLine;
        cursor_selectionIndexAnchorColumn = cursor_selectionIndexEndColumn;
    }
    else {
        preKeyboardMovementSelectionLogic(event.shiftKey);

        if (event.ctrlKey && cursor_indexColumn > 0) {
            ret_getLineBoundaryPositions_raw(cursor_indexLine);
            const lineStart = ret_getLineBoundaryPositions_start
            const lineEnd = ret_getLineBoundaryPositions_end;

            // TODO: use lineStart variable since it exists?
            let indexPosition = ret_getLineBoundaryPositions_start + cursor_indexColumn;
            let originalCharacterKind = getCharacterPrevious_KIND(cursor_indexColumn, indexPosition);
            indexPosition--;
            cursor_indexColumn--;
            cursorVisualColumnIndex--;
            let visualCorruption = false;
            visualCorruption = visualCorruption || (originalCharacterKind === 1 /*CharacterKind.Whitespace: 1*/ && textByteList_bytes[indexPosition] === 9 /*CONST_ASCII_TAB*/);
            
            while (cursor_indexColumn > 0) {
                if (getCharacterPrevious_KIND(cursor_indexColumn, indexPosition) === originalCharacterKind) {
                    indexPosition--;
                    cursor_indexColumn--;
                    cursorVisualColumnIndex--;
                    visualCorruption = visualCorruption || (originalCharacterKind === 1 /*CharacterKind.Whitespace: 1*/ && textByteList_bytes[indexPosition] === 9 /*CONST_ASCII_TAB*/);
                }
                else {
                    break;
                }
            }

            if (visualCorruption) {
                ret_getIndexFromColumn_RESET(cursor_indexColumn, lineStart, lineEnd);
                cursorVisualColumnIndex = ret_getIndexFromX_visualColumns;
            }
        }
        else {
            if (cursor_indexColumn > 0) {
                cursor_indexColumn--;
                if (textByteList_bytes[EDI_getPositionIndex_cursor_raw()] === 9 /*CONST_ASCII_TAB*/) {
                    //cursorVisualColumnIndex -= (4 - (cursorVisualColumnIndex % 4)); // (tabLength)
                    ret_getLineBoundaryPositions_raw(cursor_indexLine);
                    ret_getIndexFromColumn_RESET(cursor_indexColumn, ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
                    cursorVisualColumnIndex = ret_getIndexFromX_visualColumns;
                }
                else {
                    cursorVisualColumnIndex--;
                }
            }
            else if (cursor_indexLine > 0) {
                cursor_indexLine--;
                cursor_indexColumn = getLastValidIndexColumn_raw(cursor_indexLine);
                ret_getLineBoundaryPositions_raw(cursor_indexLine);
                cursorVisualColumnIndex = getEntireLineVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
            }
        }
        postKeyboardMovementSelectionLogic(event.shiftKey);
    }
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

/** @returns {boolean} whether invoking function ought to return */
function onKeyDown_ArrowDown(event) {
    event.preventDefault();
    event.stopPropagation();
    if (event.ctrlKey) {
        // TODO: raf or something this scrollBy?
        scroll_viewport.scrollBy(0, lineHeight);
    }
    else {
        // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
        if (cursor_editKind !== 0 /*EditKind.None*/) {
            finalizeEdit();
        }
        if (ac_isOpen()) { ac_hide(); }
        preKeyboardMovementSelectionLogic(event.shiftKey);
        if (cursor_indexLine < lineEndPositionList_count - 1) {
            cursor_indexLine++;
            ret_getLineBoundaryPositions_raw(cursor_indexLine);
            set_indexColumn_and_visualColumn_relativeTo_storedVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
        }
        postKeyboardMovementSelectionLogic(event.shiftKey);

        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }
    return false;
}

/** @returns {boolean} whether invoking function ought to return */
function onKeyDown_ArrowUp(event) {
    event.preventDefault();
    event.stopPropagation();
    if (event.ctrlKey) {
        // TODO: raf or something this scrollBy?
        scroll_viewport.scrollBy(0, -1 * lineHeight);
    }
    else {
        // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
        if (cursor_editKind !== 0 /*EditKind.None*/) {
            finalizeEdit();
        }
        if (ac_isOpen()) { ac_hide(); }
        preKeyboardMovementSelectionLogic(event.shiftKey);
        if (cursor_indexLine > 0) {
            cursor_indexLine--;
            ret_getLineBoundaryPositions_raw(cursor_indexLine);
            set_indexColumn_and_visualColumn_relativeTo_storedVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
        }
        postKeyboardMovementSelectionLogic(event.shiftKey);
        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }
    return false;
}

function onKeyDown_ArrowRight(event) {
    event.preventDefault();
    event.stopPropagation();

    // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        finalizeEdit();
    }

    if (ac_isOpen()) { ac_hide(); }

    if (EDI_cursor_hasSelection() && !event.shiftKey) {
        let large;
        if (cursor_selectionAnchor < cursor_selectionEnd) {
            large = cursor_selectionEnd;
        }
        else {
            large = cursor_selectionAnchor;
        }
        ret_getLineAndColumnIndices_raw(large);
        let lineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
        let lineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
        cursor_indexLine = lineAndColumnIndices_indexLine;
        cursor_indexColumn = lineAndColumnIndices_indexColumn;
        cursorVisualColumnIndex = lineAndColumnIndices_indexColumn;
        cursor_selectionAnchor = cursor_selectionEnd;
        cursor_selectionIndexAnchorLine = cursor_selectionIndexEndLine;
        cursor_selectionIndexAnchorColumn = cursor_selectionIndexEndColumn;
    }
    else {
        preKeyboardMovementSelectionLogic(event.shiftKey);
        let lastValidIndexColumn = getLastValidIndexColumn_raw(cursor_indexLine);
        if (event.ctrlKey && cursor_indexColumn < lastValidIndexColumn) {
            ret_getLineBoundaryPositions_raw(cursor_indexLine);
            const line_end = ret_getLineBoundaryPositions_end;
            let indexPosition = ret_getLineBoundaryPositions_start + cursor_indexColumn;
            let originalCharacterKind = getCharacterCurrent_KIND(cursor_indexColumn, indexPosition, line_end);
            if (originalCharacterKind === 1 /*CharacterKind.Whitespace: 1*/ && textByteList_bytes[EDI_getPositionIndex_cursor_raw()] === 9 /*CONST_ASCII_TAB*/) {
                cursorVisualColumnIndex += (4 - (cursorVisualColumnIndex % 4)); // (tabLength)
            }
            else {
                cursorVisualColumnIndex++;
            }
            cursor_indexColumn++;
            indexPosition++;

            while (cursor_indexColumn < lastValidIndexColumn) {
                if (getCharacterCurrent_KIND(cursor_indexColumn, indexPosition, line_end) === originalCharacterKind) {
                    if (originalCharacterKind === 1 /*CharacterKind.Whitespace: 1*/ && textByteList_bytes[EDI_getPositionIndex_cursor_raw()] === 9 /*CONST_ASCII_TAB*/) {
                        cursorVisualColumnIndex += (4 - (cursorVisualColumnIndex % 4)); // (tabLength)
                    }
                    else {
                        cursorVisualColumnIndex++;
                    }
                    cursor_indexColumn++;
                    indexPosition++;
                }
                else {
                    break;
                }
            }
        }
        else {
            if (cursor_indexColumn < lastValidIndexColumn) {
                if (textByteList_bytes[EDI_getPositionIndex_cursor_raw()] === 9 /*CONST_ASCII_TAB*/) {
                    cursorVisualColumnIndex += (4 - (cursorVisualColumnIndex % 4)); // (tabLength)
                }
                else {
                    cursorVisualColumnIndex++;
                }
                cursor_indexColumn++;
            }
            else if (cursor_indexLine < lineEndPositionList_count - 1) {
                cursor_indexColumn = 0;
                cursor_indexLine++;
                cursorVisualColumnIndex = 0;
            }
        }
        postKeyboardMovementSelectionLogic(event.shiftKey);
    }
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
}

/** @returns {boolean} whether invoking function ought to return */
function onKeyDown_Home(event) {
    event.preventDefault();
    event.stopPropagation();

    // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        finalizeEdit();
    }
    if (ac_isOpen()) { ac_hide(); }
    preKeyboardMovementSelectionLogic(event.shiftKey);
    if (event.ctrlKey) {
        cursor_indexLine = 0;
        cursor_indexColumn = 0;
        cursorVisualColumnIndex = 0;
    }
    else {
        let endExclusiveIndentationIndexColumn = measureEndExclusiveIndentationIndexColumn();
        if (cursor_indexColumn === endExclusiveIndentationIndexColumn) {
            cursor_indexColumn = 0;
            cursorVisualColumnIndex = 0;
        }
        else {
            cursor_indexColumn = endExclusiveIndentationIndexColumn;
            cursorVisualColumnIndex = cursor_cached_indentation_string_visualWidth;
        }
    }
    postKeyboardMovementSelectionLogic(event.shiftKey);
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
    return false;
}

/** @returns {boolean} whether invoking function ought to return */
function onKeyDown_End(event) {
    event.preventDefault();
    event.stopPropagation();

    // TODO: long term continue reducing the frequency of 'finalizeEdit' for now though you want things to work and not be confusing
    if (cursor_editKind !== 0 /*EditKind.None*/) {
        finalizeEdit();
    }
    if (ac_isOpen()) { ac_hide(); }
    preKeyboardMovementSelectionLogic(event.shiftKey);

    const originalLine = cursor_indexLine;
    const originalColumn = cursor_indexColumn;

    if (event.ctrlKey) {
        cursor_indexLine = lineEndPositionList_count - 1;
    }
    cursor_indexColumn = getLastValidIndexColumn_raw(cursor_indexLine);

    // TODO: if 'originalLine === cursor_indexLine' but 'originalColumn !== cursor_indexColumn'...
    // ...then you should determine the remaining visual width of the line given your current column prior to moving to the lastValidIndexColumn.
    //
    if (originalLine !== cursor_indexLine || originalColumn !== cursor_indexColumn) {
        ret_getLineBoundaryPositions_raw(cursor_indexLine);
        cursorVisualColumnIndex = getEntireLineVisualWidth(ret_getLineBoundaryPositions_start, ret_getLineBoundaryPositions_end);
    }

    postKeyboardMovementSelectionLogic(event.shiftKey);
    cursor_STORED_visualWidth = cursorVisualColumnIndex;
    EDI_render_request(18 /*RenderKind.Cursor_n*/);
    return false;
}

function onKeyDown_PageDown(event) {
    event.stopPropagation();
    event.preventDefault();

    if (event.ctrlKey) {
        cursor_indexLine = virtualIndexLine + virtualCount;
        if (virtualCount > 1) {
            // this seems to more commonly have the cursor staying within the viewport rather than overlapping outside.
            cursor_indexLine--;
        }
        if (cursor_indexLine >= lineEndPositionList_count) {
            // TODO: You can't delete EOF can you? i.e.: cursor final position of file then delete?
            cursor_indexLine = lineEndPositionList_count - 1;
        }
        cursor_indexColumn = 0;
        cursorVisualColumnIndex = 0;
        // TODO: allow someone to select via this keybind, but for now it causes a bad selection if you { 'Ctrl' + 'a' } then use it so I'm clearing any active selection here for now.
        cursor_selectionAnchor = cursor_selectionEnd;
        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }
    else {
        scroll_viewport.scrollBy(0, lineHeight * virtualCount);
    }
}

function onKeyDown_PageUp(event) {
    event.stopPropagation();
    event.preventDefault();

    if (event.ctrlKey) {        
        cursor_indexLine = virtualIndexLine;
        if (virtualCount > 1) {
            // this seems to more commonly have the cursor staying within the viewport rather than overlapping outside.
            cursor_indexLine++;
        }
        if (cursor_indexLine >= lineEndPositionList_count) {
            // TODO: You can't delete EOF can you? i.e.: cursor final position of file then delete?
            cursor_indexLine = lineEndPositionList_count - 1;
        }
        cursor_indexColumn = 0;
        cursorVisualColumnIndex = 0;
        // TODO: allow someone to select via this keybind, but for now it causes a bad selection if you { 'Ctrl' + 'a' } then use it so I'm clearing any active selection here for now.
        cursor_selectionAnchor = cursor_selectionEnd;
        EDI_render_request(18 /*RenderKind.Cursor_n*/);
    }
    else {
        scroll_viewport.scrollBy(0, -1 * lineHeight * virtualCount);
    }
}

/**
 * Make a list of the reasons why this "is async":
 * - case 'c': (copySelection)
 * - case 'x': (copySelection)
 * - case 'v': (window.myAPI.readClipboard)
 * 
 * In otherwords:
 * 
 * TODO:
 * - the tiny details of the ipc calls i.e.: what lines run synchronously
 * - is it enough lines that run synchronously before an await that it "just works"
 * 
 * - copySelection
 *     - synchronous copy with textarea and 'success = document.execCommand('copy');'
 *     - async copy logic
 *         - you could determine the text to copy immediately I wonder?
 *         - problematic is that you'd need to copy the bytes otherwise you'd be getting a subarray that points at the same data
 *         - so you'd either have to copy the data to another "array"
 *         - or lock the editor UI while the copy is being completed.
 * - window.myAPI.readClipboard
 *     - Solutions:
 *         - The synchronous paste event
 *             - side note you always wondered why they focused a textarea, in part it is from what I understand so you can paste into it and synchronously get the pasted text.
 *             - problematic case is that you can't rebind paste event
 *         - async paste logic
 *             - problematic case is that you need to lock the editor UI while the paste is being completed.
*/
async function onKeyDown_keyLengthEqualsOne_ctrlKey(event) {
    // TODO: I'm moving 'EDI_movementBasedCacheInvalidation' to the finalize of the respective edits...
    // ...this invocation doesn't have a 'finalizeEdit();' invocation immediately above it.
    // ...(!!!!this isn't the same comment as the others) THIS ONE SHOULD PROBABLY JUST INVOKE 'finalizeEdit();' STRAIGHT UP IF EDIT IS NOT NONE
    //
    // Ah you'll have to put it per case cause the paste ctrl+v for example you need to let batch.
    // 
    switch (event.key) {
        case 'c':
            
            event.preventDefault();
            event.stopPropagation();

            finalizeEdit();
            await copySelection();
            break;
        case 'x':

            event.preventDefault();
            event.stopPropagation();

            finalizeEdit();
            await copySelection();
            removeSelection();
            EDI_render_request(18 /*RenderKind.Cursor_n*/);
            break;
        case 'v':

            event.preventDefault();
            event.stopPropagation();

            await read_clipboard();
            common_event_data.ctrlKey = false;
            common_event_data.shiftKey = false;
            common_event_data.key = 'v';
            editEvent(9 /*EditKind.Paste*/, common_event_data);
            break;
        case 'd':

            event.preventDefault();
            event.stopPropagation();

            common_event_data.ctrlKey = false;
            common_event_data.shiftKey = false;
            common_event_data.key = 'd';
            editEvent(10 /*EditKind.Duplicate*/, common_event_data);
            break;
        case 'r':

            if (ac_isOpen()) {
                //AUTOCOMPLETE_events_scroll_render_trailingEdgeDo(autocomplete_get_filter());
            }

            event.preventDefault();
            event.stopPropagation();
            break;
        case 'a':

            event.preventDefault();
            event.stopPropagation();

            finalizeEdit();
            cursor_selectionAnchor = 0;
            cursor_selectionIndexAnchorColumnVISUAL = 0;
            cursor_selectionEnd = textByteList_count;
            cursor_selectionIndexEndColumnVISUAL = cursorVisualColumnIndex;
            ret_getLineAndColumnIndices_raw(cursor_selectionEnd);
            let selectionEndLineAndColumnIndices_indexLine = ret_getLineAndColumnIndices_indexLine;
            let selectionEndLineAndColumnIndices_indexColumn = ret_getLineAndColumnIndices_indexColumn;
            cursor_indexLine = selectionEndLineAndColumnIndices_indexLine;
            cursor_indexColumn = selectionEndLineAndColumnIndices_indexColumn;
            cursorVisualColumnIndex = selectionEndLineAndColumnIndices_indexColumn;
            EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/);
            break;
        case 'f':

            event.preventDefault();
            event.stopPropagation();

            findOverlay_set();
            //findOverlay_showSetter(!findOverlay_show);
            break;
        case 'z':
            //alert('undo');
            break;
        case 'y':
            //alert('redo');
            break;
        case ' ':
            event.preventDefault();
            event.stopPropagation();
            requestLspComplete();
            break;
        case '-':
            event.preventDefault();
            event.stopPropagation();
            moveCursor_indexLine_indexColumn(priorToLastJump_indexLine, priorToLastJump_indexColumn);
            break;
    }
}

function onKeyDown_keyLengthEqualsOne_altKey(event) {
    
}

function render_do_ResetSyntaxHighlighting() {
    render_force_fullscreen_redraw();
}

function DIALOG_buttonVerifyLspTextAgainstEditorText_onclick() {
    //window.myAPI.editorVerifyLspTextAgainstEditorText();
}

function DIALOG_checkboxTrueTabsFalseSpaces_onchange() {
    let checkboxTrueTabsFalseSpaces = document.getElementById('SETTINGS_trueTabs_falseSpaces');
    if (!checkboxTrueTabsFalseSpaces) return;

    finalizeEdit();
    settings_trueTabs_falseSpaces = checkboxTrueTabsFalseSpaces.checked;
    if (settings_trueTabs_falseSpaces) {
        on_tab_bytes = new Uint8Array(1);
        on_tab_bytes[0] = 9 /*CONST_ASCII_TAB*/;
        ontab_visualWidth_perCharacter = 4;
    }
    else {
        on_tab_bytes = new Uint8Array(4);
        on_tab_bytes[0] = 32 /*CONST_EDI_ASCII_SPACE*/;
        on_tab_bytes[1] = 32 /*CONST_EDI_ASCII_SPACE*/;
        on_tab_bytes[2] = 32 /*CONST_EDI_ASCII_SPACE*/;
        on_tab_bytes[3] = 32 /*CONST_EDI_ASCII_SPACE*/;
        ontab_visualWidth_perCharacter = 1;
    }
}

function DIALOG_checkboxEditorDebugShowAdjacentCharacters_onchange() {
    let checkboxEditorDebugShowAdjacentCharacters = document.getElementById('SETTINGS_editorDebugShowAdjacentCharacters');
    if (!checkboxEditorDebugShowAdjacentCharacters) return;

    settings_editorDebugShowAdjacentCharacters = checkboxEditorDebugShowAdjacentCharacters.checked;
    drawCursor(/*NOTscrollCursorIntoView*/ false);
}

export function EDI_Settings_Create(dialogBody) {
    let checkboxTrueTabsFalseSpaces = document.createElement('input');
    checkboxTrueTabsFalseSpaces.type = 'checkbox';
    checkboxTrueTabsFalseSpaces.id = 'SETTINGS_trueTabs_falseSpaces';
    checkboxTrueTabsFalseSpaces.checked = settings_trueTabs_falseSpaces; // Optional: sets the initial state to checked
    checkboxTrueTabsFalseSpaces.addEventListener('change', DIALOG_checkboxTrueTabsFalseSpaces_onchange);
    dialogBody.appendChild(checkboxTrueTabsFalseSpaces);
    // -----------------------------------------------------------
    let label_for_checkboxTrueTabsFalseSpaces = document.createElement('label');
    label_for_checkboxTrueTabsFalseSpaces.htmlFor = 'SETTINGS_trueTabs_falseSpaces';
    label_for_checkboxTrueTabsFalseSpaces.textContent = 'trueTabs_falseSpaces';
    dialogBody.appendChild(label_for_checkboxTrueTabsFalseSpaces);
    
    let checkboxEditorDebugShowAdjacentCharacters = document.createElement('input');
    checkboxEditorDebugShowAdjacentCharacters.type = 'checkbox';
    checkboxEditorDebugShowAdjacentCharacters.id = 'SETTINGS_editorDebugShowAdjacentCharacters';
    checkboxEditorDebugShowAdjacentCharacters.checked = settings_editorDebugShowAdjacentCharacters; // Optional: sets the initial state to checked
    checkboxEditorDebugShowAdjacentCharacters.addEventListener('change', DIALOG_checkboxEditorDebugShowAdjacentCharacters_onchange);
    dialogBody.appendChild(checkboxEditorDebugShowAdjacentCharacters);
    // -----------------------------------------------------------
    let label_for_checkboxEditorDebugShowAdjacentCharacters = document.createElement('label');
    label_for_checkboxEditorDebugShowAdjacentCharacters.htmlFor = 'SETTINGS_editorDebugShowAdjacentCharacters';
    label_for_checkboxEditorDebugShowAdjacentCharacters.textContent = 'editorDebugShowAdjacentCharacters';
    dialogBody.appendChild(label_for_checkboxEditorDebugShowAdjacentCharacters);
}

export function EDI_Settings_Delete() {
    let checkboxTrueTabsFalseSpaces = document.getElementById('SETTINGS_trueTabs_falseSpaces');
    if (checkboxTrueTabsFalseSpaces) {
        checkboxTrueTabsFalseSpaces.removeEventListener('change', DIALOG_checkboxTrueTabsFalseSpaces_onchange);
    }
    
    let checkboxEditorDebugShowAdjacentCharacters = document.getElementById('SETTINGS_editorDebugShowAdjacentCharacters');
    if (checkboxEditorDebugShowAdjacentCharacters) {
        checkboxEditorDebugShowAdjacentCharacters.removeEventListener('change', DIALOG_checkboxEditorDebugShowAdjacentCharacters_onchange);
    }
}

export function EDI_get_autocomplete_left_number() {
    return recentBoundingClientRect_left + gutterWidthTotal;
}

export function EDI_get_autocomplete_top_number() {
    return recentBoundingClientRect_top;
}

export function EDI_get_autocomplete_newY_number() {
    return (cursor_indexLine + 1) * lineHeight;
}

export function EDI_get_autocomplete_newX_number() {
    return cursorVisualColumnIndex * EDI_characterWidth;
}

export function EDI_set_priorToLastJump_state() {
    priorToLastJump_indexLine = cursor_indexLine;
    priorToLastJump_indexColumn = cursor_indexColumn;
}

export function EDI_get_dialog_lineHeight() {
    return lineHeight;
}

export function EDI_notify_theme_changed(arg_APP_colors, arg_EDI_tokenColors) {
    APP_colors = arg_APP_colors;
    tokenColors = arg_EDI_tokenColors;
}

/** Just invoke 'findOverlay_set()', not this */
function findOverlay_show() {
    const findOverlay = document.getElementById('FIND_OVERLAY');
    const findInput = document.getElementById('FIND_INPUT');
    const prevBtn = document.getElementById('FIND_PREV_BTN');
    const nextBtn = document.getElementById('FIND_NEXT_BTN');
    const closeBtn = document.getElementById('FIND_CLOSE_BTN');

    findOverlay_isShown = true;
    findOverlay.hidden = false;

    // 1. Live search on input (fires for typing, pasting, and IME composition)
    findInput.addEventListener('input', findOverlay_oninput);

    // 2. Keyboard navigation inside the Find input
    findInput.addEventListener('keydown', findOverlay_onkeydown);

    // Prevent clicks inside the Find overlay from bubbling to the editor's mouse handlers
    findOverlay.addEventListener('mousedown', findOverlay_onmousedown);
    findOverlay.addEventListener('pointerdown', findOverlay_onpointerdown);

    // 3. Button clicks
    nextBtn.addEventListener('click', findOverlay_goToNext);
    prevBtn.addEventListener('click', findOverlay_goToPrev);
    closeBtn.addEventListener('click', findOverlay_hide);

    // 4. Global shortcut listener (attach to your editor wrapper or window)
    window.addEventListener('keydown', findOverlay_window_onkeydown);
}

function findOverlay_hide() {
    const findOverlay = document.getElementById('FIND_OVERLAY');
    const findInput = document.getElementById('FIND_INPUT');
    const prevBtn = document.getElementById('FIND_PREV_BTN');
    const nextBtn = document.getElementById('FIND_NEXT_BTN');
    const closeBtn = document.getElementById('FIND_CLOSE_BTN');

    if (!findOverlay_isShown) return;

    // 1. Live search on input (fires for typing, pasting, and IME composition)
    findInput.removeEventListener('input', findOverlay_oninput);

    // 2. Keyboard navigation inside the Find input
    findInput.removeEventListener('keydown', findOverlay_onkeydown);

    // Prevent clicks inside the Find overlay from bubbling to the editor's mouse handlers
    findOverlay.removeEventListener('mousedown', findOverlay_onmousedown);
    findOverlay.removeEventListener('pointerdown', findOverlay_onpointerdown);

    // 3. Button clicks
    nextBtn.removeEventListener('click', findOverlay_goToNext);
    prevBtn.removeEventListener('click', findOverlay_goToPrev);
    closeBtn.removeEventListener('click', findOverlay_hide);

    // 4. Global shortcut listener (attach to your editor wrapper or window)
    window.removeEventListener('keydown', findOverlay_window_onkeydown);

    findOverlay_isShown = false;
    findOverlay.hidden = true;

    // Clear highlights and return keyboard focus to your editor
    findOverlay_clearMatches();
    imeInput.focus();
}

function findOverlay_set() {
    const findInput = document.getElementById('FIND_INPUT');

    if (!findOverlay_isShown) {
        findOverlay_show();
    }

    if (EDI_cursor_hasSelection()) {
        let selectionAnchor = cursor_selectionAnchor;
        let selectionEnd = cursor_selectionEnd;
        let small;
        let large;
        if (selectionAnchor < selectionEnd) {
            small = selectionAnchor;
            large = selectionEnd;
        }
        else {
            small = selectionEnd;
            large = selectionAnchor;
        }

        let eligibleLength = 0; // stop just prior to the first lineFeed found in selection (if there is one).

        outerFor: for (let i = small; i < large; i++) {
            switch (textByteList_bytes[i]) {
                case 10:
                    break outerFor;
                default:
                    eligibleLength++;
                    break;
            }
        }

        const selectedText = decoder.decode(textByteList_bytes.subarray(small, small + eligibleLength));

        if (selectedText.length > 0) {
            findInput.value = selectedText;
            findOverlay_runSearch(selectedText);
        }
    }

    findInput.focus();
    findInput.select();
}

function findOverlay_onmousedown(e) {
    e.stopPropagation();
}

function findOverlay_onpointerdown(e) {
    e.stopPropagation();
}

function findOverlay_oninput() {
    findOverlay_runSearch(e.target.value);
}

function findOverlay_onkeydown(e) {
    if (e.key === 'Enter') {
        e.preventDefault();
        if (e.shiftKey) {
            findOverlay_goToPrev();
        } else {
            findOverlay_goToNext();
        }
    } else if (e.key === 'Escape') {
        e.preventDefault();
        findOverlay_hide();
    }
}

function findOverlay_window_onkeydown(e) {
    const isMod = e.ctrlKey || e.metaKey;

    if (isMod && e.key.toLowerCase() === 'f') {
        e.preventDefault();
        findOverlay_set();
    } else if (e.key === 'F3') {
        e.preventDefault();
        e.shiftKey ? findOverlay_goToPrev() : findOverlay_goToNext();
    }
}

function findOverlay_refresh() {
    const findInput = document.getElementById('FIND_INPUT');

    if (findOverlay_isShown && findInput.value) {
        findOverlay_runSearch(findInput.value);
    }
}

function findOverlay_runSearch(query) {
    findOverlay_search(query);
    findOverlay_drawFindMatches(
        cursor_canvasCtx,
        virtualIndexLine,
        virtualIndexLine + virtualCount,
        lastReadNumber_scrollLeft,
        lastReadNumber_scrollTop,
        lastReadNumber_scroll_viewport_clientWidth,
        lineHeight,
        EDI_characterWidth
    );
    findOverlay_updateCountBadge(findOverlay_total, findOverlay_activeIndex);
}

function findOverlay_updateCountBadge(total, activeIndex) {
    const findInput = document.getElementById('FIND_INPUT');
    const findCount = document.getElementById('FIND_COUNT');

    if (!findInput.value) {
        findCount.textContent = 'No results';
        findCount.style.color = '#9e9e9e';
    } else if (total === 0) {
        findCount.textContent = 'No results';
        findCount.style.color = '#f48771'; // Subtle error tint when 0 matches
    } else {
        findCount.textContent = `${activeIndex + 1} of ${total}`;
        findCount.style.color = '#cccccc';
    }
}

function findOverlay_search(query) {
    // Use searchUtf8IgnoreCase or searchUtf8Exact based on your toggle state
    findOverlay_total = findOverlay_searchUtf8Exact(query, textByteList_bytes, textByteList_count);
    findOverlay_activeIndex = findOverlay_total > 0 ? 0 : -1;

    if (findOverlay_activeIndex !== -1) {
        EDI_moveCursor_position(findOverlay_matchOffsets[findOverlay_activeIndex]);
    }
    //requestRedraw();
    //return { total, activeIndex: findOverlay_activeIndex };
}

function findOverlay_goToNext() {
    findOverlay_nextMatch();
    findOverlay_updateCountBadge(findOverlay_total, findOverlay_activeIndex);
}

function findOverlay_goToPrev() {
    findOverlay_prevMatch();
    findOverlay_updateCountBadge(findOverlay_total, findOverlay_activeIndex);
}

function findOverlay_nextMatch() {
    if (findOverlay_matchCount === 0) return;
    findOverlay_activeIndex = (findOverlay_activeIndex + 1) % findOverlay_matchCount;
    EDI_moveCursor_position(findOverlay_matchOffsets[findOverlay_activeIndex]);
}

function findOverlay_prevMatch() {
    if (findOverlay_matchCount === 0) return;
    findOverlay_activeIndex = (findOverlay_activeIndex - 1 + findOverlay_matchCount) % findOverlay_matchCount;
    EDI_moveCursor_position(findOverlay_matchOffsets[findOverlay_activeIndex]);
}

function findOverlay_searchUtf8Exact(query, bytes, totalBytes) {
    findOverlay_matchCount = 0;
    if (!query) {
        findOverlay_currentQueryByteLength = 0;
        return 0;
    }

    const needle = encoder.encode(query);
    const needleLen = needle.length;
    findOverlay_currentQueryByteLength = needleLen;

    if (needleLen === 0 || needleLen > totalBytes) return 0;

    const firstByte = needle[0];
    const lastPossibleStart = totalBytes - needleLen;
    let pos = 0;

    while (pos <= lastPossibleStart) {
        // Native V8 SIMD-accelerated scan for the first byte
        pos = bytes.indexOf(firstByte, pos);
        if (pos === -1 || pos > lastPossibleStart) break;

        // Verify remaining bytes of the needle
        let matched = true;
        for (let j = 1; j < needleLen; j++) {
            if (bytes[pos + j] !== needle[j]) {
                matched = false;
                break;
            }
        }

        if (matched) {
            if (findOverlay_matchCount === findOverlay_matchOffsets.length) {
                const grown = new Uint32Array(findOverlay_matchOffsets.length * 2);
                grown.set(findOverlay_matchOffsets);
                findOverlay_matchOffsets = grown;
            }
            findOverlay_matchOffsets[findOverlay_matchCount++] = pos;
            pos += needleLen; // Advance past match (use pos += 1 for overlapping matches)
        } else {
            pos++;
        }
    }

    return findOverlay_matchCount;
}

function findOverlay_findLineForByteOffset(byteOffset, lineEnds, lineCount) {
    let low = 0;
    let high = lineCount - 1;

    while (low < high) {
        const mid = (low + high) >>> 1;
        if (lineEnds[mid] < byteOffset) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

function findOverlay_getMatchColumnRange(bytes, lineStart, lineEnd, matchStart, matchEnd) {
    let col = 0;
    let i = lineStart;

    // 1. Walk from lineStart to matchStart
    while (i < matchStart && i < lineEnd) {
        const b = bytes[i];
        if (b === 0x09) {
            col += 4 - (col & 3);
            i++;
        } else {
            col++;
            i++;
            while (i < lineEnd && (bytes[i] & 0xC0) === 0x80) i++;
        }
    }
    const startCol = col;

    // 2. Walk from matchStart to matchEnd
    while (i < matchEnd && i < lineEnd) {
        const b = bytes[i];
        if (b === 0x09) {
            col += 4 - (col & 3);
            i++;
        } else {
            col++;
            i++;
            while (i < lineEnd && (bytes[i] & 0xC0) === 0x80) i++;
        }
    }

    return { startCol, endCol: col };
}

// Returns the index of the first match at or after startByte
function findOverlay_findFirstVisibleMatchIndex(matchOffsets, matchCount, startByte) {
    let low = 0;
    let high = matchCount;

    while (low < high) {
        const mid = (low + high) >>> 1;
        if (matchOffsets[mid] < startByte) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

function findOverlay_drawFindMatches(
    ctx,
    view_startLineIndex,
    view_endLineIndex,
    scrollLeft,
    scrollTop,
    viewportWidth,
    lineHeight,
    charWidth
) {
    if (findOverlay_matchCount === 0 || findOverlay_currentQueryByteLength === 0) return;

    const lineEnds = lineEndPositionList_data;
    const lineCount = lineEndPositionList_count;
    const bytes = textByteList_bytes;

    // Clamp visible line range to valid document lines
    const firstLine = Math.max(0, view_startLineIndex);
    const lastLine = Math.min(lineCount - 1, view_endLineIndex);
    if (firstLine > lastLine) return;

    // Viewport byte boundaries
    const firstVisibleByte = firstLine === 0 ? 0 : lineEnds[firstLine - 1] + 1;
    const lastVisibleByte = lineEnds[lastLine];

    // Binary search for the first match >= firstVisibleByte
    let m = findOverlay_findFirstVisibleMatchIndex(findOverlay_matchOffsets, findOverlay_matchCount, firstVisibleByte);

    let currentLine = firstLine;
    let lineStart = firstVisibleByte;
    let lineEnd = lineEnds[currentLine];

    ctx.save();

    while (m < findOverlay_matchCount) {
        const matchStart = findOverlay_matchOffsets[m];
        if (matchStart > lastVisibleByte) break;

        // Advance currentLine forward if this match is on a later line
        if (matchStart > lineEnd) {
            currentLine = findOverlay_findLineForByteOffset(matchStart, lineEnds, lineCount);
            if (currentLine > lastLine) break;
            lineStart = currentLine === 0 ? 0 : lineEnds[currentLine - 1] + 1;
            lineEnd = lineEnds[currentLine];
        }

        const matchEnd = matchStart + findOverlay_currentQueryByteLength;
        const { startCol, endCol } = findOverlay_getMatchColumnRange(
            bytes,
            lineStart,
            lineEnd,
            matchStart,
            matchEnd
        );

        const x = startCol * charWidth - scrollLeft;
        const width = (endCol - startCol) * charWidth;
        const y = currentLine * lineHeight - scrollTop;

        // Horizontal culling check
        if (x + width >= 0 && x <= viewportWidth) {
            if (m === findOverlay_activeIndex) {
                // Active match highlight
                ctx.fillStyle = 'rgba(234, 92, 0, 0.45)';
                ctx.fillRect(x, y, width, lineHeight);
                ctx.strokeStyle = '#ff9d00';
                ctx.lineWidth = 1;
                ctx.strokeRect(x + 0.5, y + 0.5, width - 1, lineHeight - 1);
            } else {
                // Standard match highlight
                ctx.fillStyle = 'rgba(255, 215, 0, 0.25)';
                ctx.fillRect(x, y, width, lineHeight);
            }
        }

        m++;
    }

    ctx.restore();
}

function findOverlay_clearMatches() {
    findOverlay_matchCount = 0;
    findOverlay_activeIndex = -1;
    findOverlay_currentQueryByteLength = 0;
    EDI_render_request(17 /*RenderKind.Cursor_flag_doNotScrollIntoView*/)
}

/**
 * @param {number} index 
 * @param {Uint8Array} incomingBs the incoming bytes, name avoids confusion with textByteList_bytes
 * @param {number} offset the offset to begin reading from
 * @param {number} length the amount of bytes to read
 */
function textByteList_insertBytes(index, incomingBs, offset, length) {
    // 1. Validate that the source parameters are within the actual bounds of incomingBs
    if (offset < 0 || length < 0 || offset + length > incomingBs.length) {
        throw new RangeError(
            //`Invalid source bounds: offset ${offset} and length ${length} exceed incomingBs.length of ${incomingBs.length}.`
        );
    }

    // 2. Validate that the target insertion index makes sense
    if (index < 0 || index > textByteList_count) {
        throw new RangeError(
            //`Invalid insertion index: index ${index} must be between 0 and current count ${textByteList_count}.`
        );
    }

    textByteList_ensureCapacityForInsertion(index, length);

    if (index !== textByteList_count) {
        textByteList_copyTo(textByteList_bytes, index, textByteList_bytes, index + length, textByteList_count - index);
    }

    // TODO: Google AI is telling me:
    // < In JavaScript, calling .subarray(0, incomingBs.length) on a TypedArray does not duplicate memory or create a heavy object.
    // < It is already optimized under the hood.
    // < ...
    // < You can simplify your code back down to a single line without losing any performance:
    // < ...
    //
    const segmentToInsert = (offset === 0 && offset + length === incomingBs.length)
        ? incomingBs
        : incomingBs.subarray(offset, offset + length);
    textByteList_bytes.set(segmentToInsert, index);

    textByteList_count += length;
}
/**
 * Does not clear trailing information.
 * 
 * count === 0 immediately returns
 */
function textByteList_removeAt(index, count) {
    if (index > textByteList_count) { throw new Error('removeAt(...): index > textByteList_count'); }
    if (index + count > textByteList_count) { throw new Error('removeAt(...): index + count > textByteList_count'); }
    if (count === 0) { return; }

    if (index + count === textByteList_count) {
        let shiftableCount = textByteList_count - (index + count);
        if (shiftableCount > 0) {
            textByteList_copyTo(
                textByteList_bytes,
                index + count,
                textByteList_bytes,
                index,
                shiftableCount);
        }
    }
    else {
        textByteList_copyTo(
            textByteList_bytes,
            index + count,
            textByteList_bytes,
            index,
            textByteList_count - (index + count));
    }

    textByteList_count -= count;
}
/**
 * 
 * @param {number} sourceStart 
 * @param {number} destinationStart 
 * @param {number} length 
 */
function textByteList_duplicateWithin(sourceStart, destinationStart, length) {
    if (sourceStart + length > destinationStart) {
        // TODO: This perhaps could result in the initial 'copyTo' step that creates space within the array, having clobbered the source.
        //
        // TODO: I'm gonna throw an error if 'sourceStart + length > destinationStart' that should let me do the simple duplicate case and then go from there.
        //
        // TODO: When copying text you only need to remember the positions maybe, and then if the user loses focus of the app...
        // ...only then would you need to create text from their selection in case they intend to paste to an external app...
        // ...otherwise paste could just be a copyWithin if copy and paste only occurs within the app itself?
        //
        throw new Error('TODO: sourceStart + length > destinationStart');
    }

    textByteList_ensureCapacityForInsertion(destinationStart, length);

    if (destinationStart !== textByteList_count) {
        textByteList_copyTo(textByteList_bytes, destinationStart, textByteList_bytes, destinationStart + length, textByteList_count - destinationStart);
    }

    textByteList_copyTo(textByteList_bytes, sourceStart, textByteList_bytes, destinationStart, length);

    textByteList_count += length;
}
function textByteList_ensureCapacityForInsertion(index, count) {
    // TODO: sparse insertions?
    const requiredCapacity = Math.max(textByteList_count + count, index);

    // If we already have enough capacity, do absolutely nothing
    if (requiredCapacity <= textByteList_capacity) {
        return;
    }

    let capacityNew = textByteList_capacity;

    // 1. Scale geometrically by 1.125x (current + current / 8)
    capacityNew = capacityNew + (capacityNew >> 3);

    // 2. Minimum growth step: Ensure it grows by at least 1024 bytes 
    //    so small files don't reallocate on every single keystroke.
    const minGrowth = textByteList_capacity + 1024;
    if (capacityNew < minGrowth) {
        capacityNew = minGrowth;
    }

    // 3. Safety fallback for massive inserts (e.g., large copy/paste):
    //    If capacityNew still doesn't fit requiredCapacity, pad requiredCapacity 
    //    by 1024 bytes so the user can keep typing immediately after pasting.
    if (capacityNew < requiredCapacity) {
        capacityNew = requiredCapacity + 1024;
    }

    // Safety check against integer overflow / negative bounds
    if (capacityNew < textByteList_capacity) {
        throw new Error('ensureCapacityForInsertion(...): Capacity overflowed or went negative');
    }

    // Allocate and copy EXACTLY ONCE
    let bytesNew = new Uint8Array(capacityNew);
    textByteList_copyTo(textByteList_bytes, 0, bytesNew, 0, textByteList_count);

    // Commit the changes to your global/module state
    textByteList_bytes = bytesNew;
    textByteList_capacity = capacityNew;
}
/**
 * inclusive/exclusive
 */
function textByteList_copyTo(bytesSource, sourceStart, bytesDestination, destinationStart, length) {
    if (bytesSource === bytesDestination) {
        if (bytesSource !== textByteList_bytes) {
            throw new Error('bytesSource === bytesDestination ; but bytesSource !== textByteList_bytes');
        }

        textByteList_bytes.copyWithin(destinationStart, sourceStart, sourceStart + length);
    }
    else {
        bytesDestination.set(bytesSource.subarray(sourceStart, sourceStart + length), destinationStart);
    }
}

/**
 * TODO: if you are just inserting 0's add a function for that or maybe a function for anything and then you're inserting it at each position for a length from an offset.
 * 
 * @param {number} index 
 * @param {Uint8Array} incomingBs the incoming bytes, name avoids confusion with styleBuffer
 * @param {number} offset the offset to begin reading from
 * @param {number} length the amount of bytes to read
 */
function styleBuffer_insertBytes(index, incomingBs, offset, length) {
    // 1. Validate that the source parameters are within the actual bounds of incomingBs
    if (offset < 0 || length < 0 || offset + length > incomingBs.length) {
        throw new RangeError(
            //`Invalid source bounds: offset ${offset} and length ${length} exceed incomingBs.length of ${incomingBs.length}.`
        );
    }

    // 2. Validate that the target insertion index makes sense
    if (index < 0 || index > styleBuffer_count) {
        throw new RangeError(
            //`Invalid insertion index: index ${index} must be between 0 and current count ${styleBuffer_count}.`
        );
    }

    styleBuffer_ensureCapacityForInsertion(index, length);

    if (index !== styleBuffer_count) {
        styleBuffer_copyTo(styleBuffer, index, styleBuffer, index + length, styleBuffer_count - index);
    }

    // TODO: Google AI is telling me:
    // < In JavaScript, calling .subarray(0, incomingBs.length) on a TypedArray does not duplicate memory or create a heavy object.
    // < It is already optimized under the hood.
    // < ...
    // < You can simplify your code back down to a single line without losing any performance:
    // < ...
    //
    const segmentToInsert = (offset === 0 && offset + length === incomingBs.length)
        ? incomingBs
        : incomingBs.subarray(offset, offset + length);
    styleBuffer.set(segmentToInsert, index);

    styleBuffer_count += length;
}
/**
 * Does not clear trailing information.
 * 
 * count === 0 immediately returns
 */
function styleBuffer_removeAt(index, count) {
    if (index > styleBuffer_count) { throw new Error('removeAt(...): index > styleBuffer_count'); }
    if (index + count > styleBuffer_count) { throw new Error('removeAt(...): index + count > styleBuffer_count'); }
    if (count === 0) { return; }

    if (index + count === styleBuffer_count) {
        let shiftableCount = styleBuffer_count - (index + count);
        if (shiftableCount > 0) {
            styleBuffer_copyTo(
                styleBuffer,
                index + count,
                styleBuffer,
                index,
                shiftableCount);
        }
    }
    else {
        styleBuffer_copyTo(
            styleBuffer,
            index + count,
            styleBuffer,
            index,
            styleBuffer_count - (index + count));
    }

    styleBuffer_count -= count;
}
function styleBuffer_ensureCapacityForInsertion(index, count) {
    // TODO: sparse insertions?
    const requiredCapacity = Math.max(styleBuffer_count + count, index);

    // If we already have enough capacity, do absolutely nothing
    if (requiredCapacity <= styleBuffer_capacity) {
        return;
    }

    let capacityNew = styleBuffer_capacity;

    // 1. Scale geometrically by 1.125x (current + current / 8)
    capacityNew = capacityNew + (capacityNew >> 3);

    // 2. Minimum growth step: Ensure it grows by at least 1024 bytes 
    //    so small files don't reallocate on every single keystroke.
    const minGrowth = styleBuffer_capacity + 1024;
    if (capacityNew < minGrowth) {
        capacityNew = minGrowth;
    }

    // 3. Safety fallback for massive inserts (e.g., large copy/paste):
    //    If capacityNew still doesn't fit requiredCapacity, pad requiredCapacity 
    //    by 1024 bytes so the user can keep typing immediately after pasting.
    if (capacityNew < requiredCapacity) {
        capacityNew = requiredCapacity + 1024;
    }

    // Safety check against integer overflow / negative bounds
    if (capacityNew < styleBuffer_capacity) {
        throw new Error('ensureCapacityForInsertion(...): Capacity overflowed or went negative');
    }

    // Allocate and copy EXACTLY ONCE
    let bytesNew = new Uint8Array(capacityNew);
    styleBuffer_copyTo(styleBuffer, 0, bytesNew, 0, styleBuffer_count);

    // Commit the changes to your global/module state
    styleBuffer = bytesNew;
    styleBuffer_capacity = capacityNew;
}
/**
 * inclusive/exclusive
 */
function styleBuffer_copyTo(bytesSource, sourceStart, bytesDestination, destinationStart, length) {
    if (bytesSource === bytesDestination) {
        if (bytesSource !== styleBuffer) {
            throw new Error('bytesSource === bytesDestination ; but bytesSource !== styleBuffer');
        }

        styleBuffer.copyWithin(destinationStart, sourceStart, sourceStart + length);
    }
    else {
        bytesDestination.set(bytesSource.subarray(sourceStart, sourceStart + length), destinationStart);
    }
}

/**
 * This function is manually inlined and modified for performance within 'EDI_state_setText_byteArray'.
 * Within the for loop, and immediately after the for loop to handle EOF.
 * Neither the for loop nor the EOF handling is 1 to 1 at the moment. They differ slightly.
 */
function lineEndPositionList_insert(lineIndex, position, lineLengthVisual) {
    lineEndPositionList_ensureCapacityForInsertion(lineIndex, 1);

    // 1. First, tell the heap to increment the indices of all lines *at or after* lineIndex.
    // This makes a logical "hole" in the heap's index mapping.
    trackingUint32MaxHeap.batchInsertLines(lineIndex, 1);

    // 2. Shift your linear text data arrays down to open a hole in your document structure
    if (lineIndex !== lineEndPositionList_count) {
        lineEndPositionList_copyTo(lineEndPositionList_data, lineIndex, lineEndPositionList_data, lineIndex + 1, lineEndPositionList_count - lineIndex);
    }

    // 3. Now it is safe to insert the new line into the heap.
    // It will take the newly vacated lineIndex.
    trackingUint32MaxHeap.insert(lineIndex, lineLengthVisual);

    // 4. Update the linear data metrics
    lineEndPositionList_data[lineIndex] = position;
    lineEndPositionList_count++;

    // TODO: probably remove this and let the invoker do it themselves if warranted.
    if (trackingUint32MaxHeap.tryPooledPeek() &&
        (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
        longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
        longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
    }
}

/**
 * Does not clear trailing information.
 * 
 * count === 0 immediately returns
 */
function lineEndPositionList_removeAt(index, count) {
    if (index > lineEndPositionList_count) { throw new Error('removeAt(...): index > lineEndPositionList_count'); }
    if (index + count > lineEndPositionList_count) { throw new Error('removeAt(...): index + count > lineEndPositionList_count'); }
    if (count === 0) { return; }

    const endDeletedRange = index + count;

    // 1. Process the heap internally (it compacts, re-heapifies, and re-syncs its own map)
    trackingUint32MaxHeap.batchRemoveLines(index, count);

    let shiftableCount = lineEndPositionList_count - endDeletedRange;
    if (shiftableCount > 0) {
        lineEndPositionList_copyTo(
            lineEndPositionList_data,
            endDeletedRange,
            lineEndPositionList_data,
            index,
            shiftableCount
        );
    }

    lineEndPositionList_count -= count;

    if (trackingUint32MaxHeap.tryPooledPeek() &&
        (longestLine_length !== trackingUint32MaxHeap.unpack_pool_length || longestLine_indexLine !== trackingUint32MaxHeap.unpack_pool_lineIndex)) {
        longestLine_indexLine = trackingUint32MaxHeap.unpack_pool_lineIndex;
        longestLine_length = trackingUint32MaxHeap.unpack_pool_length;
    }
}
function lineEndPositionList_ensureCapacityForInsertion(index, count) {
    // TODO: sparse insertions?
    const requiredCapacity = Math.max(lineEndPositionList_count + count, index);

    // If we already have enough capacity, do absolutely nothing
    if (requiredCapacity <= lineEndPositionList_capacity) {
        return;
    }

    // Calculate the new capacity by doubling until it fits
    let capacityNew = lineEndPositionList_capacity || 1; // Prevent infinite loops if capacity is 0
    while (capacityNew < requiredCapacity) {
        capacityNew *= 2;
    }

    // Safety check against integer overflow / negative bounds
    if (capacityNew < lineEndPositionList_capacity) {
        throw new Error('ensureCapacityForInsertion(...): Capacity overflowed or went negative');
    }

    // Allocate and copy EXACTLY ONCE
    let dataNew = new Uint32Array(capacityNew);
    lineEndPositionList_copyTo(lineEndPositionList_data, 0, dataNew, 0, lineEndPositionList_count);
    // Commit the changes to your global/module state
    lineEndPositionList_data = dataNew;
    lineEndPositionList_capacity = capacityNew;
}
/**
 * inclusive/exclusive
 */
function lineEndPositionList_copyTo(bytesSource, sourceStart, bytesDestination, destinationStart, length) {
    if (bytesSource === bytesDestination) {
        if (bytesSource !== lineEndPositionList_data) {
            throw new Error('bytesSource === bytesDestination ; but bytesSource !== lineEndPositionList_data');
        }

        lineEndPositionList_data.copyWithin(destinationStart, sourceStart, sourceStart + length);
    }
    else {
        bytesDestination.set(bytesSource.subarray(sourceStart, sourceStart + length), destinationStart);
    }
}

function PENDING_lineEndPositionList_PENDING_insert() {
    PENDING_lineEndPositionList_PENDING_ensureCapacityForInsertion(index, 1);

    if (index !== PENDING_lineEndPositionList_PENDING_count) {
        PENDING_lineEndPositionList_PENDING_copyTo(PENDING_lineEndPositionList_PENDING_data, index, PENDING_lineEndPositionList_PENDING_data, index + 1, PENDING_lineEndPositionList_PENDING_count - index);
    }

    PENDING_lineEndPositionList_PENDING_data[index] = int32Value;

    PENDING_lineEndPositionList_PENDING_count++;
}
function PENDING_lineEndPositionList_PENDING_removeAt(index, count) {
    if (index > PENDING_lineEndPositionList_PENDING_count) { throw new Error('removeAt(...): index > PENDING_lineEndPositionList_PENDING_count'); }
        if (index + count > PENDING_lineEndPositionList_PENDING_count) { throw new Error('removeAt(...): index + count > PENDING_lineEndPositionList_PENDING_count'); }
        if (count === 0) { return; }

        if (index + count === PENDING_lineEndPositionList_PENDING_count) {
            let shiftableCount = PENDING_lineEndPositionList_PENDING_count - (index + count);
            if (shiftableCount > 0) {
                PENDING_lineEndPositionList_PENDING_copyTo(
                    PENDING_lineEndPositionList_PENDING_data,
                    index + count,
                    PENDING_lineEndPositionList_PENDING_data,
                    index,
                    shiftableCount);
            }
        }
        else {
            PENDING_lineEndPositionList_PENDING_copyTo(
                PENDING_lineEndPositionList_PENDING_data,
                index + count,
                PENDING_lineEndPositionList_PENDING_data,
                index,
                PENDING_lineEndPositionList_PENDING_count - (index + count));
        }

        PENDING_lineEndPositionList_PENDING_count -= count;
}
function PENDING_lineEndPositionList_PENDING_ensureCapacityForInsertion(index, count) {
    // TODO: sparse insertions?
    const requiredCapacity = Math.max(PENDING_lineEndPositionList_PENDING_count + count, index);
    
    // If we already have enough capacity, do absolutely nothing
    if (requiredCapacity <= PENDING_lineEndPositionList_PENDING_capacity) {
        return;
    }

    // Calculate the new capacity by doubling until it fits
    let capacityNew = PENDING_lineEndPositionList_PENDING_capacity || 1; // Prevent infinite loops if capacity is 0
    while (capacityNew < requiredCapacity) {
        capacityNew *= 2;
    }

    // Safety check against integer overflow / negative bounds
    if (capacityNew < PENDING_lineEndPositionList_PENDING_capacity) {
        throw new Error('ensureCapacityForInsertion(...): Capacity overflowed or went negative');
    }

    // Allocate and copy EXACTLY ONCE
    let dataNew = new Uint32Array(capacityNew);
    PENDING_lineEndPositionList_PENDING_copyTo(PENDING_lineEndPositionList_PENDING_data, 0, dataNew, 0, PENDING_lineEndPositionList_PENDING_count);
    
    // Commit the changes to your global/module state
    PENDING_lineEndPositionList_PENDING_data = dataNew;
    PENDING_lineEndPositionList_PENDING_capacity = capacityNew;
}

/**
 * inclusive/exclusive
 */
function PENDING_lineEndPositionList_PENDING_copyTo(bytesSource, sourceStart, bytesDestination, destinationStart, length) {

    if (bytesSource === bytesDestination) {
        if (bytesSource !== PENDING_lineEndPositionList_PENDING_data) {
            throw new Error('bytesSource === bytesDestination ; but bytesSource !== this');
        }

        PENDING_lineEndPositionList_PENDING_data.copyWithin(destinationStart, sourceStart, sourceStart + length);
    }
    else {
        bytesDestination.set(bytesSource.subarray(sourceStart, sourceStart + length), destinationStart);
    }
}

//let findOverlay_show = false;
//let findOverlay_wasSearched = false;
//let findOverlay_options_matchWord = false;

/*
- [ ] Further necessary details:
    - [ ] Preferably if you insert text, then remove text, but the removed text is part of the text that you inserted
          that you'd just modify the "gap buffer" and avoid:
          - insert
          - remove triggers finalize of insert
          - start remove
          - eventually finalize remove
          ============================
          versus
          - insert
          - remove just modifies the inserted text
          - eventually finalize insert
        - [ ] But from an order of implementations I don't necessarily know if it is a good idea for me to concern myself with these details or not.
        - [ ] (i.e.: not yet?)
        - [ ] Thus you get the simple batching of edits 100% correct first
        - [ ] And do the other complex batching later.
*/

/*
// If you have an extension listed here, it is expected that the "function to invoke" exists.
// As of right now any patterns to naming the function that gets invoked are tentative.
// But I am not checking whether JS_full_lex or JS_line_lex exist, I'm just switching on ExtensionKind and presuming that function exists.
// 
const ExtensionKind = Object.freeze({
    None: 0,
    JavaScript: 1,
});
*/

/*
// DeleteLtr and BackspaceRtl are both forms of removing text,
// their edits are stored the same (i.e.: both in "the form of a delete" keypress)
// The kind delete/backspace tells you how to restore the cursor when doing a ctrl+z and etc...?
// 
const EditKind = Object.freeze({
    None: 0,
    InsertLtr: 1,
    DeleteLtr: 2,
    BackspaceRtl: 3,
    RemoveTextNoBatching: 4,
    Tab: 5,
    IndentMore: 6,
    IndentLess: 7,
    Enter: 8,
    Paste: 9,
    Duplicate: 10,
});
*/

/*
// TODO: Long term this likely should be removed and all enter key logic reduced into an insertion but this will help in the time being.
// TODO: There's tons of '0' checks rather than using 'EnterKeyEventKind_None' that I'm seeing throughout the code...
// 
const EnterKeyEventKind = Object.freeze({
    None: 0,
    StartOfLine: 1,
    AmongALine: 3,
    EndOfLine: 4,
    EndOfFile: 6,
});
*/

/*
// Do not change the order/values of these, they are used in equality comparisons, the larger the number says when double clicking between a character and a punctuation
// whoever has larger number gets selected then the selection continues while the same kind is being read.
// 
const CharacterKind = Object.freeze({
    None: 0,
    Whitespace: 1,
    Punctuation: 2,
    LetterOrDigit: 3,
});
*/

/*
const RenderKind = Object.freeze({
    None: 0,
    Scroll: 1,
    Resize: 2,
    InsertLtr: 3,
    TabKey: 4,
    IndentMore: 5,
    IndentLess: 6,
    BackspaceRtl: 7,
    DeleteLtr: 8,
    RemoveSelection: 9,
    Enter: 10,
    DuplicateOrPaste: 11,
    Clear: 12,
    SetText: 13,
    CreateViewport: 14,
    SyntaxHighlighting: 15,
    Cursor_flag_scrollIntoViewExplicit: 16,
    Cursor_flag_doNotScrollIntoView: 17,
    Cursor_n: 18,
});
*/
