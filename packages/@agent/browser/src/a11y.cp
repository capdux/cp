// @agent/browser/a11y — Accessibility Semantic Utilities, Unicode Text Normalization,
// Native Control Recognition & Set-of-Marks (SoM) JSON Serialization.
//
// Complements `semanticDom.cp` without duplicating geometric pruning or locator healing:
//   1. Unicode whitespace / NBSP / zero-width / isolated emoji-decorator normalization
//      (`normalizeAxText`, `foldAxText`, `clipAxText`) inspired by browser-use `ax.py`.
//   2. Native browser widget recognition (`NativeControlKind`, `classifyNativeControl`,
//      `isValidNativeControlValue`) for date/time/month/week/color/range/select/file controls.
//   3. AX interactive/block role predicates & Set-of-Marks (SoM) JSON rendering bridging
//      both lightweight `SomBoxEntry` and `semanticDom.cp`'s `SomAnnotation`.
//
// 100% Pure-CP, Zero-FFI, Zero `unsafe`, Strict-RAII (`~init()` / `deinit()`), 0 leaks.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { SomAnnotation } from "./semanticDom.cp";

pub err A11yError {
    OutOfMemory,
}

// ============================================================================
// 1. ASCII & UTF-8 Decoding Helpers
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C;
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn trimAscii(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn isLoneSurrogateEscape(s: []const u8, pos: usize): bool {
    if (pos + 6 > s.len) return false;
    if (s[pos] != '\\' || (s[pos + 1] != 'u' && s[pos + 1] != 'U')) return false;
    const h0 = toLowerAscii(s[pos + 2]);
    const h1 = toLowerAscii(s[pos + 3]);
    if (h0 != 'd') return false;
    if (!(h1 == '8' || h1 == '9' || h1 == 'a' || h1 == 'b' || h1 == 'c' || h1 == 'd' || h1 == 'e' || h1 == 'f')) {
        return false;
    }
    return isHexDigit(s[pos + 4]) && isHexDigit(s[pos + 5]);
}

struct DecodedCp {
    cp: u32 = 0,
    byte_len: usize = 1,
    valid: bool = false,
}

/// Decodes one UTF-8 scalar value at `s[pos..]`. Returns `valid = false` for
/// malformed sequences or raw UTF-16 surrogates (`U+D800`..`U+DFFF`).
fn decodeUtf8At(s: []const u8, pos: usize): DecodedCp {
    const b0 = s[pos];
    if (b0 < 0x80) {
        return DecodedCp { cp: @as(u32, b0), byte_len: 1, valid: true };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 2 <= s.len) {
        const b1 = s[pos + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp: u32 = (@as(u32, b0 & 0x1F) << 6) | @as(u32, b1 & 0x3F);
            if (cp >= 0x80) {
                return DecodedCp { cp: cp, byte_len: 2, valid: true };
            }
        }
        return DecodedCp { cp: 0, byte_len: 1, valid: false };
    }
    if ((b0 & 0xF0) == 0xE0 && pos + 3 <= s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp: u32 = (@as(u32, b0 & 0x0F) << 12)
                | (@as(u32, b1 & 0x3F) << 6)
                | @as(u32, b2 & 0x3F);
            // Detect raw UTF-8 encoded UTF-16 lone surrogate halves (0xD800..0xDFFF)
            if (cp >= 0xD800 && cp <= 0xDFFF) {
                return DecodedCp { cp: cp, byte_len: 3, valid: false };
            }
            if (cp >= 0x800) {
                return DecodedCp { cp: cp, byte_len: 3, valid: true };
            }
        }
        return DecodedCp { cp: 0, byte_len: 1, valid: false };
    }
    if ((b0 & 0xF8) == 0xF0 && pos + 4 <= s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        const b3 = s[pos + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp: u32 = (@as(u32, b0 & 0x07) << 18)
                | (@as(u32, b1 & 0x3F) << 12)
                | (@as(u32, b2 & 0x3F) << 6)
                | @as(u32, b3 & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                return DecodedCp { cp: cp, byte_len: 4, valid: true };
            }
        }
        return DecodedCp { cp: 0, byte_len: 1, valid: false };
    }
    return DecodedCp { cp: 0, byte_len: 1, valid: false };
}

