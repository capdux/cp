// packages/encoding-rs-io/src/decoder.cp
// Streaming character decoder backing `encoding-rs-io` (UTF-8, UTF-16LE, UTF-16BE, Windows-1252, Latin1).
const std = @import("std");
import { encodeCodepoint, utf8SeqLen } from "cap:utf8";
import { lookupEncodingLabel, EncodingLabel } from "cap:encoding";

pub const REPLACEMENT_UTF8: [3]u8 = [0xEF, 0xBF, 0xBD];

/// Result of a single streaming decode call, matching `encoding_rs::CoderResult`.
pub const CoderResult = enum {
    input_empty,
    output_full,
};

/// Return tuple from `Decoder.decodeToUtf8`.
pub struct TranscodeStep {
    pub result: CoderResult,
    pub bytes_read: usize,
    pub bytes_written: usize,
    pub had_errors: bool,
}

/// Supported source encodings for streaming transcoding to UTF-8.
pub const Encoding = enum {
    utf8,
    utf16le,
    utf16be,
    windows1252,
    iso8859_1,

    pub fn name(): []const u8 {
        return switch (_) {
            .utf8 => "UTF-8",
            .utf16le => "UTF-16LE",
            .utf16be => "UTF-16BE",
            .windows1252 => "windows-1252",
            .iso8859_1 => "ISO-8859-1",
        };
    }

    pub fn eql(other: Encoding): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }

    /// Look up an `Encoding` by WHATWG label (case-insensitive, trimmed).
    pub static fn forLabel(label: []const u8): Encoding? {
        if (enc_label := lookupEncodingLabel(label)) {
            return switch (enc_label) {
                .Utf8 => .utf8,
                .Utf16Le => .utf16le,
                .Utf16Be => .utf16be,
                .Windows1252 => .windows1252,
                else => null,
            };
        }
        if (std.ascii.eqlIgnoreCase(label, "latin1") or std.ascii.eqlIgnoreCase(label, "iso-8859-1")) {
            return .iso8859_1;
        }
        return null;
    }

    /// Detect BOM encoding and BOM length from leading bytes, matching `encoding_rs::Encoding::for_bom`.
    pub static fn forBom(bytes: []const u8): BomMatch? {
        if (bytes.len >= 3 and bytes[0] == 0xEF and bytes[1] == 0xBB and bytes[2] == 0xBF) {
            return BomMatch{ .encoding = .utf8, .bom_len = 3 };
        }
        if (bytes.len >= 2 and bytes[0] == 0xFF and bytes[1] == 0xFE) {
            return BomMatch{ .encoding = .utf16le, .bom_len = 2 };
        }
        if (bytes.len >= 2 and bytes[0] == 0xFE and bytes[1] == 0xFF) {
            return BomMatch{ .encoding = .utf16be, .bom_len = 2 };
        }
        return null;
    }

    pub fn newDecoderWithBomRemoval(): Decoder {
        return Decoder.init(_, true);
    }

    pub fn newDecoderWithoutBomHandling(): Decoder {
        return Decoder.init(_, false);
    }
};

pub const UTF_8: Encoding = .utf8;
pub const UTF_16LE: Encoding = .utf16le;
pub const UTF_16BE: Encoding = .utf16be;
pub const WINDOWS_1252: Encoding = .windows1252;

pub struct BomMatch {
    pub encoding: Encoding,
    pub bom_len: usize,
}

/// Windows-1252 C1 control range (0x80..=0x9F) Unicode codepoint mapping table.
const WIN1252_C1: [32]u32 = [
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
];

fn writeReplacement(dst: []u8, pos: *usize): bool {
    if (pos.* + 3 > dst.len) return false;
    dst[pos.*] = 0xEF;
    dst[pos.* + 1] = 0xBF;
    dst[pos.* + 2] = 0xBD;
    pos.* += 3;
    return true;
}

