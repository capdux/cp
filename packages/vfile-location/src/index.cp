// Source: npm/vfile-location@5.0.4 (https://github.com/vfile/vfile-location, MIT) | Upstream LOC: 116 -> CP LOC: 199 (171.6%)

const std = @import("std");

/// A 1-based line/column position with its 0-based byte offset in the document.
///
/// Mirrors unist `Point` returned by `Location.toPoint` and accepted by `Location.toOffset`.
pub struct Point {
    /// 1-based line number (`>= 1`).
    pub line: usize,
    /// 1-based column number (`>= 1`).
    pub column: usize,
    /// 0-based byte offset in the document.
    pub offset: usize = 0,
}

/// Index of a document for bidirectional translation between 0-based byte offsets
/// and 1-based `{ line, column }` positional points.
///
/// Lines are indexed lazily on demand as `toPoint` or `toOffset` is called,
/// supporting `\n`, `\r`, and `\r\n` line endings identically to upstream `vfile-location`.
pub struct Location {
    allocator: std.mem.Allocator,
    /// Source document bytes being indexed.
    pub value: []const u8,
    /// List where each index is a 0-based line number and each value is the
    /// byte index *after* where that line ends.
    indices: std.ArrayListUnmanaged(usize),
    /// Cached byte index of the next `\r` character.
    cr: usize,
    cr_init: bool,
    cr_eof: bool,
    /// Cached byte index of the next `\n` character.
    lf: usize,
    lf_init: bool,
    lf_eof: bool,

    /// Create an index of the given document to translate between line/column
    /// and offset-based positional info.
    pub static fn init(allocator: std.mem.Allocator, doc: []const u8) -> Location {
        let empty_indices: std.ArrayListUnmanaged(usize) = .{};
        return Location {
            allocator: allocator,
            value: doc,
            indices: empty_indices,
            cr: 0,
            cr_init: false,
            cr_eof: false,
            lf: 0,
            lf_init: false,
            lf_eof: false,
        };
    }

    /// Release internal line-index memory.
    pub fn deinit(*_) {
        _.indices.deinit(_.allocator);
    }

    /// Return the last recorded line-end index, or `0` if no lines have been indexed yet.
    fn lastIndex() -> usize {
        if (_.indices.items.len == 0) {
            return 0;
        }
        return _.indices.items[_.indices.items.len - 1];
    }

    /// Find the first occurrence of `needle` in `_.value` starting at `start_idx`.
    fn indexOfByte(needle: u8, start_idx: usize) -> usize? {
        let idx: usize = start_idx;
        while (idx < _.value.len) {
            if (_.value[idx] == needle) {
                return idx;
            }
            idx += 1;
        }
        return null;
    }

    /// Add the next line to `_.indices`.
    fn grow(*_) -> bool {
        const start_idx = _.lastIndex();

        if (!_.cr_eof && (!_.cr_init || _.cr < start_idx)) {
            const found_cr = _.indexOfByte('\r', start_idx);
            _.cr_init = true;
            if (found_cr != null) {
                _.cr = found_cr.?;
            } else {
                _.cr_eof = true;
            }
        }

        if (!_.lf_eof && (!_.lf_init || _.lf < start_idx)) {
            const found_lf = _.indexOfByte('\n', start_idx);
            _.lf_init = true;
            if (found_lf != null) {
                _.lf = found_lf.?;
            } else {
                _.lf_eof = true;
            }
        }

        let eol: usize = _.value.len;
        if (!_.cr_eof && !_.lf_eof) {
            if (_.cr + 1 == _.lf) {
                eol = _.lf;
            } else if (_.cr < _.lf) {
                eol = _.cr;
            } else {
                eol = _.lf;
            }
        } else if (!_.cr_eof) {
            eol = _.cr;
        } else if (!_.lf_eof) {
            eol = _.lf;
        }

        _.indices.append(_.allocator, eol + 1) catch {
            return false;
        };
        return true;
    }

    /// Get the 1-based line/column `Point` for a 0-based byte `offset`.
    ///
    /// Returns `null` if `offset > _.value.len`.
    pub fn toPoint(*_, offset: usize) -> Point? {
        if (offset > _.value.len) {
            return null;
        }

        while (_.lastIndex() <= offset) {
            if (!_.grow()) {
                return null;
            }
        }

        // Binary search for the first line that ends after `offset`.
        let low: usize = 0;
        let high: usize = _.indices.items.len - 1;

        while (low < high) {
            const middle = (low + high) / 2;
            if (_.indices.items[middle] > offset) {
                high = middle;
            } else {
                low = middle + 1;
            }
        }

        const line_start: usize = if (low > 0) { _.indices.items[low - 1] } else { 0 };
        return Point {
            line: low + 1,
            column: (offset - line_start) + 1,
            offset: offset,
        };
    }

    /// Get the 0-based byte `offset` from a 1-based line/column `Point`.
    ///
    /// Returns `null` if `point.line == 0`, `point.column == 0`, or the
    /// line/column does not exist in the document.
    pub fn toOffset(*_, point: Point) -> usize? {
        if (point.line == 0 || point.column == 0) {
            return null;
        }

        while (_.indices.items.len < point.line && _.lastIndex() <= _.value.len) {
            if (!_.grow()) {
                return null;
            }
        }

        if (_.indices.items.len < point.line) {
            return null;
        }

        const line_start: usize = if (point.line > 1) { _.indices.items[point.line - 2] } else { 0 };
        const result_offset = line_start + point.column - 1;

        // The given `column` could not exist on this line.
        if (result_offset < _.indices.items[point.line - 1]) {
            return result_offset;
        }
        return null;
    }

    /// Convenience helper to convert `(line, column)` directly to a 0-based byte offset.
    pub fn toOffsetLineCol(*_, line: usize, column: usize) -> usize? {
        return _.toOffset(Point { line: line, column: column, offset: 0 });
    }
}

/// Create an index of the given document to translate between line/column and
/// offset-based positional info (mirrors upstream `export function location(file)`).
pub fn location(allocator: std.mem.Allocator, doc: []const u8) -> Location {
    return Location.init(allocator, doc);
}
