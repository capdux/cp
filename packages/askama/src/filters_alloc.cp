// askama/src/filters_alloc.cp — String/text/numeric filters: capitalize, lower, upper, title, trim, replace, abs, reverse, sort.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/filters/alloc.rs`).

import { CpVec } from "cap:collections";
import { appendStr, strEq, isAsciiWhitespace } from "./error.cp";

pub fn lowerInto(out: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c >= 'A' && c <= 'Z') {
            out.push(c + 32);
        } else {
            out.push(c);
        }
        i += 1;
    }
}

pub fn lower(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    lowerInto(*out, s);
    return out;
}

pub fn upperInto(out: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c >= 'a' && c <= 'z') {
            out.push(c - 32);
        } else {
            out.push(c);
        }
        i += 1;
    }
}

pub fn upper(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    upperInto(*out, s);
    return out;
}

pub fn capitalizeInto(out: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (i == 0) {
            if (c >= 'a' && c <= 'z') {
                out.push(c - 32);
            } else {
                out.push(c);
            }
        } else {
            if (c >= 'A' && c <= 'Z') {
                out.push(c + 32);
            } else {
                out.push(c);
            }
        }
        i += 1;
    }
}

pub fn capitalize(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    capitalizeInto(*out, s);
    return out;
}

pub fn titleInto(out: *CpVec<u8>, s: []const u8) {
    let at_word_start = true;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (isAsciiWhitespace(c)) {
            out.push(c);
            at_word_start = true;
        } else if (at_word_start) {
            if (c >= 'a' && c <= 'z') {
                out.push(c - 32);
            } else {
                out.push(c);
            }
            at_word_start = false;
        } else {
            if (c >= 'A' && c <= 'Z') {
                out.push(c + 32);
            } else {
                out.push(c);
            }
        }
        i += 1;
    }
}

pub fn title(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    titleInto(*out, s);
    return out;
}

pub fn trim(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isAsciiWhitespace(s[start])) {
        start += 1;
    }
    while (end > start && isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[start .. end];
}

pub fn trimStart(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiWhitespace(s[start])) {
        start += 1;
    }
    return s[start .. s.len];
}

pub fn trimEnd(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 && isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[0 .. end];
}

pub fn replaceInto(out: *CpVec<u8>, s: []const u8, needle: []const u8, replacement: []const u8) {
    if (needle.len == 0) {
        appendStr(out, s);
        return;
    }
    let i: usize = 0;
    while (i < s.len) {
        if (i + needle.len <= s.len && strEq(s[i .. i + needle.len], needle)) {
            appendStr(out, replacement);
            i += needle.len;
        } else {
            out.push(s[i]);
            i += 1;
        }
    }
}

pub fn replace(s: []const u8, needle: []const u8, replacement: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    replaceInto(*out, s, needle, replacement);
    return out;
}

pub fn reverseStrInto(out: *CpVec<u8>, s: []const u8) {
    // Reverse by UTF-8 codepoint boundaries
    let starts = CpVec<usize>.new();
    let i: usize = 0;
    while (i < s.len) {
        if ((s[i] & 0xC0) != 0x80) {
            starts.push(i);
        }
        i += 1;
    }
    let k = starts.len;
    while (k > 0) {
        k -= 1;
        const st = starts.at(k);
        const en = if (k + 1 < starts.len) starts.at(k + 1) else s.len;
        appendStr(out, s[st .. en]);
    }
}

pub fn reverseStr(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    reverseStrInto(*out, s);
    return out;
}

pub fn absI64(v: i64): i64 {
    if (v < 0) {
        return -v;
    }
    return v;
}

pub fn absF64(v: f64): f64 {
    if (v < 0.0) {
        return -v;
    }
    return v;
}

pub fn repeatStr(s: []const u8, count: usize): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len * count);
    let i: usize = 0;
    while (i < count) {
        appendStr(*out, s);
        i += 1;
    }
    return out;
}

pub fn stripTags(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    let in_tag = false;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '<') {
            in_tag = true;
        } else if (c == '>') {
            in_tag = false;
        } else if (!in_tag) {
            out.push(c);
        }
        i += 1;
    }
    return out;
}