fn writeScalar(cp: u32, dst: []u8, pos: *usize): bool {
    let tmp: [4]u8 = [0, 0, 0, 0];
    const n = encodeCodepoint(cp, &tmp);
    if (n == 0) return writeReplacement(dst, pos);
    if (pos.* + n > dst.len) return false;
    @memcpy(dst[pos.* .. pos.* + n], tmp[0..n]);
    pos.* += n;
    return true;
}

/// Stateful streaming decoder to UTF-8 with Unicode replacement character on invalid sequences.
pub struct Decoder {
    enc: Encoding,
    bom_pending: bool,
    bom_buf: [3]u8 = [0, 0, 0],
    bom_seen: u8 = 0,
    // UTF-16 streaming state
    has_pending_byte: bool = false,
    pending_byte: u8 = 0,
    pending_high_surrogate: u16 = 0,
    // UTF-8 streaming state
    utf8_buf: [4]u8 = [0, 0, 0, 0],
    utf8_len: u8 = 0,
    utf8_needed: u8 = 0,

    pub static fn init(enc: Encoding, remove_bom: bool): Decoder {
        return Decoder{
            .enc = enc,
            .bom_pending = remove_bom and (enc == .utf8 or enc == .utf16le or enc == .utf16be),
        };
    }

    pub fn encoding(): Encoding {
        return _.enc;
    }

    pub fn decodeToUtf8(*_, src: []const u8, dst: []u8, last: bool): TranscodeStep {
        let in_pos: usize = 0;
        let out_pos: usize = 0;
        let had_errors = false;

        // Handle leading BOM stripping if configured.
        if (_.bom_pending) {
            const expected_bom_len: usize = if (_.enc == .utf8) 3 else 2;
            while (_.bom_seen < expected_bom_len and in_pos < src.len) {
                const b = src[in_pos];
                const expected: u8 = switch (_.enc) {
                    .utf8 => if (_.bom_seen == 0) 0xEF else if (_.bom_seen == 1) 0xBB else 0xBF,
                    .utf16le => if (_.bom_seen == 0) 0xFF else 0xFE,
                    .utf16be => if (_.bom_seen == 0) 0xFE else 0xFF,
                    else => 0,
                };
                if (b == expected) {
                    _.bom_buf[_.bom_seen] = b;
                    _.bom_seen += 1;
                    in_pos += 1;
                } else {
                    // Not a BOM; replay buffered prefix bytes into decoder.
                    _.bom_pending = false;
                    const replay_len: usize = _.bom_seen;
                    _.bom_seen = 0;
                    if (replay_len > 0) {
                        const r = _.decodePayload(_.bom_buf[0..replay_len], dst, &out_pos, false, &had_errors);
                        if (r.result == .output_full) {
                            return TranscodeStep{ .result = .output_full, .bytes_read = in_pos, .bytes_written = out_pos, .had_errors = had_errors };
                        }
                    }
                    break;
                }
            }
            if (_.bom_pending) {
                if (_.bom_seen == expected_bom_len) {
                    _.bom_pending = false;
                    _.bom_seen = 0;
                } else if (last) {
                    _.bom_pending = false;
                    const replay_len: usize = _.bom_seen;
                    _.bom_seen = 0;
                    if (replay_len > 0) {
                        * = _.decodePayload(_.bom_buf[0..replay_len], dst, &out_pos, true, &had_errors);
                    }
                    return TranscodeStep{ .result = .input_empty, .bytes_read = in_pos, .bytes_written = out_pos, .had_errors = had_errors };
                } else {
                    return TranscodeStep{ .result = .input_empty, .bytes_read = in_pos, .bytes_written = out_pos, .had_errors = had_errors };
                }
            }
        }

        const res = _.decodePayload(src[in_pos..], dst, &out_pos, last, &had_errors);
        return TranscodeStep{
            .result = res.result,
            .bytes_read = in_pos + res.consumed,
            .bytes_written = out_pos,
            .had_errors = had_errors,
        };
    }