fn isUnicodeSpaceCp(cp: u32): bool {
    if (cp == 0x20 || cp == 0x09 || cp == 0x0A || cp == 0x0D || cp == 0x0B || cp == 0x0C) {
        return true;
    }
    // NBSP (U+00A0), OGHAM SPACE (U+1680), EN/EM/HAIR spaces (U+2000..U+200A),
    // LINE/PARAGRAPH SEPARATOR (U+2028..U+2029), NNBSP (U+202F), MMSP (U+205F), IDEOGRAPHIC SPACE (U+3000)
    if (cp == 0x00A0 || cp == 0x1680 || cp == 0x202F || cp == 0x205F || cp == 0x3000) {
        return true;
    }
    if ((cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 || cp == 0x2029) {
        return true;
    }
    return false;
}

fn isZeroWidthInvisibleCp(cp: u32): bool {
    // Soft hyphen, ZWSP, ZWNJ, Word Joiner, BOM / ZWNBSP, Invisible times/separator
    return cp == 0x00AD
        || cp == 0x200B
        || cp == 0x200C
        || cp == 0x2060
        || cp == 0xFEFF;
}

fn isEmojiDecoratorCp(cp: u32): bool {
    // Variation Selectors (U+FE0E text, U+FE0F emoji), Combining Enclosing Keycap (U+20E3),
    // Emoji Fitzpatrick Skin Tone Modifiers (U+1F3FB..U+1F3FF), Tag chars (U+E0020..U+E007F)
    if (cp == 0xFE0E || cp == 0xFE0F || cp == 0x20E3) return true;
    if (cp >= 0x1F3FB && cp <= 0x1F3FF) return true;
    if (cp >= 0xE0020 && cp <= 0xE007F) return true;
    return false;
}

fn isEmojiBaseCp(cp: u32): bool {
    // Keycap bases ('0'..'9', '#', '*'), Dingbats/Misc Symbols (U+2600..U+27BF),
    // Arrows/Misc Tech (U+2300..U+23FF), Geometric/Misc (U+25A0..U+25FF),
    // Supplementary Plane Emoji blocks (U+1F000..U+1FAFF)
    if ((cp >= '0' && cp <= '9') || cp == '#' || cp == '*') return true;
    if (cp >= 0x2300 && cp <= 0x27BF) return true;
    if (cp >= 0x1F000 && cp <= 0x1FAFF) return true;
    return false;
}

fn hasFollowingEmojiBase(s: []const u8, pos: usize): bool {
    if (pos >= s.len) return false;
    const next = decodeUtf8At(s, pos);
    if (!next.valid) return false;
    return isEmojiBaseCp(next.cp);
}

fn normalizeAxTextImpl(alloc: std.mem.Allocator, raw: []const u8, fold_case: bool): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let pending_space = false;
    let started = false;
    let prev_was_emoji_base = false;

    let i: usize = 0;
    while (i < raw.len) {
        // Strip escaped lone UTF-16 surrogate halves (e.g. `\ud83d` from cut emoji)
        if (isLoneSurrogateEscape(raw, i)) {
            prev_was_emoji_base = false;
            i += 6;
            continue;
        }

        const dec_cp = decodeUtf8At(raw, i);
        if (!dec_cp.valid) {
            // Drop raw lone UTF-16 surrogates / malformed bytes cleanly
            prev_was_emoji_base = false;
            i += dec_cp.byte_len;
            continue;
        }

        const cp = dec_cp.cp;
        const step = dec_cp.byte_len;

        // 1. Strip invisible zero-width & BOM characters (U+200B, U+200C, U+FEFF, U+2060, U+00AD)
        if (isZeroWidthInvisibleCp(cp)) {
            i += step;
            continue;
        }

        // 2. Collapse ASCII whitespace + NBSP (U+00A0, U+202F) + Unicode spaces into single space
        if (isUnicodeSpaceCp(cp)) {
            if (started) {
                pending_space = true;
            }
            prev_was_emoji_base = false;
            i += step;
            continue;
        }

        // 3. Handle ZWJ (U+200D): retain only when actively joining two emoji bases
        if (cp == 0x200D) {
            if (prev_was_emoji_base && !pending_space && hasFollowingEmojiBase(raw, i + step)) {
                out.appendSlice(raw[i .. i + step]) catch return A11yError.OutOfMemory;
            }
            prev_was_emoji_base = false;
            i += step;
            continue;
        }

        // 4. Normalize isolated emoji decorators (variation selectors U+FE0E/U+FE0F,
        //    skin-tone modifiers U+1F3FB..U+1F3FF, keycap U+20E3): drop when isolated.
        if (isEmojiDecoratorCp(cp)) {
            if (prev_was_emoji_base && !pending_space) {
                out.appendSlice(raw[i .. i + step]) catch return A11yError.OutOfMemory;
                // Allow chained decorators (e.g. emoji + skin-tone or keycap sequence)
            }
            i += step;
            continue;
        }

        if (pending_space && started) {
            out.appendByte(' ') catch return A11yError.OutOfMemory;
            pending_space = false;
        }

        if (fold_case && step == 1) {
            out.appendByte(toLowerAscii(raw[i])) catch return A11yError.OutOfMemory;
        } else {
            out.appendSlice(raw[i .. i + step]) catch return A11yError.OutOfMemory;
        }

        started = true;
        prev_was_emoji_base = isEmojiBaseCp(cp);
        i += step;
    }

    return out;
}

