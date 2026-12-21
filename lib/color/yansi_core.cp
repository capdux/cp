// Source: crates.io/yansi v1.0.1 (https://github.com/SergioBenitez/yansi)
// 1:1 CP port of Rust `yansi` v1.0.1 core primitives:
// `color.rs`, `attr_quirk.rs`, `set.rs`, `bitops.rs`, `condition.rs`, `global.rs`, `windows.rs`.

const std = @import("std");
const builtin = @import("builtin");

/// # Overview
///
/// Core terminal color, attribute, quirk, bitset, condition, global state, and
/// Windows console VT support primitives ported 1:1 from Rust `yansi` v1.0.1.
///
/// ## Feature Flags (`@cfg(FEATURE_*)` Parity with `yansi` v1.0.1)
///
/// - `FEATURE_STD`: enables OS thread yield and environment / TTY probes (`#[cfg(feature = "std")]`).
/// - `FEATURE_ALLOC`: enables heap-allocated prefix/suffix and wrapping helpers (`#[cfg(feature = "alloc")]`).
/// - `FEATURE_DETECT_TTY`: enables built-in TTY detectors (`STDOUT_IS_TTY`, `STDERR_IS_TTY`, `STDIN_IS_TTY`, `STDOUTERR_ARE_TTY`).
/// - `FEATURE_DETECT_ENV`: enables environment variable detectors (`CLICOLOR`, `YES_COLOR`, `envSetOr`).
/// - `FEATURE_DETECT_COMBO`: enables combined TTY + environment detector (`TTY_AND_COLOR`).
/// - `FEATURE_HYPERLINK`: enables OSC-8 terminal hyperlinking (`HyperlinkExt`, `PaintedLink`).
///
/// ## Migrated Rust `macro_rules!` in this module
///
/// - `set_enum!` (`yansi-1.0.1/src/macros.rs:1`) -> `Attribute` & `Quirk` `SetMember` impls + `AttrSet` / `QuirkSet`.
/// - `conditions!` (`yansi-1.0.1/src/condition.rs:256`) -> expanded cached & live `Condition` constants and functions.

// ============================================================================
// Local Compile-Time Feature Gates
// ============================================================================

/// Mirrors Cargo's `std` feature (`#[cfg(feature = "std")]`).
const FEATURE_STD: bool = true;

/// Mirrors Cargo's `alloc` feature (`#[cfg(feature = "alloc")]`).
const FEATURE_ALLOC: bool = true;

/// Mirrors Cargo's `detect-tty` feature (`#[cfg(feature = "detect-tty")]`).
const FEATURE_DETECT_TTY: bool = true;

/// Mirrors Cargo's `detect-env` feature (`#[cfg(feature = "detect-env")]`).
const FEATURE_DETECT_ENV: bool = true;

/// Mirrors `#[cfg(all(feature = "detect-env", feature = "detect-tty"))]`.
const FEATURE_DETECT_COMBO: bool = FEATURE_DETECT_TTY && FEATURE_DETECT_ENV;

// ============================================================================
// Error & Formatting Helpers
// ============================================================================

/// Error returned when formatting an ANSI sequence into a buffer fails.
pub error YansiError {
    OutOfMemory,
    BufferTooSmall,
}

pub fn yansiAppendByte(alloc: std.mem.Allocator, out: anytype, b: u8): void ! YansiError {
    if (comptime @hasDecl(@TypeOf(out.*), "appendByte")) {
        out.appendByte(b) catch return YansiError.OutOfMemory;
    } else {
        out.append(alloc, b) catch return YansiError.OutOfMemory;
    }
}

pub fn yansiAppendSlice(alloc: std.mem.Allocator, out: anytype, s: []const u8): void ! YansiError {
    if (comptime @hasDecl(@TypeOf(out.*), "appendByte")) {
        out.appendSlice(s) catch return YansiError.OutOfMemory;
    } else {
        out.appendSlice(alloc, s) catch return YansiError.OutOfMemory;
    }
}

/// Appends a decimal `u8` (`0..=255`) into a byte list.
pub fn appendDecimalU8(alloc: std.mem.Allocator, out: anytype, value: u8): void ! YansiError {
    let tmp: [3]u8 = undefined;
    let len: usize = 0;
    if (value >= 100) {
        tmp[0] = '0' + (value / 100);
        tmp[1] = '0' + ((value / 10) % 10);
        tmp[2] = '0' + (value % 10);
        len = 3;
    } else if (value >= 10) {
        tmp[0] = '0' + (value / 10);
        tmp[1] = '0' + (value % 10);
        len = 2;
    } else {
        tmp[0] = '0' + value;
        len = 1;
    }
    try yansiAppendSlice(alloc, out, tmp[0..len]);
}

// ============================================================================
// SetMember Trait (1:1 port of yansi/src/set.rs)
// ============================================================================

