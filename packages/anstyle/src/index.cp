// Source: crates.io/anstyle, crates.io/console, crates.io/colored (https://github.com/rust-cli/anstyle)
/// ANSI Text Styling (1:1 port of Rust `anstyle` v1.0.14).
///
/// *A portmanteau of "ansi style"*
///
/// `anstyle` provides core types describing ANSI styling escape codes
/// (<https://en.wikipedia.org/wiki/ANSI_escape_code>) for interoperability
/// between crates with zero heap allocations.
///
/// # Example use cases
///
/// - An argument parser allowing callers to define the colors used in help-output
///   without putting the text formatting crate in the public API.
/// - A style description parser that can work with any text formatting crate.
/// - Static stylesheet definitions using compile-time friendly constructors.
///
/// # Priorities
///
/// 1. API stability and 100% backward compatibility with `@cap/anstyle`.
/// 2. Low compile-time and binary-size overhead with zero heap allocations.
/// 3. Compile-time friendly API for statically defined stylesheets.
///
/// # Core Types
///
/// - `Style`: Combines foreground, background, underline colors and `Effects`.
/// - `Color`: Unified ANSI color representation (`AnsiColor`, `Ansi256Color`, `RgbColor`, or none).
/// - `AnsiColor`: 4-bit standard and bright ANSI palette codes (`0..15`).
/// - `Ansi256Color`: 8-bit xterm 256-color palette codes (`0..255`).
/// - `RgbColor`: 24-bit TrueColor RGB codes.
/// - `Effects`: Bitset of 12 ANSI SGR text effects with iteration and bitwise operators.
/// - `Reset`: Terminal formatting reset code (`ESC[0m`).

// ============================================================================
// Compile-Time Feature Gates (Mirrors Cargo #[cfg(feature = "std")])
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag mirroring `#![cfg_attr(not(feature = "std"), no_std)]`.
pub const FEATURE_NO_STD: bool = false;

// ============================================================================
// Public Constants (Preserved Legacy API + Full anstyle Constants)
// ============================================================================

/// Color kind tag: no color (terminal default).
pub const COLOR_NONE: u8 = 0;
/// Color kind tag: 4-bit standard/bright 16-color ANSI palette.
pub const COLOR_ANSI16: u8 = 1;
/// Color kind tag: 8-bit xterm 256-color palette.
pub const COLOR_ANSI256: u8 = 2;
/// Color kind tag: 24-bit TrueColor RGB.
pub const COLOR_RGB: u8 = 3;

/// Effect bitmask: Bold / increased intensity (SGR 1).
pub const EFFECT_BOLD: u16 = 1;
/// Effect bitmask: Dimmed / faint / decreased intensity (SGR 2).
pub const EFFECT_DIMMED: u16 = 2;
/// Effect bitmask: Italic (SGR 3). Not widely supported; sometimes treated as inverse or blink.
pub const EFFECT_ITALIC: u16 = 4;
/// Effect bitmask: Underline (SGR 4). Style extensions exist for Kitty, VTE, mintty, iTerm2.
pub const EFFECT_UNDERLINE: u16 = 8;
/// Effect bitmask: Slow blink (SGR 5).
pub const EFFECT_BLINK: u16 = 16;
/// Effect bitmask: Reverse video / swap foreground and background colors (SGR 7).
pub const EFFECT_INVERT: u16 = 32;
/// Effect bitmask: Conceal / hidden text (SGR 8).
pub const EFFECT_HIDDEN: u16 = 64;
/// Effect bitmask: Crossed-out / strikethrough (SGR 9). Not supported in Terminal.app.
pub const EFFECT_STRIKETHROUGH: u16 = 128;
/// Effect bitmask: Double underline (SGR 21).
pub const EFFECT_DOUBLE_UNDERLINE: u16 = 256;
/// Effect bitmask: Curly underline (SGR 4:3).
pub const EFFECT_CURLY_UNDERLINE: u16 = 512;
/// Effect bitmask: Dotted underline (SGR 4:4).
pub const EFFECT_DOTTED_UNDERLINE: u16 = 1024;
/// Effect bitmask: Dashed underline (SGR 4:5).
pub const EFFECT_DASHED_UNDERLINE: u16 = 2048;

/// ASCII ESC byte (`0x1B` = 27).
const BYTE_ESC: u8 = 27;

/// ANSI SGR reset sequence (`ESC[0m`).
pub const RESET: string = "\x1b[0m";

/// Maximum byte capacity of a single `DisplayBuffer` (`ESC[38;2;255;255;255m` = 19 bytes).
pub const DISPLAY_BUFFER_CAPACITY: usize = 19;

/// Number of defined ANSI text effects in `EFFECT_METADATA`.
pub const EFFECT_COUNT: usize = 12;

// ============================================================================
// Migrated Rust `macro_rules! escape!` Equivalents
// ============================================================================
//
// In Rust `anstyle/src/macros.rs`:
// ```rust
// macro_rules! escape {
//     ($($inner:expr),*) => {
//         concat!("\x1B[", $($inner),*, "m")
//     };
// }
// ```
// Migrated in CP into zero-allocation `escape*` builders and compile-time
// SGR string constants covering every escape sequence in `anstyle`.

/// Write a single byte into `out` at `pos`, returning the updated position.
/// Safely truncates without panicking if `pos >= out.len`.
fn writeByte(out: []u8, pos: usize, b: u8): usize {
    if (pos >= out.len) {
        return pos;
    }
    out[pos] = b;
    return pos + 1;
}

/// Write a string slice into `out` starting at `pos`, returning the updated position.
/// Safely truncates if `out` has insufficient remaining capacity.
fn writeSlice(out: []u8, pos: usize, s: string): usize {
    let p: usize = pos;
    let i: usize = 0;
    while (i < s.len && p < out.len) {
        out[p] = s[i];
        p += 1;
        i += 1;
    }
    return p;
}

/// Write an unsigned 8-bit integer as decimal ASCII digits into `out` at `pos`.
fn writeU8Dec(out: []u8, pos: usize, val: u8): usize {
    let p: usize = pos;
    if (val >= 100) {
        p = writeByte(out, p, (val / 100) + 48);
        p = writeByte(out, p, ((val / 10) % 10) + 48);
        p = writeByte(out, p, (val % 10) + 48);
    } else if (val >= 10) {
        p = writeByte(out, p, (val / 10) + 48);
        p = writeByte(out, p, (val % 10) + 48);
    } else {
        p = writeByte(out, p, val + 48);
    }
    return p;
}

/// Write a semicolon-delimited numeric SGR parameter into `out` at `pos`.
fn writeParam(out: []u8, pos: usize, has_prev: bool, val: u8): usize {
    let p: usize = pos;
    if (has_prev) {
        p = writeByte(out, p, 59); // ';'
    }
    return writeU8Dec(out, p, val);
}

/// Write a semicolon-delimited string SGR parameter (e.g. `"4:3"`) into `out` at `pos`.
fn writeParamStr(out: []u8, pos: usize, has_prev: bool, val: string): usize {
    let p: usize = pos;
    if (has_prev) {
        p = writeByte(out, p, 59); // ';'
    }
    return writeSlice(out, p, val);
}

/// CP migration of Rust `escape!($inner)`: writes `ESC[<inner>m` into `out` at `pos`.
pub fn escapeInto(out: []u8, pos: usize, inner: string): usize {
    let p: usize = writeByte(out, pos, BYTE_ESC);
    p = writeByte(out, p, 91); // '['
    p = writeSlice(out, p, inner);
    p = writeByte(out, p, 109); // 'm'
    return p;
}

/// CP migration of Rust `escape!($a, $b)`: writes `ESC[<a><b>m` into `out` at `pos`.
pub fn escapeInto2(out: []u8, pos: usize, a: string, b: string): usize {
    let p: usize = writeByte(out, pos, BYTE_ESC);
    p = writeByte(out, p, 91); // '['
    p = writeSlice(out, p, a);
    p = writeSlice(out, p, b);
    p = writeByte(out, p, 109); // 'm'
    return p;
}

/// CP migration of Rust `escape!($inner)` returning a stack-allocated `DisplayBuffer`.
pub fn escapeBuf(inner: string): DisplayBuffer {
    let buf = DisplayBuffer.new();
    buf = buf.writeStr("\x1b[");
    buf = buf.writeStr(inner);
    buf = buf.writeStr("m");
    return buf;
}

/// CP migration of Rust `escape!($a, $b)` returning a stack-allocated `DisplayBuffer`.
pub fn escapeBuf2(a: string, b: string): DisplayBuffer {
    let buf = DisplayBuffer.new();
    buf = buf.writeStr("\x1b[");
    buf = buf.writeStr(a);
    buf = buf.writeStr(b);
    buf = buf.writeStr("m");
    return buf;
}

// ============================================================================
// Core Traits (Mirrors core::default::Default, core::fmt::Display/Debug,
// core::ops::{BitOr, BitOrAssign, Sub, SubAssign}, core::convert::From, Iterator)
// ============================================================================

/// Trait for types with a sensible default value (mirrors `core::default::Default`).
pub trait Default {
    /// Return the default value for this type.
    pub static fn defaultValue(): Self;
}

/// Trait for formatting an ANSI style or color into a byte buffer (mirrors `core::fmt::Display`).
pub trait Display {
    /// Format this value as an ANSI escape sequence into `out`, returning bytes written.
    pub fn fmtDisplay(out: []u8): usize;
}

/// Trait for Rust-compatible debug formatting into a byte buffer (mirrors `core::fmt::Debug`).
pub trait DebugFmt {
    /// Format a human-readable debug representation into `out`, returning bytes written.
    pub fn fmtDebug(out: []u8): usize;
}

/// Trait for writing ANSI bytes to an output sink (mirrors `std::io::Write` integration).
@cfg(FEATURE_STD)
pub trait AnsiWrite {
    /// Write the rendered ANSI byte sequence into `out`, returning bytes written.
    pub fn writeAnsi(out: []u8): usize;
}

/// Trait for lossless conversion into a unified `Color` (mirrors `Into<Color>` / `From<T> for Color`).
pub trait IntoColor {
    /// Convert this value into a `Color`.
    pub fn intoColor(): Color;
}

/// Trait for bitwise OR combining with `Effects` (mirrors `core::ops::BitOr<Effects>`).
pub trait BitOrEffects {
    /// Combine `self` with `rhs` effects and return the resulting value.
    pub fn bitorEffects(rhs: Effects): Self;
}

