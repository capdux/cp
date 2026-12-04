// Source: crates.io/selectors (https://github.com/servo/stylo)
// Small helpers to abstract over different containers and CSS serialization sinks.

import { writeStr } from "cap:fmt";

/// Feature flag for standard library / heap-backed sink utilities.
const FEATURE_STD: bool = true;

/// A trait to abstract over a `push` method that may be implemented for
/// different kinds of container types.
///
/// Used to abstract over fixed buffers, `Vec`, and presence-only sinks
/// whose `push` method only toggles a boolean flag when checking existence.
pub trait PushU32 {
    /// Push a `u32` value into self.
    fn push(*_, value: u32);
}

/// A trait to abstract over a `push` method for byte sinks.
pub trait PushByte {
    /// Push a byte value into self.
    fn push_byte(*_, value: u8);
}

/// A trait for formatting CSS selector components into a text sink.
///
/// Mirrors `cssparser::ToCss` for zero-allocation selector serialization.
pub trait ToCss {
    /// Serialize `self` in CSS syntax, writing to `dest`.
    fn to_css(dest: *CssWriter): bool;
}

/// A fixed-capacity byte buffer writer for CSS serialization (`ToCss`).
@[Clone, Debug]
pub struct CssWriter {
    /// Destination byte buffer.
    buf: []u8,
    /// Current write cursor in `buf`.
    pos: usize,
    /// True if any write exceeded `buf.len`.
    overflow: bool,

    /// Create a new `CssWriter` backed by `buf`.
    pub static fn new(buf: []u8): CssWriter {
        return CssWriter{ buf: buf, pos: 0, overflow: false };
    }

    /// Return the number of bytes written so far.
    pub fn len(): usize {
        return _.pos;
    }

    /// Return whether no bytes have been written.
    pub fn is_empty(): bool {
        return _.pos == 0;
    }

    /// Return whether a write overflowed the backing buffer.
    pub fn has_overflow(): bool {
        return _.overflow;
    }

    /// Return the written prefix as a string slice.
    pub fn as_str(): string {
        return _.buf[0.._.pos] as string;
    }

    /// Write a single ASCII byte to the buffer.
    pub fn write_byte(*_, b: u8): bool {
        if (_.overflow) return false;
        if (_.pos >= _.buf.len) {
            _.overflow = true;
            return false;
        }
        _.buf[_.pos] = b;
        _.pos += 1;
        return true;
    }

    /// Write a string slice to the buffer.
    pub fn write_str(*_, s: string): bool {
        if (_.overflow) return false;
        if (_.pos + s.len > _.buf.len) {
            _.overflow = true;
            return false;
        }
        _.pos = writeStr(s, _.buf, _.pos);
        return true;
    }

    /// Write a signed 32-bit decimal integer to the buffer.
    pub fn write_i32(*_, value: i32): bool {
        if (value == 0) {
            return _.write_byte('0');
        }
        let v: i64 = value as i64;
        if (v < 0) {
            if (!_.write_byte('-')) return false;
            v = -v;
        }
        let digits: [20]u8 = [0; 20];
        let count: usize = 0;
        while (v > 0) {
            digits[count] = ('0' as u8) + ((v % 10) as u8);
            v = v / 10;
            count += 1;
        }
        let i: usize = count;
        while (i > 0) {
            i -= 1;
            if (!_.write_byte(digits[i])) return false;
        }
        return true;
    }

    /// Write an unsigned 32-bit decimal integer to the buffer.
    pub fn write_u32(*_, value: u32): bool {
        if (value == 0) {
            return _.write_byte('0');
        }
        let v: u32 = value;
        let digits: [16]u8 = [0; 16];
        let count: usize = 0;
        while (v > 0) {
            digits[count] = ('0' as u8) + ((v % 10) as u8);
            v = v / 10;
            count += 1;
        }
        let i: usize = count;
        while (i > 0) {
            i -= 1;
            if (!_.write_byte(digits[i])) return false;
        }
        return true;
    }

    /// Write a CSS identifier with minimal escaping for special characters.
    pub fn write_ident(*_, ident: string): bool {
        let i: usize = 0;
        while (i < ident.len) {
            const c = ident[i];
            if (c == 0) {
                if (!_.write_str("\u{FFFD}")) return false;
            } else if (c == '\\' || c == '"' || c == '\'') {
                if (!_.write_byte('\\')) return false;
                if (!_.write_byte(c)) return false;
            } else {
                if (!_.write_byte(c)) return false;
            }
            i += 1;
        }
        return true;
    }

    /// Write a double-quoted CSS string with escaping.
    pub fn write_css_string(*_, s: string): bool {
        if (!_.write_byte('"')) return false;
        let i: usize = 0;
        while (i < s.len) {
            const c = s[i];
            if (c == '"' || c == '\\') {
                if (!_.write_byte('\\')) return false;
                if (!_.write_byte(c)) return false;
            } else if (c == '\n') {
                if (!_.write_str("\\a ")) return false;
            } else {
                if (!_.write_byte(c)) return false;
            }
            i += 1;
        }
        return _.write_byte('"');
    }
}

/// A slice-backed `u32` sink that implements `PushU32` without heap allocation.
@[Debug]
pub struct SliceSink {
    /// Backing mutable slice.
    buf: []u32,
    /// Number of items pushed so far.
    len: usize,
    /// True if any push exceeded `buf.len`.
    overflow: bool,

    /// Create a new `SliceSink` over `buf`.
    pub static fn new(buf: []u32): SliceSink {
        return SliceSink{ buf: buf, len: 0, overflow: false };
    }

    /// Return the slice of pushed items.
    pub fn as_slice(): []const u32 {
        return _.buf[0.._.len];
    }

    /// Return whether the sink has no items.
    pub fn is_empty(): bool {
        return _.len == 0;
    }

    /// Reset the sink to empty.
    pub fn clear(*_) {
        _.len = 0;
        _.overflow = false;
    }
}

impl PushU32 for SliceSink {
    fn push(*_, value: u32) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = value;
            _.len += 1;
        } else {
            _.overflow = true;
        }
    }
}

/// A minimal sink that only records whether at least one item was pushed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PresenceSink {
    /// True once `push` has been called at least once.
    seen: bool,
    /// Count of pushed items.
    count: usize,

    /// Create a new empty `PresenceSink`.
    pub static fn new(): PresenceSink {
        return PresenceSink{ seen: false, count: 0 };
    }

    /// Return whether any item was pushed.
    pub fn has_seen(): bool {
        return _.seen;
    }

    /// Reset the presence sink.
    pub fn reset(*_) {
        _.seen = false;
        _.count = 0;
    }
}

@cfg(FEATURE_STD)
impl PushU32 for PresenceSink {
    fn push(*_, _value: u32) {
        _.seen = true;
        _.count += 1;
    }
}

@cfg(FEATURE_STD)
impl PushByte for CssWriter {
    fn push_byte(*_, value: u8) {
        * = _.write_byte(value);
    }
}