/// Trait implemented by compact enum members stored in a 16-bit bitmask set.
///
/// Mirrors `yansi::set::SetMember`.
pub trait SetMember {
    /// Returns the single-bit mask (`1 << discriminant`) for `self`.
    fn bitMask(): u16;
    /// Returns the maximum valid bit index for this enum type.
    fn maxValue(): u8;
}

// ============================================================================
// Color (1:1 port of yansi/src/color.rs)
// ============================================================================

/// Distinguishes foreground (`30..39` / `90..97`) vs background (`40..49` / `100..107`) SGR emission.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub enum ColorVariant {
    Fg,
    Bg,
}

/// 24-bit RGB payload for `Color.Rgb`.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub struct RgbTriple {
    /// Red channel (`0..=255`).
    pub r: u8,
    /// Green channel (`0..=255`).
    pub g: u8,
    /// Blue channel (`0..=255`).
    pub b: u8,
}

/// Enum representing a terminal color.
///
/// Mirrors `yansi::Color` (`Primary`, `Fixed(u8)`, `Rgb(u8, u8, u8)`,
/// standard 8 ANSI colors `Black..White`, and 8 bright variants `BrightBlack..BrightWhite`).
///
/// **Note:** The actual color rendered depends on the terminal and its configuration.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub enum Color {
    /// Terminal primary color #9 (foreground code `39`, background code `49`).
    Primary,
    /// A color from `0` to `255`, for use in 256-color terminals (`38;5;n` / `48;5;n`).
    Fixed: u8,
    /// A 24-bit RGB "true color", as specified by ISO-8613-3 (`38;2;r;g;b` / `48;2;r;g;b`).
    Rgb: RgbTriple,
    /// Black #0 (foreground code `30`, background code `40`).
    Black,
    /// Red #1 (foreground code `31`, background code `41`).
    Red,
    /// Green #2 (foreground code `32`, background code `42`).
    Green,
    /// Yellow #3 (foreground code `33`, background code `43`).
    Yellow,
    /// Blue #4 (foreground code `34`, background code `44`).
    Blue,
    /// Magenta #5 (foreground code `35`, background code `45`).
    Magenta,
    /// Cyan #6 (foreground code `36`, background code `46`).
    Cyan,
    /// White #7 (foreground code `37`, background code `47`).
    White,
    /// Bright Black #0 (foreground code `90`, background code `100`).
    BrightBlack,
    /// Bright Red #1 (foreground code `91`, background code `101`).
    BrightRed,
    /// Bright Green #2 (foreground code `92`, background code `102`).
    BrightGreen,
    /// Bright Yellow #3 (foreground code `93`, background code `103`).
    BrightYellow,
    /// Bright Blue #4 (foreground code `94`, background code `104`).
    BrightBlue,
    /// Bright Magenta #5 (foreground code `95`, background code `105`).
    BrightMagenta,
    /// Bright Cyan #6 (foreground code `96`, background code `106`).
    BrightCyan,
    /// Bright White #7 (foreground code `97`, background code `107`).
    BrightWhite,

    /// Returns the default terminal color (`Color.Primary`).
    pub static fn default(): Color {
        return Color.Primary;
    }

    /// Constructs a 24-bit RGB `Color.Rgb` variant.
    pub static fn rgb(r: u8, g: u8, b: u8): Color {
        return Color{ .Rgb = RgbTriple{ .r = r, .g = g, .b = b } };
    }

    /// Constructs an 8-bit xterm-256 `Color.Fixed` variant.
    pub static fn fixed(idx: u8): Color {
        return Color{ .Fixed = idx };
    }

    /// Returns the foreground SGR base code for `self`.
    pub fn fgBase(): u8 {
        return match (_) {
            .Black => 30,
            .Red => 31,
            .Green => 32,
            .Yellow => 33,
            .Blue => 34,
            .Magenta => 35,
            .Cyan => 36,
            .White => 37,
            .Fixed => 38,
            .Rgb => 38,
            .Primary => 39,
            .BrightBlack => 90,
            .BrightRed => 91,
            .BrightGreen => 92,
            .BrightYellow => 93,
            .BrightBlue => 94,
            .BrightMagenta => 95,
            .BrightCyan => 96,
            .BrightWhite => 97,
        };
    }

    /// Converts standard 8 ANSI colors to their bright counterparts; leaves all other variants unchanged.
    pub fn toBright(): Color {
        return match (_) {
            .Black => Color.BrightBlack,
            .Red => Color.BrightRed,
            .Green => Color.BrightGreen,
            .Yellow => Color.BrightYellow,
            .Blue => Color.BrightBlue,
            .Magenta => Color.BrightMagenta,
            .Cyan => Color.BrightCyan,
            .White => Color.BrightWhite,
            else => _,
        };
    }

    /// Formats the SGR parameter fragment for `self` into `out` according to `variant` (`Fg` or `Bg`).
    pub fn fmtInto(alloc: std.mem.Allocator, out: anytype, variant: ColorVariant): void ! YansiError {
        const base: u8 = match (variant) {
            .Fg => _.fgBase(),
            .Bg => _.fgBase() + 10,
        };
        match (_) {
            .Fixed => |num| {
                try appendDecimalU8(alloc, out, base);
                try yansiAppendSlice(alloc, out, ";5;");
                try appendDecimalU8(alloc, out, num);
            },
            .Rgb => |rgb_val| {
                try appendDecimalU8(alloc, out, base);
                try yansiAppendSlice(alloc, out, ";2;");
                try appendDecimalU8(alloc, out, rgb_val.r);
                try yansiAppendByte(alloc, out, ';');
                try appendDecimalU8(alloc, out, rgb_val.g);
                try yansiAppendByte(alloc, out, ';');
                try appendDecimalU8(alloc, out, rgb_val.b);
            },
            else => {
                try appendDecimalU8(alloc, out, base);
            },
        }
    }

    /// Returns a numeric discriminant rank matching Rust `Color` enum declaration order for `Ord`.
    pub fn ordRank(): u8 {
        return match (_) {
            .Primary => 0,
            .Fixed => 1,
            .Rgb => 2,
            .Black => 3,
            .Red => 4,
            .Green => 5,
            .Yellow => 6,
            .Blue => 7,
            .Magenta => 8,
            .Cyan => 9,
            .White => 10,
            .BrightBlack => 11,
            .BrightRed => 12,
            .BrightGreen => 13,
            .BrightYellow => 14,
            .BrightBlue => 15,
            .BrightMagenta => 16,
            .BrightCyan => 17,
            .BrightWhite => 18,
        };
    }

    /// Structural equality check for `Color`.
    pub fn eql(other: Color): bool {
        if (_.ordRank() != other.ordRank()) return false;
        return match (_) {
            .Fixed => |a| match (other) {
                .Fixed => |b| a == b,
                else => false,
            },
            .Rgb => |a| match (other) {
                .Rgb => |b| a.r == b.r && a.g == b.g && a.b == b.b,
                else => false,
            },
            else => true,
        };
    }

    /// Lexicographic ordering comparison (`< 0`, `0`, `> 0`) matching Rust `Ord for Color`.
    pub fn cmp(other: Color): i8 {
        const ra = _.ordRank();
        const rb = other.ordRank();
        if (ra < rb) return -1;
        if (ra > rb) return 1;
        return match (_) {
            .Fixed => |a| match (other) {
                .Fixed => |b| if (a < b) -1 else if (a > b) 1 else 0,
                else => 0,
            },
            .Rgb => |a| match (other) {
                .Rgb => |b| {
                    if (a.r != b.r) return if (a.r < b.r) -1 else 1;
                    if (a.g != b.g) return if (a.g < b.g) -1 else 1;
                    if (a.b != b.b) return if (a.b < b.b) -1 else 1;
                    return 0;
                },
                else => 0,
            },
            else => 0,
        };
    }

    /// Computes a deterministic 64-bit FNV-1a hash of `Color`.
    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        h = (h ^ @as(u64, _.ordRank())) *% 1099511628211;
        match (_) {
            .Fixed => |n| {
                h = (h ^ @as(u64, n)) *% 1099511628211;
            },
            .Rgb => |c| {
                h = (h ^ @as(u64, c.r)) *% 1099511628211;
                h = (h ^ @as(u64, c.g)) *% 1099511628211;
                h = (h ^ @as(u64, c.b)) *% 1099511628211;
            },
            else => {},
        }
        return h;
    }
}

