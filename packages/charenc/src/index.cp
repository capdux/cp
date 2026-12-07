// Source: npm/charenc@0.0.2 (https://github.com/pvorb/node-charenc, BSD-3-Clause) | Upstream LOC: 33 -> CP LOC: 39 (118.2%)
const std = @import("std");
import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";

pub struct Utf8Codec {
    pub static fn stringToBytes(allocator: std.mem.Allocator, str: []const u8): []u8! {
        return allocator.dupe(u8, str);
    }
    pub static fn bytesToString(allocator: std.mem.Allocator, bytes: []const u8): []u8! {
        if (!isValidUtf8(bytes)) return err.InvalidUtf8;
        return allocator.dupe(u8, bytes);
    }
}

pub struct BinCodec {
    pub static fn stringToBytes(allocator: std.mem.Allocator, str: []const u8): []u8! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let pos: usize = 0;
        while (pos < str.len) {
            const d = decodeCodepoint(str, pos);
            out.append(allocator, (d.codepoint & 0xFF) as u8)?;
            pos += if (d.len > 0) d.len else 1;
        }
        return out.toOwnedSlice(allocator);
    }
    pub static fn bytesToString(allocator: std.mem.Allocator, bytes: []const u8): []u8! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let tmp: [4]u8 = [0, 0, 0, 0];
        for (i of 0..bytes.len) {
            const n = encodeCodepoint(bytes[i] as u32, tmp[0..4]);
            out.appendSlice(allocator, tmp[0..n])?;
        }
        return out.toOwnedSlice(allocator);
    }
}
pub const utf8 = Utf8Codec;
pub const bin = BinCodec;
