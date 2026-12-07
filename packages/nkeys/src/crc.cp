// CRC16-XMODEM checksum helpers for nkeys (reusing cap:crypto crc16Xmodem)
const std = @import("std");
import { crc16Xmodem } from "cap:crypto";
import { NKeyError } from "./error.cp";

/// Compute the 16-bit CRC16-XMODEM checksum (polynomial 0x1021, initial value 0x0000)
/// used by NATS NKey Base32-encoded public keys and seeds.
pub fn crc16(data: []const u8): u16 {
    return crc16Xmodem(data);
}

/// Verify that `data` matches the expected CRC16-XMODEM checksum.
pub fn validChecksum(data: []const u8, expected: u16): bool {
    return crc16(data) == expected;
}

/// Compute CRC16-XMODEM of `data` and return its 2-byte little-endian representation.
pub fn crc16LeBytes(data: []const u8): [2]u8 {
    let out: [2]u8 = undefined;
    std.mem.writeInt(u16, &out, crc16(data), .little);
    return out;
}

/// Append the 2-byte little-endian CRC16-XMODEM checksum of `payload` right after `payload`
/// inside `buf` (which must have length >= `payload_len + 2`). Returns total length `payload_len + 2`.
pub fn appendCrcInPlace(buf: []u8, payload_len: usize): NKeyError!usize {
    if (buf.len < payload_len + 2) return NKeyError.BufferTooSmall;
    const sum = crc16(buf[0..payload_len]);
    std.mem.writeInt(u16, buf[payload_len .. payload_len + 2][0..2], sum, .little);
    return payload_len + 2;
}

/// Extract the trailing 2-byte little-endian CRC16 checksum from `raw` without modifying it.
pub fn extractCrc(raw: []const u8): NKeyError!u16 {
    if (raw.len < 2) return NKeyError.ChecksumFailure;
    const payload_len = raw.len - 2;
    return std.mem.readInt(u16, raw[payload_len..raw.len][0..2], .little);
}

/// Validate the trailing 2-byte little-endian CRC16 checksum on `raw` and return
/// the payload slice (excluding the 2 checksum bytes) on success.
pub fn verifyAndStripCrc(raw: []const u8): NKeyError![]const u8 {
    if (raw.len < 2) return NKeyError.ChecksumFailure;
    const payload_len = raw.len - 2;
    const expected = std.mem.readInt(u16, raw[payload_len..raw.len][0..2], .little);
    const payload = raw[0..payload_len];
    if (!validChecksum(payload, expected)) {
        return NKeyError.ChecksumFailure;
    }
    return payload;
}
