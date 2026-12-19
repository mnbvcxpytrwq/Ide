import {
    EDI_registerAutocompleteHooks,
    EDI_notify_theme_changed,
    EDI_set_priorToLastJump_state,
    EDI_init,
    encoder,
    decoder_CUSTOM,
    set_styleBuffer,
    EDI_render_request,
    EDI_moveCursor_position,
    textSourceIdentifier,
    EDI_getFinalizedEditsAndRawSaveFileData
} from './editorGlobal_edit.js'

import {
    ipcInit,
    mostRecent_kind,
    shouldUseCSharpToSaveFileWhenPossible,
    socketIsReady,
    sendTransaction_MessageKind_custom_saveFile,
} from './ipcTransactions.js'

import {DIALOG_show} from './dialogGlobal.js'

import {
    DIALOG_Debug_Refresh,
    FindAll_dialog_was_resized_or_moved
} from './dialogImplementationsGlobal.js'

import {
    AUTOCOMPLETE_isOpen,
    AUTOCOMPLETE_show,
    AUTOCOMPLETE_hide,
    AUTOCOMPLETE_update,
    AUTOCOMPLETE_setData
} from './autocompleteGlobal.js'

import {
    onThemeChange,
    set_colors_to_dark,
    APP_measureLineHeightAndCharacterWidth,
} from './appSettings.js'

init();

function init() {

    EDI_registerAutocompleteHooks(
        AUTOCOMPLETE_isOpen,
        AUTOCOMPLETE_show,
        AUTOCOMPLETE_hide,
        AUTOCOMPLETE_update,
    );

    onThemeChange(EDI_notify_theme_changed);
    set_colors_to_dark();
    
    document
        .getElementById('HEADER_buttonSettings')
        .addEventListener('click', HEADER_buttonSettings_onClick);

    //window.myAPI.onMessage(window_myAPI_onMessage);

    //const EDI_gotoF_button = document.getElementById('EDI_gotoF');
    //EDI_gotoF_button.addEventListener('click', window.myAPI.editorDocumentSymbolsRequest);
    document.body.addEventListener('keydown', documentBody_onKeyDown);

    ipcInit(APP_socket_onmessage, decoder_CUSTOM);

    requestAnimationFrame(APP_render_init);
}

function APP_socket_onmessage(event) {
    let view;
        
    if (typeof event.data === 'string' && event.data.length > 0) {
        if (mostRecent_kind === 3) {
            EDI_set_priorToLastJump_state();
            EDI_moveCursor_position(Number(event.data));
        }
        else if (mostRecent_kind === 4) {
            DIALOG_Debug_Refresh(JSON.parse(event.data));
        }
        else if (mostRecent_kind === 8) {
            let nodes = JSON.parse(event.data);
            let aaa = 2;
            AUTOCOMPLETE_setData(nodes);
        }
        else {
            // If the server sent it as text, convert text to a Uint8Array
            view = Uint8Array.fromBase64(event.data);
            set_styleBuffer(view);
            
            EDI_render_request(15 /*RenderKind.SyntaxHighlighting*/);
        }
    }
    else if (event.data instanceof ArrayBuffer) {
        // If it's a true binary buffer
        view = new Uint8Array(event.data);
    }
}

/**
 * TODO: "Nothing stops you" from interacting with the UI thus it is possible to do things pre-initialization? TODO: Don't let this be the case?
 */
function APP_render_init() {
    APP_measureLineHeightAndCharacterWidth();
    EDI_init();
}

/** TODO: This function doesn't work, it broke when changing to the import/export rather than one file */
async function documentBody_onKeyDown_saveFileAs(rawData) {
    const result = await window.myAPI.editorSaveFileAs(rawData.uint8arrayTextBytes, rawData.countOfBytesInUse, rawData.lineEndString, rawData.fileStartsWithBom);
    if (result.success) {
        textSourceIdentifier = result.absolutePath;
        FORMATTED_textSourceIdentifier = result.formattedAbsolutePath;
    }
}

function documentBody_onKeyDown(event) {
    switch (event.key) {
        case 's':
        case 'S':
            if (!event.ctrlKey) return;

            const unvalidatedAbsolutePath = textSourceIdentifier;
            const rawData = EDI_getFinalizedEditsAndRawSaveFileData();

            if (rawData.uint8arrayTextBytes) {
                event.preventDefault();
                event.stopPropagation();
                if (unvalidatedAbsolutePath === null) {
                    documentBody_onKeyDown_saveFileAs(rawData);
                }
                else if (shouldUseCSharpToSaveFileWhenPossible && socketIsReady()) {
                    sendTransaction_MessageKind_custom_saveFile();
                }
                else {
                    window.myAPI.editorSaveFile(unvalidatedAbsolutePath, rawData.uint8arrayTextBytes, rawData.countOfBytesInUse, rawData.lineEndString, rawData.fileStartsWithBom);
                }
            }
            return;
        case 'F':
            if (!event.ctrlKey) return;
            DIALOG_show(1 /*DialogKind.FindAll: 1*/, FindAll_dialog_was_resized_or_moved, null);
        case 'Escape':
            const editor = document.getElementById('EDI_imeInput');
            if (editor) {
                editor.focus();
            }
            return;
        case 'e':
            if (event.altKey) {
                EXPLORER_setShow(true);
                const EXPLORER_Element = document.getElementById('EXPLORER');
                if (EXPLORER_Element.children.length === 1) {
                    EXPLORER_Element.children[0].focus();
                }
            }
            return;
        case 'E':
            if (event.altKey && event.shiftKey) {
                const editor = document.getElementById('EDI_imeInput');
                if (editor) {
                    editor.focus();
                    EXPLORER_setShow(false);
                }
            }
            return;
        case 'd':
            if (event.altKey) {
                const dialogCloseButton = document.getElementById('DIALOG_closeButton');
                if (dialogCloseButton) {
                    dialogCloseButton.focus();
                }
            }
            return;
        case 'h':
            if (event.altKey) {
                const settingsButton = document.getElementById('HEADER_buttonSettings');
                if (settingsButton) {
                    settingsButton.focus();
                }
            }
            return;
    }
}

function HEADER_buttonSettings_onClick() {
    DIALOG_show(2 /*DialogKind.Settings: 2*/, null, null);
}

function DocumentSymbol_debug_onClick() {
}

//async function window_myAPI_onMessage(data) {
//    switch (data.method) {
//        case 'window/showMessage':
//            alert(`${data.result.type}: ${data.result.message}`);
//            break;
//    }
//}
