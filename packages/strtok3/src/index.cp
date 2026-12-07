// Source: npm/strtok3@10.8.0 (https://github.com/Borewit/strtok3, MIT) | Upstream LOC: 1413 -> CP LOC: 1341 (94.9%)
const std = @import("std");

export {
    DEFAULT_MAX_BUFFER_SIZE,
    StrtokError,
    AbortSignal,
    throwIfAborted,
    FileInfo,
    CloseCallback,
    TokenizerOptions,
    ReadBufferOptions,
    NormalizedReadOptions,
    BufferSizeViolation,
    BoundaryViolation,
    getMaxBufferSize,
    validateBufferSize,
    normalizeReadOptions,
} from "./errors.cp";

export {
    DEFAULT_IGNORE_CHUNK_SIZE,
    SliceStreamSource,
    ChunkedStreamSource,
    StreamSource,
    StreamReader,
} from "./stream.cp";

export {
    BufferTokenizer,
    BlobTokenizer,
    FileTokenizer,
    ReadStreamTokenizer,
    Tokenizer,
    isRandomAccessTokenizer,
} from "./tokenizers.cp";

export {
    TokenizerView,
    createTokenizerView,
} from "./view.cp";

export {
    DEFAULT_INITIAL_CAPACITY,
    MINIMUM_CAPACITY,
    TokenWriterOptions,
    TokenWriter,
} from "./writer.cp";

import { TokenizerOptions } from "./errors.cp";
import { StreamReader } from "./stream.cp";
import { BufferTokenizer, BlobTokenizer, FileTokenizer, ReadStreamTokenizer, Tokenizer } from "./tokenizers.cp";

/// Construct a random-access Tokenizer from a byte slice (BufferTokenizer).
export fn fromBuffer(data: []const u8, options: TokenizerOptions): !Tokenizer {
    return Tokenizer { .buffer = try BufferTokenizer.init(data, options) };
}

/// Construct a random-access Tokenizer from a Blob byte slice with optional MIME type.
export fn fromBlob(data: []const u8, mime_type: ([]const u8)?, options: TokenizerOptions): !Tokenizer {
    return Tokenizer { .blob = try BlobTokenizer.init(data, mime_type, options) };
}

/// Construct a random-access Tokenizer from a regular file path.
export fn fromFile(path: []const u8, options: TokenizerOptions): !Tokenizer {
    return Tokenizer { .file = try FileTokenizer.fromFilePath(path, options) };
}

/// Construct a sequential streaming Tokenizer from a single byte slice.
export fn fromStream(allocator: std.mem.Allocator, data: []const u8, options: TokenizerOptions): !Tokenizer {
    const reader = StreamReader.fromSlice(allocator, data);
    return Tokenizer { .stream = try ReadStreamTokenizer.init(allocator, reader, options) };
}

/// Construct a sequential streaming Tokenizer from chunked byte slices.
export fn fromChunks(allocator: std.mem.Allocator, chunks: []const []const u8, options: TokenizerOptions): !Tokenizer {
    const reader = StreamReader.fromChunks(allocator, chunks);
    return Tokenizer { .stream = try ReadStreamTokenizer.init(allocator, reader, options) };
}