/// Trait for in-place bitwise OR assignment with `Effects` (mirrors `core::ops::BitOrAssign<Effects>`).
pub trait BitOrAssignEffects {
    /// Insert `rhs` effects into `self` in place.
    pub fn bitorAssignEffects(*_, rhs: Effects);
}

/// Trait for removing `Effects` via subtraction (mirrors `core::ops::Sub<Effects>`).
pub trait SubEffects {
    /// Remove `rhs` effects from `self` and return the resulting value.
    pub fn subEffects(rhs: Effects): Self;
}

/// Trait for in-place subtraction assignment of `Effects` (mirrors `core::ops::SubAssign<Effects>`).
pub trait SubAssignEffects {
    /// Remove `rhs` effects from `self` in place.
    pub fn subAssignEffects(*_, rhs: Effects);
}

/// Trait for iterating over enabled `Effects` flags (mirrors `Iterator<Item = Effects>`).
pub trait EffectIterator {
    /// Advance the iterator and return the next enabled `Effects` flag, or `null` when done.
    pub fn nextEffect(*_): Effects?;
}

/// Trait for iterating over enabled effect table indices (mirrors `Iterator<Item = usize>`).
pub trait EffectIndexIterator {
    /// Advance the iterator and return the next enabled metadata index, or `null` when done.
    pub fn nextIndex(*_): usize?;
}

// ============================================================================
// DisplayBuffer & NullFormatter (Zero-Heap Fixed-Capacity ANSI Buffers)
// ============================================================================

