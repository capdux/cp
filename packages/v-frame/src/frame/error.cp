// packages/v-frame/src/frame/error.cp
// Error types for YUV frame construction and validation.

pub const FrameError = error{
    /// Returned when attempting to create a frame with bit depth outside 8..=16.
    UnsupportedBitDepth,
    /// Returned when pixel type `T` (`u8` vs `u16`) does not match the requested bit depth.
    DataTypeMismatch,
    /// Returned when frame dimensions or padding are incompatible with the chroma subsampling.
    UnsupportedResolution,
    /// Allocation failure while constructing frame planes.
    OutOfMemory,
};

/// Human-readable description matching upstream `Display for FrameError`.
pub fn describeFrameError(err: FrameError): []const u8 {
    return switch (err) {
        error.UnsupportedBitDepth => "only 8-16 bit frame data is supported",
        error.DataTypeMismatch => "bit depth did not match requested data type",
        error.UnsupportedResolution => "selected chroma subsampling does not support this resolution or padding",
        error.OutOfMemory => "failed to allocate frame plane buffer",
    };
}
