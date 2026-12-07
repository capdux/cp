// SseError types for sse-stream (crates.io/sse-stream@0.3.0)

/// A terminal decoding error. After returning this error, the decoder ends.
pub const SseError = error{
    Body,
    Utf8Parse,
    UnknownField,
    OutOfMemory,
};

/// Metadata that cannot be represented in an SSE event block.
pub const EncodeError = error{
    InvalidEvent,
    InvalidId,
    OutOfMemory,
};

/// A terminal error from an encoding HTTP body.
pub const BodyError = error{
    Stream,
    EncodeInvalidEvent,
    EncodeInvalidId,
    OutOfMemory,
};

pub fn bodyErrorFromEncode(e: EncodeError): BodyError {
    return match (e) {
        EncodeError.InvalidEvent => BodyError.EncodeInvalidEvent,
        EncodeError.InvalidId => BodyError.EncodeInvalidId,
        EncodeError.OutOfMemory => BodyError.OutOfMemory,
    };
}
