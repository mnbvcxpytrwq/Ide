import {APP_colors} from './appSettings.js'
import {ListComponent} from "./listComponent.js";
import {EDI_get_autocomplete_left_number, EDI_get_autocomplete_top_number, EDI_get_autocomplete_newY_number, EDI_get_autocomplete_newX_number} from "./editorGlobal_edit.js";

export let autocompleteExists = false;
let isRenderPending = false;

let queueHead = 0;
let queueTail = 0;

export let autocompleteRootElement = null;

let data = [];

let AUTOCOMPLETE_listComponent_ringBufferCache = [];

function AUTOCOMPLETE_listComponent_onMeasure() {
    if (AUTOCOMPLETE_listComponent_ringBufferCache === null || AUTOCOMPLETE_listComponent_ringBufferCache === undefined || AUTOCOMPLETE_listComponent_ringBufferCache.length !== AUTOCOMPLETE_listComponent.virtualCount) {
        AUTOCOMPLETE_listComponent_ringBufferCache = new Array(AUTOCOMPLETE_listComponent.virtualCount);
    }
}

export const AUTOCOMPLETE_listComponent = new ListComponent(
    16, AUTOCOMPLETE_listComponent_renderLines, AUTOCOMPLETE_listComponent_dblClick_or_space_or_enter, AUTOCOMPLETE_listComponent_oncontextmenu, AUTOCOMPLETE_listComponent_onMeasure, AUTOCOMPLETE_listComponent_onblur);

function AUTOCOMPLETE_listComponent_renderLines(lineIndexLower, lineIndexUpper, ringBufferIndex, decodingBoundLower, decodingBoundUpper) {

    const ctx = AUTOCOMPLETE_listComponent.canvasContext2d;
    ctx.clearRect(0, 0, AUTOCOMPLETE_listComponent.canvas.width, AUTOCOMPLETE_listComponent.canvas.height);
    
    let vertical = 0;

    // TODO: All of the below 'Optimization heuristic goal' suck. Cause you have no idea whether they're actually effective you're just hearing rumors and then throwing them all at a dart board and hoping everything works out.
    // ^ I'm specifically referencing my blind application of them en masse like a fool without ever having confirmed that they are improvements let alone meaningful ones.
    // ^ for absolute clarification I'm not saying the heuristics suck I'm saying I suck cause I never once validated their usefulness.
    //
    /** Optimization heuristic goal: assumedly reduce reference chasing by creating a const reference to fields that are frequently accessed via a member access on a reference variable. It is rumored that this permits loop optimization. */
    /** Optimization heuristic goal: similarly^ assumedly improve caching by explicitly telling the code generator that the reference which 'foo' points to "will not change". In garbage collection, when defragmenting the heap every reference to an object that was repositioned needs to have its reference updated to point to the new location of the object, so I'm not quite sure how this works out idk. It is rumored that this permits loop optimization. */
    const VIRTUAL_COUNT = AUTOCOMPLETE_listComponent.virtualCount;
    const COUNT = AUTOCOMPLETE_listComponent.count;
    const LINE_CACHE = AUTOCOMPLETE_listComponent_ringBufferCache;
    const ITEM_HEIGHT_NUMBER = AUTOCOMPLETE_listComponent.itemHeightNumber;

    /** Optimization heuristic goal: make the upper bound a constant, and do not modify 'i' within the loop, have not measured if this is truly impactful. It is rumored that this permits loop optimization. */
    const LINE_INDEX_UPPER = lineIndexUpper;

    // --- STEP 2: RENDER ACTIVE SOLID CURSOR LINE ---
    ctx.fillStyle = '#3f7581'; // Solid cursor accent color
    const cursorLine = AUTOCOMPLETE_listComponent.cursorIndex;
    if (cursorLine >= lineIndexLower && cursorLine < lineIndexUpper) {
        const cursorY = (cursorLine - lineIndexLower) * AUTOCOMPLETE_listComponent.itemHeightNumber;
        ctx.fillRect(0, cursorY, AUTOCOMPLETE_listComponent.canvas.width, AUTOCOMPLETE_listComponent.itemHeightNumber);
    }

    ctx.fillStyle = APP_colors.standardText;

    for (let i = lineIndexLower; i < LINE_INDEX_UPPER; i++) {
        ringBufferIndex++;
        if (ringBufferIndex >= VIRTUAL_COUNT) {
            ringBufferIndex -= VIRTUAL_COUNT;
        }

        if (i >= decodingBoundLower && i < decodingBoundUpper) {
            if (i < COUNT) {
                const key = AUTOCOMPLETE_listComponent.data[i];
                if (key < data.length) {
                    LINE_CACHE[ringBufferIndex] = data[key];
                }
                else {
                    LINE_CACHE[ringBufferIndex] = '' + key;
                }
            }
            else {
                LINE_CACHE[ringBufferIndex] = '~';
            }
        }

        ctx.fillText(LINE_CACHE[ringBufferIndex], 0, vertical); // There's a max width argument in the fillText?
        vertical += ITEM_HEIGHT_NUMBER;
    }
}