/// Normalizes AX tree text: strips zero-width/BOM characters (`U+200B`, `U+FEFF`, etc.),
/// folds NBSP (`U+00A0`, `U+202F`) and consecutive whitespace runs into single ASCII spaces,
/// trims leading/trailing whitespace, and removes isolated emoji decorators / lone surrogates
/// while preserving valid emoji sequences and letter casing.
pub fn normalizeAxText(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes! {
    return normalizeAxTextImpl(alloc, raw, false);
}

/// Matching-oriented AX text normalizer: applies `normalizeAxText` and folds ASCII
/// letters to lowercase for deterministic substring / equality checks.
pub fn foldAxText(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes! {
    return normalizeAxTextImpl(alloc, raw, true);
}

/// UTF-8 safe clipping helper appending `"..."` when `raw` exceeds `max_bytes`.
pub fn clipAxText(alloc: std.mem.Allocator, raw: []const u8, max_bytes: usize): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (max_bytes == 0 || raw.len == 0) return out;
    if (raw.len <= max_bytes) {
        out.appendSlice(raw) catch return A11yError.OutOfMemory;
        return out;
    }

    const ellipsis = "...";
    if (max_bytes <= ellipsis.len) {
        let cut: usize = 0;
        while (cut < raw.len) {
            const d = decodeUtf8At(raw, cut);
            if (cut + d.byte_len > max_bytes) break;
            cut += d.byte_len;
        }
        out.appendSlice(raw[0..cut]) catch return A11yError.OutOfMemory;
        return out;
    }

    const body_limit = max_bytes - ellipsis.len;
    let cut: usize = 0;
    while (cut < raw.len) {
        const d = decodeUtf8At(raw, cut);
        if (cut + d.byte_len > body_limit) break;
        cut += d.byte_len;
    }
    out.appendSlice(raw[0..cut]) catch return A11yError.OutOfMemory;
    out.appendSlice(ellipsis) catch return A11yError.OutOfMemory;
    return out;
}

// ============================================================================
// 2. Native Browser Control Recognition (Date/Time/Color/Range/Select/File)
// ============================================================================

/// Native browser widgets whose internal shadow DOM / OS pickers require direct
/// value assignment or specialized CDP handling instead of raw click+keystroke.
pub enum NativeControlKind: u8 {
    None = 0,
    Date = 1,
    Time = 2,
    DateTimeLocal = 3,
    Month = 4,
    Week = 5,
    Color = 6,
    Range = 7,
    Select = 8,
    File = 9,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .Date => "date",
            .Time => "time",
            .DateTimeLocal => "datetime-local",
            .Month => "month",
            .Week => "week",
            .Color => "color",
            .Range => "range",
            .Select => "select",
            .File => "file",
        };
    }

    pub fn isDateOrTime(): bool {
        return switch (_) {
            .Date, .Time, .DateTimeLocal, .Month, .Week => true,
            else => false,
        };
    }

    /// True when the widget should be updated via programmatic value/input/change
    /// dispatch rather than clicking into OS-rendered sub-widgets.
    pub fn requiresDirectValueSet(): bool {
        return switch (_) {
            .Date, .Time, .DateTimeLocal, .Month, .Week, .Color, .Range, .Select => true,
            else => false,
        };
    }

    /// Returns the expected canonical input format hint for LLM/agent prompting.
    pub fn expectedFormatHint(): []const u8 {
        return switch (_) {
            .None => "",
            .Date => "YYYY-MM-DD",
            .Time => "HH:MM",
            .DateTimeLocal => "YYYY-MM-DDTHH:MM",
            .Month => "YYYY-MM",
            .Week => "YYYY-Www",
            .Color => "#RRGGBB",
            .Range => "numeric",
            .Select => "option_label_or_value",
            .File => "file_path",
        };
    }
}

