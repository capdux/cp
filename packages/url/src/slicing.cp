// Source: crates.io/url (https://github.com/servo/rust-url)
// Component-based URL slicing (`Position`, `RangeArg`, `count_digits`, and `Url` index helpers).
// 1:1 parity with `url-2.5.8/src/slicing.rs` and `lib.rs:2874-2900`.

import { Url } from "./parser.cp";

/// Counts how many base-10 digits are required to represent `n` (`0..=65535`).
///
/// Mirrors `count_digits` (`url-2.5.8/src/slicing.rs:42-50`).
pub fn count_digits(n: u16): usize {
    if (n <= 9) { return 1; }
    if (n <= 99) { return 2; }
    if (n <= 999) { return 3; }
    if (n <= 9999) { return 4; }
    return 5;
}

/// Indicates a position within a URL based on its components.
///
/// A range of positions can be used for slicing `Url`:
///
/// ```text
/// url =
///     scheme ":"
///     [ "//" [ username [ ":" password ]? "@" ]? host [ ":" port ]? ]?
///     path [ "?" query ]? [ "#" fragment ]?
/// ```
///
/// When a given component is not present, its "before" and "after" positions are
/// equal (so slicing `BeforeFoo..AfterFoo` yields `""`) and component ordering
/// is preserved.
///
/// `BeforeScheme` and `AfterFragment` are always the start and end of the entire URL.
///
/// Mirrors `url::Position` (`url-2.5.8/src/slicing.rs:104-122`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Position {
    /// Start of the URL serialization (index 0).
    BeforeScheme,
    /// End of scheme, immediately before `:`.
    AfterScheme,
    /// Start of username (after `://` or `:`).
    BeforeUsername,
    /// End of username.
    AfterUsername,
    /// Start of password (after `:` if present).
    BeforePassword,
    /// End of password (before `@` if present).
    AfterPassword,
    /// Start of host.
    BeforeHost,
    /// End of host.
    AfterHost,
    /// Start of port (after `:` if present).
    BeforePort,
    /// End of port.
    AfterPort,
    /// Start of path (including leading `/`).
    BeforePath,
    /// End of path (before `?` or `#`, or end of URL).
    AfterPath,
    /// Start of query (after `?` if present).
    BeforeQuery,
    /// End of query (before `#`, or end of URL).
    AfterQuery,
    /// Start of fragment (after `#` if present).
    BeforeFragment,
    /// End of the URL serialization.
    AfterFragment,
}

/// Resolves a `Position` within `url` to a byte offset in `url.serialization`.
///
/// Mirrors `Url::index(&self, position: Position) -> usize` (`url-2.5.8/src/slicing.rs:125-217`).
pub fn url_position_index(url: *const Url, position: Position): usize {
    return match (position) {
        Position.BeforeScheme => 0,
        Position.AfterScheme => url.*.scheme_end as usize,
        Position.BeforeUsername => {
            if (url.*.hasAuthorityFlag()) {
                return (url.*.scheme_end as usize) + 3; // "://".len()
            }
            return (url.*.scheme_end as usize) + 1; // ":".len()
        },
        Position.AfterUsername => url.*.username_end as usize,
        Position.BeforePassword => {
            if (url.*.hasAuthorityFlag() && url.*.byte_at(url.*.username_end) == 0x3A) {
                return (url.*.username_end as usize) + 1;
            }
            return url.*.username_end as usize;
        },
        Position.AfterPassword => {
            if (url.*.hasAuthorityFlag() && url.*.byte_at(url.*.username_end) == 0x3A) {
                return (url.*.host_start as usize) - 1; // before '@'
            }
            return url.*.host_start as usize;
        },
        Position.BeforeHost => url.*.host_start as usize,
        Position.AfterHost => url.*.host_end as usize,
        Position.BeforePort => {
            if (url.*.port != null) {
                return (url.*.host_end as usize) + 1;
            }
            return url.*.host_end as usize;
        },
        Position.AfterPort => {
            if (p := url.*.port) {
                return (url.*.host_end as usize) + 1 + count_digits(p);
            }
            return url.*.host_end as usize;
        },
        Position.BeforePath => url.*.path_start as usize,
        Position.AfterPath => {
            if (q := url.*.query_start) {
                return q as usize;
            }
            if (f := url.*.fragment_start) {
                return f as usize;
            }
            return url.*.serialization.len;
        },
        Position.BeforeQuery => {
            if (q := url.*.query_start) {
                return (q as usize) + 1;
            }
            if (f := url.*.fragment_start) {
                return f as usize;
            }
            return url.*.serialization.len;
        },
        Position.AfterQuery => {
            if (f := url.*.fragment_start) {
                return f as usize;
            }
            return url.*.serialization.len;
        },
        Position.BeforeFragment => {
            if (f := url.*.fragment_start) {
                return (f as usize) + 1;
            }
            return url.*.serialization.len;
        },
        Position.AfterFragment => url.*.serialization.len,
    };
}