/// Fixed-capacity stack buffer for rendering a single ANSI escape sequence without heap allocation.
///
/// Capacity is 19 bytes, sufficient for the longest single SGR color sequence
/// (`\x1b[38;2;255;255;255m`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DisplayBuffer {
    pub buffer: [DISPLAY_BUFFER_CAPACITY]u8,
    pub len: usize,

    /// Construct an empty `DisplayBuffer`.
    pub static fn new(): DisplayBuffer {
        return DisplayBuffer {
            buffer: [0; DISPLAY_BUFFER_CAPACITY],
            len: 0,
        };
    }

    /// Append a string slice to this buffer and return the updated buffer.
    pub fn writeStr(part: string): DisplayBuffer {
        let next = DisplayBuffer{ buffer: _.buffer, len: _.len };
        let i: usize = 0;
        while (i < part.len && next.len < DISPLAY_BUFFER_CAPACITY) {
            next.buffer[next.len] = part[i];
            next.len += 1;
            i += 1;
        }
        return next;
    }

    /// Append a decimal `u8` color code (`0..=255`) to this buffer and return the updated buffer.
    pub fn writeCode(code: u8): DisplayBuffer {
        let next = DisplayBuffer{ buffer: _.buffer, len: _.len };
        const c1: u8 = (code / 100) % 10;
        const c2: u8 = (code / 10) % 10;
        const c3: u8 = code % 10;

        let printed: bool = false;
        if (c1 != 0) {
            printed = true;
            if (next.len < DISPLAY_BUFFER_CAPACITY) {
                next.buffer[next.len] = 48 + c1;
                next.len += 1;
            }
        }
        if (c2 != 0 || printed) {
            if (next.len < DISPLAY_BUFFER_CAPACITY) {
                next.buffer[next.len] = 48 + c2;
                next.len += 1;
            }
        }
        // Always emit the units digit even when `code == 0`.
        if (next.len < DISPLAY_BUFFER_CAPACITY) {
            next.buffer[next.len] = 48 + c3;
            next.len += 1;
        }
        return next;
    }

    /// Return the number of bytes currently written in this buffer.
    pub fn byteLen(): usize {
        return _.len;
    }

    /// Return `true` if no bytes have been written to this buffer.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Copy the buffered ANSI escape bytes into `out`, returning the number of bytes written.
    pub fn copyTo(out: []u8): usize {
        let i: usize = 0;
        while (i < _.len && i < out.len) {
            out[i] = _.buffer[i];
            i += 1;
        }
        return i;
    }

    /// Compare the buffered bytes for exact equality with `expected`.
    pub fn equalsStr(expected: string): bool {
        if (_.len != expected.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (_.buffer[i] != expected[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Write the buffered ANSI escape bytes to an output buffer (`std` feature).
    @cfg(FEATURE_STD)
    pub fn writeTo(out: []u8): usize {
        return _.copyTo(out);
    }
}

impl Default for DisplayBuffer {
    pub static fn defaultValue(): DisplayBuffer {
        return DisplayBuffer.new();
    }
}

impl Display for DisplayBuffer {
    pub fn fmtDisplay(out: []u8): usize {
        return _.copyTo(out);
    }
}

@cfg(FEATURE_STD)
impl AnsiWrite for DisplayBuffer {
    pub fn writeAnsi(out: []u8): usize {
        return _.copyTo(out);
    }
}

/// Zero-overhead formatter wrapping a static ANSI escape string without alignment padding.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NullFormatter {
    pub inner: string,

    /// Create a `NullFormatter` wrapping `s`.
    pub static fn new(s: string): NullFormatter {
        return NullFormatter { inner: s };
    }

    /// Return the underlying ANSI escape string.
    pub fn asStr(): string {
        return _.inner;
    }

    /// Return the byte length of the wrapped ANSI escape string.
    pub fn byteLen(): usize {
        return _.inner.len;
    }

    /// Copy the wrapped escape string into `out`, returning the number of bytes written.
    pub fn copyTo(out: []u8): usize {
        return writeSlice(out, 0, _.inner);
    }
}

impl Default for NullFormatter {
    pub static fn defaultValue(): NullFormatter {
        return NullFormatter { inner: "" };
    }
}

impl Display for NullFormatter {
    pub fn fmtDisplay(out: []u8): usize {
        return writeSlice(out, 0, _.inner);
    }
}

// ============================================================================
// Reset (1:1 Port of anstyle/src/reset.rs)
// ============================================================================

/// Reset terminal formatting (`ESC[0m`).
///
/// `Reset` implements `Display` directly, and also exposes `render()` for API parity
/// with Rust's `anstyle::Reset`.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Reset {
    pub _marker: u8,

    /// Construct a `Reset` token.
    pub static fn new(): Reset {
        return Reset { _marker: 0 };
    }

    /// Render the ANSI reset code.
    ///
    /// `Reset` also implements `Display` directly, so calling this method is optional.
    pub fn render(): Reset {
        return _;
    }

    /// Return the static ANSI reset string (`"\x1b[0m"`).
    pub fn asStr(): string {
        return RESET;
    }

    /// Render `ESC[0m` into `out`, returning the number of bytes written.
    pub fn renderInto(out: []u8): usize {
        return writeSlice(out, 0, RESET);
    }
}

impl Default for Reset {
    pub static fn defaultValue(): Reset {
        return Reset.new();
    }
}

impl Display for Reset {
    pub fn fmtDisplay(out: []u8): usize {
        return writeSlice(out, 0, RESET);
    }
}

impl DebugFmt for Reset {
    pub fn fmtDebug(out: []u8): usize {
        return writeSlice(out, 0, "Reset");
    }
}

@cfg(FEATURE_STD)
impl AnsiWrite for Reset {
    pub fn writeAnsi(out: []u8): usize {
        return writeSlice(out, 0, RESET);
    }
}

// ============================================================================
// AnsiColor (1:1 Port of anstyle/src/color.rs :: AnsiColor)
// ============================================================================

/// Available 4-bit ANSI color palette codes.
///
/// The user's terminal defines the meaning of each palette code.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub enum AnsiColor: u8 {
    /// Black: #0 (foreground code `30`, background code `40`).
    Black = 0,
    /// Red: #1 (foreground code `31`, background code `41`).
    Red = 1,
    /// Green: #2 (foreground code `32`, background code `42`).
    Green = 2,
    /// Yellow: #3 (foreground code `33`, background code `43`).
    Yellow = 3,
    /// Blue: #4 (foreground code `34`, background code `44`).
    Blue = 4,
    /// Magenta: #5 (foreground code `35`, background code `45`).
    Magenta = 5,
    /// Cyan: #6 (foreground code `36`, background code `46`).
    Cyan = 6,
    /// White: #7 (foreground code `37`, background code `47`).
    White = 7,
    /// Bright black: #8 (foreground code `90`, background code `100`).
    BrightBlack = 8,
    /// Bright red: #9 (foreground code `91`, background code `101`).
    BrightRed = 9,
    /// Bright green: #10 (foreground code `92`, background code `102`).
    BrightGreen = 10,
    /// Bright yellow: #11 (foreground code `93`, background code `103`).
    BrightYellow = 11,
    /// Bright blue: #12 (foreground code `94`, background code `104`).
    BrightBlue = 12,
    /// Bright magenta: #13 (foreground code `95`, background code `105`).
    BrightMagenta = 13,
    /// Bright cyan: #14 (foreground code `96`, background code `106`).
    BrightCyan = 14,
    /// Bright white: #15 (foreground code `97`, background code `107`).
    BrightWhite = 15,

    /// Convert a raw palette index `0..=15` into an `AnsiColor`, or `null` if out of range.
    pub static fn fromIndex(idx: u8): AnsiColor? {
        switch (idx) {
            0 => { return AnsiColor.Black; },
            1 => { return AnsiColor.Red; },
            2 => { return AnsiColor.Green; },
            3 => { return AnsiColor.Yellow; },
            4 => { return AnsiColor.Blue; },
            5 => { return AnsiColor.Magenta; },
            6 => { return AnsiColor.Cyan; },
            7 => { return AnsiColor.White; },
            8 => { return AnsiColor.BrightBlack; },
            9 => { return AnsiColor.BrightRed; },
            10 => { return AnsiColor.BrightGreen; },
            11 => { return AnsiColor.BrightYellow; },
            12 => { return AnsiColor.BrightBlue; },
            13 => { return AnsiColor.BrightMagenta; },
            14 => { return AnsiColor.BrightCyan; },
            15 => { return AnsiColor.BrightWhite; },
            else => { return null; },
        }
    }

    /// Return the 4-bit palette index (`0..=15`) of this `AnsiColor`.
    pub fn toIndex(): u8 {
        switch (_) {
            AnsiColor.Black => { return 0; },
            AnsiColor.Red => { return 1; },
            AnsiColor.Green => { return 2; },
            AnsiColor.Yellow => { return 3; },
            AnsiColor.Blue => { return 4; },
            AnsiColor.Magenta => { return 5; },
            AnsiColor.Cyan => { return 6; },
            AnsiColor.White => { return 7; },
            AnsiColor.BrightBlack => { return 8; },
            AnsiColor.BrightRed => { return 9; },
            AnsiColor.BrightGreen => { return 10; },
            AnsiColor.BrightYellow => { return 11; },
            AnsiColor.BrightBlue => { return 12; },
            AnsiColor.BrightMagenta => { return 13; },
            AnsiColor.BrightCyan => { return 14; },
            AnsiColor.BrightWhite => { return 15; },
        }
    }

    /// Return the canonical Rust variant name for this `AnsiColor`.
    pub fn variantName(): string {
        switch (_) {
            AnsiColor.Black => { return "Black"; },
            AnsiColor.Red => { return "Red"; },
            AnsiColor.Green => { return "Green"; },
            AnsiColor.Yellow => { return "Yellow"; },
            AnsiColor.Blue => { return "Blue"; },
            AnsiColor.Magenta => { return "Magenta"; },
            AnsiColor.Cyan => { return "Cyan"; },
            AnsiColor.White => { return "White"; },
            AnsiColor.BrightBlack => { return "BrightBlack"; },
            AnsiColor.BrightRed => { return "BrightRed"; },
            AnsiColor.BrightGreen => { return "BrightGreen"; },
            AnsiColor.BrightYellow => { return "BrightYellow"; },
            AnsiColor.BrightBlue => { return "BrightBlue"; },
            AnsiColor.BrightMagenta => { return "BrightMagenta"; },
            AnsiColor.BrightCyan => { return "BrightCyan"; },
            AnsiColor.BrightWhite => { return "BrightWhite"; },
        }
    }

    /// Create a `Style` with this color as foreground and `background` as background.
    pub fn on(background: Color): Style {
        const s0 = Style.new();
        const s1 = s0.fgColor(Color.fromAnsiColor(_));
        return s1.bgColor(background);
    }

    /// Create a `Style` with this color as foreground and the terminal default background.
    pub fn onDefault(): Style {
        const s0 = Style.new();
        return s0.fgColor(Color.fromAnsiColor(_));
    }

    /// Return the static foreground ANSI escape string (migrated from `escape!("3", ...)` / `escape!("9", ...)`).
    pub fn asFgStr(): string {
        switch (_) {
            AnsiColor.Black => { return "\x1b[30m"; },
            AnsiColor.Red => { return "\x1b[31m"; },
            AnsiColor.Green => { return "\x1b[32m"; },
            AnsiColor.Yellow => { return "\x1b[33m"; },
            AnsiColor.Blue => { return "\x1b[34m"; },
            AnsiColor.Magenta => { return "\x1b[35m"; },
            AnsiColor.Cyan => { return "\x1b[36m"; },
            AnsiColor.White => { return "\x1b[37m"; },
            AnsiColor.BrightBlack => { return "\x1b[90m"; },
            AnsiColor.BrightRed => { return "\x1b[91m"; },
            AnsiColor.BrightGreen => { return "\x1b[92m"; },
            AnsiColor.BrightYellow => { return "\x1b[93m"; },
            AnsiColor.BrightBlue => { return "\x1b[94m"; },
            AnsiColor.BrightMagenta => { return "\x1b[95m"; },
            AnsiColor.BrightCyan => { return "\x1b[96m"; },
            AnsiColor.BrightWhite => { return "\x1b[97m"; },
        }
    }

    /// Render the ANSI code for a foreground color into a `NullFormatter`.
    pub fn renderFg(): NullFormatter {
        return NullFormatter.new(_.asFgStr());
    }

    /// Render the ANSI foreground code into a `DisplayBuffer`.
    pub fn asFgBuffer(): DisplayBuffer {
        const b = DisplayBuffer.new();
        return b.writeStr(_.asFgStr());
    }

    /// Return the static background ANSI escape string (migrated from `escape!("4", ...)` / `escape!("10", ...)`).
    pub fn asBgStr(): string {
        switch (_) {
            AnsiColor.Black => { return "\x1b[40m"; },
            AnsiColor.Red => { return "\x1b[41m"; },
            AnsiColor.Green => { return "\x1b[42m"; },
            AnsiColor.Yellow => { return "\x1b[43m"; },
            AnsiColor.Blue => { return "\x1b[44m"; },
            AnsiColor.Magenta => { return "\x1b[45m"; },
            AnsiColor.Cyan => { return "\x1b[46m"; },
            AnsiColor.White => { return "\x1b[47m"; },
            AnsiColor.BrightBlack => { return "\x1b[100m"; },
            AnsiColor.BrightRed => { return "\x1b[101m"; },
            AnsiColor.BrightGreen => { return "\x1b[102m"; },
            AnsiColor.BrightYellow => { return "\x1b[103m"; },
            AnsiColor.BrightBlue => { return "\x1b[104m"; },
            AnsiColor.BrightMagenta => { return "\x1b[105m"; },
            AnsiColor.BrightCyan => { return "\x1b[106m"; },
            AnsiColor.BrightWhite => { return "\x1b[107m"; },
        }
    }

    /// Render the ANSI code for a background color into a `NullFormatter`.
    pub fn renderBg(): NullFormatter {
        return NullFormatter.new(_.asBgStr());
    }

    /// Render the ANSI background code into a `DisplayBuffer`.
    pub fn asBgBuffer(): DisplayBuffer {
        const b = DisplayBuffer.new();
        return b.writeStr(_.asBgStr());
    }

    /// Render the ANSI underline color code into a `DisplayBuffer`.
    /// No per-color 4-bit underline codes exist, so this delegates to `Ansi256Color`.
    pub fn asUnderlineBuffer(): DisplayBuffer {
        return Ansi256Color.fromAnsi(_).asUnderlineBuffer();
    }

    /// Change the color to or from its bright counterpart.
    pub fn bright(yes: bool): AnsiColor {
        if (yes) {
            switch (_) {
                AnsiColor.Black => { return AnsiColor.BrightBlack; },
                AnsiColor.Red => { return AnsiColor.BrightRed; },
                AnsiColor.Green => { return AnsiColor.BrightGreen; },
                AnsiColor.Yellow => { return AnsiColor.BrightYellow; },
                AnsiColor.Blue => { return AnsiColor.BrightBlue; },
                AnsiColor.Magenta => { return AnsiColor.BrightMagenta; },
                AnsiColor.Cyan => { return AnsiColor.BrightCyan; },
                AnsiColor.White => { return AnsiColor.BrightWhite; },
                AnsiColor.BrightBlack => { return _; },
                AnsiColor.BrightRed => { return _; },
                AnsiColor.BrightGreen => { return _; },
                AnsiColor.BrightYellow => { return _; },
                AnsiColor.BrightBlue => { return _; },
                AnsiColor.BrightMagenta => { return _; },
                AnsiColor.BrightCyan => { return _; },
                AnsiColor.BrightWhite => { return _; },
            }
        } else {
            switch (_) {
                AnsiColor.Black => { return _; },
                AnsiColor.Red => { return _; },
                AnsiColor.Green => { return _; },
                AnsiColor.Yellow => { return _; },
                AnsiColor.Blue => { return _; },
                AnsiColor.Magenta => { return _; },
                AnsiColor.Cyan => { return _; },
                AnsiColor.White => { return _; },
                AnsiColor.BrightBlack => { return AnsiColor.Black; },
                AnsiColor.BrightRed => { return AnsiColor.Red; },
                AnsiColor.BrightGreen => { return AnsiColor.Green; },
                AnsiColor.BrightYellow => { return AnsiColor.Yellow; },
                AnsiColor.BrightBlue => { return AnsiColor.Blue; },
                AnsiColor.BrightMagenta => { return AnsiColor.Magenta; },
                AnsiColor.BrightCyan => { return AnsiColor.Cyan; },
                AnsiColor.BrightWhite => { return AnsiColor.White; },
            }
        }
    }

    /// Report whether this `AnsiColor` is in the bright (`8..=15`) palette range.
    pub fn isBright(): bool {
        switch (_) {
            AnsiColor.Black => { return false; },
            AnsiColor.Red => { return false; },
            AnsiColor.Green => { return false; },
            AnsiColor.Yellow => { return false; },
            AnsiColor.Blue => { return false; },
            AnsiColor.Magenta => { return false; },
            AnsiColor.Cyan => { return false; },
            AnsiColor.White => { return false; },
            AnsiColor.BrightBlack => { return true; },
            AnsiColor.BrightRed => { return true; },
            AnsiColor.BrightGreen => { return true; },
            AnsiColor.BrightYellow => { return true; },
            AnsiColor.BrightBlue => { return true; },
            AnsiColor.BrightMagenta => { return true; },
            AnsiColor.BrightCyan => { return true; },
            AnsiColor.BrightWhite => { return true; },
        }
    }
}

impl IntoColor for AnsiColor {
    pub fn intoColor(): Color {
        return Color.fromAnsiColor(_);
    }
}

impl DebugFmt for AnsiColor {
    pub fn fmtDebug(out: []u8): usize {
        let p: usize = writeSlice(out, 0, "AnsiColor::");
        p = writeSlice(out, p, _.variantName());
        return p;
    }
}

// ============================================================================
// Ansi256Color (1:1 Port of anstyle/src/color.rs :: Ansi256Color)
// ============================================================================

