// Source: npm/index-to-position@1.2.0 (https://github.com/sindresorhus/index-to-position, MIT) | Upstream LOC: 33 -> CP LOC: 35 (106.1%)
const std = @import("std");
pub const IndexToPositionError = error{ IndexOutOfBounds };
pub struct Options {
    pub oneBased: bool = false,
    pub oneBasedLine: bool? = null,
    pub oneBasedColumn: bool? = null,
}
pub struct Position { pub line: usize, pub column: usize }
pub struct Offsets { pub lineOffset: usize, pub columnOffset: usize }

pub fn getOffsets(options: Options) -> Offsets {
    return Offsets{
        .lineOffset = if (options.oneBasedLine ?? options.oneBased) @as(usize, 1) else @as(usize, 0),
        .columnOffset = if (options.oneBasedColumn ?? options.oneBased) @as(usize, 1) else @as(usize, 0),
    };
}

pub fn getPosition(text: []const u8, textIndex: usize, options: Options) -> Position {
    const offsets = getOffsets(options);
    const lastNl = std.mem.lastIndexOfScalar(u8, text[0..textIndex], '\n');
    if (lastNl == null) {
        return Position{ .line = offsets.lineOffset, .column = textIndex + offsets.columnOffset };
    }
    const breakIdx = lastNl.?;
    return Position{
        .line = std.mem.count(u8, text[0 .. breakIdx + 1], "\n") + offsets.lineOffset,
        .column = textIndex - breakIdx - 1 + offsets.columnOffset,
    };
}

pub fn indexToPosition(text: []const u8, textIndex: i64, options: Options) -> IndexToPositionError!Position {
    if (textIndex < 0 || textIndex > @as(i64, @intCast(text.len))) return IndexToPositionError.IndexOutOfBounds;
    return getPosition(text, @as(usize, @intCast(textIndex)), options);
}
