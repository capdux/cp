// GraphemerIterator — lazy iterator yielding UTF-8 grapheme cluster slices
// Mirror of npm/graphemer@1.4.0 lib/GraphemerIterator.js

pub type NextBreakFn = fn ([]const u8, usize): usize;

pub struct GraphemerIterator {
    pub str: []const u8,
    pub index: usize,
    pub next_break_fn: NextBreakFn,

    pub static fn init(str: []const u8, next_break_fn: NextBreakFn): GraphemerIterator {
        return GraphemerIterator {
            str: str,
            index: 0,
            next_break_fn: next_break_fn,
        };
    }

    /// Returns the next grapheme cluster slice, or `null` when exhausted.
    pub fn next(*_): ([]const u8)? {
        if (_.index >= _.str.len) return null;
        const brk = _.next_break_fn(_.str, _.index);
        if (brk < _.str.len) {
            const value = _.str[_.index..brk];
            _.index = brk;
            return value;
        }
        const value = _.str[_.index..];
        _.index = _.str.len;
        return value;
    }
}
