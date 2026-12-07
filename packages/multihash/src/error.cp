// Error types for Multihash parsing, encoding, and sizing.
// 1:1 port of `multihash/src/error.rs`.

import { Vec } from "cap:collections";
import { IoError, IoErrorKind } from "./noStdIo.cp";

/// Varint decode error kinds mirroring `unsigned_varint::decode::Error`.
pub enum VarintErrorKind {
    None,
    Insufficient,
    Overflow,
    NotMinimal,
}

/// Top-level `Multihash` error category.
pub enum ErrorKind {
    None,
    Io,
    InvalidSize,
    Varint,
}

/// Opaque error struct for operations involving a `Multihash` (`multihash::Error`).
pub struct MultihashError {
    pub kind: ErrorKind = ErrorKind.None;
    pub invalid_size: u64 = 0;
    pub io_kind: IoErrorKind = IoErrorKind.None;
    pub varint_kind: VarintErrorKind = VarintErrorKind.None;

    pub static fn ok(): MultihashError {
        return MultihashError {};
    }

    pub static fn invalidSize(size: u64): MultihashError {
        return MultihashError { kind: ErrorKind.InvalidSize, invalid_size: size };
    }

    pub static fn insufficientVarintBytes(): MultihashError {
        return MultihashError { kind: ErrorKind.Varint, varint_kind: VarintErrorKind.Insufficient };
    }

    pub static fn varintOverflow(): MultihashError {
        return MultihashError { kind: ErrorKind.Varint, varint_kind: VarintErrorKind.Overflow };
    }

    pub static fn varintNotMinimal(): MultihashError {
        return MultihashError { kind: ErrorKind.Varint, varint_kind: VarintErrorKind.NotMinimal };
    }

    pub static fn fromIo(err: IoError): MultihashError {
        return MultihashError { kind: ErrorKind.Io, io_kind: err.kind };
    }

    pub fn isOk(): bool {
        return _.kind == ErrorKind.None;
    }

    pub fn eql(other: MultihashError): bool {
        return _.kind == other.kind &&
            _.invalid_size == other.invalid_size &&
            _.io_kind == other.io_kind &&
            _.varint_kind == other.varint_kind;
    }

    /// Formats a human-readable diagnostic message into `out`.
    pub fn formatDisplay(out: *Vec<u8>) {
        switch (_.kind) {
            ErrorKind.None => appendStr(out, "ok"),
            ErrorKind.Io => {
                switch (_.io_kind) {
                    IoErrorKind.WriteZero => appendStr(out, "io error: write zero"),
                    IoErrorKind.Interrupted => appendStr(out, "io error: interrupted"),
                    IoErrorKind.UnexpectedEof => appendStr(out, "io error: unexpected eof"),
                    IoErrorKind.None => appendStr(out, "io error"),
                }
            },
            ErrorKind.InvalidSize => {
                appendStr(out, "Invalid multihash size ");
                appendU64(out, _.invalid_size);
                out.push('.');
            },
            ErrorKind.Varint => {
                switch (_.varint_kind) {
                    VarintErrorKind.Insufficient => appendStr(out, "varint error: insufficient bytes"),
                    VarintErrorKind.Overflow => appendStr(out, "varint error: overflow"),
                    VarintErrorKind.NotMinimal => appendStr(out, "varint error: not minimal"),
                    VarintErrorKind.None => appendStr(out, "varint error"),
                }
            },
        }
    }
}

fn appendStr(out: *Vec<u8>, s: []const u8) {
    for (i of 0..s.len) out.push(s[i]);
}

fn appendU64(out: *Vec<u8>, val_in: u64) {
    if (val_in == 0) {
        out.push('0');
        return;
    }
    let digits: [20]u8 = [0; 20];
    let n: usize = 0;
    let v = val_in;
    while (v > 0) {
        digits[n] = ('0' as u8) + ((v % 10) as u8);
        v /= 10;
        n += 1;
    }
    let i = n;
    while (i > 0) {
        i -= 1;
        out.push(digits[i]);
    }
}