// ============================================================================
// Attribute & Quirk (1:1 port of yansi/src/attr_quirk.rs + set_enum! macro)
// ============================================================================

/// Enum representing ANSI SGR text attributes (`1..=9`), largely for text formatting.
///
/// Attributes are idempotent: applying an attribute more than once has no
/// additional effect beyond applying it once.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub enum Attribute {
    /// Makes text bold (SGR code `1`).
    Bold,
    /// Makes text dim / faint (SGR code `2`).
    Dim,
    /// Displays text in italics (SGR code `3`).
    Italic,
    /// Underlines text (SGR code `4`).
    Underline,
    /// Slow blink (SGR code `5`).
    Blink,
    /// Rapid blink (SGR code `6`).
    RapidBlink,
    /// Inverts (flips) foreground and background colors (SGR code `7`).
    Invert,
    /// Conceals / hides text (SGR code `8`).
    Conceal,
    /// Displays text with a strikethrough (SGR code `9`).
    Strike,

    /// Maximum bit index for `Attribute` (`set_enum!` parity).
    pub const MAX_VALUE: u8 = 8;

    /// Returns the single-bit mask (`1 << discriminant`) for `self`.
    pub fn bitMask(): u16 {
        const idx: u4 = @intCast(@intFromEnum(_));
        return (@as(u16, 1)) << idx;
    }

    /// Decodes a single-bit mask back into an `Attribute`, if valid.
    pub static fn fromBitMask(value: u16): Attribute? {
        if (value == Attribute.Bold.bitMask()) return Attribute.Bold;
        if (value == Attribute.Dim.bitMask()) return Attribute.Dim;
        if (value == Attribute.Italic.bitMask()) return Attribute.Italic;
        if (value == Attribute.Underline.bitMask()) return Attribute.Underline;
        if (value == Attribute.Blink.bitMask()) return Attribute.Blink;
        if (value == Attribute.RapidBlink.bitMask()) return Attribute.RapidBlink;
        if (value == Attribute.Invert.bitMask()) return Attribute.Invert;
        if (value == Attribute.Conceal.bitMask()) return Attribute.Conceal;
        if (value == Attribute.Strike.bitMask()) return Attribute.Strike;
        return null;
    }

    /// Returns the ANSI SGR parameter code (`1..=9`) for this attribute.
    pub fn code(): u8 {
        return match (_) {
            .Bold => 1,
            .Dim => 2,
            .Italic => 3,
            .Underline => 4,
            .Blink => 5,
            .RapidBlink => 6,
            .Invert => 7,
            .Conceal => 8,
            .Strike => 9,
        };
    }

    /// Appends the ANSI SGR code for this attribute into `out`.
    pub fn fmtInto(alloc: std.mem.Allocator, out: anytype): void ! YansiError {
        try appendDecimalU8(alloc, out, _.code());
    }
}