/// 256 (8-bit) color support.
///
/// - `0..16` are `AnsiColor` palette codes
/// - `16..232` map to a 6x6x6 `RgbColor` color cube
/// - `232..=255` map to 24 gray-scale `RgbColor` values
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Ansi256Color {
    pub code: u8,

    /// Construct an `Ansi256Color` from a raw `u8` palette index.
    pub static fn new(code: u8): Ansi256Color {
        return Ansi256Color { code: code };
    }

    /// Convert from a raw `u8` (mirrors `From<u8> for Ansi256Color`).
    pub static fn fromU8(inner: u8): Ansi256Color {
        return Ansi256Color { code: inner };
    }

    /// Losslessly convert from `AnsiColor` (mirrors `From<AnsiColor> for Ansi256Color`).
    pub static fn fromAnsi(color: AnsiColor): Ansi256Color {
        return Ansi256Color { code: color.toIndex() };
    }

    /// Create a `Style` with this color as foreground and `background` as background.
    pub fn on(background: Color): Style {
        const s0 = Style.new();
        const s1 = s0.fgColor(Color.fromAnsi256Color(_));
        return s1.bgColor(background);
    }

    /// Create a `Style` with this color as foreground and the terminal default background.
    pub fn onDefault(): Style {
        const s0 = Style.new();
        return s0.fgColor(Color.fromAnsi256Color(_));
    }

    /// Get the raw 8-bit palette index.
    pub fn index(): u8 {
        return _.code;
    }

    /// Convert to `AnsiColor` when there is a 1:1 mapping (`0..=15`), otherwise `null`.
    pub fn intoAnsi(): AnsiColor? {
        return AnsiColor.fromIndex(_.code);
    }

    /// Render the ANSI code for a foreground color into a `DisplayBuffer`.
    pub fn renderFg(): DisplayBuffer {
        return _.asFgBuffer();
    }

    /// Format foreground escape sequence `\x1b[38;5;<index>m` into a `DisplayBuffer`.
    pub fn asFgBuffer(): DisplayBuffer {
        let b = DisplayBuffer.new();
        b = b.writeStr("\x1b[38;5;");
        b = b.writeCode(_.code);
        b = b.writeStr("m");
        return b;
    }

    /// Render the ANSI code for a background color into a `DisplayBuffer`.
    pub fn renderBg(): DisplayBuffer {
        return _.asBgBuffer();
    }

    /// Format background escape sequence `\x1b[48;5;<index>m` into a `DisplayBuffer`.
    pub fn asBgBuffer(): DisplayBuffer {
        let b = DisplayBuffer.new();
        b = b.writeStr("\x1b[48;5;");
        b = b.writeCode(_.code);
        b = b.writeStr("m");
        return b;
    }

    /// Format underline color escape sequence `\x1b[58;5;<index>m` into a `DisplayBuffer`.
    pub fn asUnderlineBuffer(): DisplayBuffer {
        let b = DisplayBuffer.new();
        b = b.writeStr("\x1b[58;5;");
        b = b.writeCode(_.code);
        b = b.writeStr("m");
        return b;
    }
}

impl IntoColor for Ansi256Color {
    pub fn intoColor(): Color {
        return Color.fromAnsi256Color(_);
    }
}

impl DebugFmt for Ansi256Color {
    pub fn fmtDebug(out: []u8): usize {
        let p: usize = writeSlice(out, 0, "Ansi256Color(");
        p = writeU8Dec(out, p, _.code);
        p = writeByte(out, p, 41); // ')'
        return p;
    }
}

// ============================================================================
// RgbColor (1:1 Port of anstyle/src/color.rs :: RgbColor)
// ============================================================================

/// 24-bit ANSI TrueColor RGB color codes.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct RgbColor {
    pub r_val: u8,
    pub g_val: u8,
    pub b_val: u8,

    /// Construct a new `RgbColor(red, green, blue)`.
    pub static fn new(red: u8, green: u8, blue: u8): RgbColor {
        return RgbColor { r_val: red, g_val: green, b_val: blue };
    }

    /// Create a `Style` with this color as foreground and `background` as background.
    pub fn on(background: Color): Style {
        const s0 = Style.new();
        const s1 = s0.fgColor(Color.fromRgbColor(_));
        return s1.bgColor(background);
    }

    /// Create a `Style` with this color as foreground and the terminal default background.
    pub fn onDefault(): Style {
        const s0 = Style.new();
        return s0.fgColor(Color.fromRgbColor(_));
    }

    /// Red channel (`0..=255`).
    pub fn r(): u8 {
        return _.r_val;
    }

    /// Green channel (`0..=255`).
    pub fn g(): u8 {
        return _.g_val;
    }

    /// Blue channel (`0..=255`).
    pub fn b(): u8 {
        return _.b_val;
    }

    /// Render the ANSI code for a foreground color into a `DisplayBuffer`.
    pub fn renderFg(): DisplayBuffer {
        return _.asFgBuffer();
    }

    /// Format foreground escape sequence `\x1b[38;2;<r>;<g>;<b>m` into a `DisplayBuffer`.
    pub fn asFgBuffer(): DisplayBuffer {
        let buf = DisplayBuffer.new();
        buf = buf.writeStr("\x1b[38;2;");
        buf = buf.writeCode(_.r_val);
        buf = buf.writeStr(";");
        buf = buf.writeCode(_.g_val);
        buf = buf.writeStr(";");
        buf = buf.writeCode(_.b_val);
        buf = buf.writeStr("m");
        return buf;
    }

    /// Render the ANSI code for a background color into a `DisplayBuffer`.
    pub fn renderBg(): DisplayBuffer {
        return _.asBgBuffer();
    }

    /// Format background escape sequence `\x1b[48;2;<r>;<g>;<b>m` into a `DisplayBuffer`.
    pub fn asBgBuffer(): DisplayBuffer {
        let buf = DisplayBuffer.new();
        buf = buf.writeStr("\x1b[48;2;");
        buf = buf.writeCode(_.r_val);
        buf = buf.writeStr(";");
        buf = buf.writeCode(_.g_val);
        buf = buf.writeStr(";");
        buf = buf.writeCode(_.b_val);
        buf = buf.writeStr("m");
        return buf;
    }

    /// Format underline color escape sequence `\x1b[58;2;<r>;<g>;<b>m` into a `DisplayBuffer`.
    pub fn asUnderlineBuffer(): DisplayBuffer {
        let buf = DisplayBuffer.new();
        buf = buf.writeStr("\x1b[58;2;");
        buf = buf.writeCode(_.r_val);
        buf = buf.writeStr(";");
        buf = buf.writeCode(_.g_val);
        buf = buf.writeStr(";");
        buf = buf.writeCode(_.b_val);
        buf = buf.writeStr("m");
        return buf;
    }
}

impl IntoColor for RgbColor {
    pub fn intoColor(): Color {
        return Color.fromRgbColor(_);
    }
}

impl DebugFmt for RgbColor {
    pub fn fmtDebug(out: []u8): usize {
        let p: usize = writeSlice(out, 0, "RgbColor(");
        p = writeU8Dec(out, p, _.r_val);
        p = writeSlice(out, p, ", ");
        p = writeU8Dec(out, p, _.g_val);
        p = writeSlice(out, p, ", ");
        p = writeU8Dec(out, p, _.b_val);
        p = writeByte(out, p, 41); // ')'
        return p;
    }
}

// ============================================================================
// Color (Preserved Struct Layout + Full anstyle::Color 1:1 API)
// ============================================================================

/// Any ANSI color code scheme.
///
/// Supports `COLOR_NONE` (terminal default), `COLOR_ANSI16` (4-bit `AnsiColor`),
/// `COLOR_ANSI256` (8-bit `Ansi256Color`), and `COLOR_RGB` (24-bit `RgbColor`).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Color {
    pub kind: u8,
    pub r: u8,
    pub g: u8,
    pub b: u8,

    /// No color (terminal default).
    pub static fn none(): Color {
        return Color { kind: COLOR_NONE, r: 0, g: 0, b: 0 };
    }

    /// Standard 16-color ANSI palette index (0..7 normal, 8..15 bright).
    pub static fn ansi(idx: u8): Color {
        return Color { kind: COLOR_ANSI16, r: idx & 15, g: 0, b: 0 };
    }

    /// 256-color xterm palette index (0..255).
    pub static fn ansi256(idx: u8): Color {
        return Color { kind: COLOR_ANSI256, r: idx, g: 0, b: 0 };
    }

    /// 24-bit TrueColor RGB.
    pub static fn rgb(r: u8, g: u8, b: u8): Color {
        return Color { kind: COLOR_RGB, r: r, g: g, b: b };
    }

    /// Convert from `AnsiColor` (mirrors `From<AnsiColor> for Color`).
    pub static fn fromAnsiColor(c: AnsiColor): Color {
        return Color { kind: COLOR_ANSI16, r: c.toIndex(), g: 0, b: 0 };
    }

    /// Convert from `Ansi256Color` (mirrors `From<Ansi256Color> for Color`).
    pub static fn fromAnsi256Color(c: Ansi256Color): Color {
        return Color { kind: COLOR_ANSI256, r: c.code, g: 0, b: 0 };
    }

    /// Convert from `RgbColor` (mirrors `From<RgbColor> for Color`).
    pub static fn fromRgbColor(c: RgbColor): Color {
        return Color { kind: COLOR_RGB, r: c.r_val, g: c.g_val, b: c.b_val };
    }

    /// Convert from a raw `u8` xterm-256 index (mirrors `From<u8> for Color`).
    pub static fn fromU8(idx: u8): Color {
        return Color.ansi256(idx);
    }

    /// Return `true` if this color is unset (`COLOR_NONE`).
    pub fn isNone(): bool {
        return _.kind == COLOR_NONE;
    }

    /// Return `true` if this color is a 4-bit ANSI palette color.
    pub fn isAnsi(): bool {
        return _.kind == COLOR_ANSI16;
    }

    /// Return `true` if this color is an 8-bit 256-palette color.
    pub fn isAnsi256(): bool {
        return _.kind == COLOR_ANSI256;
    }

    /// Return `true` if this color is a 24-bit TrueColor RGB color.
    pub fn isRgb(): bool {
        return _.kind == COLOR_RGB;
    }

    /// Extract the `AnsiColor` if this color is `COLOR_ANSI16`, otherwise `null`.
    pub fn asAnsi(): AnsiColor? {
        if (_.kind != COLOR_ANSI16) {
            return null;
        }
        return AnsiColor.fromIndex(_.r);
    }

    /// Extract the `Ansi256Color` if this color is `COLOR_ANSI256`, otherwise `null`.
    pub fn asAnsi256(): Ansi256Color? {
        if (_.kind != COLOR_ANSI256) {
            return null;
        }
        return Ansi256Color.new(_.r);
    }

    /// Extract the `RgbColor` if this color is `COLOR_RGB`, otherwise `null`.
    pub fn asRgb(): RgbColor? {
        if (_.kind != COLOR_RGB) {
            return null;
        }
        return RgbColor.new(_.r, _.g, _.b);
    }

    /// Create a `Style` with this color as foreground and `background` as background.
    pub fn on(background: Color): Style {
        const s0 = Style.new();
        const s1 = s0.fgColor(_);
        return s1.bgColor(background);
    }

    /// Create a `Style` with this color as foreground and the terminal default background.
    pub fn onDefault(): Style {
        const s0 = Style.new();
        return s0.fgColor(_);
    }

    /// Render the ANSI code for a foreground color into a `DisplayBuffer`.
    pub fn renderFg(): DisplayBuffer {
        if (_.kind == COLOR_ANSI16) {
            const cOpt = AnsiColor.fromIndex(_.r);
            if (cOpt != null) {
                const c = cOpt ?? AnsiColor.Black;
                return c.asFgBuffer();
            }
            return DisplayBuffer.new();
        }
        if (_.kind == COLOR_ANSI256) {
            return Ansi256Color.new(_.r).asFgBuffer();
        }
        if (_.kind == COLOR_RGB) {
            return RgbColor.new(_.r, _.g, _.b).asFgBuffer();
        }
        return DisplayBuffer.new();
    }

    /// Render the ANSI code for a background color into a `DisplayBuffer`.
    pub fn renderBg(): DisplayBuffer {
        if (_.kind == COLOR_ANSI16) {
            const cOpt = AnsiColor.fromIndex(_.r);
            if (cOpt != null) {
                const c = cOpt ?? AnsiColor.Black;
                return c.asBgBuffer();
            }
            return DisplayBuffer.new();
        }
        if (_.kind == COLOR_ANSI256) {
            return Ansi256Color.new(_.r).asBgBuffer();
        }
        if (_.kind == COLOR_RGB) {
            return RgbColor.new(_.r, _.g, _.b).asBgBuffer();
        }
        return DisplayBuffer.new();
    }

    /// Render the ANSI code for an underline color into a `DisplayBuffer`.
    pub fn renderUnderline(): DisplayBuffer {
        if (_.kind == COLOR_ANSI16) {
            const cOpt = AnsiColor.fromIndex(_.r);
            if (cOpt != null) {
                const c = cOpt ?? AnsiColor.Black;
                return c.asUnderlineBuffer();
            }
            return DisplayBuffer.new();
        }
        if (_.kind == COLOR_ANSI256) {
            return Ansi256Color.new(_.r).asUnderlineBuffer();
        }
        if (_.kind == COLOR_RGB) {
            return RgbColor.new(_.r, _.g, _.b).asUnderlineBuffer();
        }
        return DisplayBuffer.new();
    }

    /// Write the foreground ANSI escape sequence to `out` (`std` feature).
    @cfg(FEATURE_STD)
    pub fn writeFgTo(out: []u8): usize {
        return _.renderFg().writeTo(out);
    }

    /// Write the background ANSI escape sequence to `out` (`std` feature).
    @cfg(FEATURE_STD)
    pub fn writeBgTo(out: []u8): usize {
        return _.renderBg().writeTo(out);
    }

    /// Write the underline color ANSI escape sequence to `out` (`std` feature).
    @cfg(FEATURE_STD)
    pub fn writeUnderlineTo(out: []u8): usize {
        return _.renderUnderline().writeTo(out);
    }
}