    const PayloadStep = struct {
        result: CoderResult,
        consumed: usize,
    };

    fn decodePayload(*_, src: []const u8, dst: []u8, out_pos: *usize, last: bool, had_errors: *bool): PayloadStep {
        return switch (_.enc) {
            .utf16le => _.decodeUtf16(src, dst, out_pos, last, had_errors, true),
            .utf16be => _.decodeUtf16(src, dst, out_pos, last, had_errors, false),
            .utf8 => _.decodeUtf8(src, dst, out_pos, last, had_errors),
            .windows1252 => _.decodeSingleByte(src, dst, out_pos, true),
            .iso8859_1 => _.decodeSingleByte(src, dst, out_pos, false),
        };
    }

    fn decodeSingleByte(*_, src: []const u8, dst: []u8, out_pos: *usize, win1252: bool): PayloadStep {
        let i: usize = 0;
        while (i < src.len) {
            const b = src[i];
            const cp: u32 = if (b < 0x80) @as(u32, b)
                else if (win1252 and b >= 0x80 and b <= 0x9F) WIN1252_C1[b - 0x80]
                else @as(u32, b);
            if (!writeScalar(cp, dst, out_pos)) {
                return PayloadStep{ .result = .output_full, .consumed = i };
            }
            i += 1;
        }
        return PayloadStep{ .result = .input_empty, .consumed = i };
    }

    fn decodeUtf16(*_, src: []const u8, dst: []u8, out_pos: *usize, last: bool, had_errors: *bool, le: bool): PayloadStep {
        let i: usize = 0;
        while (i < src.len) {
            if (!_.has_pending_byte) {
                if (i + 1 >= src.len) {
                    _.pending_byte = src[i];
                    _.has_pending_byte = true;
                    i += 1;
                    break;
                }
            }
            let b0: u8 = 0;
            let b1: u8 = 0;
            let step: usize = 2;
            if (_.has_pending_byte) {
                b0 = _.pending_byte;
                b1 = src[i];
                step = 1;
            } else {
                b0 = src[i];
                b1 = src[i + 1];
            }
            const unit: u16 = if (le) (@as(u16, b0) | (@as(u16, b1) << 8)) else ((@as(u16, b0) << 8) | @as(u16, b1));

            if (_.pending_high_surrogate != 0) {
                if (unit >= 0xDC00 and unit <= 0xDFFF) {
                    const hi: u32 = @as(u32, _.pending_high_surrogate - 0xD800);
                    const lo: u32 = @as(u32, unit - 0xDC00);
                    const cp: u32 = 0x10000 + ((hi << 10) | lo);
                    if (!writeScalar(cp, dst, out_pos)) {
                        return PayloadStep{ .result = .output_full, .consumed = i };
                    }
                    _.pending_high_surrogate = 0;
                    _.has_pending_byte = false;
                    i += step;
                    continue;
                } else {
                    // Unpaired high surrogate: emit replacement and re-process `unit`.
                    if (!writeReplacement(dst, out_pos)) {
                        return PayloadStep{ .result = .output_full, .consumed = i };
                    }
                    had_errors.* = true;
                    _.pending_high_surrogate = 0;
                    // Fall through to handle `unit` without consuming again if not written
                }
            }

            if (unit >= 0xD800 and unit <= 0xDBFF) {
                _.pending_high_surrogate = unit;
                _.has_pending_byte = false;
                i += step;
            } else if (unit >= 0xDC00 and unit <= 0xDFFF) {
                if (!writeReplacement(dst, out_pos)) {
                    return PayloadStep{ .result = .output_full, .consumed = i };
                }
                had_errors.* = true;
                _.has_pending_byte = false;
                i += step;
            } else {
                if (!writeScalar(@as(u32, unit), dst, out_pos)) {
                    return PayloadStep{ .result = .output_full, .consumed = i };
                }
                _.has_pending_byte = false;
                i += step;
            }
        }

        if (last) {
            if (_.pending_high_surrogate != 0) {
                if (!writeReplacement(dst, out_pos)) {
                    return PayloadStep{ .result = .output_full, .consumed = i };
                }
                had_errors.* = true;
                _.pending_high_surrogate = 0;
            }
            if (_.has_pending_byte) {
                if (!writeReplacement(dst, out_pos)) {
                    return PayloadStep{ .result = .output_full, .consumed = i };
                }
                had_errors.* = true;
                _.has_pending_byte = false;
            }
        }
        return PayloadStep{ .result = .input_empty, .consumed = i };
    }

