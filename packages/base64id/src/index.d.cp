// Type definitions for CP

import { fillRandom } from "cap:crypto";
import { Base64 } from "cap:encoding";
export class Base64Id {
    bytes_buffer: [BUFFER_SIZE]u8,
    has_buffer: bool,
    bytes_buffer_index: isize,
    is_generating_bytes: bool,
    sequence_number: i32,
    fn init(): Base64Id;
    fn refillBuffer(_: auto);
    fn getRandomBytesInto(_: auto, out: []u8);
    fn getRandomBytes(_: auto, allocator: std.mem.Allocator, bytes: usize): ![]u8;
    fn generateIdInto(_: auto, out: &mut [ID_LEN]u8): &[]u8;
    fn generateId(_: auto, allocator: std.mem.Allocator): ![]u8;
}

