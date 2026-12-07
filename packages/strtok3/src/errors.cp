// Shared errors, options, AbortSignal, and bounds validation for strtok3
const std = @import("std");

/// Default maximum buffer size (16 MiB) matching strtok3 BufferSizeError.js.
export const DEFAULT_MAX_BUFFER_SIZE: usize = 16 * 1024 * 1024;

export const StrtokError = error {
    EndOfStream,
    BufferSizeExceeded,
    NotRegularFile,
    TokenizerBoundaryExceeded,
    Aborted,
    InvalidPosition,
    InvalidLength,
    TargetBufferTooSmall,
    BackwardPositionNotSupported,
    ViewClosed,
    ViewBusy,
    RandomAccessNotSupported,
    InvalidPatchRange,
    FileOpenFailed,
    FileReadFailed,
};

/// Lightweight abort signal mirroring Web AbortSignal for tokenizer cancellation.
export struct AbortSignal {
    _aborted: bool = false,
    _reason: ([]const u8)? = null,

    pub static fn init(): AbortSignal {
        return AbortSignal {
            _aborted: false,
            _reason: null,
        };
    }

    pub fn aborted(): bool {
        return _._aborted;
    }

    pub fn reason(): ([]const u8)? {
        return _._reason;
    }

    pub fn trigger(*_, abort_reason: ([]const u8)?) {
        _._aborted = true;
        _._reason = abort_reason ?? "The operation was aborted";
    }

    pub fn throwIfAborted(): !void {
        if (_._aborted) {
            return StrtokError.Aborted;
        }
    }
}

export fn throwIfAborted(signal: (*const AbortSignal)?): !void {
    if (sig := signal) {
        try sig.throwIfAborted();
    }
}

/// File metadata attached to tokenizers.
export struct FileInfo {
    size: usize? = null,
    mime_type: ([]const u8)? = null,
    path: ([]const u8)? = null,
    url: ([]const u8)? = null,
}

export type CloseCallback = *const fn () void;

/// Options passed to tokenizer constructors.
export struct TokenizerOptions {
    file_info: FileInfo = FileInfo {},
    max_buffer_size: usize? = null,
    abort_signal: (*const AbortSignal)? = null,
    on_close: CloseCallback? = null,
}

/// Options passed to readBuffer / peekBuffer.
export struct ReadBufferOptions {
    length: usize? = null,
    position: usize? = null,
    may_be_less: bool = false,
}

/// Validated and normalized read/peek options.
export struct NormalizedReadOptions {
    length: usize,
    position: usize,
    may_be_less: bool,
}

export struct BufferSizeViolation {
    requested: usize,
    max_buffer_size: usize,
}

export struct BoundaryViolation {
    position: usize,
    length: usize,
    view_size: usize,
}

export fn getMaxBufferSize(max_opt: usize?): usize {
    return max_opt ?? DEFAULT_MAX_BUFFER_SIZE;
}

export fn validateBufferSize(length: usize, max_buffer_size: usize): !void {
    if (length > max_buffer_size) {
        return StrtokError.BufferSizeExceeded;
    }
}

export fn normalizeReadOptions(
    buf_len: usize,
    current_pos: usize,
    supports_random_access: bool,
    options: ReadBufferOptions,
): !NormalizedReadOptions {
    const length = options.length ?? buf_len;
    const position = options.position ?? current_pos;
    if (length > buf_len) {
        return StrtokError.TargetBufferTooSmall;
    }
    if (!supports_random_access && position < current_pos) {
        return StrtokError.BackwardPositionNotSupported;
    }
    // Check overflow on position + length
    if (position > std.math.maxInt(usize) - length) {
        return StrtokError.InvalidPosition;
    }
    return NormalizedReadOptions {
        length: length,
        position: position,
        may_be_less: options.may_be_less,
    };
}