impl Default for Color {
    pub static fn defaultValue(): Color {
        return Color.none();
    }
}

impl IntoColor for Color {
    pub fn intoColor(): Color {
        return _;
    }
}

impl DebugFmt for Color {
    pub fn fmtDebug(out: []u8): usize {
        if (_.kind == COLOR_NONE) {
            return writeSlice(out, 0, "Color::None");
        }
        if (_.kind == COLOR_ANSI16) {
            let p: usize = writeSlice(out, 0, "Color::Ansi(");
            const cOpt = AnsiColor.fromIndex(_.r);
            if (cOpt != null) {
                const c = cOpt ?? AnsiColor.Black;
                p = writeSlice(out, p, c.variantName());
            }
            p = writeByte(out, p, 41); // ')'
            return p;
        }
        if (_.kind == COLOR_ANSI256) {
            let p: usize = writeSlice(out, 0, "Color::Ansi256(");
            p = writeU8Dec(out, p, _.r);
            p = writeByte(out, p, 41); // ')'
            return p;
        }
        let p: usize = writeSlice(out, 0, "Color::Rgb(");
        p = writeU8Dec(out, p, _.r);
        p = writeSlice(out, p, ", ");
        p = writeU8Dec(out, p, _.g);
        p = writeSlice(out, p, ", ");
        p = writeU8Dec(out, p, _.b);
        p = writeByte(out, p, 41); // ')'
        return p;
    }
}

// ============================================================================
// Effects, EffectMetadata, EffectsDisplay, EffectIter, EffectIndexIter
// (1:1 Port of anstyle/src/effect.rs)
// ============================================================================

/// Static metadata entry describing a single ANSI text effect.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EffectMetadata {
    /// Rust-style uppercase identifier (e.g. `"BOLD"`, `"DOUBLE_UNDERLINE"`).
    pub name: string,
    /// Complete ANSI SGR escape sequence (migrated from `escape!(...)`).
    pub escape: string,
    /// Bitmask in `Effects.bits`.
    pub bit: u16,
    /// Parameter body inside `ESC[...m` for combined SGR rendering.
    pub param: string,
}

/// Complete 12-entry metadata table mirroring `anstyle::effect::METADATA`.
pub const EFFECT_METADATA: [EFFECT_COUNT]EffectMetadata = [
    EffectMetadata { name: "BOLD", escape: "\x1b[1m", bit: EFFECT_BOLD, param: "1" },
    EffectMetadata { name: "DIMMED", escape: "\x1b[2m", bit: EFFECT_DIMMED, param: "2" },
    EffectMetadata { name: "ITALIC", escape: "\x1b[3m", bit: EFFECT_ITALIC, param: "3" },
    EffectMetadata { name: "UNDERLINE", escape: "\x1b[4m", bit: EFFECT_UNDERLINE, param: "4" },
    EffectMetadata { name: "DOUBLE_UNDERLINE", escape: "\x1b[21m", bit: EFFECT_DOUBLE_UNDERLINE, param: "21" },
    EffectMetadata { name: "CURLY_UNDERLINE", escape: "\x1b[4:3m", bit: EFFECT_CURLY_UNDERLINE, param: "4:3" },
    EffectMetadata { name: "DOTTED_UNDERLINE", escape: "\x1b[4:4m", bit: EFFECT_DOTTED_UNDERLINE, param: "4:4" },
    EffectMetadata { name: "DASHED_UNDERLINE", escape: "\x1b[4:5m", bit: EFFECT_DASHED_UNDERLINE, param: "4:5" },
    EffectMetadata { name: "BLINK", escape: "\x1b[5m", bit: EFFECT_BLINK, param: "5" },
    EffectMetadata { name: "INVERT", escape: "\x1b[7m", bit: EFFECT_INVERT, param: "7" },
    EffectMetadata { name: "HIDDEN", escape: "\x1b[8m", bit: EFFECT_HIDDEN, param: "8" },
    EffectMetadata { name: "STRIKETHROUGH", escape: "\x1b[9m", bit: EFFECT_STRIKETHROUGH, param: "9" },
];

/// A set of ANSI text effects represented as a compact `u16` bitset.
///
/// Mirrors `anstyle::Effects` with full support for all 12 SGR effects,
/// bitwise combination (`BitOrEffects`, `SubEffects`), debug formatting,
/// and zero-allocation iteration (`EffectIter`, `EffectIndexIter`).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Effects {
    pub bits: u16,

    /// Empty effects bitset (no effects enabled).
    pub static fn new(): Effects {
        return Effects { bits: 0 };
    }

    /// No effects applied (`Effects::PLAIN`).
    pub static fn plain(): Effects {
        return Effects { bits: 0 };
    }

    /// Construct `Effects` with `BOLD` enabled.
    pub static fn bold(): Effects {
        return Effects { bits: EFFECT_BOLD };
    }

    /// Construct `Effects` with `DIMMED` enabled.
    pub static fn dimmed(): Effects {
        return Effects { bits: EFFECT_DIMMED };
    }

    /// Construct `Effects` with `ITALIC` enabled.
    pub static fn italic(): Effects {
        return Effects { bits: EFFECT_ITALIC };
    }

    /// Construct `Effects` with `UNDERLINE` enabled.
    pub static fn underline(): Effects {
        return Effects { bits: EFFECT_UNDERLINE };
    }

    /// Construct `Effects` with `DOUBLE_UNDERLINE` enabled.
    pub static fn doubleUnderline(): Effects {
        return Effects { bits: EFFECT_DOUBLE_UNDERLINE };
    }

    /// Construct `Effects` with `CURLY_UNDERLINE` enabled.
    pub static fn curlyUnderline(): Effects {
        return Effects { bits: EFFECT_CURLY_UNDERLINE };
    }

    /// Construct `Effects` with `DOTTED_UNDERLINE` enabled.
    pub static fn dottedUnderline(): Effects {
        return Effects { bits: EFFECT_DOTTED_UNDERLINE };
    }

    /// Construct `Effects` with `DASHED_UNDERLINE` enabled.
    pub static fn dashedUnderline(): Effects {
        return Effects { bits: EFFECT_DASHED_UNDERLINE };
    }

    /// Construct `Effects` with `BLINK` enabled.
    pub static fn blink(): Effects {
        return Effects { bits: EFFECT_BLINK };
    }

    /// Construct `Effects` with `INVERT` enabled.
    pub static fn invert(): Effects {
        return Effects { bits: EFFECT_INVERT };
    }

    /// Construct `Effects` with `HIDDEN` enabled.
    pub static fn hidden(): Effects {
        return Effects { bits: EFFECT_HIDDEN };
    }

    /// Construct `Effects` with `STRIKETHROUGH` enabled.
    pub static fn strikethrough(): Effects {
        return Effects { bits: EFFECT_STRIKETHROUGH };
    }

    /// Return `true` if no text effects are enabled (preserved legacy API).
    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Check if no effects are enabled (mirrors `Effects::is_plain`).
    pub fn isPlain(): bool {
        return _.bits == 0;
    }

    /// Returns `true` if all of the effects in `other` are contained within `self`.
    pub fn contains(other: Effects): bool {
        return (other.bits & _.bits) == other.bits;
    }

    /// Inserts the specified effects and returns the updated `Effects`.
    pub fn insert(other: Effects): Effects {
        return Effects { bits: _.bits | other.bits };
    }

    /// Removes the specified effects and returns the updated `Effects`.
    pub fn remove(other: Effects): Effects {
        return Effects { bits: _.bits & (~other.bits) };
    }

    /// Reset all effects, returning an empty `Effects`.
    pub fn clear(): Effects {
        return Effects.new();
    }

    /// Enable or disable the specified effects depending on `enable`.
    pub fn set(other: Effects, enable: bool): Effects {
        if (enable) {
            return _.insert(other);
        }
        return _.remove(other);
    }

    /// Return the intersection of two `Effects` sets.
    pub fn intersect(other: Effects): Effects {
        return Effects { bits: _.bits & other.bits };
    }

    /// Count how many individual effects are currently enabled.
    pub fn count(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < EFFECT_COUNT) {
            if ((_.bits & EFFECT_METADATA[i].bit) != 0) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    /// Iterate over each enabled effect flag.
    pub fn iter(): EffectIter {
        return EffectIter { index: 0, effects: _ };
    }

    /// Iterate over each enabled effect index into `EFFECT_METADATA`.
    pub fn indexIter(): EffectIndexIter {
        return EffectIndexIter { index: 0, effects: _ };
    }

    /// Render the ANSI codes for all enabled effects via `EffectsDisplay`.
    pub fn render(): EffectsDisplay {
        return EffectsDisplay { effects: _ };
    }

    /// Write the ANSI escape codes for all enabled effects into `out` (`std` feature).
    @cfg(FEATURE_STD)
    pub fn writeTo(out: []u8): usize {
        let p: usize = 0;
        let it = _.indexIter();
        while (true) {
            const idxOpt = it.nextIndex();
            if (idxOpt == null) {
                break;
            }
            const idx = idxOpt ?? 0;
            p = writeSlice(out, p, EFFECT_METADATA[idx].escape);
        }
        return p;
    }
}

