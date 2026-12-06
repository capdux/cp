// Fixed-capacity validated string wrappers for `num-format`, ported 1:1 from
// `num-format/src/strings.rs` (`DecString`, `InfString`, `MinString`, `NanString`,
// `PlusString`, `SepString`).

import {
    MAX_DEC_LEN,
    MAX_INF_LEN,
    MAX_MIN_LEN,
    MAX_NAN_LEN,
    MAX_PLUS_LEN,
    MAX_SEP_LEN,
} from "./constants.cp";
import { NumFormatError } from "./error.cp";

/// Fixed-capacity 8-byte validated string (used for decimal, minus, plus, separator).
pub struct SmallFmtString {
    pub buf: [8]u8;
    pub len: usize;

    pub static fn empty(): SmallFmtString {
        return SmallFmtString { buf: [0; 8], len: 0 };
    }

    pub static fn fromSlice(s: []const u8): SmallFmtString {
        let out = SmallFmtString { buf: [0; 8], len: 0 };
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

    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eq(other: SmallFmtString): bool {
        if (_.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (_.buf[i] != other.buf[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Fixed-capacity 64-byte validated string (used for NaN representation).
pub struct NanFmtString {
    pub buf: [64]u8;
    pub len: usize;

    pub static fn empty(): NanFmtString {
        return NanFmtString { buf: [0; 64], len: 0 };
    }

    pub static fn fromSlice(s: []const u8): NanFmtString {
        let out = NanFmtString { buf: [0; 64], len: 0 };
        let n = s.len;
        if (n > 64) {
            n = 64;
        }
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len = n;
        return out;
    }

    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn eq(other: NanFmtString): bool {
        if (_.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (_.buf[i] != other.buf[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Fixed-capacity 128-byte validated string (used for Infinity representation).
pub struct InfFmtString {
    pub buf: [128]u8;
    pub len: usize;

    pub static fn empty(): InfFmtString {
        return InfFmtString { buf: [0; 128], len: 0 };
    }

    pub static fn fromSlice(s: []const u8): InfFmtString {
        let out = InfFmtString { buf: [0; 128], len: 0 };
        let n = s.len;
        if (n > 128) {
            n = 128;
        }
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len = n;
        return out;
    }

    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn eq(other: InfFmtString): bool {
        if (_.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (_.buf[i] != other.buf[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Validates a decimal point string length against `MAX_DEC_LEN`.
pub fn validateDecimal(s: []const u8): NumFormatError {
    if (s.len > MAX_DEC_LEN) {
        return NumFormatError.capacity(s.len, MAX_DEC_LEN);
    }
    return NumFormatError.none();
}

/// Validates an infinity string length against `MAX_INF_LEN`.
pub fn validateInfinity(s: []const u8): NumFormatError {
    if (s.len > MAX_INF_LEN) {
        return NumFormatError.capacity(s.len, MAX_INF_LEN);
    }
    return NumFormatError.none();
}

/// Validates a minus sign string length against `MAX_MIN_LEN`.
pub fn validateMinusSign(s: []const u8): NumFormatError {
    if (s.len > MAX_MIN_LEN) {
        return NumFormatError.capacity(s.len, MAX_MIN_LEN);
    }
    return NumFormatError.none();
}

/// Validates a NaN string length against `MAX_NAN_LEN`.
pub fn validateNan(s: []const u8): NumFormatError {
    if (s.len > MAX_NAN_LEN) {
        return NumFormatError.capacity(s.len, MAX_NAN_LEN);
    }
    return NumFormatError.none();
}

/// Validates a plus sign string length against `MAX_PLUS_LEN`.
pub fn validatePlusSign(s: []const u8): NumFormatError {
    if (s.len > MAX_PLUS_LEN) {
        return NumFormatError.capacity(s.len, MAX_PLUS_LEN);
    }
    return NumFormatError.none();
}

/// Validates a thousands separator string length against `MAX_SEP_LEN`.
pub fn validateSeparator(s: []const u8): NumFormatError {
    if (s.len > MAX_SEP_LEN) {
        return NumFormatError.capacity(s.len, MAX_SEP_LEN);
    }
    return NumFormatError.none();
}