/// Slices the full serialization of `url` (`&url[..]`, `Index<RangeFull>` parity).
pub fn url_slice_full(url: *const Url): []const u8 {
    return url.*.serialization.asStr();
}

/// Slices `url` from `start` to the end (`&url[start..]`, `Index<RangeFrom<Position>>` parity).
pub fn url_slice_from(url: *const Url, start: Position): []const u8 {
    const s = url_position_index(url, start);
    return url.*.serialization.sliceRange(s, url.*.serialization.len);
}

/// Slices `url` from the beginning up to `end` (`&url[..end]`, `Index<RangeTo<Position>>` parity).
pub fn url_slice_to(url: *const Url, end: Position): []const u8 {
    const e = url_position_index(url, end);
    return url.*.serialization.sliceRange(0, e);
}

/// Slices `url` between `start` and `end` (`&url[start..end]`, `Index<Range<Position>>` parity).
pub fn url_slice_range(url: *const Url, start: Position, end: Position): []const u8 {
    const s = url_position_index(url, start);
    const e = url_position_index(url, end);
    return url.*.serialization.sliceRange(s, e);
}

// ============================================================================
// RangeArg Trait & Range Types (`url-2.5.8/src/lib.rs:2874-2900`)
// ============================================================================

/// Trait for slicing a string by `u32` range bounds (`url::RangeArg` parity).
pub trait RangeArg {
    /// Slices `s` according to this range.
    pub fn slice_of(s: []const u8): []const u8;
}

/// Bounded half-open `u32` range `[start..end)` implementing `RangeArg`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct U32Range {
    pub start: u32,
    pub end: u32,

    pub static fn new(start: u32, end: u32): U32Range {
        return U32Range { start: start, end: end };
    }
}

impl RangeArg for U32Range {
    pub fn slice_of(s: []const u8): []const u8 {
        const a = _.start as usize;
        const b = _.end as usize;
        if (a >= b || a >= s.len) {
            return s[0..0];
        }
        const e = if (b <= s.len) { b } else { s.len };
        return s[a..e];
    }
}

/// Lower-bounded `u32` range `[start..)` implementing `RangeArg`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct U32RangeFrom {
    pub start: u32,

    pub static fn new(start: u32): U32RangeFrom {
        return U32RangeFrom { start: start };
    }
}

impl RangeArg for U32RangeFrom {
    pub fn slice_of(s: []const u8): []const u8 {
        const a = _.start as usize;
        if (a >= s.len) {
            return s[0..0];
        }
        return s[a..s.len];
    }
}

/// Upper-bounded `u32` range `[..end)` implementing `RangeArg`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct U32RangeTo {
    pub end: u32,

    pub static fn new(end: u32): U32RangeTo {
        return U32RangeTo { end: end };
    }
}

impl RangeArg for U32RangeTo {
    pub fn slice_of(s: []const u8): []const u8 {
        const b = _.end as usize;
        const e = if (b <= s.len) { b } else { s.len };
        return s[0..e];
    }
}