function AUTOCOMPLETE_listComponent_onblur() {
}

function AUTOCOMPLETE_listComponent_dblClick_or_space_or_enter(eventKey, indexItem, ringBufferIndexItem) {
}

function AUTOCOMPLETE_listComponent_oncontextmenu(indexItem, event_button, event_clientX, event_clientY, relativeIndex) {
}

const renderBuffer = new Uint8Array(32 /*BUFFER_SIZE*/);

function AUTOCOMPLETE_render_request(renderKind) {
    if (queueHead !== queueTail) {
        const lastAbsoluteIndex = (queueTail - 1) & 31 /*UI_SLOT_MASK*/;
        if (renderBuffer[lastAbsoluteIndex] === renderKind) {
            return;
        }
    }

    const absoluteIndex = queueTail & 31 /*UI_SLOT_MASK*/;
    renderBuffer[absoluteIndex] = renderKind;
    queueTail++;
    
    if (!isRenderPending) {
        isRenderPending = true;
        requestAnimationFrame(AUTOCOMPLETE_render_do);
    }
}

function AUTOCOMPLETE_render_do() {
    while (queueHead !== queueTail) {
        // Uses the exact same masking logic, but reads from the higher memory region
        const absoluteIndex = queueHead & 31 /*UI_SLOT_MASK*/;
        const renderKind = renderBuffer[absoluteIndex];
        queueHead++; 

        switch (renderKind) {
            case 1 /*AUTOCOMPLETErenderKind.Show: 1*/:
                AUTOCOMPLETE_render_do_show();
                break;
            case 2 /*AUTOCOMPLETErenderKind.Hide: 2*/:
                AUTOCOMPLETE_render_do_hide();
                break;
        }
    }
    isRenderPending = false;
}

function AUTOCOMPLETE_render_do_show() {
    if (autocompleteExists) {
        //AUTOCOMPLETE_render_RESET_lines(AUTOCOMPLETE_itemList);
    }
    else {
        autocompleteRootElement = document.createElement('div');
        autocompleteRootElement.id = 'AUTOCOMPLETE';
        autocompleteRootElement.style.left = EDI_get_autocomplete_left_number() + 'px';
        autocompleteRootElement.style.top = EDI_get_autocomplete_top_number() + 'px';
        const newY = EDI_get_autocomplete_newY_number();
        const newX = EDI_get_autocomplete_newX_number();
        autocompleteRootElement.style.transform = `translate3d(${newX}px, ${newY}px, 0)`;
        document.body.appendChild(autocompleteRootElement);
        autocompleteExists = true;
        AUTOCOMPLETE_listComponent.initialize(autocompleteRootElement);
        AUTOCOMPLETE_listComponent.drawScrollbarHeight();
        //AUTOCOMPLETE_listComponent.rootElement.focus();
    }
}

export function AUTOCOMPLETE_show(lspResult) {
    AUTOCOMPLETE_render_request(1 /*AUTOCOMPLETErenderKind.Show: 1*/);
}

function AUTOCOMPLETE_render_do_hide() {
    if (autocompleteExists) {
        autocompleteExists = false;
        autocompleteRootElement.remove();
        AUTOCOMPLETE_listComponent.softDispose();
    }
}

export function AUTOCOMPLETE_hide() {
    AUTOCOMPLETE_render_request(2 /*AUTOCOMPLETErenderKind.Hide: 2*/);
}

export function AUTOCOMPLETE_setData(data) {
    data = data;
    AUTOCOMPLETE_listComponent.clear();
    for (let i = 0; i < data.length; i++) {
        AUTOCOMPLETE_listComponent.insert(AUTOCOMPLETE_listComponent.count, i);
    }
    AUTOCOMPLETE_listComponent.drawScrollbarHeight();
    AUTOCOMPLETE_listComponent.forceFullscreen_renderScroll();
}

export function AUTOCOMPLETE_isOpen() {
  return autocompleteExists && autocompleteRootElement !== null; // adjust to match your exact condition
}

export function AUTOCOMPLETE_update(cursor_indexLine, lineHeight, cursorVisualColumnIndex, EDI_characterWidth) {
    const newY = (cursor_indexLine + 1) * lineHeight;
    const newX = cursorVisualColumnIndex * EDI_characterWidth;
    autocompleteRootElement.style.transform = `translate3d(${newX}px, ${newY}px, 0)`;
}

/*
const AUTOCOMPLETErenderKind = Object.freeze({
    None: 0,
    Show: 1,
    Hide: 2,
    CursorSet: 3,
    CreateLines: 4,
    Scroll: 5,
});
*/