impl SetMember for Attribute {
    fn bitMask(): u16 {
        return _.bitMask();
    }

    fn maxValue(): u8 {
        return Attribute.MAX_VALUE;
    }
}

/// Enum representing a `yansi` quirk controlling reset, wrapping, masking, and brightening behavior.
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub enum Quirk {
    /// Mask: omit the value completely when painting is disabled.
    Mask,
    /// Wrap: replace internal `\x1B[0m` resets with the outer style's prefix.
    Wrap,
    /// Linger: do not emit a trailing `\x1B[0m` reset after the value.
    Linger,
    /// Deprecated alias for `Quirk.Resetting`.
    Clear,
    /// Always emit a trailing `\x1B[0m` reset, even if no styling was applied; overrides `Linger`.
    Resetting,
    /// Brighten the foreground color if it is one of the 8 standard colors.
    Bright,
    /// Brighten the background color if it is one of the 8 standard colors.
    OnBright,

    /// Maximum bit index for `Quirk` (`set_enum!` parity).
    pub const MAX_VALUE: u8 = 6;

    /// Returns the single-bit mask (`1 << discriminant`) for `self`.
    pub fn bitMask(): u16 {
        const idx: u4 = @intCast(@intFromEnum(_));
        return (@as(u16, 1)) << idx;
    }

    /// Decodes a single-bit mask back into a `Quirk`, if valid.
    pub static fn fromBitMask(value: u16): Quirk? {
        if (value == Quirk.Mask.bitMask()) return Quirk.Mask;
        if (value == Quirk.Wrap.bitMask()) return Quirk.Wrap;
        if (value == Quirk.Linger.bitMask()) return Quirk.Linger;
        if (value == Quirk.Clear.bitMask()) return Quirk.Clear;
        if (value == Quirk.Resetting.bitMask()) return Quirk.Resetting;
        if (value == Quirk.Bright.bitMask()) return Quirk.Bright;
        if (value == Quirk.OnBright.bitMask()) return Quirk.OnBright;
        return null;
    }
}

impl SetMember for Quirk {
    fn bitMask(): u16 {
        return _.bitMask();
    }

    fn maxValue(): u8 {
        return Quirk.MAX_VALUE;
    }
}

// ============================================================================
// Bitmask Sets & Iterators (1:1 port of yansi/src/set.rs + bitops.rs)
// ============================================================================

/// Iterator yielding each `Attribute` present in an `AttrSet` in canonical SGR order.
@[derive(Debug, Copy, Clone)]
pub struct AttrSetIter {
    index: u8,
    bits: u16,

    /// Returns the next `Attribute` in the set, or `null` when exhausted.
    pub fn next(*_): Attribute? {
        while (_.index <= Attribute.MAX_VALUE) {
            const shift: u4 = @intCast(_.index);
            const mask: u16 = (@as(u16, 1)) << shift;
            _.index += 1;
            if ((_.bits & mask) == mask) {
                if (attr := Attribute.fromBitMask(mask)) {
                    return attr;
                }
            }
        }
        return null;
    }
}