impl Default for Effects {
    pub static fn defaultValue(): Effects {
        return Effects.new();
    }
}

impl DebugFmt for Effects {
    pub fn fmtDebug(out: []u8): usize {
        let p: usize = writeSlice(out, 0, "Effects(");
        let it = _.indexIter();
        let emitted: usize = 0;
        while (true) {
            const idxOpt = it.nextIndex();
            if (idxOpt == null) {
                break;
            }
            const idx = idxOpt ?? 0;
            if (emitted != 0) {
                p = writeSlice(out, p, " | ");
            }
            p = writeSlice(out, p, EFFECT_METADATA[idx].name);
            emitted += 1;
        }
        p = writeByte(out, p, 41); // ')'
        return p;
    }
}

impl BitOrEffects for Effects {
    pub fn bitorEffects(rhs: Effects): Effects {
        return _.insert(rhs);
    }
}

impl BitOrAssignEffects for Effects {
    pub fn bitorAssignEffects(*_, rhs: Effects) {
        _.bits = _.bits | rhs.bits;
    }
}

impl SubEffects for Effects {
    pub fn subEffects(rhs: Effects): Effects {
        return _.remove(rhs);
    }
}

impl SubAssignEffects for Effects {
    pub fn subAssignEffects(*_, rhs: Effects) {
        _.bits = _.bits & (~rhs.bits);
    }
}

@cfg(FEATURE_STD)
impl AnsiWrite for Effects {
    pub fn writeAnsi(out: []u8): usize {
        return _.writeTo(out);
    }
}

/// Display adapter for rendering each enabled effect in `Effects` as individual SGR codes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EffectsDisplay {
    pub effects: Effects,

    /// Construct an `EffectsDisplay` wrapper.
    pub static fn new(effects: Effects): EffectsDisplay {
        return EffectsDisplay { effects: effects };
    }
}

impl Default for EffectsDisplay {
    pub static fn defaultValue(): EffectsDisplay {
        return EffectsDisplay { effects: Effects.new() };
    }
}

impl Display for EffectsDisplay {
    pub fn fmtDisplay(out: []u8): usize {
        let p: usize = 0;
        let it = _.effects.indexIter();
        while (true) {
            const idxOpt = it.nextIndex();
            if (idxOpt == null) {
                break;
            }
            const idx = idxOpt ?? 0;
            p = writeSlice(out, p, EFFECT_METADATA[idx].escape);
        }
        return p;
    }
}

/// Enumerate each enabled single-flag value in `Effects`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EffectIter {
    pub index: usize,
    pub effects: Effects,

    /// Return the remaining number of metadata slots to scan.
    pub fn remainingSlots(): usize {
        if (_.index >= EFFECT_COUNT) {
            return 0;
        }
        return EFFECT_COUNT - _.index;
    }
}

impl EffectIterator for EffectIter {
    pub fn nextEffect(*_): Effects? {
        while (_.index < EFFECT_COUNT) {
            const idx = _.index;
            _.index += 1;
            const effect = Effects { bits: EFFECT_METADATA[idx].bit };
            if (_.effects.contains(effect)) {
                return effect;
            }
        }
        return null;
    }
}

/// Enumerate the `EFFECT_METADATA` indices of each enabled flag in `Effects`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EffectIndexIter {
    pub index: usize,
    pub effects: Effects,
}

impl EffectIndexIterator for EffectIndexIter {
    pub fn nextIndex(*_): usize? {
        while (_.index < EFFECT_COUNT) {
            const idx = _.index;
            _.index += 1;
            const effect = Effects { bits: EFFECT_METADATA[idx].bit };
            if (_.effects.contains(effect)) {
                return idx;
            }
        }
        return null;
    }
}

// ============================================================================
// Style & StyleDisplay (1:1 Port of anstyle/src/style.rs + Preserved API)
// ============================================================================