/// Classifies a DOM element (`tag`, `input_type`) and/or AX role into a `NativeControlKind`.
pub fn classifyNativeControl(
    tag: []const u8,
    input_type: []const u8,
    ax_role: []const u8,
): NativeControlKind {
    const t = trimAscii(tag);
    const ty = trimAscii(input_type);
    const r = trimAscii(ax_role);

    if (eqlIgnoreCase(t, "select")) {
        return NativeControlKind.Select;
    }

    if (t.len == 0 || eqlIgnoreCase(t, "input")) {
        if (eqlIgnoreCase(ty, "date")) return NativeControlKind.Date;
        if (eqlIgnoreCase(ty, "time")) return NativeControlKind.Time;
        if (eqlIgnoreCase(ty, "datetime-local")) return NativeControlKind.DateTimeLocal;
        if (eqlIgnoreCase(ty, "month")) return NativeControlKind.Month;
        if (eqlIgnoreCase(ty, "week")) return NativeControlKind.Week;
        if (eqlIgnoreCase(ty, "color")) return NativeControlKind.Color;
        if (eqlIgnoreCase(ty, "range")) return NativeControlKind.Range;
        if (eqlIgnoreCase(ty, "file")) return NativeControlKind.File;
    }

    // Fallback to Chrome/ARIA Accessibility Tree native widget roles (`ax.py` NATIVE_INPUTS)
    if (eqlIgnoreCase(r, "Date")) return NativeControlKind.Date;
    if (eqlIgnoreCase(r, "InputTime")) return NativeControlKind.Time;
    if (eqlIgnoreCase(r, "DateTime")) return NativeControlKind.DateTimeLocal;
    if (eqlIgnoreCase(r, "ColorWell")) return NativeControlKind.Color;
    if (eqlIgnoreCase(r, "slider")) return NativeControlKind.Range;
    if (eqlIgnoreCase(r, "MenuListPopup")) return NativeControlKind.Select;

    return NativeControlKind.None;
}

/// Returns true if the element is a native special control (date/time/month/week/color/range/select/file).
pub fn isNativeSpecialControl(
    tag: []const u8,
    input_type: []const u8,
    ax_role: []const u8,
): bool {
    return classifyNativeControl(tag, input_type, ax_role) != NativeControlKind.None;
}

fn parseTwoDigits(s: []const u8, pos: usize): u8? {
    if (pos + 2 > s.len) return null;
    if (!isAsciiDigit(s[pos]) || !isAsciiDigit(s[pos + 1])) return null;
    return (s[pos] - '0') * 10 + (s[pos + 1] - '0');
}

fn hasFourDigits(s: []const u8, pos: usize): bool {
    if (pos + 4 > s.len) return false;
    return isAsciiDigit(s[pos])
        && isAsciiDigit(s[pos + 1])
        && isAsciiDigit(s[pos + 2])
        && isAsciiDigit(s[pos + 3]);
}

