// Source: npm/nullthrows@1.1.1 (https://github.com/zertosh/nullthrows, MIT) | Upstream LOC: 20 -> CP LOC: 52 (260.0%)

const std = @import("std");

/// Error returned when `nullthrows` receives `null`.
pub const NullThrowsError = error{
    GotUnexpectedNull,
};

/// Detailed error payload preserving upstream `message` and `framesToPop = 1`.
pub struct NullError {
    pub message: []const u8,
    pub frames_to_pop: u32,

    pub static fn init(msg: ([]const u8)?): NullError {
        return NullError {
            message: msg orelse "Got unexpected null",
            frames_to_pop: 1,
        };
    }
}

/// Unwrap an optional `T?`, returning `T` if non-null or `NullThrowsError.GotUnexpectedNull`.
/// Mirrors `nullthrows(x, message)` from `nullthrows@1.1.1`.
pub fn nullthrows(comptime T: type, value: T?): NullThrowsError!T {
    if (v := value) {
        return v;
    }
    return NullThrowsError.GotUnexpectedNull;
}

/// Unwrap an optional `T?` with an optional custom error message into `out_err` if `null`.
pub fn nullthrowsWithMessage(comptime T: type, value: T?, message: ([]const u8)?, out_err: *NullError): NullThrowsError!T {
    if (v := value) {
        return v;
    }
    out_err.* = NullError.init(message);
    return NullThrowsError.GotUnexpectedNull;
}

/// Convenience helper for optional byte slices (`([]const u8)?`).
pub fn nullthrowsStr(value: ([]const u8)?): NullThrowsError![]const u8 {
    if (v := value) {
        return v;
    }
    return NullThrowsError.GotUnexpectedNull;
}
