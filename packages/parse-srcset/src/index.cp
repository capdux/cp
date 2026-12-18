// Source: npm/parse-srcset@1.0.2 (https://github.com/albell/parse-srcset, MIT) | Upstream LOC: 330 -> CP LOC: 323 (97.9%)
// Pure CP 1:1 port of WHATWG HTML srcset attribute parser (albell/parse-srcset).

const std = @import("std");
import { isDigit } from "cap:ascii";

/// A parsed image candidate from an HTML `srcset` attribute.
///
/// `url` is a slice borrowing directly from the input string (zero-copy).
/// `w` is the width descriptor (`<int>w`), `d` is the pixel density descriptor (`<float>x`),
/// and `h` is the future-compat height descriptor (`<int>h`).
pub struct SrcsetCandidate {
    url: []const u8,
    w: u64? = null,
    d: f64? = null,
    h: u64? = null,
}

const TokenState = enum {
    in_descriptor,
    in_parens,
    after_descriptor,
};

/// WHATWG HTML ASCII whitespace (space, tab, LF, FF, CR; excludes vertical tab 0x0B).
fn isSpace(c: u8): bool {
    return c == 0x20 || c == 0x09 || c == 0x0A || c == 0x0C || c == 0x0D;
}

/// Validates `^\d+$` (WHATWG valid non-negative integer).
fn isValidNonNegativeInteger(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (!isDigit(c)) return false;
    }
    return true;
}

/// Validates `^-?(?:[0-9]+|[0-9]*\.[0-9]+)(?:[eE][+-]?[0-9]+)?$`
/// (WHATWG valid floating-point number: no leading `+`, decimal point must be followed by a digit).
fn isValidFloatingPoint(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;

    // Optional leading minus sign (no leading plus allowed per spec).
    if (s[i] == '-') {
        i += 1;
        if (i >= s.len) return false;
    }

    // Integer part digits.
    const int_start: usize = i;
    while (i < s.len && isDigit(s[i])) : (i += 1) {}
    const has_int_digits: bool = i > int_start;

    // Optional fractional part: if '.' is present, must be followed by >= 1 digit.
    let has_frac_digits: bool = false;
    if (i < s.len && s[i] == '.') {
        i += 1;
        const frac_start: usize = i;
        while (i < s.len && isDigit(s[i])) : (i += 1) {}
        has_frac_digits = i > frac_start;
        if (!has_frac_digits) return false;
    }

    if (!has_int_digits && !has_frac_digits) return false;

    // Optional exponent part: [eE][+-]?[0-9]+
    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        i += 1;
        if (i < s.len && (s[i] == '+' || s[i] == '-')) {
            i += 1;
        }
        const exp_start: usize = i;
        while (i < s.len && isDigit(s[i])) : (i += 1) {}
        if (i == exp_start) return false;
    }

    return i == s.len;
}

/// Removes all trailing U+002C COMMA characters from `s`.
fn stripTrailingCommas(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 && s[end - 1] == ',') {
        end -= 1;
    }
    return s[0..end];
}

struct SrcsetParser {
    input: []const u8,
    pos: usize = 0,
    candidates: std.ArrayListUnmanaged(SrcsetCandidate) = .empty,
    descriptors: std.ArrayListUnmanaged([]const u8) = .empty,

