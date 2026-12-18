// askama/src/html.cp — Fast HTML5 string and character escaping.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/html.rs`).

import { CpVec } from "cap:collections";
import { appendStr } from "./error.cp";
import { ShortAscii } from "./ascii_str.cp";

pub const HTML_ESCAPED_MIN_CHAR: u8 = '"';
pub const HTML_ESCAPED_MAX_CHAR: u8 = '>';

pub fn getHtmlEscaped(byte: u8): ShortAscii? {
    if (byte == '&') {
        return ShortAscii.fromStr("&#38;");
    }
    if (byte == '<') {
        return ShortAscii.fromStr("&#60;");
    }
    if (byte == '>') {
        return ShortAscii.fromStr("&#62;");
    }
    if (byte == '"') {
        return ShortAscii.fromStr("&#34;");
    }
    if (byte == '\'') {
        return ShortAscii.fromStr("&#39;");
    }
    return null;
}

pub fn getHtmlNamedEscaped(byte: u8): ([]const u8)? {
    if (byte == '&') {
        return "&amp;";
    }
    if (byte == '<') {
        return "&lt;";
    }
    if (byte == '>') {
        return "&gt;";
    }
    if (byte == '"') {
        return "&quot;";
    }
    if (byte == '\'') {
        return "&#x27;";
    }
    return null;
}

pub fn writeEscapedHtmlStr(out: *CpVec<u8>, input: []const u8) {
    let last_end: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b >= HTML_ESCAPED_MIN_CHAR && b <= HTML_ESCAPED_MAX_CHAR) {
            if (esc := getHtmlEscaped(b)) {
                if (i > last_end) {
                    appendStr(out, input[last_end .. i]);
                }
                esc.writeTo(out);
                last_end = i + 1;
            }
        }
        i += 1;
    }
    if (last_end < input.len) {
        appendStr(out, input[last_end .. input.len]);
    }
}

pub fn writeEscapedHtmlNamedStr(out: *CpVec<u8>, input: []const u8) {
    let last_end: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b >= HTML_ESCAPED_MIN_CHAR && b <= HTML_ESCAPED_MAX_CHAR) {
            if (esc := getHtmlNamedEscaped(b)) {
                if (i > last_end) {
                    appendStr(out, input[last_end .. i]);
                }
                appendStr(out, esc);
                last_end = i + 1;
            }
        }
        i += 1;
    }
    if (last_end < input.len) {
        appendStr(out, input[last_end .. input.len]);
    }
}

pub fn writeEscapedHtmlChar(out: *CpVec<u8>, cp: u32) {
    if (cp < 0x80) {
        const b = u8(cp);
        if (esc := getHtmlEscaped(b)) {
            esc.writeTo(out);
            return;
        }
        out.push(b);
        return;
    }
    if (cp < 0x800) {
        out.push(u8(0xC0 | (cp >> 6)));
        out.push(u8(0x80 | (cp & 0x3F)));
        return;
    }
    if (cp < 0x10000) {
        out.push(u8(0xE0 | (cp >> 12)));
        out.push(u8(0x80 | ((cp >> 6) & 0x3F)));
        out.push(u8(0x80 | (cp & 0x3F)));
        return;
    }
    out.push(u8(0xF0 | (cp >> 18)));
    out.push(u8(0x80 | ((cp >> 12) & 0x3F)));
    out.push(u8(0x80 | ((cp >> 6) & 0x3F)));
    out.push(u8(0x80 | (cp & 0x3F)));
}

pub fn escapeHtml(input: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(input.len);
    writeEscapedHtmlStr(*out, input);
    return out;
}

pub fn escapeHtmlNamed(input: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(input.len);
    writeEscapedHtmlNamedStr(*out, input);
    return out;
}

pub fn needsHtmlEscaping(input: []const u8): bool {
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b == '&' || b == '<' || b == '>' || b == '"' || b == '\'') {
            return true;
        }
        i += 1;
    }
    return false;
}
