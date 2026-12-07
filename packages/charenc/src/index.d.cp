// Type definitions for CP

import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";
export class Utf8Codec {
    fn stringToBytes(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
    fn bytesToString(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
}

export class BinCodec {
    fn stringToBytes(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
    fn bytesToString(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
}