    /// Collects a sequence of space characters or U+002C COMMA characters.
    fn skipCommasOrSpaces(*_) {
        while (_.pos < _.input.len) {
            const c = _.input[_.pos];
            if (c == ',' || isSpace(c)) {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    /// Collects a sequence of space characters.
    fn skipSpaces(*_) {
        while (_.pos < _.input.len && isSpace(_.input[_.pos])) {
            _.pos += 1;
        }
    }

    /// Collects a sequence of characters that are not space characters.
    fn collectNotSpaces(*_): []const u8 {
        const start = _.pos;
        while (_.pos < _.input.len && !isSpace(_.input[_.pos])) {
            _.pos += 1;
        }
        return _.input[start.._.pos];
    }

    /// Step 8.1-8.4: Descriptor tokenizer.
    fn tokenize(*_, alloc: std.mem.Allocator, url: []const u8): !void {
        // 8.1. Skip leading whitespace.
        _.skipSpaces();

        // 8.2. Let current descriptor be the empty string.
        let desc_start: usize = _.pos;
        let desc_len: usize = 0;

        // 8.3. Let state be in descriptor.
        let state: TokenState = .in_descriptor;

        while (true) {
            // 8.4. Let c be the character at position (or EOF if past end).
            const is_eof: bool = _.pos >= _.input.len;
            const c: u8 = if (is_eof) 0 else _.input[_.pos];

            if (state == .in_descriptor) {
                if (!is_eof && isSpace(c)) {
                    // Space character: flush current descriptor if non-empty, transition to after_descriptor.
                    if (desc_len > 0) {
                        try _.descriptors.append(alloc, _.input[desc_start .. desc_start + desc_len]);
                        desc_len = 0;
                        state = .after_descriptor;
                    }
                } else if (!is_eof && c == ',') {
                    // U+002C COMMA: advance position, flush current descriptor, parse descriptors.
                    _.pos += 1;
                    if (desc_len > 0) {
                        try _.descriptors.append(alloc, _.input[desc_start .. desc_start + desc_len]);
                    }
                    try _.parseDescriptors(alloc, url);
                    return;
                } else if (!is_eof && c == '(') {
                    // U+0028 LEFT PARENTHESIS: append to current descriptor, enter in_parens.
                    if (desc_len == 0) desc_start = _.pos;
                    desc_len += 1;
                    state = .in_parens;
                } else if (is_eof) {
                    // EOF: flush current descriptor if non-empty, parse descriptors.
                    if (desc_len > 0) {
                        try _.descriptors.append(alloc, _.input[desc_start .. desc_start + desc_len]);
                    }
                    try _.parseDescriptors(alloc, url);
                    return;
                } else {
                    // Anything else: append c to current descriptor.
                    if (desc_len == 0) desc_start = _.pos;
                    desc_len += 1;
                }
            } else if (state == .in_parens) {
                if (!is_eof && c == ')') {
                    // U+0029 RIGHT PARENTHESIS: append and return to in_descriptor.
                    if (desc_len == 0) desc_start = _.pos;
                    desc_len += 1;
                    state = .in_descriptor;
                } else if (is_eof) {
                    // EOF: append current descriptor (even if empty) and parse descriptors.
                    try _.descriptors.append(alloc, _.input[desc_start .. desc_start + desc_len]);
                    try _.parseDescriptors(alloc, url);
                    return;
                } else {
                    // Anything else: append c to current descriptor.
                    if (desc_len == 0) desc_start = _.pos;
                    desc_len += 1;
                }
            } else {
                // state == .after_descriptor
                if (!is_eof && isSpace(c)) {
                    // Space character: stay in this state.
                } else if (is_eof) {
                    // EOF: jump to descriptor parser.
                    try _.parseDescriptors(alloc, url);
                    return;
                } else {
                    // Anything else: set state to in_descriptor and reconsume current char.
                    state = .in_descriptor;
                    continue;
                }
            }

            // Advance position to the next character in input.
            _.pos += 1;
        }
    }

    /// Steps 9-15: Descriptor parser. Validates descriptors and appends candidate if valid.
    fn parseDescriptors(*_, alloc: std.mem.Allocator, url: []const u8): !void {
        // 9. Let error be no.
        let p_error: bool = false;

        // 10-12. Width, density, and future-compat height initially absent.
        let w: u64? = null;
        let d: f64? = null;
        let h: u64? = null;

        // 13. For each descriptor in descriptors, validate and apply rules.
        for (desc of _.descriptors.items) {
            if (desc.len < 2) {
                p_error = true;
                continue;
            }
            const last_char: u8 = desc[desc.len - 1];
            const value: []const u8 = desc[0 .. desc.len - 1];

            if (last_char == 'w' && isValidNonNegativeInteger(value)) {
                // Width descriptor: must not conflict with existing width or density.
                if (w != null || d != null) {
                    p_error = true;
                }
                const int_val = std.fmt.parseInt(u64, value, 10) catch {
                    p_error = true;
                    continue;
                };
                if (int_val == 0) {
                    p_error = true;
                } else {
                    w = int_val;
                }
            } else if (last_char == 'x' && isValidFloatingPoint(value)) {
                // Density descriptor: must not conflict with width, density, or height.
                if (w != null || d != null || h != null) {
                    p_error = true;
                }
                const float_val = std.fmt.parseFloat(f64, value) catch {
                    p_error = true;
                    continue;
                };
                if (float_val < 0.0 || std.math.isNan(float_val) || std.math.isInf(float_val)) {
                    p_error = true;
                } else {
                    d = float_val;
                }
            } else if (last_char == 'h' && isValidNonNegativeInteger(value)) {
                // Future-compat height descriptor: must not conflict with height or density.
                if (h != null || d != null) {
                    p_error = true;
                }
                const int_val = std.fmt.parseInt(u64, value, 10) catch {
                    p_error = true;
                    continue;
                };
                if (int_val == 0) {
                    p_error = true;
                } else {
                    h = int_val;
                }
            } else {
                // Anything else: parse error.
                p_error = true;
            }
        }

        // 15. If error is still no, append the candidate to candidates.
        if (!p_error) {
            try _.candidates.append(alloc, SrcsetCandidate {
                url: url,
                w: w,
                d: d,
                h: h,
            });
        }
    }
}

/// Parses an HTML `srcset` attribute string into an owned slice of `SrcsetCandidate`.
///
/// Caller owns the returned slice and must free it with `alloc.free(result)`.
/// Each candidate's `url` borrows directly from `input`.
pub fn parseSrcset(alloc: std.mem.Allocator, input: []const u8): ![]SrcsetCandidate {
    let parser = SrcsetParser { input: input };
    errdefer parser.candidates.deinit(alloc);
    defer parser.descriptors.deinit(alloc);

    // 4. Splitting loop:
    while (true) {
        parser.skipCommasOrSpaces();

        // 5. If position is past the end of input, return candidates.
        if (parser.pos >= parser.input.len) {
            return try parser.candidates.toOwnedSlice(alloc);
        }

        // 6. Collect a sequence of characters that are not space characters -> url.
        let url = parser.collectNotSpaces();

        // 7. Let descriptors be a new empty list.
        parser.descriptors.clearRetainingCapacity();

        // 8. If url ends with a comma, strip trailing commas and emit candidate directly;
        //    otherwise run the descriptor tokenizer.
        if (url.len > 0 && url[url.len - 1] == ',') {
            url = stripTrailingCommas(url);
            try parser.parseDescriptors(alloc, url);
        } else {
            try parser.tokenize(alloc, url);
        }
    }
}
