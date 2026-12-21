// Source: npm/randombytes@2.1.0 (https://github.com/crypto-browserify/randombytes, MIT) | Upstream LOC: 51 -> CP LOC: 53 (103.9%)
const std = @import("std");
import { fillRandom } from "cap:crypto";

/// Chunk limit matching Web Crypto `getRandomValues` (65536 bytes).
pub const MAX_BYTES: usize = 65536;

/// Maximum byte count supported per request (2^32 - 1).
pub const MAX_UINT32: u64 = 4294967295;

pub const RandomBytesError = error{
    TooManyBytes,
    OutOfMemory,
};

/// Fill an existing buffer with cryptographically secure random bytes in `MAX_BYTES` chunks.
pub fn randomBytesInto(buf: []u8): !void {
    if (@as(u64, buf.len) > MAX_UINT32) {
        return error.TooManyBytes;
    }
    if (buf.len == 0) {
        return;
    }
    if (buf.len > MAX_BYTES) {
        let generated: usize = 0;
        while (generated < buf.len) {
            const end = @min(generated + MAX_BYTES, buf.len);
            fillRandom(buf[generated..end]);
            generated = end;
        }
    } else {
        fillRandom(buf);
    }
}

/// Allocate and return `size` cryptographically secure random bytes.
/// Returns `error.TooManyBytes` if `size > MAX_UINT32`.
pub fn randomBytes(allocator: std.mem.Allocator, size: u64): ![]u8 {
    if (size > MAX_UINT32) {
        return error.TooManyBytes;
    }
    const len: usize = @intCast(size);
    const bytes = try unsafe { allocator.alloc(u8, len) };
    if (len > 0) {
        try randomBytesInto(bytes);
    }
    return bytes;
}

/// Free a buffer previously returned by `randomBytes`.
pub fn freeBytes(allocator: std.mem.Allocator, bytes: []u8) {
    unsafe { allocator.free(bytes); }
}
