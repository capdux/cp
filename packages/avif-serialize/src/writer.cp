// writer.cp — ISO-BMFF binary box writer backend and error types
// 1:1 port of `crates.io/avif-serialize@0.8.9/src/writer.rs`.

const std = @import("std");
import { Vec } from "cap:collections";

/// Out-of-memory sentinel matching upstream `OOM`.
pub struct OOM {}

/// Error categories returned during AVIF box construction and serialization.
pub enum AvifErrorKind {
    None,
    InvalidInput,
    OutOfMemory,
    BoxLengthMismatch,
}

/// Structured error returned by AVIF serialization APIs.
pub struct AvifError {
    pub kind: AvifErrorKind,
    pub message: []const u8,

    pub static fn ok() -> AvifError {
        return AvifError {
            kind: AvifErrorKind.None,
            message: "",
        };
    }

    pub static fn invalidInput(msg: []const u8) -> AvifError {
        return AvifError {
            kind: AvifErrorKind.InvalidInput,
            message: msg,
        };
    }

    pub static fn oom() -> AvifError {
        return AvifError {
            kind: AvifErrorKind.OutOfMemory,
            message: "out of memory",
        };
    }

    pub static fn lengthMismatch(msg: []const u8) -> AvifError {
        return AvifError {
            kind: AvifErrorKind.BoxLengthMismatch,
            message: msg,
        };
    }

    pub fn isOk() -> bool {
        return _.kind == AvifErrorKind.None;
    }

    pub fn isErr() -> bool {
        return _.kind != AvifErrorKind.None;
    }
}

/// Big-endian ISO-BMFF box writer backed by `Vec<u8>`.
/// Tracks remaining expected bytes (`left`) for box framing verification.
pub struct Writer {
    pub out: *Vec<u8>,
    pub left: usize,
    pub track_left: bool,

    pub static fn new(out: *Vec<u8>) -> Writer {
        return Writer {
            out: out,
            left: 0,
            track_left: false,
        };
    }

    /// Begin writing a full box (`size: u32`, `typ: [4]u8`, `version: u8`, `flags: [3]u8`).
    pub fn fullBox(*_, box_len: usize, typ: [4]u8, version: u8) -> Writer {
        let mut_b = _.basicBox(box_len, typ);
        let hdr: [4]u8 = [version, 0, 0, 0];
        mut_b.push(hdr[0..4]);
        return mut_b;
    }

    /// Begin writing a basic box (`size: u32` or extended `size: u64`, `typ: [4]u8`).
    pub fn basicBox(*_, box_len: usize, typ: [4]u8) -> Writer {
        if (_.track_left && _.left >= box_len) {
            _.left -= box_len;
        }
        let mut_b = Writer {
            out: _.out,
            left: box_len,
            track_left: true,
        };
        if (box_len <= 0xFFFFFFFF) {
            mut_b.writeU32(@as(u32, @intCast(box_len)));
        } else {
            mut_b.writeU32(1);
            mut_b.writeU64(@as(u64, @intCast(box_len)));
        }
        mut_b.push(typ[0..4]);
        return mut_b;
    }

    /// Append raw byte slice to the output buffer.
    pub fn push(*_, data: []const u8) {
        if (_.track_left && _.left >= data.len) {
            _.left -= data.len;
        }
        let mut_i: usize = 0;
        while (mut_i < data.len) {
            _.out.push(data[mut_i]);
            mut_i += 1;
        }
    }

    /// Append a single `u8`.
    pub fn writeU8(*_, val: u8) {
        let buf: [1]u8 = [val];
        _.push(buf[0..1]);
    }

    /// Append a big-endian `u16`.
    pub fn writeU16(*_, val: u16) {
        let buf: [2]u8 = [
            @as(u8, @intCast((val >> 8) & 0xFF)),
            @as(u8, @intCast(val & 0xFF)),
        ];
        _.push(buf[0..2]);
    }

    /// Append a big-endian `u32`.
    pub fn writeU32(*_, val: u32) {
        let buf: [4]u8 = [
            @as(u8, @intCast((val >> 24) & 0xFF)),
            @as(u8, @intCast((val >> 16) & 0xFF)),
            @as(u8, @intCast((val >> 8) & 0xFF)),
            @as(u8, @intCast(val & 0xFF)),
        ];
        _.push(buf[0..4]);
    }

    /// Append a big-endian `u64`.
    pub fn writeU64(*_, val: u64) {
        let buf: [8]u8 = [
            @as(u8, @intCast((val >> 56) & 0xFF)),
            @as(u8, @intCast((val >> 48) & 0xFF)),
            @as(u8, @intCast((val >> 40) & 0xFF)),
            @as(u8, @intCast((val >> 32) & 0xFF)),
            @as(u8, @intCast((val >> 24) & 0xFF)),
            @as(u8, @intCast((val >> 16) & 0xFF)),
            @as(u8, @intCast((val >> 8) & 0xFF)),
            @as(u8, @intCast(val & 0xFF)),
        ];
        _.push(buf[0..8]);
    }

    /// Returns true if all expected bytes for this box were written.
    pub fn isComplete() -> bool {
        return !_.track_left || _.left == 0;
    }
}
