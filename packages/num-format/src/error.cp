// Error types for `num-format`, ported 1:1 from `num-format/src/error.rs` and `error_kind.rs`.

import { MAX_ERR_LEN } from "./constants.cp";

/// Discriminant for `NumFormatError` (mirrors `num_format::ErrorKind`).
pub enum ErrorKind {
    /// No error.
    None,
    /// Input exceeds fixed buffer capacity.
    Capacity,
    /// Locale name contains an interior nul byte.
    InteriorNulByte,
    /// Other miscellaneous error.
    Other,
    /// Failed to parse input into a valid locale.
    ParseLocale,
    /// Failed to parse input into a number.
    ParseNumber,
    /// OS locale API returned invalid data.
    SystemInvalidReturn,
    /// System locale uses an unsupported encoding.
    SystemUnsupportedEncoding,
    /// System locale returned unsupported grouping data.
    SystemUnsupportedGrouping,
}

/// Unified error type for `num-format` (mirrors `num_format::Error`).
pub struct NumFormatError {
    pub kind_val: ErrorKind;
    pub input_len: usize;
    pub cap_len: usize;
    pub detail_buf: [128]u8;
    pub detail_len: usize;

    pub static fn none(): NumFormatError {
        return NumFormatError {
            kind_val: ErrorKind.None,
            input_len: 0,
            cap_len: 0,
            detail_buf: [0; 128],
            detail_len: 0,
        };
    }

    pub static fn capacity(len: usize, cap: usize): NumFormatError {
        return NumFormatError {
            kind_val: ErrorKind.Capacity,
            input_len: len,
            cap_len: cap,
            detail_buf: [0; 128],
            detail_len: 0,
        };
    }

    static fn withDetail(k: ErrorKind, msg: []const u8): NumFormatError {
        let e = NumFormatError {
            kind_val: k,
            input_len: 0,
            cap_len: 0,
            detail_buf: [0; 128],
            detail_len: 0,
        };
        let n = msg.len;
        if (n > MAX_ERR_LEN) {
            n = MAX_ERR_LEN;
        }
        let i: usize = 0;
        while (i < n) {
            e.detail_buf[i] = msg[i];
            i += 1;
        }
        e.detail_len = n;
        return e;
    }

    pub static fn interiorNulByte(locale_name: []const u8): NumFormatError {
        return NumFormatError.withDetail(ErrorKind.InteriorNulByte, locale_name);
    }

    pub static fn other(msg: []const u8): NumFormatError {
        return NumFormatError.withDetail(ErrorKind.Other, msg);
    }

    pub static fn parseLocale(input: []const u8): NumFormatError {
        return NumFormatError.withDetail(ErrorKind.ParseLocale, input);
    }

    pub static fn parseNumber(input: []const u8): NumFormatError {
        return NumFormatError.withDetail(ErrorKind.ParseNumber, input);
    }

    pub static fn systemInvalidReturn(msg: []const u8): NumFormatError {
        return NumFormatError.withDetail(ErrorKind.SystemInvalidReturn, msg);
    }

    pub static fn systemUnsupportedEncoding(enc: []const u8): NumFormatError {
        return NumFormatError.withDetail(ErrorKind.SystemUnsupportedEncoding, enc);
    }

    pub static fn systemUnsupportedGrouping(msg: []const u8): NumFormatError {
        return NumFormatError.withDetail(ErrorKind.SystemUnsupportedGrouping, msg);
    }

    pub fn isErr(): bool {
        return _.kind_val != ErrorKind.None;
    }

    pub fn kind(): ErrorKind {
        return _.kind_val;
    }

    pub fn detail(): []const u8 {
        return _.detail_buf[0.._.detail_len];
    }

    pub fn description(): []const u8 {
        if (_.kind_val == ErrorKind.Capacity) {
            return "input exceeds buffer capacity";
        }
        if (_.kind_val == ErrorKind.InteriorNulByte) {
            return "locale name contains an interior nul byte";
        }
        if (_.kind_val == ErrorKind.ParseLocale) {
            return "failed to parse input into a valid locale";
        }
        if (_.kind_val == ErrorKind.ParseNumber) {
            return "failed to parse input into a number";
        }
        if (_.kind_val == ErrorKind.SystemInvalidReturn) {
            return "system locale API returned invalid data";
        }
        if (_.kind_val == ErrorKind.SystemUnsupportedEncoding) {
            return "system locale uses an unsupported encoding";
        }
        if (_.kind_val == ErrorKind.SystemUnsupportedGrouping) {
            return "system locale returned unsupported grouping";
        }
        if (_.detail_len > 0) {
            return _.detail();
        }
        return "num-format error";
    }
}