/// Compact 16-bit bitset of `Attribute` values (`yansi::set::Set<Attribute>`).
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub struct AttrSet {
    /// Underlying bitmask storage.
    pub bits: u16,

    /// Empty attribute set.
    pub const EMPTY: AttrSet = AttrSet{ .bits = 0 };

    /// Returns an empty `AttrSet`.
    pub static fn default(): AttrSet {
        return AttrSet.EMPTY;
    }

    /// Creates a singleton `AttrSet` containing `attr`.
    pub static fn from(attr: Attribute): AttrSet {
        return AttrSet{ .bits = attr.bitMask() };
    }

    /// Returns `true` if `attr` is present in the set.
    pub fn contains(attr: Attribute): bool {
        const m = attr.bitMask();
        return (_.bits & m) == m;
    }

    /// Returns a new `AttrSet` with `attr` inserted.
    pub fn insert(attr: Attribute): AttrSet {
        return AttrSet{ .bits = _.bits | attr.bitMask() };
    }

    /// Returns a new `AttrSet` with `attr` removed.
    pub fn remove(attr: Attribute): AttrSet {
        return AttrSet{ .bits = _.bits & ~attr.bitMask() };
    }

    /// Returns the union of two `AttrSet` values (`BitOr` parity).
    pub fn bitOr(other: AttrSet): AttrSet {
        return AttrSet{ .bits = _.bits | other.bits };
    }

    /// Inserts `attr` into `self` in place (`BitOrAssign` parity).
    pub fn bitOrAssign(*_, attr: Attribute) {
        _.bits |= attr.bitMask();
    }

    /// Returns `true` when no attributes are set.
    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Returns the number of attributes enabled in this set.
    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    /// Returns an iterator over all enabled attributes in ascending order.
    pub fn iter(): AttrSetIter {
        return AttrSetIter{ .index = 0, .bits = _.bits };
    }

    /// Equality comparison matching Rust `PartialEq for Set<T>`.
    pub fn eql(other: AttrSet): bool {
        return _.bits == other.bits;
    }

    /// Ordering comparison matching Rust `Ord for Set<T>`.
    pub fn cmp(other: AttrSet): i8 {
        if (_.bits < other.bits) return -1;
        if (_.bits > other.bits) return 1;
        return 0;
    }
}

/// Iterator yielding each `Quirk` present in a `QuirkSet` in canonical order.
@[derive(Debug, Copy, Clone)]
pub struct QuirkSetIter {
    index: u8,
    bits: u16,

    /// Returns the next `Quirk` in the set, or `null` when exhausted.
    pub fn next(*_): Quirk? {
        while (_.index <= Quirk.MAX_VALUE) {
            const shift: u4 = @intCast(_.index);
            const mask: u16 = (@as(u16, 1)) << shift;
            _.index += 1;
            if ((_.bits & mask) == mask) {
                if (q := Quirk.fromBitMask(mask)) {
                    return q;
                }
            }
        }
        return null;
    }
}

/// Compact 16-bit bitset of `Quirk` values (`yansi::set::Set<Quirk>`).
@[derive(Debug, PartialEq, Eq, Copy, Clone)]
pub struct QuirkSet {
    /// Underlying bitmask storage.
    pub bits: u16,

    /// Empty quirk set.
    pub const EMPTY: QuirkSet = QuirkSet{ .bits = 0 };

    /// Returns an empty `QuirkSet`.
    pub static fn default(): QuirkSet {
        return QuirkSet.EMPTY;
    }

    /// Creates a singleton `QuirkSet` containing `quirk`.
    pub static fn from(quirk: Quirk): QuirkSet {
        return QuirkSet{ .bits = quirk.bitMask() };
    }

    /// Returns `true` if `quirk` is present in the set.
    pub fn contains(quirk: Quirk): bool {
        const m = quirk.bitMask();
        return (_.bits & m) == m;
    }

    /// Returns a new `QuirkSet` with `quirk` inserted.
    pub fn insert(quirk: Quirk): QuirkSet {
        return QuirkSet{ .bits = _.bits | quirk.bitMask() };
    }

    /// Returns a new `QuirkSet` with `quirk` removed.
    pub fn remove(quirk: Quirk): QuirkSet {
        return QuirkSet{ .bits = _.bits & ~quirk.bitMask() };
    }

    /// Returns the union of two `QuirkSet` values (`BitOr` parity).
    pub fn bitOr(other: QuirkSet): QuirkSet {
        return QuirkSet{ .bits = _.bits | other.bits };
    }

    /// Inserts `quirk` into `self` in place (`BitOrAssign` parity).
    pub fn bitOrAssign(*_, quirk: Quirk) {
        _.bits |= quirk.bitMask();
    }

    /// Returns `true` when no quirks are set.
    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Returns the number of quirks enabled in this set.
    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    /// Returns an iterator over all enabled quirks in ascending order.
    pub fn iter(): QuirkSetIter {
        return QuirkSetIter{ .index = 0, .bits = _.bits };
    }

    /// Equality comparison matching Rust `PartialEq for Set<T>`.
    pub fn eql(other: QuirkSet): bool {
        return _.bits == other.bits;
    }

    /// Ordering comparison matching Rust `Ord for Set<T>`.
    pub fn cmp(other: QuirkSet): i8 {
        if (_.bits < other.bits) return -1;
        if (_.bits > other.bits) return 1;
        return 0;
    }
}

// ============================================================================
// CachedBool & Windows Console Support (1:1 port of condition.rs & windows.rs)
// ============================================================================