fn isValidDatePrefix(s: []const u8): bool {
    if (s.len < 10) return false;
    if (!hasFourDigits(s, 0) || s[4] != '-' || s[7] != '-') return false;
    const mm = parseTwoDigits(s, 5) ?? return false;
    const dd = parseTwoDigits(s, 8) ?? return false;
    return mm >= 1 && mm <= 12 && dd >= 1 && dd <= 31;
}

fn isValidTimeSlice(s: []const u8): bool {
    if (s.len != 5 && s.len != 8) return false;
    if (s[2] != ':') return false;
    const hh = parseTwoDigits(s, 0) ?? return false;
    const mi = parseTwoDigits(s, 3) ?? return false;
    if (hh > 23 || mi > 59) return false;
    if (s.len == 8) {
        if (s[5] != ':') return false;
        const ss = parseTwoDigits(s, 6) ?? return false;
        if (ss > 59) return false;
    }
    return true;
}

fn isValidNumericSlice(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[0] == '-' || s[0] == '+') {
        i = 1;
        if (i >= s.len) return false;
    }
    let has_digit = false;
    let seen_dot = false;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isAsciiDigit(c)) {
            has_digit = true;
        } else if (c == '.' && !seen_dot) {
            seen_dot = true;
        } else {
            return false;
        }
    }
    return has_digit;
}

/// Validates whether `value` matches the canonical HTML5 format required for `kind`.
pub fn isValidNativeControlValue(kind: NativeControlKind, value: []const u8): bool {
    return switch (kind) {
        .None => true,
        .Date => value.len == 10 && isValidDatePrefix(value),
        .Time => isValidTimeSlice(value),
        .DateTimeLocal => (value.len == 16 || value.len == 19)
            && isValidDatePrefix(value)
            && (value[10] == 'T' || value[10] == 't')
            && isValidTimeSlice(value[11..]),
        .Month => {
            if (value.len != 7 || !hasFourDigits(value, 0) || value[4] != '-') return false;
            const mm = parseTwoDigits(value, 5) ?? return false;
            return mm >= 1 && mm <= 12;
        },
        .Week => {
            if (value.len != 8 || !hasFourDigits(value, 0) || value[4] != '-') return false;
            if (value[5] != 'W' && value[5] != 'w') return false;
            const ww = parseTwoDigits(value, 6) ?? return false;
            return ww >= 1 && ww <= 53;
        },
        .Color => {
            if (value.len != 7 || value[0] != '#') return false;
            let k: usize = 1;
            while (k < 7) : (k += 1) {
                if (!isHexDigit(value[k])) return false;
            }
            return true;
        },
        .Range => isValidNumericSlice(value),
        .Select, .File => value.len > 0,
    };
}

// ============================================================================
// 3. AX Role Predicates, Compression Ratio & Set-of-Marks (SoM) JSON Helpers
// ============================================================================

/// Returns true for interactive ARIA/AX roles (matching `browser-use` `ax.py` `CONTROLS`).
pub fn isAxInteractiveRole(role: []const u8): bool {
    const r = trimAscii(role);
    if (r.len == 0) return false;
    return eqlIgnoreCase(r, "button")
        || eqlIgnoreCase(r, "link")
        || eqlIgnoreCase(r, "textbox")
        || eqlIgnoreCase(r, "searchbox")
        || eqlIgnoreCase(r, "combobox")
        || eqlIgnoreCase(r, "listbox")
        || eqlIgnoreCase(r, "option")
        || eqlIgnoreCase(r, "checkbox")
        || eqlIgnoreCase(r, "radio")
        || eqlIgnoreCase(r, "switch")
        || eqlIgnoreCase(r, "slider")
        || eqlIgnoreCase(r, "spinbutton")
        || eqlIgnoreCase(r, "tab")
        || eqlIgnoreCase(r, "menuitem")
        || eqlIgnoreCase(r, "menuitemcheckbox")
        || eqlIgnoreCase(r, "menuitemradio")
        || eqlIgnoreCase(r, "treeitem");
}

