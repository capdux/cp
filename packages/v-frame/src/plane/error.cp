// packages/v-frame/src/plane/error.cp
// Error types for plane copy and subsampling operations.

pub const CopyError = error{
    /// The input slice length did not match the expected pixel or byte count.
    DataLength,
    /// The provided row stride was smaller than the visible plane width.
    InvalidStride,
};

pub const SubsamplingError = error{
    /// Dimensions or padding were not evenly divisible by the subsampling ratio.
    InvalidSubsampling,
};

/// Structured details for diagnostic reporting of a `CopyError`.
pub const CopyErrorDetail = union(enum) {
    data_length: struct {
        expected: usize,
        found: usize,
    },
    invalid_stride: struct {
        stride: usize,
        width: usize,
    },

    pub fn toError(): CopyError {
        return switch (_) {
            .data_length => error.DataLength,
            .invalid_stride => error.InvalidStride,
        };
    }

    pub fn message(): []const u8 {
        return switch (_) {
            .data_length => "input data length does not match plane dimensions",
            .invalid_stride => "input row stride is shorter than visible plane width",
        };
    }
};
