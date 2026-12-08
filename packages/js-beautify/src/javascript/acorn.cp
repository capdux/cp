// JavaScript Acorn identifier, whitespace, and line-break utilities for js-beautify
const std = @import("std");
import { isHexDigit } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
import { InputScanner } from "../core/input_scanner.cp";

pub fn isBaseAsciiIdentStart(b: u8): bool {
    return (b >= 'A' and b <= 'Z') or (b >= 'a' and b <= 'z') or
        b == '_' or b == '$' or b == '#' or b == '@';
}

pub fn isBaseAsciiIdentPart(b: u8): bool {
    return (b >= 'A' and b <= 'Z') or (b >= 'a' and b <= 'z') or
        (b >= '0' and b <= '9') or b == '_' or b == '$';
}

pub fn isNonAsciiIdentStart(cp: u32): bool {
    if (cp < 0x80) {
        return false;
    }
    if (cp == 0xAA or cp == 0xB5 or cp == 0xBA) return true;
    if ((cp >= 0xC0 and cp <= 0xD6) or (cp >= 0xD8 and cp <= 0xF6) or (cp >= 0xF8 and cp <= 0x02C1)) return true;
    if ((cp >= 0x02C6 and cp <= 0x02D1) or (cp >= 0x02E0 and cp <= 0x02E4) or cp == 0x02EC or cp == 0x02EE) return true;
    if ((cp >= 0x0370 and cp <= 0x0374) or cp == 0x0376 or cp == 0x0377 or (cp >= 0x037A and cp <= 0x037D)) return true;
    if (cp == 0x0386 or (cp >= 0x0388 and cp <= 0x038A) or cp == 0x038C or (cp >= 0x038E and cp <= 0x03A1)) return true;
    if ((cp >= 0x03A3 and cp <= 0x03F5) or (cp >= 0x03F7 and cp <= 0x0481) or (cp >= 0x048A and cp <= 0x0527)) return true;
    if ((cp >= 0x0531 and cp <= 0x0556) or cp == 0x0559 or (cp >= 0x0561 and cp <= 0x0587)) return true;
    if ((cp >= 0x05D0 and cp <= 0x05EA) or (cp >= 0x05F0 and cp <= 0x05F2) or (cp >= 0x0620 and cp <= 0x064A)) return true;
    if (cp == 0x066E or cp == 0x066F or (cp >= 0x0671 and cp <= 0x06D3) or cp == 0x06D5) return true;
    if ((cp >= 0x0904 and cp <= 0x0939) or (cp >= 0x0E01 and cp <= 0x0E30)) return true;
    if ((cp >= 0x1D00 and cp <= 0x1DBF) or (cp >= 0x1E00 and cp <= 0x1F15) or (cp >= 0x2102 and cp <= 0x2188)) return true;
    if ((cp >= 0x3041 and cp <= 0x3096) or (cp >= 0x30A1 and cp <= 0x30FA) or (cp >= 0x3400 and cp <= 0x4DB5)) return true;
    if ((cp >= 0x4E00 and cp <= 0x9FCC) or (cp >= 0xAC00 and cp <= 0xD7A3)) return true;
    if ((cp >= 0xFF21 and cp <= 0xFF3A) or (cp >= 0xFF41 and cp <= 0xFF5A) or (cp >= 0xFF66 and cp <= 0xFFBE)) return true;
    return false;
}

pub fn isNonAsciiIdentPart(cp: u32): bool {
    if (isNonAsciiIdentStart(cp)) {
        return true;
    }
    if ((cp >= 0x0300 and cp <= 0x036F) or (cp >= 0x0483 and cp <= 0x0487)) return true;
    if (cp == 0x200C or cp == 0x200D or cp == 0x203F or cp == 0x2040 or cp == 0x2054) return true;
    if ((cp >= 0xFE00 and cp <= 0xFE0F) or (cp >= 0xFF10 and cp <= 0xFF19) or cp == 0xFF3F) return true;
    return false;
}

pub fn isIdentStartCodepoint(cp: u32): bool {
    if (cp < 0x80) {
        return isBaseAsciiIdentStart(@intCast(cp));
    }
    return isNonAsciiIdentStart(cp);
}

