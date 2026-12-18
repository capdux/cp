// konst/src/string.cp — Const string slicing, trimming, searching, splitting, char iterators, and concatenation.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/string.rs`, `src/string/*`).

import { CpVec } from "cap:col";
import { Ordering, eqBytes, cmpBytes } from "./ordering.cp";
import { DecodedChar, decodeUtf8First, decodeUtf8Last, isCharBoundary } from "./chr.cp";

pub fn strEq(a: []const u8, b: []const u8): bool { return eqBytes(a, b); }
pub fn strCmp(a: []const u8, b: []const u8): Ordering { return cmpBytes(a, b); }

pub fn strGet(s: []const u8, start: usize, end: usize): ([]const u8)? {
    if (start > end || end > s.len) {
        return null;
    }
    if (!isCharBoundary(s, start) || !isCharBoundary(s, end)) {
        return null;
    }
    return s[start .. end];
}

pub fn strGetFrom(s: []const u8, start: usize): ([]const u8)? {
    return strGet(s, start, s.len);
}

pub fn strGetUpTo(s: []const u8, end: usize): ([]const u8)? {
    return strGet(s, 0, end);
}

pub fn strSplitAt(s: []const u8, mid: usize): [[]const u8, []const u8]? {
    if (mid > s.len || !isCharBoundary(s, mid)) {
        return null;
    }
    return [s[0 .. mid], s[mid .. s.len]];
}

pub fn strStartsWith(s: []const u8, pat: []const u8): bool {
    if (pat.len > s.len) {
        return false;
    }
    return eqBytes(s[0 .. pat.len], pat);
}

pub fn strEndsWith(s: []const u8, pat: []const u8): bool {
    if (pat.len > s.len) {
        return false;
    }
    return eqBytes(s[s.len - pat.len .. s.len], pat);
}

pub fn strStripPrefix(s: []const u8, pat: []const u8): ([]const u8)? {
    if (!strStartsWith(s, pat)) {
        return null;
    }
    return s[pat.len .. s.len];
}

pub fn strStripSuffix(s: []const u8, pat: []const u8): ([]const u8)? {
    if (!strEndsWith(s, pat)) {
        return null;
    }
    return s[0 .. s.len - pat.len];
}

fn isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

pub fn strTrimStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isSpace(s[i])) {
        i += 1;
    }
    return s[i .. s.len];
}

pub fn strTrimEnd(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isSpace(s[end - 1])) {
        end -= 1;
    }
    return s[0 .. end];
}

pub fn strTrim(s: []const u8): []const u8 {
    return strTrimEnd(strTrimStart(s));
}

pub fn strTrimStartMatches(s: []const u8, pat: []const u8): []const u8 {
    if (pat.len == 0) {
        return s;
    }
    let cur = s;
    while (strStartsWith(cur, pat)) {
        cur = cur[pat.len .. cur.len];
    }
    return cur;
}

pub fn strTrimEndMatches(s: []const u8, pat: []const u8): []const u8 {
    if (pat.len == 0) {
        return s;
    }
    let cur = s;
    while (strEndsWith(cur, pat)) {
        cur = cur[0 .. cur.len - pat.len];
    }
    return cur;
}

pub fn strTrimMatches(s: []const u8, pat: []const u8): []const u8 {
    return strTrimEndMatches(strTrimStartMatches(s, pat), pat);
}

pub fn strFind(s: []const u8, pat: []const u8): usize? {
    if (pat.len == 0) {
        return 0;
    }
    if (pat.len > s.len) {
        return null;
    }
    let i: usize = 0;
    while (i + pat.len <= s.len) {
        if (eqBytes(s[i .. i + pat.len], pat)) {
            return i;
        }
        i += 1;
    }
    return null;
}

pub fn strRFind(s: []const u8, pat: []const u8): usize? {
    if (pat.len == 0) {
        return s.len;
    }
    if (pat.len > s.len) {
        return null;
    }
    let i = s.len - pat.len + 1;
    while (i > 0) {
        i -= 1;
        if (eqBytes(s[i .. i + pat.len], pat)) {
            return i;
        }
    }
    return null;
}

pub fn strContains(s: []const u8, pat: []const u8): bool {
    return strFind(s, pat) != null;
}

pub fn strSplitOnce(s: []const u8, pat: []const u8): [[]const u8, []const u8]? {
    if (pos := strFind(s, pat)) {
        return [s[0 .. pos], s[pos + pat.len .. s.len]];
    }
    return null;
}

pub fn strRSplitOnce(s: []const u8, pat: []const u8): [[]const u8, []const u8]? {
    if (pos := strRFind(s, pat)) {
        return [s[0 .. pos], s[pos + pat.len .. s.len]];
    }
    return null;
}

// ============================================================================
// StrSplit, StrRSplit, StrSplitTerminator, StrChars, StrCharIndices, StrLines
// ============================================================================

pub struct StrSplit {
    rem: []const u8 = "";
    pat: []const u8 = "";
    finished: bool = false;

