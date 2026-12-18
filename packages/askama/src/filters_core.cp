// askama/src/filters_core.cp — Core template filters: truncate, join, center, pluralize, wordcount, linebreaks, default, unique, reject.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/filters/core.rs`, `src/filters/default.rs`, `src/filters/std.rs`).

import { CpVec } from "cap:collections";
import { appendStr, strEq, isAsciiWhitespace } from "./error.cp";

// ============================================================================
// truncate
// ============================================================================

pub fn truncateInto(out: *CpVec<u8>, s: []const u8, max_chars: usize, ellipsis: []const u8) {
    let count: usize = 0;
    let i: usize = 0;
    let cut_byte: usize = 0;
    let truncated = false;

    while (i < s.len) {
        if (count == max_chars) {
            cut_byte = i;
            truncated = true;
            break;
        }
        const b = s[i];
        let step: usize = 1;
        if ((b & 0xE0) == 0xC0) {
            step = 2;
        } else if ((b & 0xF0) == 0xE0) {
            step = 3;
        } else if ((b & 0xF8) == 0xF0) {
            step = 4;
        }
        if (i + step > s.len) {
            step = s.len - i;
        }
        i += step;
        count += 1;
    }

    if (!truncated) {
        appendStr(out, s);
        return;
    }
    appendStr(out, s[0 .. cut_byte]);
    appendStr(out, ellipsis);
}

pub fn truncate(s: []const u8, max_chars: usize): CpVec<u8> {
    let out = CpVec<u8>.new();
    truncateInto(*out, s, max_chars, "...");
    return out;
}

pub fn truncateWith(s: []const u8, max_chars: usize, ellipsis: []const u8): CpVec<u8> {
    let out = CpVec<u8>.new();
    truncateInto(*out, s, max_chars, ellipsis);
    return out;
}

// ============================================================================
// join
// ============================================================================

pub fn joinInto(out: *CpVec<u8>, items: []const []const u8, sep: []const u8) {
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) {
            appendStr(out, sep);
        }
        appendStr(out, items[i]);
        i += 1;
    }
}

pub fn join(items: []const []const u8, sep: []const u8): CpVec<u8> {
    let out = CpVec<u8>.new();
    joinInto(*out, items, sep);
    return out;
}

// ============================================================================
// center
// ============================================================================

pub fn utf8CharCount(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if ((s[i] & 0xC0) != 0x80) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

pub fn centerInto(out: *CpVec<u8>, s: []const u8, width: usize) {
    const clen = utf8CharCount(s);
    if (clen >= width) {
        appendStr(out, s);
        return;
    }
    const diff = width - clen;
    const left_pad = diff / 2;
    const right_pad = diff - left_pad;
    let i: usize = 0;
    while (i < left_pad) {
        out.push(' ');
        i += 1;
    }
    appendStr(out, s);
    let j: usize = 0;
    while (j < right_pad) {
        out.push(' ');
        j += 1;
    }
}

pub fn center(s: []const u8, width: usize): CpVec<u8> {
    let out = CpVec<u8>.new();
    centerInto(*out, s, width);
    return out;
}

// ============================================================================
// pluralize
// ============================================================================

pub fn pluralize(count: i64, singular: []const u8, plural: []const u8): []const u8 {
    if (count == 1) {
        return singular;
    }
    return plural;
}

pub fn pluralizeDefault(count: i64): []const u8 {
    return pluralize(count, "", "s");
}

// ============================================================================
// wordcount
// ============================================================================

pub fn wordcount(s: []const u8): usize {
    let count: usize = 0;
    let in_word = false;
    let i: usize = 0;
    while (i < s.len) {
        if (isAsciiWhitespace(s[i])) {
            in_word = false;
        } else {
            if (!in_word) {
                count += 1;
                in_word = true;
            }
        }
        i += 1;
    }
    return count;
}

// ============================================================================
// linebreaks, linebreaksbr, paragraphbreaks
// ============================================================================

pub fn linebreaksbrInto(out: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\r' && i + 1 < s.len && s[i + 1] == '\n') {
            appendStr(out, "<br/>");
            i += 2;
        } else if (s[i] == '\n') {
            appendStr(out, "<br/>");
            i += 1;
        } else {
            out.push(s[i]);
            i += 1;
        }
    }
}

pub fn linebreaksbr(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    linebreaksbrInto(*out, s);
    return out;
}

pub fn linebreaksInto(out: *CpVec<u8>, s: []const u8) {
    appendStr(out, "<p>");
    let i: usize = 0;
    let nl_run: usize = 0;
    while (i < s.len) {
        if (s[i] == '\r' && i + 1 < s.len && s[i + 1] == '\n') {
            nl_run += 1;
            i += 2;
            continue;
        }
        if (s[i] == '\n') {
            nl_run += 1;
            i += 1;
            continue;
        }
        if (nl_run >= 2) {
            appendStr(out, "</p><p>");
        } else if (nl_run == 1) {
            appendStr(out, "<br/>");
        }
        nl_run = 0;
        out.push(s[i]);
        i += 1;
    }
    appendStr(out, "</p>");
}

pub fn linebreaks(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len + 7);
    linebreaksInto(*out, s);
    return out;
}

pub fn paragraphbreaksInto(out: *CpVec<u8>, s: []const u8) {
    appendStr(out, "<p>");
    let i: usize = 0;
    let nl_run: usize = 0;
    while (i < s.len) {
        if (s[i] == '\r' && i + 1 < s.len && s[i + 1] == '\n') {
            nl_run += 1;
            i += 2;
            continue;
        }
        if (s[i] == '\n') {
            nl_run += 1;
            i += 1;
            continue;
        }
        if (nl_run >= 2) {
            appendStr(out, "</p><p>");
        } else if (nl_run == 1) {
            out.push('\n');
        }
        nl_run = 0;
        out.push(s[i]);
        i += 1;
    }
    appendStr(out, "</p>");
}

pub fn paragraphbreaks(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len + 7);
    paragraphbreaksInto(*out, s);
    return out;
}

// ============================================================================
// assigned_or (default filter), unique, reject
// ============================================================================

pub fn assignedOrStr(val: []const u8, fallback: []const u8): []const u8 {
    if (val.len == 0) {
        return fallback;
    }
    return val;
}

pub fn assignedOrOptStr(val: ([]const u8)?, fallback: []const u8): []const u8 {
    if (v := val) {
        if (v.len > 0) {
            return v;
        }
    }
    return fallback;
}

pub fn assignedOrI64(val: i64, fallback: i64): i64 {
    if (val == 0) {
        return fallback;
    }
    return val;
}

pub fn uniqueStrs(items: []const []const u8): CpVec<[]const u8> {
    let out = CpVec<[]const u8>.new();
    let i: usize = 0;
    while (i < items.len) {
        let seen = false;
        let j: usize = 0;
        while (j < out.len) {
            if (strEq(out.at(j), items[i])) {
                seen = true;
                break;
            }
            j += 1;
        }
        if (!seen) {
            out.push(items[i]);
        }
        i += 1;
    }
    return out;
}

pub fn rejectStrs(items: []const []const u8, exclude: []const u8): CpVec<[]const u8> {
    let out = CpVec<[]const u8>.new();
    let i: usize = 0;
    while (i < items.len) {
        if (!strEq(items[i], exclude)) {
            out.push(items[i]);
        }
        i += 1;
    }
    return out;
}