    fn decodeUtf8(*_, src: []const u8, dst: []u8, out_pos: *usize, last: bool, had_errors: *bool): PayloadStep {
        let i: usize = 0;
        while (i < src.len) {
            const b = src[i];
            if (_.utf8_needed == 0) {
                if (b < 0x80) {
                    if (out_pos.* >= dst.len) {
                        return PayloadStep{ .result = .output_full, .consumed = i };
                    }
                    dst[out_pos.*] = b;
                    out_pos.* += 1;
                    i += 1;
                    continue;
                }
                const seq = utf8SeqLen(b);
                if (seq < 2) {
                    if (!writeReplacement(dst, out_pos)) {
                        return PayloadStep{ .result = .output_full, .consumed = i };
                    }
                    had_errors.* = true;
                    i += 1;
                    continue;
                }
                _.utf8_buf[0] = b;
                _.utf8_len = 1;
                _.utf8_needed = @intCast(seq);
                i += 1;
            } else {
                if ((b & 0xC0) != 0x80) {
                    // Truncated sequence; emit replacement and reprocess `b`.
                    if (!writeReplacement(dst, out_pos)) {
                        return PayloadStep{ .result = .output_full, .consumed = i };
                    }
                    had_errors.* = true;
                    _.utf8_len = 0;
                    _.utf8_needed = 0;
                    continue;
                }
                _.utf8_buf[_.utf8_len] = b;
                _.utf8_len += 1;
                i += 1;
                if (_.utf8_len == _.utf8_needed) {
                    const n: usize = _.utf8_len;
                    const valid = isValidSeq(_.utf8_buf[0..n]);
                    if (valid) {
                        if (out_pos.* + n > dst.len) {
                            // Roll back last byte so caller retries with bigger buffer
                            _.utf8_len -= 1;
                            i -= 1;
                            return PayloadStep{ .result = .output_full, .consumed = i };
                        }
                        @memcpy(dst[out_pos.* .. out_pos.* + n], _.utf8_buf[0..n]);
                        out_pos.* += n;
                    } else {
                        if (!writeReplacement(dst, out_pos)) {
                            _.utf8_len -= 1;
                            i -= 1;
                            return PayloadStep{ .result = .output_full, .consumed = i };
                        }
                        had_errors.* = true;
                    }
                    _.utf8_len = 0;
                    _.utf8_needed = 0;
                }
            }
        }
        if (last and _.utf8_needed > 0) {
            if (!writeReplacement(dst, out_pos)) {
                return PayloadStep{ .result = .output_full, .consumed = i };
            }
            had_errors.* = true;
            _.utf8_len = 0;
            _.utf8_needed = 0;
        }
        return PayloadStep{ .result = .input_empty, .consumed = i };
    }
}

fn isValidSeq(seq: []const u8): bool {
    if (seq.len == 2) return seq[0] >= 0xC2 and seq[0] <= 0xDF;
    if (seq.len == 3) {
        if (seq[0] == 0xE0 and seq[1] < 0xA0) return false;
        if (seq[0] == 0xED and seq[1] >= 0xA0) return false;
        return true;
    }
    if (seq.len == 4) {
        if (seq[0] == 0xF0 and seq[1] < 0x90) return false;
        if (seq[0] == 0xF4 and seq[1] > 0x8F) return false;
        return true;
    }
    return false;
}