/// Lock-free atomic lazily-cached boolean (`yansi::condition::CachedBool`).
///
/// State transitions: `UNINIT (2)` -> `INITING (3)` -> `FALSE (0)` | `TRUE (1)`.
pub struct CachedBool {
    state: std.atomic.Value(u8),

    const FALSE_VAL: u8 = 0;
    const TRUE_VAL: u8 = 1;
    const UNINIT: u8 = 2;
    const INITING: u8 = 3;

    /// Creates a new uninitialized `CachedBool`.
    pub static fn new(): CachedBool {
        return CachedBool{ .state = std.atomic.Value(u8).init(CachedBool.UNINIT) };
    }

    /// Returns the cached boolean value, initializing it with `f()` on first access.
    pub fn getOrInit(*_, f: *const fn(): bool): bool {
        if (_.state.cmpxchgStrong(CachedBool.UNINIT, CachedBool.INITING, .acq_rel, .monotonic) == null) {
            const val = f();
            _.state.store(if (val) CachedBool.TRUE_VAL else CachedBool.FALSE_VAL, .release);
            return val;
        }
        let current = _.state.load(.acquire);
        while (current == CachedBool.INITING) {
            if (FEATURE_STD) {
                std.Thread.yield() catch {};
            }
            current = _.state.load(.acquire);
        }
        return current == CachedBool.TRUE_VAL;
    }

    /// Resets the cached boolean back to `UNINIT` (useful for testing).
    pub fn reset(*_) {
        _.state.store(CachedBool.UNINIT, .release);
    }
}

/// Attempts to enable Windows virtual terminal processing (`ENABLE_VIRTUAL_TERMINAL_PROCESSING`).
/// Outside Windows, unconditionally returns `true`.
pub fn windowsEnable(): bool {
    if (builtin.os.tag == .windows) {
        // On Windows consoles, modern Windows 10+ / Windows Terminal supports VT sequences.
        const ENABLE_VIRTUAL_TERMINAL_PROCESSING: u32 = 0x0004;
        const handle = std.os.windows.GetStdHandle(std.os.windows.STD_OUTPUT_HANDLE) catch return false;
        let mode: u32 = 0;
        if (std.os.windows.kernel32.GetConsoleMode(handle, &mode) == 0) {
            return false;
        }
        mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        return std.os.windows.kernel32.SetConsoleMode(handle, mode) != 0;
    }
    return true;
}

let WINDOWS_ENABLED_CACHE: CachedBool = CachedBool.new();

/// Attempts to enable Windows ANSI VT processing at most once and caches the result.
pub fn windowsCacheEnable(): bool {
    return WINDOWS_ENABLED_CACHE.getOrInit(windowsEnable);
}

// ============================================================================
// Environment & TTY Helpers (1:1 port of yansi/src/condition.rs)
// ============================================================================

/// Returns `true` if the environment variable `name` is set and not equal to `"0"`,
/// or `default_val` if the variable is unset.
///
/// Mirrors `yansi::condition::env_set_or`.
@cfg(FEATURE_DETECT_ENV)
pub fn envSetOr(name: [:0]const u8, default_val: bool): bool {
    if (raw := std.c.getenv(name.ptr)) {
        const slice = std.mem.span(raw);
        return !std.mem.eql(u8, slice, "0");
    }
    return default_val;
}

/// Checks whether a file descriptor refers to an interactive TTY (`isatty`).
@cfg(FEATURE_DETECT_TTY)
fn fdIsTty(fd: std.posix.fd_t): bool {
    return std.posix.isatty(fd);
}

// CachedBool slots for built-in conditions (migrated from `conditions!` macro)
let CACHE_STDOUT_TTY: CachedBool = CachedBool.new();
let CACHE_STDERR_TTY: CachedBool = CachedBool.new();
let CACHE_STDIN_TTY: CachedBool = CachedBool.new();
let CACHE_STDOUTERR_TTY: CachedBool = CachedBool.new();
let CACHE_CLICOLOR: CachedBool = CachedBool.new();
let CACHE_NO_COLOR: CachedBool = CachedBool.new();
let CACHE_TTY_AND_COLOR: CachedBool = CachedBool.new();

// ============================================================================
// Condition & AtomicCondition (1:1 port of yansi/src/condition.rs)
// ============================================================================

/// A function that decides whether ANSI styling should be applied.
///
/// A `Condition` can be specified globally via `whenever()` or locally on a
/// `Style` via `Style.whenever()`. Both must evaluate to `true` for ANSI
/// escape sequences to be emitted.
@[derive(Debug, Copy, Clone)]
pub struct Condition {
    /// The predicate function evaluated whenever styling is checked.
    pub predicate: *const fn(): bool,

    /// A condition that evaluates to `true` if the OS supports ANSI coloring.
    pub const DEFAULT: Condition = Condition{ .predicate = Condition.osSupport };

    /// A condition that always evaluates to `true`.
    pub const ALWAYS: Condition = Condition{ .predicate = Condition.always };

