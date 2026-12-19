export let shouldUseCSharpToSaveFileWhenPossible = false;
export function set_shouldUseCSharpToSaveFileWhenPossible(value) {
    shouldUseCSharpToSaveFileWhenPossible = value;
}

/**
 * Connect to the single threaded C# console app (custom language server)
 * 
 * TODO: You need to be careful about a congested websocket buffer...
 * ...you say you want to remove the async logic because TCP will...
 * ...guarantee byte delivery in order...
 * ...and single threaded server means each message is only ever handled in order...
 * ...you perhaps need to coallesce or flush or etc... just keep this in mind.
 */
let socket = null;
export function socketIsReady() {
    return socket && socket.readyState === WebSocket.OPEN;
}

let send_buffer_capacity = 1024;
let send_buffer = new Uint8Array(send_buffer_capacity);

/**
 * the max amount of digits in a uint32 is 10,
 * the message kind is 1 byte
 * the delimiter from kind to byteLength of content is 1 byte '_'
 * the delimiter from byteLengthOfContent to content is 1 byte '_'
 */
let send_buffer_maximum_byteLength_not_countingDataItself = 13;
/** TODO: idk maybe you have multiple parameters so this is just thoughtlessly being made incase you have 13 intra_content_parameters, if you have 14 you can crash? */
let PADDED_send_buffer_maximum_byteLength_not_countingDataItself = send_buffer_maximum_byteLength_not_countingDataItself * 2;

let send_id = 0;

export let mostRecent_kind = 0;

let decoder_CUSTOM = null;

export function ipcInit(onMessageHandler, decoder_CUSTOM_arg) {

    decoder_CUSTOM = decoder_CUSTOM_arg;

    try {
        // 2. Assign without re-declaring 'let' or 'const' inside the block
        const tempSocket = new WebSocket('ws://127.0.0.1:8080');
        tempSocket.binaryType = 'arraybuffer';
        tempSocket.onmessage = onMessageHandler; // Standard message handler

        // 3. Handle asynchronous connection drops / offline states
        tempSocket.onerror = cleanupSocket;
        tempSocket.onclose = cleanupSocket;

        // Commit to the scoped variable only if creation didn't throw synchronously
        socket = tempSocket; 
    }
    catch (error) {
        // Catches synchronous errors like malformed URLs
        socket = null;
    }
}

// Example function to send your transaction buffer
function sendTransaction_MessageKind_string(messageString) {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    if ((messageString.length + PADDED_send_buffer_maximum_byteLength_not_countingDataItself) > send_buffer_capacity) {
        // TODO: if you overflow this bad etc... i.e.: like correctly resize the send_buffer or something
        send_buffer_capacity = messageString.length + PADDED_send_buffer_maximum_byteLength_not_countingDataItself + 23;
        send_buffer = new Uint8Array(send_buffer_capacity);
    }
    const buf = send_buffer;
    let index = 0;

    // message kind
    mostRecent_kind = 1;
    buf[index++] = 49; // '1'
    buf[index++] = 95; // '_'

    // message byte length
    const pathByteLength = decoder_CUSTOM.getUtf8ByteLength(messageString);
    index = decoder_CUSTOM.writeAsciiUint(buf, index, pathByteLength);
    buf[index++] = 95; // '_' (delimiter)

    // message content
    index = decoder_CUSTOM.writeUtf8String(buf, index, messageString);

    socket.send(buf.subarray(0, index));
}

/** TODO: This is likely to have a race condition issue because Anything other than sending the exact same bytes that the editor read from the OS is likely to have a race condition issue */
export function sendTransaction_MessageKind_textDocument_didOpen(filePath) {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    if ((filePath.length + PADDED_send_buffer_maximum_byteLength_not_countingDataItself) > send_buffer_capacity) {
        // TODO: if you overflow this bad etc... i.e.: like correctly resize the send_buffer or something
        send_buffer_capacity = filePath.length + PADDED_send_buffer_maximum_byteLength_not_countingDataItself + 23;
        send_buffer = new Uint8Array(send_buffer_capacity);
    }
    const buf = send_buffer;
    let index = 0;

    // message kind
    mostRecent_kind = 2;
    buf[index++] = 50; // '2' (message kind)
    buf[index++] = 95; // '_' (delimiter)

    // message byte length
    const pathByteLength = decoder_CUSTOM.getUtf8ByteLength(filePath);
    index = decoder_CUSTOM.writeAsciiUint(buf, index, pathByteLength);
    buf[index++] = 95; // '_' (delimiter)

    // message content
    index = decoder_CUSTOM.writeUtf8String(buf, index, filePath);

    socket.send(buf.subarray(0, index));
}

export function sendTransaction_MessageKind_textDocument_definition(positionIndex) {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    const buf = send_buffer;
    let index = 0;
    
    // message kind
    mostRecent_kind = 3;
    buf[index++] = 51; // '3'
    buf[index++] = 95; // '_'

    // message byte length
    const digitCount = uintDigitCount(positionIndex);
    index = decoder_CUSTOM.writeAsciiUint(buf, index, digitCount);
    buf[index++] = 95; // '_'

    // message content
    index = decoder_CUSTOM.writeAsciiUint(buf, index, positionIndex);

    socket.send(buf.subarray(0, index));
}