/// ANSI Text styling combining foreground, background, underline colors and text effects.
///
/// Supports both:
/// - Compact combined SGR rendering (`renderStart`, `renderReset`, `paint`) for zero-copy buffers.
/// - Per-component Rust `anstyle::Style` rendering (`render`, `fmtTo`, `writeTo`, `writeResetTo`).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Style {
    pub fg: Color,
    pub bg: Color,
    pub effects: Effects,
    pub underline_col: Color,

    /// Construct an empty (plain) style with no colors or effects.
    pub static fn new(): Style {
        return Style {
            fg: Color.none(),
            bg: Color.none(),
            effects: Effects.new(),
            underline_col: Color.none(),
        };
    }

    /// Construct a `Style` from `Effects` (mirrors `From<Effects> for Style`).
    pub static fn fromEffects(effects: Effects): Style {
        return Style {
            fg: Color.none(),
            bg: Color.none(),
            effects: effects,
            underline_col: Color.none(),
        };
    }

    /// Return `true` if this style sets neither colors nor effects.
    pub fn isPlain(): bool {
        return _.fg.kind == COLOR_NONE &&
            _.bg.kind == COLOR_NONE &&
            _.underline_col.kind == COLOR_NONE &&
            _.effects.bits == 0;
    }

    /// Set foreground color (preserved legacy API).
    pub fn fgColor(c: Color): Style {
        return Style {
            fg: c,
            bg: _.bg,
            effects: _.effects,
            underline_col: _.underline_col,
        };
    }

    /// Set foreground color from an optional `Color?` (mirrors `Style::fg_color(Option<Color>)`).
    pub fn fgColorOpt(fg: Color?): Style {
        const c = fg ?? Color.none();
        return _.fgColor(c);
    }

    /// Set background color (preserved legacy API).
    pub fn bgColor(c: Color): Style {
        return Style {
            fg: _.fg,
            bg: c,
            effects: _.effects,
            underline_col: _.underline_col,
        };
    }

    /// Set background color from an optional `Color?` (mirrors `Style::bg_color(Option<Color>)`).
    pub fn bgColorOpt(bg: Color?): Style {
        const c = bg ?? Color.none();
        return _.bgColor(c);
    }

    /// Set underline color (mirrors `Style::underline_color`).
    pub fn underlineColor(c: Color): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: _.effects,
            underline_col: c,
        };
    }

    /// Set underline color from an optional `Color?` (mirrors `Style::underline_color(Option<Color>)`).
    pub fn underlineColorOpt(c: Color?): Style {
        const col = c ?? Color.none();
        return _.underlineColor(col);
    }

    /// Replace the text effects bitset (mirrors `Style::effects`).
    pub fn withEffects(effects: Effects): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: effects,
            underline_col: _.underline_col,
        };
    }

    /// Enable bold effect (SGR 1).
    pub fn bold(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_BOLD },
            underline_col: _.underline_col,
        };
    }

    /// Enable dimmed effect (SGR 2).
    pub fn dimmed(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_DIMMED },
            underline_col: _.underline_col,
        };
    }

    /// Enable italic effect (SGR 3).
    pub fn italic(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_ITALIC },
            underline_col: _.underline_col,
        };
    }

    /// Enable underline effect (SGR 4).
    pub fn underline(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_UNDERLINE },
            underline_col: _.underline_col,
        };
    }

    /// Enable double underline effect (SGR 21).
    pub fn doubleUnderline(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_DOUBLE_UNDERLINE },
            underline_col: _.underline_col,
        };
    }

    /// Enable curly underline effect (SGR 4:3).
    pub fn curlyUnderline(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_CURLY_UNDERLINE },
            underline_col: _.underline_col,
        };
    }

    /// Enable dotted underline effect (SGR 4:4).
    pub fn dottedUnderline(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_DOTTED_UNDERLINE },
            underline_col: _.underline_col,
        };
    }

    /// Enable dashed underline effect (SGR 4:5).
    pub fn dashedUnderline(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_DASHED_UNDERLINE },
            underline_col: _.underline_col,
        };
    }

    /// Enable blink effect (SGR 5).
    pub fn blink(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_BLINK },
            underline_col: _.underline_col,
        };
    }

    /// Enable reverse/invert effect (SGR 7).
    pub fn invert(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_INVERT },
            underline_col: _.underline_col,
        };
    }

    /// Enable hidden effect (SGR 8).
    pub fn hidden(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_HIDDEN },
            underline_col: _.underline_col,
        };
    }

    /// Enable strikethrough effect (SGR 9).
    pub fn strikethrough(): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: Effects { bits: _.effects.bits | EFFECT_STRIKETHROUGH },
            underline_col: _.underline_col,
        };
    }

    /// Get the foreground color if set, otherwise `null` (mirrors `Style::get_fg_color`).
    pub fn getFgColor(): Color? {
        if (_.fg.kind == COLOR_NONE) {
            return null;
        }
        return _.fg;
    }

    /// Get the background color if set, otherwise `null` (mirrors `Style::get_bg_color`).
    pub fn getBgColor(): Color? {
        if (_.bg.kind == COLOR_NONE) {
            return null;
        }
        return _.bg;
    }

    /// Get the underline color if set, otherwise `null` (mirrors `Style::get_underline_color`).
    pub fn getUnderlineColor(): Color? {
        if (_.underline_col.kind == COLOR_NONE) {
            return null;
        }
        return _.underline_col;
    }

    /// Get the enabled `Effects` bitset (mirrors `Style::get_effects`).
    pub fn getEffects(): Effects {
        return _.effects;
    }

    /// Compare this `Style` for equality with a pure `Effects` set (mirrors `PartialEq<Effects> for Style`).
    pub fn eqEffects(other: Effects): bool {
        return _.fg.kind == COLOR_NONE &&
            _.bg.kind == COLOR_NONE &&
            _.underline_col.kind == COLOR_NONE &&
            _.effects.bits == other.bits;
    }

    /// Return a `StyleDisplay` adapter for rendering per-component ANSI sequences.
    pub fn render(): StyleDisplay {
        return StyleDisplay { style: _ };
    }

    /// Return `RESET` if this style is non-plain, or `""` if plain (mirrors `Style::render_reset`).
    pub fn renderResetStr(): string {
        if (!_.isPlain()) {
            return RESET;
        }
        return "";
    }

    /// Format this style using Rust `anstyle` per-component ANSI sequence layout into `out`.
    pub fn fmtTo(out: []u8): usize {
        let p: usize = 0;
        const ed = _.effects.render();
        p += ed.fmtDisplay(out[p..out.len]);

        if (_.fg.kind != COLOR_NONE && p < out.len) {
            const fgBuf = _.fg.renderFg();
            p += fgBuf.copyTo(out[p..out.len]);
        }

        if (_.bg.kind != COLOR_NONE && p < out.len) {
            const bgBuf = _.bg.renderBg();
            p += bgBuf.copyTo(out[p..out.len]);
        }

        if (_.underline_col.kind != COLOR_NONE && p < out.len) {
            const ulBuf = _.underline_col.renderUnderline();
            p += ulBuf.copyTo(out[p..out.len]);
        }

        return p;
    }

    /// Format either the opening ANSI sequence (`alternate == false`) or the elided reset
    /// (`alternate == true`), mirroring Rust's `{style}` vs `{style:#}` `Display` formatting.
    pub fn fmtAlternate(out: []u8, alternate: bool): usize {
        if (alternate) {
            return writeSlice(out, 0, _.renderResetStr());
        }
        return _.fmtTo(out);
    }

    /// Write the ANSI code for this style into `out` (`std` feature, mirrors `Style::write_to`).
    @cfg(FEATURE_STD)
    pub fn writeTo(out: []u8): usize {
        let p: usize = 0;
        p += _.effects.writeTo(out[p..out.len]);

        if (_.fg.kind != COLOR_NONE && p < out.len) {
            p += _.fg.writeFgTo(out[p..out.len]);
        }

        if (_.bg.kind != COLOR_NONE && p < out.len) {
            p += _.bg.writeBgTo(out[p..out.len]);
        }

        if (_.underline_col.kind != COLOR_NONE && p < out.len) {
            p += _.underline_col.writeUnderlineTo(out[p..out.len]);
        }

        return p;
    }

    /// Write the relevant `Reset` code into `out`, eliding it for plain styles (`std` feature).
    @cfg(FEATURE_STD)
    pub fn writeResetTo(out: []u8): usize {
        if (!_.isPlain()) {
            return writeSlice(out, 0, RESET);
        }
        return 0;
    }

    /// Render the opening ANSI SGR sequence (`ESC[...m`) into `out`.
    /// Writes 0 bytes for a plain style. Safely truncates if `out` is too small.
    pub fn renderStart(out: []u8): usize {
        if (_.isPlain() || out.len == 0) {
            return 0;
        }
        let p: usize = 0;
        p = writeByte(out, p, BYTE_ESC);
        p = writeByte(out, p, 91); // '['
        let has_prev: bool = false;

        // Effects
        const bits: u16 = _.effects.bits;
        if ((bits & EFFECT_BOLD) != 0) { p = writeParam(out, p, has_prev, 1); has_prev = true; }
        if ((bits & EFFECT_DIMMED) != 0) { p = writeParam(out, p, has_prev, 2); has_prev = true; }
        if ((bits & EFFECT_ITALIC) != 0) { p = writeParam(out, p, has_prev, 3); has_prev = true; }
        if ((bits & EFFECT_UNDERLINE) != 0) { p = writeParam(out, p, has_prev, 4); has_prev = true; }
        if ((bits & EFFECT_DOUBLE_UNDERLINE) != 0) { p = writeParam(out, p, has_prev, 21); has_prev = true; }
        if ((bits & EFFECT_CURLY_UNDERLINE) != 0) { p = writeParamStr(out, p, has_prev, "4:3"); has_prev = true; }
        if ((bits & EFFECT_DOTTED_UNDERLINE) != 0) { p = writeParamStr(out, p, has_prev, "4:4"); has_prev = true; }
        if ((bits & EFFECT_DASHED_UNDERLINE) != 0) { p = writeParamStr(out, p, has_prev, "4:5"); has_prev = true; }
        if ((bits & EFFECT_BLINK) != 0) { p = writeParam(out, p, has_prev, 5); has_prev = true; }
        if ((bits & EFFECT_INVERT) != 0) { p = writeParam(out, p, has_prev, 7); has_prev = true; }
        if ((bits & EFFECT_HIDDEN) != 0) { p = writeParam(out, p, has_prev, 8); has_prev = true; }
        if ((bits & EFFECT_STRIKETHROUGH) != 0) { p = writeParam(out, p, has_prev, 9); has_prev = true; }

        // Foreground color
        if (_.fg.kind == COLOR_ANSI16) {
            const code: u8 = if (_.fg.r < 8) _.fg.r + 30 else (_.fg.r - 8) + 90;
            p = writeParam(out, p, has_prev, code);
            has_prev = true;
        } else if (_.fg.kind == COLOR_ANSI256) {
            p = writeParam(out, p, has_prev, 38);
            p = writeParam(out, p, true, 5);
            p = writeParam(out, p, true, _.fg.r);
            has_prev = true;
        } else if (_.fg.kind == COLOR_RGB) {
            p = writeParam(out, p, has_prev, 38);
            p = writeParam(out, p, true, 2);
            p = writeParam(out, p, true, _.fg.r);
            p = writeParam(out, p, true, _.fg.g);
            p = writeParam(out, p, true, _.fg.b);
            has_prev = true;
        }

        // Background color
        if (_.bg.kind == COLOR_ANSI16) {
            const code: u8 = if (_.bg.r < 8) _.bg.r + 40 else (_.bg.r - 8) + 100;
            p = writeParam(out, p, has_prev, code);
            has_prev = true;
        } else if (_.bg.kind == COLOR_ANSI256) {
            p = writeParam(out, p, has_prev, 48);
            p = writeParam(out, p, true, 5);
            p = writeParam(out, p, true, _.bg.r);
            has_prev = true;
        } else if (_.bg.kind == COLOR_RGB) {
            p = writeParam(out, p, has_prev, 48);
            p = writeParam(out, p, true, 2);
            p = writeParam(out, p, true, _.bg.r);
            p = writeParam(out, p, true, _.bg.g);
            p = writeParam(out, p, true, _.bg.b);
            has_prev = true;
        }

        // Underline color
        if (_.underline_col.kind == COLOR_ANSI16) {
            p = writeParam(out, p, has_prev, 58);
            p = writeParam(out, p, true, 5);
            p = writeParam(out, p, true, _.underline_col.r);
        } else if (_.underline_col.kind == COLOR_ANSI256) {
            p = writeParam(out, p, has_prev, 58);
            p = writeParam(out, p, true, 5);
            p = writeParam(out, p, true, _.underline_col.r);
        } else if (_.underline_col.kind == COLOR_RGB) {
            p = writeParam(out, p, has_prev, 58);
            p = writeParam(out, p, true, 2);
            p = writeParam(out, p, true, _.underline_col.r);
            p = writeParam(out, p, true, _.underline_col.g);
            p = writeParam(out, p, true, _.underline_col.b);
        }

        p = writeByte(out, p, 109); // 'm'
        return p;
    }

    /// Render the ANSI SGR reset sequence (`ESC[0m`) into `out`.
    /// Writes 0 bytes for a plain style.
    pub fn renderReset(out: []u8): usize {
        if (_.isPlain() || out.len == 0) {
            return 0;
        }
        let p: usize = 0;
        p = writeByte(out, p, BYTE_ESC);
        p = writeByte(out, p, 91);  // '['
        p = writeByte(out, p, 48);  // '0'
        p = writeByte(out, p, 109); // 'm'
        return p;
    }

    /// Wrap `text` with this style's opening SGR and trailing `ESC[0m` reset.
    /// Plain styles pass `text` through unchanged without escape codes.
    pub fn paint(text: string, out: []u8): usize {
        if (out.len == 0) {
            return 0;
        }
        if (_.isPlain()) {
            let p: usize = 0;
            while (p < text.len && p < out.len) {
                out[p] = text[p];
                p += 1;
            }
            return p;
        }
        let p: usize = _.renderStart(out);
        let i: usize = 0;
        while (i < text.len && p < out.len) {
            out[p] = text[i];
            p += 1;
            i += 1;
        }
        if (p < out.len) {
            const r: usize = _.renderReset(out[p..out.len]);
            p += r;
        }
        return p;
    }
}

impl Default for Style {
    pub static fn defaultValue(): Style {
        return Style.new();
    }
}

impl Display for Style {
    pub fn fmtDisplay(out: []u8): usize {
        return _.fmtTo(out);
    }
}

impl DebugFmt for Style {
    pub fn fmtDebug(out: []u8): usize {
        let p: usize = writeSlice(out, 0, "Style { fg: ");
        p += _.fg.fmtDebug(out[p..out.len]);
        p = writeSlice(out, p, ", bg: ");
        p += _.bg.fmtDebug(out[p..out.len]);
        p = writeSlice(out, p, ", underline: ");
        p += _.underline_col.fmtDebug(out[p..out.len]);
        p = writeSlice(out, p, ", effects: ");
        p += _.effects.fmtDebug(out[p..out.len]);
        p = writeSlice(out, p, " }");
        return p;
    }
}