    /// A condition that always evaluates to `false`.
    pub const NEVER: Condition = Condition{ .predicate = Condition.never };

    /// Creates a dynamically checked `Condition` from a function pointer `f`.
    pub static fn from(f: *const fn(): bool): Condition {
        return Condition{ .predicate = f };
    }

    /// Creates a `Condition` that is `ALWAYS` when `value` is `true` and `NEVER` otherwise.
    pub static fn cached(value: bool): Condition {
        return if (value) Condition.ALWAYS else Condition.NEVER;
    }

    /// Returns `Condition.DEFAULT`.
    pub static fn default(): Condition {
        return Condition.DEFAULT;
    }

    /// Evaluates the condition predicate.
    pub fn check(): bool {
        return _.predicate();
    }

    /// Pointer equality comparison between two `Condition` values.
    pub fn eql(other: Condition): bool {
        return unsafe { @intFromPtr(_.predicate) == @intFromPtr(other.predicate) };
    }

    /// Backing function for `Condition.ALWAYS`. Always returns `true`.
    pub static fn always(): bool {
        return true;
    }

    /// Backing function for `Condition.NEVER`. Always returns `false`.
    pub static fn never(): bool {
        return false;
    }

    /// Backing function for `Condition.DEFAULT`. Checks OS VT support (cached on Windows).
    pub static fn osSupport(): bool {
        return windowsCacheEnable();
    }

    // --- Migrated `conditions!` macro: feature = "detect-tty" ---

    /// Cached condition: `stdout` is a TTY.
    pub const STDOUT_IS_TTY: Condition = Condition{ .predicate = Condition.stdoutIsTty };
    /// Live condition: `stdout` is a TTY (checked on every call).
    pub const STDOUT_IS_TTY_LIVE: Condition = Condition{ .predicate = Condition.stdoutIsTtyLive };

    /// Cached condition: `stderr` is a TTY.
    pub const STDERR_IS_TTY: Condition = Condition{ .predicate = Condition.stderrIsTty };
    /// Live condition: `stderr` is a TTY (checked on every call).
    pub const STDERR_IS_TTY_LIVE: Condition = Condition{ .predicate = Condition.stderrIsTtyLive };

    /// Cached condition: `stdin` is a TTY.
    pub const STDIN_IS_TTY: Condition = Condition{ .predicate = Condition.stdinIsTty };
    /// Live condition: `stdin` is a TTY (checked on every call).
    pub const STDIN_IS_TTY_LIVE: Condition = Condition{ .predicate = Condition.stdinIsTtyLive };

    /// Cached condition: both `stdout` and `stderr` are TTYs.
    pub const STDOUTERR_ARE_TTY: Condition = Condition{ .predicate = Condition.stdouterrAreTty };
    /// Live condition: both `stdout` and `stderr` are TTYs (checked on every call).
    pub const STDOUTERR_ARE_TTY_LIVE: Condition = Condition{ .predicate = Condition.stdouterrAreTtyLive };