export function sendTransaction_MessageKind_custom_editorGetNodesAdjacentToCursor(positionIndex) {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    const buf = send_buffer;
    let index = 0;
    
    // message kind
    mostRecent_kind = 4;
    buf[index++] = 52; // '4'
    buf[index++] = 95; // '_'

    // message byte length
    const digitCount = uintDigitCount(positionIndex);
    index = decoder_CUSTOM.writeAsciiUint(buf, index, digitCount);
    buf[index++] = 95; // '_'

    // message content
    index = decoder_CUSTOM.writeAsciiUint(buf, index, positionIndex);

    socket.send(buf.subarray(0, index));
}

export function sendTransaction_MessageKind_custom_saveFile() {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    const buf = send_buffer;
    let index = 0;
    
    // message kind
    mostRecent_kind = 5;
    buf[index++] = 53; // '5'
    buf[index++] = 95; // '_'

    socket.send(buf.subarray(0, index));
}

export function sendTransaction_MessageKind_custom_edit_InsertLtr(positionIndex, bytes) {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    if ((bytes.length + PADDED_send_buffer_maximum_byteLength_not_countingDataItself) > send_buffer_capacity) {
        // TODO: if you overflow this bad etc... i.e.: like correctly resize the send_buffer or something
        send_buffer_capacity = bytes.length + PADDED_send_buffer_maximum_byteLength_not_countingDataItself + 23;
        send_buffer = new Uint8Array(send_buffer_capacity);
    }
    const buf = send_buffer;
    let index = 0;
    
    // message kind
    mostRecent_kind = 6;
    buf[index++] = 54; // '6'
    buf[index++] = 95; // '_'

    // message byte length
    // message byte length (positionIndex)
    const digitCount_positionIndex = uintDigitCount(positionIndex);
    // message byte length (_)
    const byteLength_separate_positionIndex_from_length = 1;
    // message byte length (bytes)
    const length_of_bytes = bytes.length;
    index = decoder_CUSTOM.writeAsciiUint(buf, index, digitCount_positionIndex + byteLength_separate_positionIndex_from_length + length_of_bytes);
    buf[index++] = 95; // '_'

    // message content
    // message content (positionIndex)
    index = decoder_CUSTOM.writeAsciiUint(buf, index, positionIndex);
    buf[index++] = 95; // '_'
    // message content (inserted bytes)
    buf.set(bytes, index);
    index += length_of_bytes;

    socket.send(buf.subarray(0, index));
}

export function sendTransaction_MessageKind_custom_edit_Remove(positionIndex, length) {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    const buf = send_buffer;
    let index = 0;
    
    // message kind
    mostRecent_kind = 7;
    buf[index++] = 55; // '7'
    buf[index++] = 95; // '_'

    // message byte length
    // message byte length (positionIndex)
    const digitCount_positionIndex = uintDigitCount(positionIndex);
    // message byte length (_)
    const byteLength_separate_positionIndex_from_length = 1;
    // message byte length (length)
    const digitCount_length = uintDigitCount(length);
    index = decoder_CUSTOM.writeAsciiUint(buf, index, digitCount_positionIndex + byteLength_separate_positionIndex_from_length + digitCount_length);
    buf[index++] = 95; // '_'

    // message content
    // message content (start positionIndex of removal)
    index = decoder_CUSTOM.writeAsciiUint(buf, index, positionIndex);
    buf[index++] = 95; // '_'
    // message content (length of removal)
    index = decoder_CUSTOM.writeAsciiUint(buf, index, length);

    socket.send(buf.subarray(0, index)); // Sends raw binary data
}

export function sendTransaction_MessageKind_custom_autocomplete(positionIndex) {
    if (!socket || socket.readyState !== WebSocket.OPEN) { return; }
    const buf = send_buffer;
    let index = 0;
    
    // message kind
    mostRecent_kind = 8;
    buf[index++] = 56; // '8'
    buf[index++] = 95; // '_'

    // message byte length
    const digitCount = uintDigitCount(positionIndex);
    index = decoder_CUSTOM.writeAsciiUint(buf, index, digitCount);
    buf[index++] = 95; // '_'

    // message content
    index = decoder_CUSTOM.writeAsciiUint(buf, index, positionIndex);

    socket.send(buf.subarray(0, index)); // Sends raw binary data
}

function uintDigitCount(uint) {
    // Zero-allocation decimal digit count for unsigned 32-bit integer
    // woah this is unreachable code when you put a newline after 'return' assumedly that semicolon automation logic dictates this?
    return uint < 10 ? 1 :
        uint < 100 ? 2 :
        uint < 1000 ? 3 :
        uint < 10000 ? 4 :
        uint < 100000 ? 5 :
        uint < 1000000 ? 6 :
        uint < 10000000 ? 7 :
        uint < 100000000 ? 8 :
        uint < 1000000000 ? 9 : 10;
}

// Goal is to use the same wording as LSP where possible for clarity of communication.
//const MessageKind_string = 1;
//const MessageKind_textDocument_didOpen = 2;
//const MessageKind_textDocument_definition = 3;
//const MessageKind_custom_editorGetNodesAdjacentToCursor = 4;
//const MessageKind_custom_saveFile = 5;
//const MessageKind_custom_edit_InsertLtr = 6;
//const MessageKind_custom_edit_Remove = 7;
//const MessageKind_custom_autocomplete = 8;

// The save can actually be done from the C# code.
// (from whichever it is more sensible to do from I mean)
// (cause I presume the UI would have the most overhead and that C# would recover from the GC overhead of a save much faster.)

function cleanupSocket() {
    if (socket) {
        socket.onmessage = null;
        socket.onerror = null;
        socket.onclose = null;
        socket = null; // Now it is safely null for the rest of your app
    }
}
