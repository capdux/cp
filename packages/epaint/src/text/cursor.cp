// packages/epaint/src/text/cursor.cp — Text cursors CCursor and LayoutCursor (epaint::text::cursor)
import { CharIndex } from "./index.cp";
import { countChars } from "./unicode.cp";

/// Character cursor pointing into a `Galley`.
pub struct CCursor {
    /// Character offset (NOT byte offset!).
    index: CharIndex = CharIndex.ZERO,

    /// If this cursor sits right at the border of a wrapped row break (NOT paragraph break),
    /// prefer the start of the next row when true.
    prefer_next_row: bool = false,

    pub static fn default(): CCursor {
        return CCursor{
            index: CharIndex.ZERO,
            prefer_next_row: false,
        };
    }

    /// Create a cursor at the given character offset.
    pub static fn new(index: usize): CCursor {
        return CCursor{
            index: CharIndex.new(index),
            prefer_next_row: false,
        };
    }

    /// Create a cursor from a `CharIndex`.
    pub static fn fromCharIndex(index: CharIndex): CCursor {
        return CCursor{
            index: index,
            prefer_next_row: false,
        };
    }

    /// Place a cursor after the last character of `text`.
    pub static fn endOfStr(text: []const u8): CCursor {
        return CCursor.new(countChars(text));
    }

    /// Two `CCursor`s are equal if they refer to the same character boundary.
    pub fn eq(other: CCursor): bool {
        return _.index.eq(other.index);
    }

    pub fn addUsize(rhs: usize): CCursor {
        return CCursor{
            index: _.index.saturatingAdd(rhs),
            prefer_next_row: _.prefer_next_row,
        };
    }

    pub fn addCharIndex(rhs: CharIndex): CCursor {
        return CCursor{
            index: _.index.add(rhs),
            prefer_next_row: _.prefer_next_row,
        };
    }

    pub fn subUsize(rhs: usize): CCursor {
        return CCursor{
            index: _.index.saturatingSub(rhs),
            prefer_next_row: _.prefer_next_row,
        };
    }

    pub fn subCharIndex(rhs: CharIndex): CCursor {
        return CCursor{
            index: _.index.sub(rhs),
            prefer_next_row: _.prefer_next_row,
        };
    }

    pub fn addAssign(*_, rhs: usize) {
        _.index = _.index.saturatingAdd(rhs);
    }

    pub fn subAssign(*_, rhs: usize) {
        _.index = _.index.saturatingSub(rhs);
    }
}

/// Row/column cursor in layout terms (text wrapping creates multiple rows).
pub struct LayoutCursor {
    /// 0-based row index.
    row: usize = 0,
    /// Character-based column offset (may exceed current row length during vertical motion).
    column: CharIndex = CharIndex.ZERO,

    pub static fn default(): LayoutCursor {
        return LayoutCursor{
            row: 0,
            column: CharIndex.ZERO,
        };
    }

    pub static fn new(row: usize, column: usize): LayoutCursor {
        return LayoutCursor{
            row: row,
            column: CharIndex.new(column),
        };
    }

    pub fn eq(other: LayoutCursor): bool {
        return _.row == other.row && _.column.eq(other.column);
    }
}
