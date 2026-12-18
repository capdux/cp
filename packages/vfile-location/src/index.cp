// Source: npm/vfile-location@5.0.4 (https://github.com/vfile/vfile-location, MIT) | Upstream LOC: 116 -> CP LOC: 116 (100.0%)
const std = @import("std");

pub struct Point {
    pub line: usize,
    pub column: usize,
    pub offset: usize = 0,
}

pub struct Location {
    allocator: std.mem.Allocator,
    pub value: []const u8,
    indices: std.ArrayListUnmanaged(usize),
    cr: usize,
    cr_init: bool,
    cr_eof: bool,
    lf: usize,
    lf_init: bool,
    lf_eof: bool,

    pub static fn init(allocator: std.mem.Allocator, doc: []const u8) -> Location {
        return Location {
            allocator: allocator,
            value: doc,
            indices: .empty,
            cr: 0,
            cr_init: false,
            cr_eof: false,
            lf: 0,
            lf_init: false,
            lf_eof: false,
        };
    }

    pub fn deinit(*_) {
        _.indices.deinit(_.allocator);
    }

    fn lastIndex() -> usize {
        return if (_.indices.items.len == 0) 0 else _.indices.items[_.indices.items.len - 1];
    }

    fn grow(*_) -> bool {
        const start_idx = _.lastIndex();

        if (!_.cr_eof && (!_.cr_init || _.cr < start_idx)) {
            _.cr_init = true;
            if (idx := std.mem.indexOfScalarPos(u8, _.value, start_idx, '\r')) {
                _.cr = idx;
            } else {
                _.cr_eof = true;
            }
        }

        if (!_.lf_eof && (!_.lf_init || _.lf < start_idx)) {
            _.lf_init = true;
            if (idx := std.mem.indexOfScalarPos(u8, _.value, start_idx, '\n')) {
                _.lf = idx;
            } else {
                _.lf_eof = true;
            }
        }

        let eol: usize = _.value.len;
        if (!_.cr_eof && !_.lf_eof) {
            eol = if (_.cr + 1 == _.lf) _.lf else if (_.cr < _.lf) _.cr else _.lf;
        } else if (!_.cr_eof) {
            eol = _.cr;
        } else if (!_.lf_eof) {
            eol = _.lf;
        }

        _.indices.append(_.allocator, eol + 1) catch return false;
        return true;
    }

    pub fn toPoint(*_, offset: usize) -> Point? {
        if (offset > _.value.len) return null;
        while (_.lastIndex() <= offset) {
            if (!_.grow()) return null;
        }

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

        const line_start: usize = if (low > 0) _.indices.items[low - 1] else 0;
        return Point { line: low + 1, column: (offset - line_start) + 1, offset: offset };
    }

    pub fn toOffset(*_, point: Point) -> usize? {
        if (point.line == 0 || point.column == 0) return null;
        while (_.indices.items.len < point.line && _.lastIndex() <= _.value.len) {
            if (!_.grow()) return null;
        }
        if (_.indices.items.len < point.line) return null;
        const line_start: usize = if (point.line > 1) _.indices.items[point.line - 2] else 0;
        const result_offset = line_start + point.column - 1;
        return if (result_offset < _.indices.items[point.line - 1]) result_offset else null;
    }

    pub fn toOffsetLineCol(*_, line: usize, column: usize) -> usize? {
        return _.toOffset(Point { line: line, column: column, offset: 0 });
    }
}

pub fn location(allocator: std.mem.Allocator, doc: []const u8) -> Location {
    return Location.init(allocator, doc);
}
