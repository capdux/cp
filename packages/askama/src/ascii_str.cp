// askama/src/ascii_str.cp — AsciiChar and AsciiStr compact zero-copy ASCII representation.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/ascii_str.rs`).

import { CpVec } from "cap:collections";
import { appendStr, strEq } from "./error.cp";

pub struct AsciiChar {
    byte: u8 = 0;

    pub static fn fromByte(b: u8): AsciiChar? {
        if (b < 0x80) {
            return AsciiChar{ byte: b };
        }
        return null;
    }

    pub static fn fromByteUnchecked(b: u8): AsciiChar {
        return AsciiChar{ byte: b & 0x7F };
    }

    pub fn asByte(): u8 {
        return _.byte;
    }

    pub fn isEmpty(): bool {
        return _.byte == 0;
    }

    pub fn isAsciiAlpha(): bool {
        return (_.byte >= 'a' && _.byte <= 'z') || (_.byte >= 'A' && _.byte <= 'Z');
    }

    pub fn isAsciiDigit(): bool {
        return _.byte >= '0' && _.byte <= '9';
    }

    pub fn isAsciiHexDigit(): bool {
        return _.isAsciiDigit() || (_.byte >= 'a' && _.byte <= 'f') || (_.byte >= 'A' && _.byte <= 'F');
    }

    pub fn isAsciiAlphanumeric(): bool {
        return _.isAsciiAlpha() || _.isAsciiDigit();
    }

    pub fn isAsciiWhitespace(): bool {
        return _.byte == ' ' || _.byte == '\t' || _.byte == '\n' || _.byte == '\r' || _.byte == 0x0C;
    }

    pub fn toLower(): AsciiChar {
        if (_.byte >= 'A' && _.byte <= 'Z') {
            return AsciiChar{ byte: _.byte + 32 };
        }
        return _;
    }

    pub fn toUpper(): AsciiChar {
        if (_.byte >= 'a' && _.byte <= 'z') {
            return AsciiChar{ byte: _.byte - 32 };
        }
        return _;
    }
}

pub struct AsciiStr {
    data: []const u8 = "";

    pub static fn new(s: []const u8): AsciiStr? {
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] >= 0x80) {
                return null;
            }
            i += 1;
        }
        return AsciiStr{ data: s };
    }

    pub static fn newSized(s: []const u8, max_len: usize): AsciiStr? {
        if (s.len > max_len) {
            return null;
        }
        return AsciiStr.new(s);
    }

    pub static fn empty(): AsciiStr {
        return AsciiStr{ data: "" };
    }

    pub fn asStr(): []const u8 {
        return _.data;
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn get(idx: usize): AsciiChar? {
        if (idx >= _.data.len) {
            return null;
        }
        return AsciiChar{ byte: _.data[idx] };
    }

    pub fn eqStr(other: []const u8): bool {
        return strEq(_.data, other);
    }

    pub fn writeTo(out: *CpVec<u8>) {
        appendStr(out, _.data);
    }
}

pub struct ShortAscii {
    buf: [8]u8 = [0; 8];
    len: usize = 0;

    pub static fn empty(): ShortAscii {
        return ShortAscii{ buf: [0; 8], len: 0 };
    }

    pub static fn fromStr(s: []const u8): ShortAscii {
        let out = ShortAscii{ buf: [0; 8], len: 0 };
        let n = s.len;
        if (n > 8) {
            n = 8;
        }
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len = n;
        return out;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn writeTo(out: *CpVec<u8>) {
        let i: usize = 0;
        while (i < _.len) {
            out.push(_.buf[i]);
            i += 1;
        }
    }
}
