// Source: npm/index-to-position@1.2.0 (https://github.com/sindresorhus/index-to-position, MIT) | Upstream LOC: 33 -> CP LOC: 97 (293.9%)

const std = @import("std");

/// Error set returned when `indexToPosition` receives an out-of-bounds index.
pub const IndexToPositionError = error{
    IndexOutOfBounds,
};

/// Configuration options controlling 0-based vs 1-based line and column indexing.
pub struct Options {
    /// Whether to use 1-based or 0-based indexing for the result.
    /// Defaults to `false` (0-based).
    pub oneBased: bool = false,

    /// Whether to use 1-based or 0-based line indexing for the result.
    /// Defaults to `oneBased` when `null`.
    pub oneBasedLine: bool? = null,

    /// Whether to use 1-based or 0-based column indexing for the result.
    /// Defaults to `oneBased` when `null`.
    pub oneBasedColumn: bool? = null,
}

/// Line and column position corresponding to a string index.
pub struct Position {
    pub line: usize,
    pub column: usize,
}

/// Resolved line and column base offsets (`0` or `1`).
pub struct Offsets {
    pub lineOffset: usize,
    pub columnOffset: usize,
}

/// Resolve line and column offsets from `Options`, mirroring upstream `getOffsets`.
pub fn getOffsets(options: Options) -> Offsets {
    const useLine = options.oneBasedLine ?? options.oneBased;
    const useColumn = options.oneBasedColumn ?? options.oneBased;
    return Offsets{
        .lineOffset = if (useLine) @as(usize, 1) else @as(usize, 0),
        .columnOffset = if (useColumn) @as(usize, 1) else @as(usize, 0),
    };
}

/// Compute line and column position for a validated `textIndex` within `text`.
/// Mirrors upstream `getPosition` (https://github.com/sindresorhus/index-to-position/pull/9).
pub fn getPosition(text: []const u8, textIndex: usize, options: Options) -> Position {
    let lineBreakBefore: i64 = -1;
    if (textIndex > 0) {
        let scan: usize = textIndex;
        while (scan > 0) {
            scan -= 1;
            if (text[scan] == '\n') {
                lineBreakBefore = @as(i64, @intCast(scan));
                break;
            }
        }
    }

    const offsets = getOffsets(options);
    if (lineBreakBefore == -1) {
        return Position{
            .line = offsets.lineOffset,
            .column = textIndex + offsets.columnOffset,
        };
    }

    const breakIdx: usize = @as(usize, @intCast(lineBreakBefore));
    let newlineCount: usize = 0;
    let i: usize = 0;
    while (i <= breakIdx) {
        if (text[i] == '\n') {
            newlineCount += 1;
        }
        i += 1;
    }

    return Position{
        .line = newlineCount + offsets.lineOffset,
        .column = textIndex - breakIdx - 1 + offsets.columnOffset,
    };
}

/// Convert a string index to its line and column position.
///
/// - `text`: The text in which to find the line and column position.
/// - `textIndex`: The index in the string for which to find the line and column position.
/// - `options`: Optional 1-based / 0-based indexing configuration.
/// Returns `error.IndexOutOfBounds` if `textIndex < 0` or `textIndex > text.len`.
pub fn indexToPosition(text: []const u8, textIndex: i64, options: Options) -> IndexToPositionError!Position {
    if (textIndex < 0 || textIndex > @as(i64, @intCast(text.len))) {
        return IndexToPositionError.IndexOutOfBounds;
    }
    return getPosition(text, @as(usize, @intCast(textIndex)), options);
}
