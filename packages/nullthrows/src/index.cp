// Source: npm/nullthrows@1.1.1 (https://github.com/zertosh/nullthrows, MIT) | Upstream LOC: 20 -> CP LOC: 23 (115.0%)

pub const NullThrowsError = error{ GotUnexpectedNull };

pub struct NullError {
    pub message: []const u8,
    pub frames_to_pop: u32,
    pub static fn init(msg: ([]const u8)?): NullError {
        return NullError { message: msg orelse "Got unexpected null", frames_to_pop: 1 };
    }
}

pub fn nullthrows(comptime T: type, value: T?): NullThrowsError!T {
    return value orelse NullThrowsError.GotUnexpectedNull;
}

pub fn nullthrowsWithMessage(comptime T: type, value: T?, message: ([]const u8)?, out_err: *NullError): NullThrowsError!T {
    if (v := value) { return v; }
    out_err.* = NullError.init(message);
    return NullThrowsError.GotUnexpectedNull;
}

pub fn nullthrowsStr(value: ([]const u8)?): NullThrowsError![]const u8 { return nullthrows([]const u8, value); }
