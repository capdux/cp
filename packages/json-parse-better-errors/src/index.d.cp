// Type definitions for CP

export class ParseErrorInfo {
    message: []u8,
    position: usize?,
    base_message: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export union ParseOutcome {
    ok: std.json.Parsed(std.json.Value),
    err: ParseErrorInfo,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn formatNonStringError(allocator: std.mem.Allocator, is_empty_array: bool, repr: &[]u8): ![]u8;
export fn asciiStartsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;
export fn extractErrorIndex(err_msg: &[]u8, txt_len: usize): usize?;
export fn formatContextMessage(allocator: std.mem.Allocator, base_message: &[]u8, txt: &[]u8, err_idx: usize?, context_opt: usize?): ![]u8;
export class LocatedError {
    pos: usize?,
    is_eof: bool,
    bad_byte: u8?,
}

export fn locateJsonError(allocator: std.mem.Allocator, txt: &[]u8): LocatedError;
export fn parseJson(allocator: std.mem.Allocator, txt: &[]u8, context: usize?): !ParseOutcome;