/// Returns true for block-boundary AX roles whose child text should stay grouped on one line.
pub fn isAxBlockRole(role: []const u8): bool {
    const r = trimAscii(role);
    if (r.len == 0) return false;
    return eqlIgnoreCase(r, "paragraph")
        || eqlIgnoreCase(r, "listitem")
        || eqlIgnoreCase(r, "row")
        || eqlIgnoreCase(r, "LabelText");
}

/// Computes compression ratio percentage vs. a raw HTML byte count.
pub fn computeCompressionPct(raw_html_bytes: usize, compact_bytes: usize): u32 {
    if (raw_html_bytes == 0 || compact_bytes >= raw_html_bytes) {
        return 0;
    }
    const saved: u64 = @as(u64, raw_html_bytes - compact_bytes);
    return @intCast((saved * 100) / @as(u64, raw_html_bytes));
}

/// Integer screen-space bounding box for lightweight Set-of-Marks (SoM) overlays.
pub struct BoundingBox {
    pub x: i32 = 0,
    pub y: i32 = 0,
    pub w: i32 = 0,
    pub h: i32 = 0,
}

/// Maps a stable `ref_id` (`[1]`, `[2]`, ...) and role tag to integer layout geometry.
pub struct SomBoxEntry {
    pub ref_id: u32 = 0,
    pub role: []const u8 = "",
    pub bbox: BoundingBox = BoundingBox {},
}

fn appendJsonEscaped(out: *OwnedBytes, src: []const u8): void! {
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const ch = src[i];
        if (ch == '"') {
            out.appendSlice("\\\"") catch return A11yError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice("\\\\") catch return A11yError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return A11yError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice("\\r") catch return A11yError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice("\\t") catch return A11yError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return A11yError.OutOfMemory;
        }
    }
}

/// Renders lightweight Set-of-Marks (SoM) bounding-box annotations as JSON
/// for visual overlay rendering and console streaming.
pub fn renderSomAnnotationsJson(
    alloc: std.mem.Allocator,
    boxes: []const SomBoxEntry,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendByte('[') catch return A11yError.OutOfMemory;
    let i: usize = 0;
    while (i < boxes.len) : (i += 1) {
        if (i > 0) {
            out.appendByte(',') catch return A11yError.OutOfMemory;
        }
        const b = boxes[i];
        out.appendFmt("{{\"ref_id\":{d},\"role\":\"", .{b.ref_id}) catch return A11yError.OutOfMemory;
        appendJsonEscaped(*out, b.role)?;
        out.appendFmt(
            "\",\"x\":{d},\"y\":{d},\"w\":{d},\"h\":{d}}}",
            .{ b.bbox.x, b.bbox.y, b.bbox.w, b.bbox.h },
        ) catch return A11yError.OutOfMemory;
    }
    out.appendByte(']') catch return A11yError.OutOfMemory;
    return out;
}

/// Renders `semanticDom.cp`'s `SomAnnotation` array directly into overlay JSON,
/// avoiding duplicate bounding-box conversion boilerplate.
pub fn renderSemanticSomJson(
    alloc: std.mem.Allocator,
    annotations: []const SomAnnotation,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendByte('[') catch return A11yError.OutOfMemory;
    let i: usize = 0;
    while (i < annotations.len) : (i += 1) {
        if (i > 0) {
            out.appendByte(',') catch return A11yError.OutOfMemory;
        }
        const a = annotations[i];
        const xi: i32 = @intFromFloat(@round(a.bounds.x));
        const yi: i32 = @intFromFloat(@round(a.bounds.y));
        const wi: i32 = @intFromFloat(@round(a.bounds.width));
        const hi: i32 = @intFromFloat(@round(a.bounds.height));
        out.appendFmt("{{\"ref_id\":{d},\"role\":\"", .{a.mark_id}) catch return A11yError.OutOfMemory;
        appendJsonEscaped(*out, a.role)?;
        out.appendFmt(
            "\",\"x\":{d},\"y\":{d},\"w\":{d},\"h\":{d}}}",
            .{ xi, yi, wi, hi },
        ) catch return A11yError.OutOfMemory;
    }
    out.appendByte(']') catch return A11yError.OutOfMemory;
    return out;
}
