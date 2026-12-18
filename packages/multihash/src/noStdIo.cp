// Minimal `no_std` I/O reader/writer backfill for Multihash streaming.
// 1:1 port of `multihash/src/no_std_io/{error,traits,impls}.rs`.

import { CpVec } from "cap:col";

/// Categories of `no_std` I/O errors (`no_std_io::ErrorKind`).
pub enum IoErrorKind {
    None,
    WriteZero,
    Interrupted,
    UnexpectedEof,
}

/// Minimal `no_std` I/O error (`no_std_io::Error`).
pub struct IoError {
    pub kind: IoErrorKind = IoErrorKind.None;
    pub message: []const u8 = "";

    pub static fn ok(): IoError {
        return IoError { kind: IoErrorKind.None, message: "" };
    }

    pub static fn new(kind: IoErrorKind, msg: []const u8): IoError {
        return IoError { kind: kind, message: msg };
    }

    pub fn isOk(): bool {
        return _.kind == IoErrorKind.None;
    }

    pub fn eql(other: IoError): bool {
        return _.kind == other.kind;
    }
}

/// Result of an I/O read/write returning byte count.
pub struct IoCountResult {
    pub ok: bool = true;
    pub count: usize = 0;
    pub err: IoError = IoError.ok();
}

/// Cursor-based reader over an immutable byte slice (`&[u8]` Read impl).
pub struct SliceReader {
    pub data: []const u8 = "",
    pub pos: usize = 0;

    pub static fn new(data: []const u8): SliceReader {
        return SliceReader { data: data, pos: 0 };
    }

    pub fn remaining(): []const u8 {
        if (_.pos >= _.data.len) return "";
        return _.data[_.pos.._.data.len];
    }

    pub fn remainingLen(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    /// Reads up to `buf.len` bytes into `buf`, advancing the cursor.
    pub fn read(*_, buf: []u8): IoCountResult {
        const avail = _.remainingLen();
        const amt = if (avail < buf.len) avail else buf.len;
        for (i of 0..amt) {
            buf[i] = _.data[_.pos + i];
        }
        _.pos += amt;
        return IoCountResult { ok: true, count: amt, err: IoError.ok() };
    }

    /// Reads exactly `buf.len` bytes into `buf`, or returns `UnexpectedEof`.
    pub fn readExact(*_, buf: []u8): IoError {
        if (_.remainingLen() < buf.len) {
            return IoError.new(IoErrorKind.UnexpectedEof, "failed to fill whole buffer");
        }
        for (i of 0..buf.len) {
            buf[i] = _.data[_.pos + i];
        }
        _.pos += buf.len;
        return IoError.ok();
    }

    /// Reads a single byte, or returns `null` at EOF.
    pub fn readByte(*_): u8? {
        if (_.pos >= _.data.len) return null;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }
}

/// Cursor-based writer into a fixed mutable byte slice (`&mut [u8]` Write impl).
pub struct SliceWriter {
    pub buf: []u8;
    pub pos: usize = 0;

    pub static fn new(buf: []u8): SliceWriter {
        return SliceWriter { buf: buf, pos: 0 };
    }

    pub fn remainingLen(): usize {
        if (_.pos >= _.buf.len) return 0;
        return _.buf.len - _.pos;
    }

    pub fn written(): []const u8 {
        return _.buf[0.._.pos];
    }

    /// Writes as many bytes as fit into `_.buf`.
    pub fn write(*_, src: []const u8): IoCountResult {
        const avail = _.remainingLen();
        const amt = if (avail < src.len) avail else src.len;
        for (i of 0..amt) {
            _.buf[_.pos + i] = src[i];
        }
        _.pos += amt;
        return IoCountResult { ok: true, count: amt, err: IoError.ok() };
    }

    /// Writes all bytes of `src` into `_.buf`, or returns `WriteZero` if space is insufficient.
    pub fn writeAll(*_, src: []const u8): IoError {
        if (_.remainingLen() < src.len) {
            return IoError.new(IoErrorKind.WriteZero, "failed to write whole buffer");
        }
        for (i of 0..src.len) {
            _.buf[_.pos + i] = src[i];
        }
        _.pos += src.len;
        return IoError.ok();
    }
}

/// Appending writer backed by a growable `CpVec<u8>` (`CpVec<u8>` Write impl).
pub struct VecWriter {
    pub out: *CpVec<u8>;

    pub static fn new(out: *CpVec<u8>): VecWriter {
        return VecWriter { out: out };
    }

    pub fn writeAll(*_, src: []const u8): IoError {
        for (i of 0..src.len) {
            _.out.push(src[i]);
        }
        return IoError.ok();
    }
}