    /// Returns `true` if `stdout` is a TTY (cached after first call).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stdoutIsTty(): bool {
        return CACHE_STDOUT_TTY.getOrInit(Condition.stdoutIsTtyLive);
    }

    /// Returns `true` if `stdout` is a TTY (evaluated live).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stdoutIsTtyLive(): bool {
        return fdIsTty(std.posix.STDOUT_FILENO);
    }

    /// Returns `true` if `stderr` is a TTY (cached after first call).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stderrIsTty(): bool {
        return CACHE_STDERR_TTY.getOrInit(Condition.stderrIsTtyLive);
    }

    /// Returns `true` if `stderr` is a TTY (evaluated live).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stderrIsTtyLive(): bool {
        return fdIsTty(std.posix.STDERR_FILENO);
    }

    /// Returns `true` if `stdin` is a TTY (cached after first call).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stdinIsTty(): bool {
        return CACHE_STDIN_TTY.getOrInit(Condition.stdinIsTtyLive);
    }

    /// Returns `true` if `stdin` is a TTY (evaluated live).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stdinIsTtyLive(): bool {
        return fdIsTty(std.posix.STDIN_FILENO);
    }

    /// Returns `true` if both `stdout` and `stderr` are TTYs (cached after first call).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stdouterrAreTty(): bool {
        return CACHE_STDOUTERR_TTY.getOrInit(Condition.stdouterrAreTtyLive);
    }

    /// Returns `true` if both `stdout` and `stderr` are TTYs (evaluated live).
    @cfg(FEATURE_DETECT_TTY)
    pub static fn stdouterrAreTtyLive(): bool {
        return fdIsTty(std.posix.STDOUT_FILENO) && fdIsTty(std.posix.STDERR_FILENO);
    }

    // --- Migrated `conditions!` macro: feature = "detect-env" ---

    /// Cached condition: `CLICOLOR_FORCE != 0 || CLICOLOR != 0` (defaulting `CLICOLOR` to true).
    pub const CLICOLOR: Condition = Condition{ .predicate = Condition.clicolor };
    /// Live condition: `CLICOLOR_FORCE != 0 || CLICOLOR != 0`.
    pub const CLICOLOR_LIVE: Condition = Condition{ .predicate = Condition.clicolorLive };

    /// Cached condition: `NO_COLOR` is unset or `"0"`.
    pub const YES_COLOR: Condition = Condition{ .predicate = Condition.noColor };
    /// Live condition: `NO_COLOR` is unset or `"0"`.
    pub const YES_COLOR_LIVE: Condition = Condition{ .predicate = Condition.noColorLive };

    /// Returns `true` if `CLICOLOR_FORCE` or `CLICOLOR` permits color (cached).
    @cfg(FEATURE_DETECT_ENV)
    pub static fn clicolor(): bool {
        return CACHE_CLICOLOR.getOrInit(Condition.clicolorLive);
    }

    /// Returns `true` if `CLICOLOR_FORCE` or `CLICOLOR` permits color (live).
    @cfg(FEATURE_DETECT_ENV)
    pub static fn clicolorLive(): bool {
        return envSetOr("CLICOLOR_FORCE", false) || envSetOr("CLICOLOR", true);
    }

    /// Returns `true` if `NO_COLOR` is not disabling color (cached).
    @cfg(FEATURE_DETECT_ENV)
    pub static fn noColor(): bool {
        return CACHE_NO_COLOR.getOrInit(Condition.noColorLive);
    }

    /// Returns `true` if `NO_COLOR` is not disabling color (live).
    @cfg(FEATURE_DETECT_ENV)
    pub static fn noColorLive(): bool {
        return !envSetOr("NO_COLOR", false);
    }

    // --- Migrated `conditions!` macro: all(feature = "detect-env", feature = "detect-tty") ---

    /// Cached combo condition: `stdouterrAreTty() && clicolor() && noColor()`.
    pub const TTY_AND_COLOR: Condition = Condition{ .predicate = Condition.ttyAndColor };
    /// Live combo condition: `stdouterrAreTty() && clicolor() && noColor()`.
    pub const TTY_AND_COLOR_LIVE: Condition = Condition{ .predicate = Condition.ttyAndColorLive };

    /// Returns `true` if both stdout/stderr are TTYs and env vars allow color (cached).
    @cfg(FEATURE_DETECT_COMBO)
    pub static fn ttyAndColor(): bool {
        return CACHE_TTY_AND_COLOR.getOrInit(Condition.ttyAndColorLive);
    }

    /// Returns `true` if both stdout/stderr are TTYs and env vars allow color (live).
    @cfg(FEATURE_DETECT_COMBO)
    pub static fn ttyAndColorLive(): bool {
        return Condition.stdouterrAreTty() && Condition.clicolor() && Condition.noColor();
    }
}

/// Thread-safe atomic cell storing the active global `Condition`.
///
/// Mirrors `yansi::condition::AtomicCondition`.
pub struct AtomicCondition {
    ptr: std.atomic.Value(usize),

    /// Creates an `AtomicCondition` initialized with `value`.
    pub static fn from(value: Condition): AtomicCondition {
        const raw_ptr: usize = unsafe { @intFromPtr(value.predicate) };
        return AtomicCondition{
            .ptr = std.atomic.Value(usize).init(raw_ptr),
        };
    }

    /// Atomically stores a new `Condition` with `Release` ordering.
    pub fn store(*_, cond: Condition) {
        const raw_ptr: usize = unsafe { @intFromPtr(cond.predicate) };
        _.ptr.store(raw_ptr, .release);
    }

    /// Atomically loads the current `Condition` with `Acquire` ordering and evaluates it.
    pub fn read(): bool {
        const addr = _.ptr.load(.acquire);
        if (addr == 0) return Condition.osSupport();
        const func: *const fn(): bool = unsafe { @ptrFromInt(addr) };
        return func();
    }
}

// ============================================================================
// Global Enable / Disable / Whenever API (1:1 port of yansi/src/global.rs)
// ============================================================================

/// Global atomic condition controlling ANSI emission (`0` means `Condition.DEFAULT`).
let GLOBAL_ENABLED: AtomicCondition = AtomicCondition{
    .ptr = std.atomic.Value(usize).init(0),
};

/// Unconditionally disables ANSI styling globally.
pub fn disable() {
    GLOBAL_ENABLED.store(Condition.NEVER);
}

/// Unconditionally enables ANSI styling globally.
pub fn enable() {
    GLOBAL_ENABLED.store(Condition.ALWAYS);
}

/// Dynamically enables or disables ANSI styling globally based on `condition`.
pub fn whenever(condition: Condition) {
    GLOBAL_ENABLED.store(condition);
}

/// Returns `true` if ANSI styling is globally enabled and `false` otherwise.
pub fn isEnabled(): bool {
    return GLOBAL_ENABLED.read();
}