impl BitOrEffects for Style {
    pub fn bitorEffects(rhs: Effects): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: _.effects.insert(rhs),
            underline_col: _.underline_col,
        };
    }
}

impl BitOrAssignEffects for Style {
    pub fn bitorAssignEffects(*_, rhs: Effects) {
        _.effects = _.effects.insert(rhs);
    }
}

impl SubEffects for Style {
    pub fn subEffects(rhs: Effects): Style {
        return Style {
            fg: _.fg,
            bg: _.bg,
            effects: _.effects.remove(rhs),
            underline_col: _.underline_col,
        };
    }
}

impl SubAssignEffects for Style {
    pub fn subAssignEffects(*_, rhs: Effects) {
        _.effects = _.effects.remove(rhs);
    }
}

@cfg(FEATURE_STD)
impl AnsiWrite for Style {
    pub fn writeAnsi(out: []u8): usize {
        return _.writeTo(out);
    }
}

/// Display adapter for rendering a `Style` via per-component ANSI escape codes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StyleDisplay {
    pub style: Style,

    /// Construct a `StyleDisplay` wrapper.
    pub static fn new(style: Style): StyleDisplay {
        return StyleDisplay { style: style };
    }
}

impl Default for StyleDisplay {
    pub static fn defaultValue(): StyleDisplay {
        return StyleDisplay { style: Style.new() };
    }
}

impl Display for StyleDisplay {
    pub fn fmtDisplay(out: []u8): usize {
        return _.style.fmtTo(out);
    }
}

// ============================================================================
// Stylesheet & Palette Conversion Utilities (anstyle Ecosystem Interop)
// ============================================================================

/// Convert an xterm-256 palette index (`0..=255`) into its approximate 24-bit `RgbColor`.
///
/// - `0..16`: Standard ANSI 16-color palette RGB approximation.
/// - `16..232`: Standard 6x6x6 RGB cube (`0, 95, 135, 175, 215, 255`).
/// - `232..=255`: 24-step grayscale ramp (`8 + 10 * (idx - 232)`).
pub fn ansi256ToRgb(color: Ansi256Color): RgbColor {
    const idx = color.code;
    if (idx < 16) {
        switch (idx) {
            0 => { return RgbColor.new(0, 0, 0); },
            1 => { return RgbColor.new(128, 0, 0); },
            2 => { return RgbColor.new(0, 128, 0); },
            3 => { return RgbColor.new(128, 128, 0); },
            4 => { return RgbColor.new(0, 0, 128); },
            5 => { return RgbColor.new(128, 0, 128); },
            6 => { return RgbColor.new(0, 128, 128); },
            7 => { return RgbColor.new(192, 192, 192); },
            8 => { return RgbColor.new(128, 128, 128); },
            9 => { return RgbColor.new(255, 0, 0); },
            10 => { return RgbColor.new(0, 255, 0); },
            11 => { return RgbColor.new(255, 255, 0); },
            12 => { return RgbColor.new(0, 0, 255); },
            13 => { return RgbColor.new(255, 0, 255); },
            14 => { return RgbColor.new(0, 255, 255); },
            else => { return RgbColor.new(255, 255, 255); },
        }
    }
    if (idx < 232) {
        const c = idx - 16;
        const rIdx: u8 = c / 36;
        const gIdx: u8 = (c / 6) % 6;
        const bIdx: u8 = c % 6;
        const r: u8 = if (rIdx == 0) 0 else 55 + rIdx * 40;
        const g: u8 = if (gIdx == 0) 0 else 55 + gIdx * 40;
        const b: u8 = if (bIdx == 0) 0 else 55 + bIdx * 40;
        return RgbColor.new(r, g, b);
    }
    const gray: u8 = 8 + (idx - 232) * 10;
    return RgbColor.new(gray, gray, gray);
}

/// Convert a 24-bit `RgbColor` to the nearest xterm-256 `Ansi256Color` index.
pub fn rgbToAnsi256(color: RgbColor): Ansi256Color {
    if (color.r_val == color.g_val && color.g_val == color.b_val) {
        if (color.r_val < 8) {
            return Ansi256Color.new(16);
        }
        if (color.r_val > 248) {
            return Ansi256Color.new(231);
        }
        const grayStep: u16 = ((u16(color.r_val) - 8) * 24) / 247;
        return Ansi256Color.new(u8(232 + grayStep));
    }
    const rStep: u16 = (u16(color.r_val) * 5) / 255;
    const gStep: u16 = (u16(color.g_val) * 5) / 255;
    const bStep: u16 = (u16(color.b_val) * 5) / 255;
    const code: u16 = 16 + (36 * rStep) + (6 * gStep) + bStep;
    return Ansi256Color.new(u8(code));
}

/// Convert a 24-bit `RgbColor` to the nearest 4-bit `AnsiColor` using Euclidean distance in RGB space.
pub fn rgbToAnsi16(color: RgbColor): AnsiColor {
    let bestIdx: u8 = 0;
    let bestDist: u32 = 0xFFFFFFFF;
    let i: u8 = 0;
    while (i < 16) {
        const refRgb = ansi256ToRgb(Ansi256Color.new(i));
        const dr: i32 = i32(color.r_val) - i32(refRgb.r_val);
        const dg: i32 = i32(color.g_val) - i32(refRgb.g_val);
        const db: i32 = i32(color.b_val) - i32(refRgb.b_val);
        const dist: u32 = u32(dr * dr + dg * dg + db * db);
        if (dist < bestDist) {
            bestDist = dist;
            bestIdx = i;
        }
        i += 1;
    }
    return AnsiColor.fromIndex(bestIdx) ?? AnsiColor.Black;
}

/// Downgrade any `Color` to a 4-bit `AnsiColor` (lossy conversion for legacy 16-color terminals).
pub fn colorToAnsi16(color: Color): AnsiColor? {
    if (color.kind == COLOR_NONE) {
        return null;
    }
    if (color.kind == COLOR_ANSI16) {
        return AnsiColor.fromIndex(color.r);
    }
    if (color.kind == COLOR_ANSI256) {
        const direct = AnsiColor.fromIndex(color.r);
        if (direct != null) {
            return direct;
        }
        const rgb = ansi256ToRgb(Ansi256Color.new(color.r));
        return rgbToAnsi16(rgb);
    }
    return rgbToAnsi16(RgbColor.new(color.r, color.g, color.b));
}

/// Downgrade any `Color` to an 8-bit `Ansi256Color`.
pub fn colorToAnsi256(color: Color): Ansi256Color? {
    if (color.kind == COLOR_NONE) {
        return null;
    }
    if (color.kind == COLOR_ANSI16 || color.kind == COLOR_ANSI256) {
        return Ansi256Color.new(color.r);
    }
    return rgbToAnsi256(RgbColor.new(color.r, color.g, color.b));
}

/// Upgrade any `Color` to a 24-bit `RgbColor`.
pub fn colorToRgb(color: Color): RgbColor? {
    if (color.kind == COLOR_NONE) {
        return null;
    }
    if (color.kind == COLOR_RGB) {
        return RgbColor.new(color.r, color.g, color.b);
    }
    return ansi256ToRgb(Ansi256Color.new(color.r));
}

/// Merge two `Style` values: fields set on `overlay` override fields on `base`,
/// and `effects` are combined via bitwise OR.
pub fn mergeStyles(base: Style, overlay: Style): Style {
    const fg = if (overlay.fg.kind != COLOR_NONE) overlay.fg else base.fg;
    const bg = if (overlay.bg.kind != COLOR_NONE) overlay.bg else base.bg;
    const ul = if (overlay.underline_col.kind != COLOR_NONE) overlay.underline_col else base.underline_col;
    const eff = base.effects.insert(overlay.effects);
    return Style {
        fg: fg,
        bg: bg,
        effects: eff,
        underline_col: ul,
    };
}

/// Format a styled text span using Rust `anstyle` per-component rendering (`{style}{text}{style:#}`).
pub fn renderStyledSpan(style: Style, text: string, out: []u8): usize {
    if (out.len == 0) {
        return 0;
    }
    let p: usize = style.fmtTo(out);
    p = writeSlice(out, p, text);
    if (p < out.len) {
        p += style.fmtAlternate(out[p..out.len], true);
    }
    return p;
}

/// Fixed-buffer ANSI writer for composing multiple styled fragments without heap allocation.
@cfg(FEATURE_STD)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StyledWriter {
    pub written: usize,

    /// Create a new `StyledWriter` starting at offset 0.
    pub static fn new(): StyledWriter {
        return StyledWriter { written: 0 };
    }

    /// Write a `Style` opening escape sequence into `out`.
    pub fn pushStyle(*_, style: Style, out: []u8): usize {
        if (_.written >= out.len) {
            return 0;
        }
        const n = style.writeTo(out[_.written..out.len]);
        _.written += n;
        return n;
    }

    /// Write raw text into `out`.
    pub fn pushText(*_, text: string, out: []u8): usize {
        const before = _.written;
        _.written = writeSlice(out, _.written, text);
        return _.written - before;
    }

    /// Write an elided `Style` reset sequence into `out`.
    pub fn pushStyleReset(*_, style: Style, out: []u8): usize {
        if (_.written >= out.len) {
            return 0;
        }
        const n = style.writeResetTo(out[_.written..out.len]);
        _.written += n;
        return n;
    }

    /// Write an unconditional `Reset` (`ESC[0m`) into `out`.
    pub fn pushReset(*_, out: []u8): usize {
        if (_.written >= out.len) {
            return 0;
        }
        const n = Reset.new().renderInto(out[_.written..out.len]);
        _.written += n;
        return n;
    }

    /// Write a complete styled span (`style + text + reset`) into `out`.
    pub fn pushSpan(*_, style: Style, text: string, out: []u8): usize {
        const before = _.written;
        const _s = _.pushStyle(style, out);
        const _t = _.pushText(text, out);
        const _r = _.pushStyleReset(style, out);
        return _.written - before;
    }

    /// Return the total number of bytes written so far.
    pub fn len(): usize {
        return _.written;
    }

    /// Reset the write cursor to 0.
    pub fn clear(*_) {
        _.written = 0;
    }
}