pub fn isIdentPartCodepoint(cp: u32): bool {
    if (cp < 0x80) {
        return isBaseAsciiIdentPart(@intCast(cp));
    }
    return isNonAsciiIdentPart(cp);
}

pub fn matchUnicodeEscape(s: []const u8, pos: usize): usize {
    if (pos + 2 >= s.len or s[pos] != '\\' or s[pos + 1] != 'u') {
        return 0;
    }
    if (s[pos + 2] == '{') {
        let p = pos + 3;
        while (p < s.len and isHexDigit(s[p])) : (p += 1) {}
        if (p > pos + 3 and p < s.len and s[p] == '}') {
            return (p + 1) - pos;
        }
        return 0;
    }
    if (pos + 6 <= s.len and
        isHexDigit(s[pos + 2]) and isHexDigit(s[pos + 3]) and
        isHexDigit(s[pos + 4]) and isHexDigit(s[pos + 5])) {
        return 6;
    }
    return 0;
}

pub fn readJsIdentifier(scanner: *InputScanner): []const u8 {
    const start = scanner.position;
    const s = scanner.input;
    if (start >= s.len) {
        return "";
    }

    const esc_len = matchUnicodeEscape(s, scanner.position);
    if (esc_len > 0) {
        scanner.position += esc_len;
    } else {
        const b = s[scanner.position];
        if (b < 0x80) {
            if (!isBaseAsciiIdentStart(b)) {
                return "";
            }
            scanner.position += 1;
        } else {
            const decoded = decodeCodepoint(s, scanner.position);
            if (!decoded.valid or !isNonAsciiIdentStart(decoded.codepoint)) {
                return "";
            }
            scanner.position += decoded.len;
        }
    }

    while (scanner.position < s.len) {
        const p_esc = matchUnicodeEscape(s, scanner.position);
        if (p_esc > 0) {
            scanner.position += p_esc;
            continue;
        }
        const b = s[scanner.position];
        if (b < 0x80) {
            if (!isBaseAsciiIdentPart(b)) {
                break;
            }
            scanner.position += 1;
        } else {
            const decoded = decodeCodepoint(s, scanner.position);
            if (!decoded.valid or !isNonAsciiIdentPart(decoded.codepoint)) {
                break;
            }
            scanner.position += decoded.len;
        }
    }

    return s[start..scanner.position];
}

pub fn containsLineBreak(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '\n' or b == '\r') {
            return true;
        }
        if (b == 0xE2 and i + 2 < s.len and s[i + 1] == 0x80 and (s[i + 2] == 0xA8 or s[i + 2] == 0xA9)) {
            return true;
        }
    }
    return false;
}

pub fn detectFirstLineBreak(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '\r') {
            if (i + 1 < s.len and s[i + 1] == '\n') {
                return "\r\n";
            }
            return "\r";
        }
        if (b == '\n') {
            return "\n";
        }
        if (b == 0xE2 and i + 2 < s.len and s[i + 1] == 0x80 and (s[i + 2] == 0xA8 or s[i + 2] == 0xA9)) {
            return s[i .. i + 3];
        }
    }
    return "\n";
}

pub fn normalizeAllLineBreaks(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);

    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == '\r') {
            try buf.append(allocator, '\n');
            i += 1;
            if (i < s.len and s[i] == '\n') {
                i += 1;
            }
            continue;
        }
        if (b == 0xE2 and i + 2 < s.len and s[i + 1] == 0x80 and (s[i + 2] == 0xA8 or s[i + 2] == 0xA9)) {
            try buf.append(allocator, '\n');
            i += 3;
            continue;
        }
        try buf.append(allocator, b);
        i += 1;
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn normalizeAsciiLineBreaks(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);

    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == '\r') {
            try buf.append(allocator, '\n');
            i += 1;
            if (i < s.len and s[i] == '\n') {
                i += 1;
            }
            continue;
        }
        try buf.append(allocator, b);
        i += 1;
    }
    return try buf.toOwnedSlice(allocator);
}
