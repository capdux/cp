// Source: npm/base64id@2.0.0 (https://github.com/faeldt/base64id, MIT) | Upstream LOC: 103 -> CP LOC: 100 (97.1%)
const std = @import("std");
import { fillRandom } from "cap:crypto";
import { Base64 } from "cap:encoding";

pub const BUFFER_SIZE: usize = 4096;
pub const DEFAULT_RANDOM_BYTES: usize = 12;
pub const RAW_ID_BYTES: usize = 15;
pub const ID_LEN: usize = 20;

/// Buffered URL-safe Base64 ID generator (original algorithm from socket.io / base64id).
pub struct Base64Id {
    pub bytes_buffer: [BUFFER_SIZE]u8 = undefined;
    pub has_buffer: bool = false;
    pub bytes_buffer_index: isize = -1;
    pub is_generating_bytes: bool = false;
    pub sequence_number: i32 = 0;

    pub static fn init(): Base64Id {
        return Base64Id {};
    }

    fn refillBuffer(*_) {
        if (_.is_generating_bytes) return;
        _.is_generating_bytes = true;
        fillRandom(&_.bytes_buffer);
        _.has_buffer = true;
        _.bytes_buffer_index = 0;
        _.is_generating_bytes = false;
    }

    /// Fill `out` with cryptographically secure random bytes.
    /// Uses an internal 4096-byte pool with an 85% refill threshold,
    /// falling back directly to `cap:crypto.fillRandom` for large requests.
    pub fn getRandomBytesInto(*_, out: []u8) {
        const bytes = out.len;
        if (bytes == 0) return;

        if (bytes > BUFFER_SIZE) {
            fillRandom(out);
            return;
        }

        const bytes_in_buffer: usize = BUFFER_SIZE / bytes;
        const threshold: usize = @intFromFloat(@as(f64, @floatFromInt(bytes_in_buffer)) * 0.85);

        if (threshold == 0) {
            fillRandom(out);
            return;
        }

        if (_.bytes_buffer_index >= @as(isize, @intCast(bytes_in_buffer))) {
            _.has_buffer = false;
            _.bytes_buffer_index = -1;
        }

        // No buffered bytes available or index above threshold
        if (_.bytes_buffer_index == -1 || _.bytes_buffer_index > @as(isize, @intCast(threshold))) {
            if (!_.is_generating_bytes) {
                _.refillBuffer();
            }
            if (_.bytes_buffer_index == -1 || !_.has_buffer) {
                fillRandom(out);
                return;
            }
        }

        const idx: usize = @intCast(_.bytes_buffer_index);
        const start = bytes * idx;
        @memcpy(out, _.bytes_buffer[start .. start + bytes]);
        _.bytes_buffer_index += 1;
    }

    /// Allocate and return `bytes` random bytes (defaults to 12 when `bytes == 0`).
    pub fn getRandomBytes(*_, allocator: std.mem.Allocator, bytes: usize): []u8! {
        const count = if (bytes == 0) DEFAULT_RANDOM_BYTES else bytes;
        let out = unsafe { allocator.alloc(u8, count) }?;
        _.getRandomBytesInto(out);
        return out;
    }

    /// Generate a 20-character URL-safe Base64 ID into `out` (`-` and `_`, no padding).
    pub fn generateIdInto(*_, out: *[ID_LEN]u8): []const u8 {
        let rand: [RAW_ID_BYTES]u8 = undefined;
        _.sequence_number = _.sequence_number +% 1;
        std.mem.writeInt(i32, rand[11..15], _.sequence_number, .big);
        _.getRandomBytesInto(rand[0..DEFAULT_RANDOM_BYTES]);
        const written = Base64.encodeURLSafe(out, &rand);
        return out[0..written];
    }

    /// Allocate and return a 20-character URL-safe Base64 ID.
    pub fn generateId(*_, allocator: std.mem.Allocator): []u8! {
        let out = unsafe { allocator.alloc(u8, ID_LEN) }?;
        let stack_id: [ID_LEN]u8 = undefined;
        * = _.generateIdInto(&stack_id);
        @memcpy(out, &stack_id);
        return out;
    }
}
