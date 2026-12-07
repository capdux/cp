// Single-quote shell escaping for Bourne shells.
// 1:1 port of `gix-quote/src/single.rs`.

import { Vec } from "cap:collections";

/// Helper to push all bytes of `slice` into `buf`.
fn pushSlice(buf: *Vec<u8>, slice: []const u8) {
    let i: usize = 0;
    while (i < slice.len) {
        buf.push(slice[i]);
        i += 1;
    }
}

/// Find the first index in `haystack` containing either `'` (0x27) or `!` (0x21).
fn findQuoteOrBang(haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) {
        const b = haystack[i];
        if (b == '\'' || b == '!') {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Transforms the given `value` to be suitable for use as an argument for Bourne shells
/// by wrapping it into single quotes.
///
/// Every single-quote `'` is escaped as `'\''`, every exclamation mark `!` is escaped as `'\!'`,
/// and the entire string is enclosed in single quotes.
pub fn single(value: []const u8): Vec<u8> {
    let quoted: Vec<u8> = Vec.new();
    quoted.push('\'');

    let remaining = value;
    while (true) {
        const posOpt = findQuoteOrBang(remaining);
        if (pos := posOpt) {
            pushSlice(&quoted, remaining[0..pos]);
            quoted.push('\'');
            quoted.push('\\');
            quoted.push(remaining[pos]);
            quoted.push('\'');
            remaining = remaining[(pos + 1)..];
        } else {
            break;
        }
    }

    pushSlice(&quoted, remaining);
    quoted.push('\'');
    return quoted;
}
