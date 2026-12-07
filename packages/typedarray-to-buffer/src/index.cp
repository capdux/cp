// Source: npm/typedarray-to-buffer@4.0.0 (https://github.com/feross/typedarray-to-buffer, MIT) | Upstream LOC: 18 -> CP LOC: 18 (100.0%)
const std = @import("std");

pub struct TypedArrayView {
    pub buffer: []u8,
    pub byte_offset: usize,
    pub byte_length: usize,
}

pub fn typedarrayToBuffer(view: TypedArrayView): []u8 {
    const start = if (view.byte_offset <= view.buffer.len) view.byte_offset else view.buffer.len;
    const avail = view.buffer.len - start;
    const len = if (view.byte_length <= avail) view.byte_length else avail;
    return view.buffer[start .. start + len];
}

pub fn sliceToBuffer(comptime T: type, arr: []T): []u8 { return std.mem.sliceAsBytes(arr); }
pub fn constSliceToBuffer(comptime T: type, arr: []const T): []const u8 { return std.mem.sliceAsBytes(arr); }
