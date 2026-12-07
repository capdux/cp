// RLP decoder error types (mirrors `src/error.rs`).

/// Error concerning the RLP decoder.
pub const DecoderError = error{
    /// Data has additional bytes at the end of the valid RLP fragment.
    RlpIsTooBig,
    /// Data has too few bytes for valid RLP.
    RlpIsTooShort,
    /// Expect an encoded list, RLP was something else.
    RlpExpectedToBeList,
    /// Expect encoded data, RLP was something else.
    RlpExpectedToBeData,
    /// Expected a different size list.
    RlpIncorrectListLen,
    /// Data length number has a prefixed zero byte, invalid for numbers.
    RlpDataLenWithZeroPrefix,
    /// List length number has a prefixed zero byte, invalid for numbers.
    RlpListLenWithZeroPrefix,
    /// Non-canonical (longer than necessary) representation used for data or list.
    RlpInvalidIndirection,
    /// Declared length is inconsistent with data specified after.
    RlpInconsistentLengthAndData,
    /// Declared length is invalid and results in overflow.
    RlpInvalidLength,
    /// Custom RLP decoding error.
    Custom,
    /// Memory allocation failure while decoding owned values.
    OutOfMemory,
};

/// Return a human-readable description of a `DecoderError`.
pub fn decoderErrorMessage(err: DecoderError): []const u8 {
    return switch (err) {
        DecoderError.RlpIsTooBig => "RlpIsTooBig",
        DecoderError.RlpIsTooShort => "RlpIsTooShort",
        DecoderError.RlpExpectedToBeList => "RlpExpectedToBeList",
        DecoderError.RlpExpectedToBeData => "RlpExpectedToBeData",
        DecoderError.RlpIncorrectListLen => "RlpIncorrectListLen",
        DecoderError.RlpDataLenWithZeroPrefix => "RlpDataLenWithZeroPrefix",
        DecoderError.RlpListLenWithZeroPrefix => "RlpListLenWithZeroPrefix",
        DecoderError.RlpInvalidIndirection => "RlpInvalidIndirection",
        DecoderError.RlpInconsistentLengthAndData => "RlpInconsistentLengthAndData",
        DecoderError.RlpInvalidLength => "RlpInvalidLength",
        DecoderError.Custom => "Custom",
        DecoderError.OutOfMemory => "OutOfMemory",
    };
}

/// Errors that can occur during streaming RLP encoding.
pub const EncoderError = error{
    /// Attempted to append more items than declared in `beginList`.
    ListOverflow,
    /// Attempted to finalize an unbounded list when none is open or top list is bounded.
    InvalidListState,
    /// Attempted to call `out()` while one or more lists remain unfinished.
    UnfinishedList,
    /// Payload size exceeds supported 32-bit RLP length header.
    LengthOverflow,
    /// Memory allocation failure.
    OutOfMemory,
};

/// Return a human-readable description of an `EncoderError`.
pub fn encoderErrorMessage(err: EncoderError): []const u8 {
    return switch (err) {
        EncoderError.ListOverflow => "ListOverflow",
        EncoderError.InvalidListState => "InvalidListState",
        EncoderError.UnfinishedList => "UnfinishedList",
        EncoderError.LengthOverflow => "LengthOverflow",
        EncoderError.OutOfMemory => "OutOfMemory",
    };
}
