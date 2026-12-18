// packages/utoipa-gen/src/text_buf.cp — Text/JSON codegen buffer, case converters, and doc-comment parser
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/doc_comment.rs & string/token utilities)

import { CpVec } from "cap:col";

/// Growable byte buffer for OpenAPI JSON emission, Rust/CP codegen, and string transforms.
pub struct TextBuf {
    pub bytes: CpVec<u8>;

    pub static fn new(): TextBuf {
        return TextBuf { bytes: CpVec<u8>.new() };
    }

    pub fn deinit(*_) {
        _.bytes.deinit();
    }

    pub fn clear(*_) {
        _.bytes.clear();
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn asSlice(): string {
        return _.bytes.data[0.._.bytes.len];
    }

    pub fn pushByte(*_, b: u8) {
        _.bytes.push(b);
    }

    pub fn pushStr(*_, s: string) {
        let i: usize = 0;
        while (i < s.len) {
            _.bytes.push(s[i]);
            i += 1;
        }
    }

    pub fn pushLine(*_, s: string) {
        _.pushStr(s);
        _.pushByte(10);
    }

    pub fn pushIndent(*_, spaces: usize) {
        let i: usize = 0;
        while (i < spaces) {
            _.bytes.push(32);
            i += 1;
        }
    }

    pub fn pushUsize(*_, n: usize) {
        if (n == 0) {
            _.bytes.push(48);
            return;
        }
        let digits = CpVec<u8>.new();
        defer digits.deinit();
        let v = n;
        while (v > 0) {
            digits.push((48 + (v % 10)) as u8);
            v = v / 10;
        }
        let i = digits.len;
        while (i > 0) {
            i -= 1;
            _.bytes.push(digits.data[i]);
        }
    }

    pub fn pushI64(*_, n: i64) {
        if (n < 0) {
            _.bytes.push(45);
            let mag: usize = (0 - n) as usize;
            _.pushUsize(mag);
            return;
        }
        _.pushUsize(n as usize);
    }

    pub fn pushBool(*_, b: bool) {
        if (b) {
            _.pushStr("true");
        } else {
            _.pushStr("false");
        }
    }

    /// Appends a JSON-escaped quoted string literal `"..."`.
    pub fn pushJsonString(*_, s: string) {
        _.bytes.push(34);
        let i: usize = 0;
        while (i < s.len) {
            let c = s[i];
            if (c == 34) {
                _.pushStr("\\\"");
            } else if (c == 92) {
                _.pushStr("\\\\");
            } else if (c == 10) {
                _.pushStr("\\n");
            } else if (c == 13) {
                _.pushStr("\\r");
            } else if (c == 9) {
                _.pushStr("\\t");
            } else {
                _.bytes.push(c);
            }
            i += 1;
        }
        _.bytes.push(34);
    }

    /// Appends `"key": "value"` JSON field pair.
    pub fn pushJsonKvStr(*_, key: string, val: string, comma: bool) {
        if (comma) {
            _.pushStr(", ");
        }
        _.pushJsonString(key);
        _.pushStr(": ");
        _.pushJsonString(val);
    }

    /// Appends `"key": true|false` JSON field pair.
    pub fn pushJsonKvBool(*_, key: string, val: bool, comma: bool) {
        if (comma) {
            _.pushStr(", ");
        }
        _.pushJsonString(key);
        _.pushStr(": ");
        _.pushBool(val);
    }

    /// Appends `"key": <i64>` JSON field pair.
    pub fn pushJsonKvI64(*_, key: string, val: i64, comma: bool) {
        if (comma) {
            _.pushStr(", ");
        }
        _.pushJsonString(key);
        _.pushStr(": ");
        _.pushI64(val);
    }

    /// Appends `"key": <usize>` JSON field pair.
    pub fn pushJsonKvUsize(*_, key: string, val: usize, comma: bool) {
        if (comma) {
            _.pushStr(", ");
        }
        _.pushJsonString(key);
        _.pushStr(": ");
        _.pushUsize(val);
    }
}

/// Checks exact string equality.
pub fn strEq(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Checks if `haystack` starts with `prefix`.
pub fn strStartsWith(haystack: string, prefix: string): bool {
    if (prefix.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (haystack[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Checks if `haystack` ends with `suffix`.
pub fn strEndsWith(haystack: string, suffix: string): bool {
    if (suffix.len > haystack.len) {
        return false;
    }
    let off = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (haystack[off + i] != suffix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Finds first occurrence of `needle` inside `haystack`, or null.
pub fn strFind(haystack: string, needle: string): usize? {
    if (needle.len == 0) {
        return 0;
    }
    if (needle.len > haystack.len) {
        return null;
    }
    let limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) {
        let j: usize = 0;
        let ok = true;
        while (j < needle.len) {
            if (haystack[i + j] != needle[j]) {
                ok = false;
                break;
            }
            j += 1;
        }
        if (ok) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Checks if `haystack` contains `needle`.
pub fn strContains(haystack: string, needle: string): bool {
    return strFind(haystack, needle) != null;
}

/// Trims leading and trailing ASCII whitespace (` `, `\t`, `\r`, `\n`).
pub fn trimAscii(s: string): string {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

pub fn isAsciiSpace(b: u8): bool {
    return b == 32 || b == 9 || b == 10 || b == 13;
}

pub fn isAsciiUpper(b: u8): bool {
    return b >= 65 && b <= 90;
}

pub fn isAsciiLower(b: u8): bool {
    return b >= 97 && b <= 122;
}

pub fn isAsciiDigit(b: u8): bool {
    return b >= 48 && b <= 57;
}

pub fn isAsciiIdentChar(b: u8): bool {
    return isAsciiUpper(b) || isAsciiLower(b) || isAsciiDigit(b) || b == 95;
}

pub fn toAsciiLower(b: u8): u8 {
    if (isAsciiUpper(b)) {
        return b + 32;
    }
    return b;
}

pub fn toAsciiUpper(b: u8): u8 {
    if (isAsciiLower(b)) {
        return b - 32;
    }
    return b;
}

/// Splits a string by a top-level delimiter byte, respecting `()`, `[]`, `{}`, `<>`, and `"..."`.
pub fn splitTopLevel(input: string, delim: u8): CpVec<string> {
    let parts = CpVec<string>.new();
    let start: usize = 0;
    let i: usize = 0;
    let paren: usize = 0;
    let bracket: usize = 0;
    let brace: usize = 0;
    let angle: usize = 0;
    let in_str = false;

    while (i < input.len) {
        let c = input[i];
        if (in_str) {
            if (c == 92 && i + 1 < input.len) {
                i += 2;
                continue;
            }
            if (c == 34) {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (c == 34) {
            in_str = true;
        } else if (c == 40) {
            paren += 1;
        } else if (c == 41 && paren > 0) {
            paren -= 1;
        } else if (c == 91) {
            bracket += 1;
        } else if (c == 93 && bracket > 0) {
            bracket -= 1;
        } else if (c == 123) {
            brace += 1;
        } else if (c == 125 && brace > 0) {
            brace -= 1;
        } else if (c == 60) {
            angle += 1;
        } else if (c == 62 && angle > 0) {
            angle -= 1;
        } else if (c == delim && paren == 0 && bracket == 0 && brace == 0 && angle == 0) {
            parts.push(trimAscii(input[start..i]));
            start = i + 1;
        }
        i += 1;
    }
    if (start <= input.len) {
        let tail = trimAscii(input[start..input.len]);
        if (tail.len > 0 || parts.len > 0) {
            parts.push(tail);
        }
    }
    return parts;
}

/// Strips surrounding double quotes `"..."` if present.
pub fn unquote(s: string): string {
    let t = trimAscii(s);
    if (t.len >= 2 && t[0] == 34 && t[t.len - 1] == 34) {
        return t[1..t.len - 1];
    }
    return t;
}

/// Parses a signed decimal integer string, returning null on invalid input.
pub fn parseI64(s: string): i64? {
    let t = trimAscii(s);
    if (t.len == 0) {
        return null;
    }
    let neg = false;
    let i: usize = 0;
    if (t[0] == 45) {
        neg = true;
        i = 1;
    } else if (t[0] == 43) {
        i = 1;
    }
    if (i >= t.len) {
        return null;
    }
    let acc: i64 = 0;
    while (i < t.len) {
        if (!isAsciiDigit(t[i])) {
            return null;
        }
        acc = acc * 10 + ((t[i] - 48) as i64);
        i += 1;
    }
    if (neg) {
        return 0 - acc;
    }
    return acc;
}

/// Parses an unsigned decimal integer string, returning null on invalid input.
pub fn parseUsize(s: string): usize? {
    let t = trimAscii(s);
    if (t.len == 0) {
        return null;
    }
    let acc: usize = 0;
    let i: usize = 0;
    while (i < t.len) {
        if (!isAsciiDigit(t[i])) {
            return null;
        }
        acc = acc * 10 + ((t[i] - 48) as usize);
        i += 1;
    }
    return acc;
}

/// Extracts words from an identifier (handling `snake_case`, `camelCase`, `PascalCase`, `kebab-case`)
/// and writes them transformed into `out` according to a target case convention.
pub fn convertToLowerCase(input: string, out: *TextBuf) {
    out.clear();
    let i: usize = 0;
    while (i < input.len) {
        out.pushByte(toAsciiLower(input[i]));
        i += 1;
    }
}

pub fn convertToUpperCase(input: string, out: *TextBuf) {
    out.clear();
    let i: usize = 0;
    while (i < input.len) {
        out.pushByte(toAsciiUpper(input[i]));
        i += 1;
    }
}

pub fn convertToSnakeCase(input: string, out: *TextBuf) {
    out.clear();
    let i: usize = 0;
    while (i < input.len) {
        let c = input[i];
        if (c == 45 || c == 32) {
            out.pushByte(95);
        } else if (isAsciiUpper(c)) {
            if (i > 0 && input[i - 1] != 95 && input[i - 1] != 45 && !isAsciiUpper(input[i - 1])) {
                out.pushByte(95);
            }
            out.pushByte(toAsciiLower(c));
        } else {
            out.pushByte(c);
        }
        i += 1;
    }
}

pub fn convertToScreamingSnakeCase(input: string, out: *TextBuf) {
    let tmp = TextBuf.new();
    defer tmp.deinit();
    convertToSnakeCase(input, *tmp);
    convertToUpperCase(tmp.asSlice(), out);
}

pub fn convertToKebabCase(input: string, out: *TextBuf) {
    let tmp = TextBuf.new();
    defer tmp.deinit();
    convertToSnakeCase(input, *tmp);
    out.clear();
    let s = tmp.asSlice();
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 95) {
            out.pushByte(45);
        } else {
            out.pushByte(s[i]);
        }
        i += 1;
    }
}

pub fn convertToScreamingKebabCase(input: string, out: *TextBuf) {
    let tmp = TextBuf.new();
    defer tmp.deinit();
    convertToKebabCase(input, *tmp);
    convertToUpperCase(tmp.asSlice(), out);
}

pub fn convertToCamelCase(input: string, out: *TextBuf) {
    out.clear();
    let cap_next = false;
    let first_written = false;
    let i: usize = 0;
    while (i < input.len) {
        let c = input[i];
        if (c == 95 || c == 45 || c == 32) {
            if (first_written) {
                cap_next = true;
            }
        } else if (!first_written) {
            out.pushByte(toAsciiLower(c));
            first_written = true;
            cap_next = false;
        } else if (cap_next) {
            out.pushByte(toAsciiUpper(c));
            cap_next = false;
        } else {
            out.pushByte(c);
        }
        i += 1;
    }
}

pub fn convertToPascalCase(input: string, out: *TextBuf) {
    out.clear();
    let cap_next = true;
    let i: usize = 0;
    while (i < input.len) {
        let c = input[i];
        if (c == 95 || c == 45 || c == 32) {
            cap_next = true;
        } else if (cap_next) {
            out.pushByte(toAsciiUpper(c));
            cap_next = false;
        } else {
            out.pushByte(c);
        }
        i += 1;
    }
}

/// Doc comment attribute container matching `utoipa-gen/src/doc_comment.rs::CommentAttributes`.
/// Extracts summary (first paragraph) and full description from `///` doc lines.
pub struct CommentAttributes {
    pub lines: CpVec<string>;

    pub static fn new(): CommentAttributes {
        return CommentAttributes { lines: CpVec<string>.new() };
    }

    pub fn deinit(*_) {
        _.lines.deinit();
    }

    pub fn pushLine(*_, line: string) {
        _.lines.push(trimAscii(line));
    }

    /// Parses raw `/// ...` lines from a source snippet into `CommentAttributes`.
    pub static fn fromDocBlock(raw_block: string): CommentAttributes {
        let ca = CommentAttributes.new();
        let start: usize = 0;
        let i: usize = 0;
        while (i <= raw_block.len) {
            if (i == raw_block.len || raw_block[i] == 10) {
                let line = trimAscii(raw_block[start..i]);
                if (strStartsWith(line, "///")) {
                    ca.pushLine(line[3..line.len]);
                } else if (strStartsWith(line, "//!")) {
                    ca.pushLine(line[3..line.len]);
                } else if (line.len > 0) {
                    ca.pushLine(line);
                }
                start = i + 1;
            }
            i += 1;
        }
        return ca;
    }

    pub fn isEmpty(): bool {
        return _.lines.len == 0;
    }

    pub fn len(): usize {
        return _.lines.len;
    }

    /// Returns the first non-empty line as the OpenAPI operation/schema summary.
    pub fn firstLine(): string {
        let i: usize = 0;
        while (i < _.lines.len) {
            if (_.lines.data[i].len > 0) {
                return _.lines.data[i];
            }
            i += 1;
        }
        return "";
    }

    /// Joins all doc comment lines with `\n` into `out` as the OpenAPI description.
    pub fn formatDescription(out: *TextBuf) {
        out.clear();
        let i: usize = 0;
        while (i < _.lines.len) {
            if (i > 0) {
                out.pushByte(10);
            }
            out.pushStr(_.lines.data[i]);
            i += 1;
        }
    }
}
