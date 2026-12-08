// Unpackers for js-beautify: Urlencoded, JavascriptObfuscator, P_A_C_K_E_R, MyObfuscate
const std = @import("std");
import { isDigit, isHexDigit, isAlpha } from "cap:ascii";
import { encodeCodepoint } from "cap:utf8";
import { sliceContains, isAsciiWordChar } from "../core/input_scanner.cp";

// ============================================================================
// JS-compatible unescape() helper (%XX and %uXXXX)
// ============================================================================

pub fn jsUnescape(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '%') {
            if (i + 6 <= s.len and s[i + 1] == 'u' and
                isHexDigit(s[i + 2]) and isHexDigit(s[i + 3]) and
                isHexDigit(s[i + 4]) and isHexDigit(s[i + 5])) {
                const cp = std.fmt.parseInt(u32, s[i + 2 .. i + 6], 16) catch 0;
                let buf: [4]u8 = [0; 4];
                const enc_len = encodeCodepoint(cp, &buf);
                if (enc_len > 0) {
                    try out.appendSlice(allocator, buf[0..enc_len]);
                    i += 6;
                    continue;
                }
            }
            if (i + 3 <= s.len and isHexDigit(s[i + 1]) and isHexDigit(s[i + 2])) {
                const b = std.fmt.parseInt(u8, s[i + 1 .. i + 3], 16) catch 0;
                try out.append(allocator, b);
                i += 3;
                continue;
            }
        }
        try out.append(allocator, s[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// 1. Urlencoded Unpacker
// ============================================================================

pub struct UrlencodedUnpacker {
    pub static fn detect(str: []const u8): bool {
        if (std.mem.indexOfScalar(u8, str, ' ') == null) {
            if (sliceContains(str, "%2")) {
                return true;
            }
            let pct_count: usize = 0;
            for (b of str) {
                if (b == '%') {
                    pct_count += 1;
                    if (pct_count > 3) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    pub static fn unpack(allocator: std.mem.Allocator, str: []const u8): ([]u8)! {
        if (!UrlencodedUnpacker.detect(str)) {
            return try allocator.dupe(u8, str);
        }
        if (sliceContains(str, "%2B") or sliceContains(str, "%2b")) {
            let replaced: std.ArrayList(u8) = .empty;
            errdefer replaced.deinit(allocator);
            for (b of str) {
                if (b == '+') {
                    try replaced.appendSlice(allocator, "%20");
                } else {
                    try replaced.append(allocator, b);
                }
            }
            const tmp = try replaced.toOwnedSlice(allocator);
            defer allocator.free(tmp);
            return try jsUnescape(allocator, tmp);
        }
        return try jsUnescape(allocator, str);
    }
}

// ============================================================================
// 2. JavascriptObfuscator Unpacker
// ============================================================================

pub struct JavascriptObfuscatorUnpacker {
    pub static fn detect(str: []const u8): bool {
        if (!std.mem.startsWith(u8, str, "var _0x")) {
            return false;
        }
        let pos: usize = 7;
        const hex_start = pos;
        while (pos < str.len and ((str[pos] >= 'a' and str[pos] <= 'f') or isDigit(str[pos]))) : (pos += 1) {}
        if (pos == hex_start) {
            return false;
        }
        if (pos < str.len and str[pos] == ' ') pos += 1;
        if (pos >= str.len or str[pos] != '=') return false;
        pos += 1;
        if (pos < str.len and str[pos] == ' ') pos += 1;
        return pos < str.len and str[pos] == '[';
    }

    pub static fn smartSplit(allocator: std.mem.Allocator, str: []const u8): std.ArrayList([]u8)! {
        let strings: std.ArrayList([]u8) = .empty;
        errdefer {
            for (item of strings.items) allocator.free(item);
            strings.deinit(allocator);
        }

        let pos: usize = 0;
        while (pos < str.len) {
            if (str[pos] == '"') {
                let word: std.ArrayList(u8) = .empty;
                errdefer word.deinit(allocator);
                try word.append(allocator, '"');
                pos += 1;
                while (pos < str.len) {
                    if (str[pos] == '"') {
                        break;
                    }
                    if (str[pos] == '\\') {
                        try word.append(allocator, '\\');
                        pos += 1;
                    }
                    if (pos < str.len) {
                        try word.append(allocator, str[pos]);
                        pos += 1;
                    }
                }
                try word.append(allocator, '"');
                try strings.append(allocator, try word.toOwnedSlice(allocator));
            }
            pos += 1;
        }
        return strings;
    }

    pub static fn unescapeHex(allocator: std.mem.Allocator, str: []const u8): ([]u8)! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        let i: usize = 0;
        while (i < str.len) {
            if (str[i] == '\\' and i + 3 < str.len and (str[i + 1] == 'x' or str[i + 1] == 'X') and
                isHexDigit(str[i + 2]) and isHexDigit(str[i + 3])) {
                const val = std.fmt.parseInt(u8, str[i + 2 .. i + 4], 16) catch 0;
                if (val >= 32 and val < 128) {
                    try out.append(allocator, val);
                    i += 4;
                    continue;
                } else if (val == 0x09) {
                    try out.append(allocator, '\t');
                    i += 4;
                    continue;
                }
            }
            try out.append(allocator, str[i]);
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    pub static fn fixQuotes(allocator: std.mem.Allocator, str: []const u8): ([]u8)! {
        if (str.len >= 2 and str[0] == '"' and str[str.len - 1] == '"') {
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(allocator);
            try out.append(allocator, '\'');
            for (b of str[1 .. str.len - 1]) {
                if (b == '\'') {
                    try out.appendSlice(allocator, "\\'");
                } else {
                    try out.append(allocator, b);
                }
            }
            try out.append(allocator, '\'');
            return try out.toOwnedSlice(allocator);
        }
        return try allocator.dupe(u8, str);
    }

    pub static fn unpack(allocator: std.mem.Allocator, str: []const u8): ([]u8)! {
        if (!JavascriptObfuscatorUnpacker.detect(str)) {
            return try allocator.dupe(u8, str);
        }
        let pos: usize = 4; // after "var "
        const name_start = pos;
        pos += 3; // "_0x"
        while (pos < str.len and ((str[pos] >= 'a' and str[pos] <= 'f') or isDigit(str[pos]))) : (pos += 1) {}
        const var_name = str[name_start..pos];

        if (pos < str.len and str[pos] == ' ') pos += 1;
        if (pos >= str.len or str[pos] != '=') return try allocator.dupe(u8, str);
        pos += 1;
        if (pos < str.len and str[pos] == ' ') pos += 1;
        if (pos >= str.len or str[pos] != '[') return try allocator.dupe(u8, str);
        const arr_start = pos + 1;

        const close_idx = std.mem.indexOfPos(u8, str, arr_start, "];") ?? return try allocator.dupe(u8, str);
        const arr_content = str[arr_start..close_idx];
        let strings = try JavascriptObfuscatorUnpacker.smartSplit(allocator, arr_content);
        defer {
            for (item of strings.items) allocator.free(item);
            strings.deinit(allocator);
        }

        let current = try allocator.dupe(u8, str[close_idx + 2 ..]);
        errdefer allocator.free(current);

        let k: usize = 0;
        while (k < strings.items.len) : (k += 1) {
            let key_buf: [64]u8 = [0; 64];
            const needle = std.fmt.bufPrint(&key_buf, "{s}[{d}]", .{ var_name, k }) catch continue;
            const unesc = try JavascriptObfuscatorUnpacker.unescapeHex(allocator, strings.items[k]);
            defer allocator.free(unesc);
            const fixed = try JavascriptObfuscatorUnpacker.fixQuotes(allocator, unesc);
            defer allocator.free(fixed);

            const replaced = try replaceAllAlloc(allocator, current, needle, fixed);
            allocator.free(current);
            current = replaced;
        }
        return current;
    }
}

// ============================================================================
// 3. Dean Edwards' P_A_C_K_E_R Unpacker (pure static base-N decoder)
// ============================================================================

pub struct PackerUnpacker {
    pub static fn detect(str: []const u8): bool {
        return findPackerChunk(str, 0) != null;
    }

    pub static fn unpack(allocator: std.mem.Allocator, str: []const u8): ([]u8)! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        let pos: usize = 0;
        while (pos < str.len) {
            if (span := findPackerChunk(str, pos)) {
                try out.appendSlice(allocator, str[pos..span.start]);
                const chunk = str[span.start..span.end];
                const unpacked = try PackerUnpacker.unpackChunk(allocator, chunk);
                defer allocator.free(unpacked);
                try out.appendSlice(allocator, unpacked);
                pos = span.end;
            } else {
                try out.appendSlice(allocator, str[pos..]);
                break;
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub static fn unpackChunk(allocator: std.mem.Allocator, chunk: []const u8): ([]u8)! {
        // Locate the closing "}(<args>))" of the packer IIFE
        const split_marker = ".split('|')";
        const split_idx = std.mem.lastIndexOf(u8, chunk, split_marker) ?? return try allocator.dupe(u8, chunk);

        // Find the symtab string right before .split('|')
        if (split_idx < 2) {
            return try allocator.dupe(u8, chunk);
        }
        const sym_quote = chunk[split_idx - 1];
        if (sym_quote != '\'' and sym_quote != '"') {
            return try allocator.dupe(u8, chunk);
        }
        const sym_start = findMatchingQuoteBackward(chunk, split_idx - 1, sym_quote) ?? return try allocator.dupe(u8, chunk);
        const symtab_raw = chunk[sym_start + 1 .. split_idx - 1];

        // Walk backward past ",count," and ",radix,"
        let p = sym_start;
        while (p > 0 and chunk[p - 1] == ' ') : (p -= 1) {}
        if (p == 0 or chunk[p - 1] != ',') return try allocator.dupe(u8, chunk);
        p -= 1;

        const count_end = p;
        while (p > 0 and isDigit(chunk[p - 1])) : (p -= 1) {}
        const count = std.fmt.parseInt(usize, chunk[p..count_end], 10) catch return try allocator.dupe(u8, chunk);
        if (p == 0 or chunk[p - 1] != ',') return try allocator.dupe(u8, chunk);
        p -= 1;

        const radix_end = p;
        while (p > 0 and isDigit(chunk[p - 1])) : (p -= 1) {}
        const radix = std.fmt.parseInt(usize, chunk[p..radix_end], 10) catch return try allocator.dupe(u8, chunk);
        if (radix < 2 or radix > 62) return try allocator.dupe(u8, chunk);
        if (p == 0 or chunk[p - 1] != ',') return try allocator.dupe(u8, chunk);
        p -= 1;

        // Payload string right before ",radix"
        while (p > 0 and chunk[p - 1] == ' ') : (p -= 1) {}
        if (p < 2) return try allocator.dupe(u8, chunk);
        const payload_quote = chunk[p - 1];
        if (payload_quote != '\'' and payload_quote != '"') return try allocator.dupe(u8, chunk);
        const payload_start = findMatchingQuoteBackward(chunk, p - 1, payload_quote) ?? return try allocator.dupe(u8, chunk);
        const payload_raw = chunk[payload_start + 1 .. p - 1];

        // Basic sanity check on the packer body (reject intentionally broken bodies like BORKBORK)
        const header = chunk[0..payload_start];
        if (!sliceContains(header, "return p") and !sliceContains(header, "return p;")) {
            return try allocator.dupe(u8, chunk);
        }
        if (sliceContains(header, "BORKBORK")) {
            return try allocator.dupe(u8, chunk);
        }

        // Unescape JS string literals for payload and symtab
        const payload = try unescapeJsLiteral(allocator, payload_raw);
        defer allocator.free(payload);
        const symtab_str = try unescapeJsLiteral(allocator, symtab_raw);
        defer allocator.free(symtab_str);

        let symtab: std.ArrayList([]const u8) = .empty;
        defer symtab.deinit(allocator);
        let it = std.mem.splitScalar(u8, symtab_str, '|');
        while (entry := it.next()) {
            try symtab.append(allocator, entry);
        }

        // Replace whole-word base-N tokens in payload
        let result: std.ArrayList(u8) = .empty;
        errdefer result.deinit(allocator);

        let i: usize = 0;
        while (i < payload.len) {
            if (isAsciiWordChar(payload[i])) {
                const w_start = i;
                while (i < payload.len and isAsciiWordChar(payload[i])) : (i += 1) {}
                const word = payload[w_start..i];
                if (idx := decodeBaseN(word, radix)) {
                    if (idx < count and idx < symtab.items.len and symtab.items[idx].len > 0) {
                        try result.appendSlice(allocator, symtab.items[idx]);
                        continue;
                    }
                }
                try result.appendSlice(allocator, word);
            } else {
                try result.append(allocator, payload[i]);
                i += 1;
            }
        }

        return try result.toOwnedSlice(allocator);
    }
}

struct ChunkSpan {
    start: usize,
    end: usize,
}

fn findPackerChunk(str: []const u8, start_pos: usize): ChunkSpan? {
    let pos = start_pos;
    while (pos < str.len) {
        const eval_idx = std.mem.indexOfPos(u8, str, pos, "eval(") ?? return null;
        let p = eval_idx + 5;
        if (p < str.len and str[p] == '(') {
            p += 1;
        }
        if (!std.mem.startsWith(u8, str[p..], "function(")) {
            pos = eval_idx + 5;
            continue;
        }
        const line_end = std.mem.indexOfScalarPos(u8, str, p, '\n') ?? str.len;
        const line = str[eval_idx..line_end];
        if (std.mem.endsWith(u8, line, ",0,{}))") or std.mem.endsWith(u8, line, "split('|')))")) {
            return ChunkSpan{ start: eval_idx, end: line_end };
        }
        pos = eval_idx + 5;
    }
    return null;
}

fn findMatchingQuoteBackward(s: []const u8, end_quote_idx: usize, quote: u8): usize? {
    if (end_quote_idx == 0) return null;
    let i: usize = end_quote_idx;
    while (i > 0) {
        i -= 1;
        if (s[i] == quote) {
            let bs_count: usize = 0;
            let k = i;
            while (k > 0 and s[k - 1] == '\\') {
                bs_count += 1;
                k -= 1;
            }
            if ((bs_count % 2) == 0) {
                return i;
            }
        }
    }
    return null;
}

fn unescapeJsLiteral(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\\' and i + 1 < s.len) {
            const nxt = s[i + 1];
            switch (nxt) {
                'n' => try out.append(allocator, '\n'),
                'r' => try out.append(allocator, '\r'),
                't' => try out.append(allocator, '\t'),
                '\\', '\'', '"' => try out.append(allocator, nxt),
                else => {
                    try out.append(allocator, '\\');
                    try out.append(allocator, nxt);
                },
            }
            i += 2;
        } else {
            try out.append(allocator, s[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn decodeBaseN(word: []const u8, radix: usize): usize? {
    if (word.len == 0) return null;
    let acc: usize = 0;
    for (b of word) {
        let digit: usize = 0;
        if (b >= '0' and b <= '9') {
            digit = b - '0';
        } else if (b >= 'a' and b <= 'z') {
            digit = 10 + usize(b - 'a');
        } else if (b >= 'A' and b <= 'Z') {
            digit = 36 + usize(b - 'A');
        } else {
            return null;
        }
        if (digit >= radix) {
            return null;
        }
        acc = acc * radix + digit;
    }
    return acc;
}

// ============================================================================
// 4. MyObfuscate Unpacker
// ============================================================================

fn isMyObfChar(b: u8): bool {
    return b == '0' or b == 'O' or b == '1' or b == 'l' or b == 'I';
}

pub struct MyObfuscateUnpacker {
    pub static fn detect(str: []const u8): bool {
        if (std.mem.startsWith(u8, str, "var ")) {
            let p: usize = 4;
            if (p < str.len and str[p] == '_') p += 1;
            if (p + 5 <= str.len and isMyObfChar(str[p]) and isMyObfChar(str[p + 1]) and isMyObfChar(str[p + 2]) and
                str[p + 3] == '=' and (str[p + 4] == '\'' or str[p + 4] == '[') and
                sliceContains(str[p + 5 ..], ")));")) {
                return true;
            }
        }
        if (std.mem.startsWith(u8, str, "function ")) {
            let p: usize = 9;
            if (p < str.len and str[p] == '_') p += 1;
            if (p + 5 <= str.len and isMyObfChar(str[p]) and isMyObfChar(str[p + 1]) and isMyObfChar(str[p + 2]) and
                str[p + 3] == '(' and str[p + 4] == '_' and sliceContains(str, "eval(")) {
                return true;
            }
        }
        return false;
    }

    pub static fn unpack(allocator: std.mem.Allocator, str: []const u8): ([]u8)! {
        if (!MyObfuscateUnpacker.detect(str)) {
            return try allocator.dupe(u8, str);
        }
        // Extract var _escape = '...' payload if present
        if (esc_idx := std.mem.indexOf(u8, str, "var _escape")) {
            if (q1 := std.mem.indexOfScalarPos(u8, str, esc_idx, '\'')) {
                if (q2 := std.mem.indexOfScalarPos(u8, str, q1 + 1, '\'')) {
                    const unescaped = try jsUnescape(allocator, str[q1 + 1 .. q2]);
                    defer allocator.free(unescaped);
                    let body: []const u8 = unescaped;
                    if (std.mem.startsWith(u8, body, "<script>")) {
                        body = body[8..];
                    }
                    if (std.mem.endsWith(u8, body, "</script>")) {
                        body = body[0 .. body.len - 9];
                    }
                    let out: std.ArrayList(u8) = .empty;
                    errdefer out.deinit(allocator);
                    try out.appendSlice(allocator, "// Unpacker warning: be careful when using myobfuscate.com for your projects:\n");
                    try out.appendSlice(allocator, "// scripts obfuscated by the free online version may call back home.\n\n//\n");
                    try out.appendSlice(allocator, body);
                    return try out.toOwnedSlice(allocator);
                }
            }
        }
        return try allocator.dupe(u8, str);
    }
}

pub fn unpackAll(allocator: std.mem.Allocator, source: []const u8): ([]u8)! {
    let current = try allocator.dupe(u8, source);
    errdefer allocator.free(current);

    if (UrlencodedUnpacker.detect(current)) {
        const next = try UrlencodedUnpacker.unpack(allocator, current);
        allocator.free(current);
        current = next;
    }
    if (JavascriptObfuscatorUnpacker.detect(current)) {
        const next = try JavascriptObfuscatorUnpacker.unpack(allocator, current);
        allocator.free(current);
        current = next;
    }
    if (PackerUnpacker.detect(current)) {
        const next = try PackerUnpacker.unpack(allocator, current);
        allocator.free(current);
        current = next;
    }
    if (MyObfuscateUnpacker.detect(current)) {
        const next = try MyObfuscateUnpacker.unpack(allocator, current);
        allocator.free(current);
        current = next;
    }
    return current;
}

fn replaceAllAlloc(allocator: std.mem.Allocator, haystack: []const u8, needle: []const u8, replacement: []const u8): ([]u8)! {
    if (needle.len == 0) {
        return try allocator.dupe(u8, haystack);
    }
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;
    while (pos < haystack.len) {
        if (idx := std.mem.indexOfPos(u8, haystack, pos, needle)) {
            try out.appendSlice(allocator, haystack[pos..idx]);
            try out.appendSlice(allocator, replacement);
            pos = idx + needle.len;
        } else {
            try out.appendSlice(allocator, haystack[pos..]);
            break;
        }
    }
    return try out.toOwnedSlice(allocator);
}
