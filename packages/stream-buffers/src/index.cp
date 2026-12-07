// Source: npm/stream-buffers@3.0.3 (https://github.com/samcday/node-stream-buffer, Unlicense) | Upstream LOC: 199 -> CP LOC: 448 (225.1%)
//
// Buffer-backed readable and writable streams for reading and writing binary/text data.
// Ported 1:1 from `stream-buffers@3.0.3`.

export {
    DEFAULT_INITIAL_SIZE,
    DEFAULT_INCREMENT_AMOUNT,
    DEFAULT_FREQUENCY,
    DEFAULT_CHUNK_SIZE,
    Encoding,
    StreamBufferError,
    decodeString,
    encodeBytes,
    calcNewCapacity,
} from "./constants.cp";

export {
    ReadableStreamBufferOptions,
    ReadableStreamBuffer,
} from "./readable_stream_buffer.cp";

export {
    WritableStreamBufferOptions,
    WritableStreamBuffer,
} from "./writable_stream_buffer.cp";