    pub static fn new(s: []const u8, pat: []const u8): StrSplit {
        return StrSplit{ rem: s, pat: pat, finished: false };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.finished) {
            return null;
        }
        if (_.pat.len == 0) {
            _.finished = true;
            return _.rem;
        }
        if (pos := strFind(_.rem, _.pat)) {
            const part = _.rem[0 .. pos];
            _.rem = _.rem[pos + _.pat.len .. _.rem.len];
            return part;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct StrRSplit {
    rem: []const u8 = "";
    pat: []const u8 = "";
    finished: bool = false;

    pub static fn new(s: []const u8, pat: []const u8): StrRSplit {
        return StrRSplit{ rem: s, pat: pat, finished: false };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.finished) {
            return null;
        }
        if (_.pat.len == 0) {
            _.finished = true;
            return _.rem;
        }
        if (pos := strRFind(_.rem, _.pat)) {
            const part = _.rem[pos + _.pat.len .. _.rem.len];
            _.rem = _.rem[0 .. pos];
            return part;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct StrSplitTerminator {
    rem: []const u8 = "";
    pat: []const u8 = "";
    finished: bool = false;

    pub static fn new(s: []const u8, pat: []const u8): StrSplitTerminator {
        return StrSplitTerminator{ rem: s, pat: pat, finished: s.len == 0 };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.finished || _.rem.len == 0) {
            _.finished = true;
            return null;
        }
        if (pos := strFind(_.rem, _.pat)) {
            const part = _.rem[0 .. pos];
            _.rem = _.rem[pos + _.pat.len .. _.rem.len];
            if (_.rem.len == 0) {
                _.finished = true;
            }
            return part;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct StrChars {
    rem: []const u8 = "";

    pub static fn new(s: []const u8): StrChars {
        return StrChars{ rem: s };
    }

    pub fn asStr(): []const u8 {
        return _.rem;
    }

    pub fn next(*_): u32? {
        if (decoded := decodeUtf8First(_.rem)) {
            _.rem = _.rem[decoded.byte_len .. _.rem.len];
            return decoded.cp;
        }
        return null;
    }

    pub fn nextBack(*_): u32? {
        if (decoded := decodeUtf8Last(_.rem)) {
            _.rem = _.rem[0 .. _.rem.len - decoded.byte_len];
            return decoded.cp;
        }
        return null;
    }

    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.next() != null) {
            n += 1;
        }
        return n;
    }
}

pub struct CharIndex {
    index: usize = 0;
    ch: u32 = 0;
}

pub struct StrCharIndices {
    rem: []const u8 = "";
    offset: usize = 0;

    pub static fn new(s: []const u8): StrCharIndices {
        return StrCharIndices{ rem: s, offset: 0 };
    }

    pub fn next(*_): CharIndex? {
        if (decoded := decodeUtf8First(_.rem)) {
            const idx = _.offset;
            _.rem = _.rem[decoded.byte_len .. _.rem.len];
            _.offset += decoded.byte_len;
            return CharIndex{ index: idx, ch: decoded.cp };
        }
        return null;
    }
}

pub struct StrLines {
    rem: []const u8 = "";

    pub static fn new(s: []const u8): StrLines {
        return StrLines{ rem: s };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.rem.len == 0) {
            return null;
        }
        if (pos := strFind(_.rem, "\n")) {
            let end = pos;
            if (end > 0 && _.rem[end - 1] == '\r') {
                end -= 1;
            }
            const line = _.rem[0 .. end];
            _.rem = _.rem[pos + 1 .. _.rem.len];
            return line;
        }
        const last = _.rem;
        _.rem = "";
        return last;
    }
}

pub fn concatStrs(parts: []const []const u8): CpVec<u8> {
    let total: usize = 0;
    let i: usize = 0;
    while (i < parts.len) {
        total += parts[i].len;
        i += 1;
    }
    let out = CpVec<u8>.withCapacity(total);
    let j: usize = 0;
    while (j < parts.len) {
        const p = parts[j];
        let k: usize = 0;
        while (k < p.len) {
            out.push(p[k]);
            k += 1;
        }
        j += 1;
    }
    return out;
}

pub fn joinStrs(sep: []const u8, parts: []const []const u8): CpVec<u8> {
    let out = CpVec<u8>.new();
    let i: usize = 0;
    while (i < parts.len) {
        if (i > 0) {
            let s: usize = 0;
            while (s < sep.len) {
                out.push(sep[s]);
                s += 1;
            }
        }
        const p = parts[i];
        let k: usize = 0;
        while (k < p.len) {
            out.push(p[k]);
            k += 1;
        }
        i += 1;
    }
    return out;
}

pub fn repeatStr(s: []const u8, count: usize): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len * count);
    let i: usize = 0;
    while (i < count) {
        let k: usize = 0;
        while (k < s.len) {
            out.push(s[k]);
            k += 1;
        }
        i += 1;
    }
    return out;
}
