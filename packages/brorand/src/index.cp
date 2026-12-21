// Source: npm/brorand@1.1.0 (https://github.com/indutny/brorand, MIT) | Upstream LOC: 65 -> CP LOC: 64 (98.5%)
const std = @import("std");
import { fillRandom, randomBytes } from "cap:crypto";

pub const GetBytesFn = *const fn (ctx: *anyopaque, out: []u8) void;
pub const GetByteFn = *const fn (ctx: *anyopaque) u8;

pub struct CustomRandSource {
    pub ctx: *anyopaque,
    pub get_bytes: GetBytesFn? = null,
    pub get_byte: GetByteFn? = null,
}

pub struct Rand {
    source: CustomRandSource?,

    pub static fn init(): Rand {
        return Rand { source: null };
    }

    pub static fn initCustom(source: CustomRandSource): Rand {
        return Rand { source: source };
    }

    pub fn generateInto(buf: []u8) {
        _._randInto(buf);
    }

    pub fn generate(len: usize): []u8 {
        if (_.source == null) {
            return randomBytes(len);
        }
        const buf = unsafe { std.heap.page_allocator.alloc(u8, len) } catch unreachable;
        _._randInto(buf);
        return buf;
    }

    pub fn generateAlloc(alloc: std.mem.Allocator, len: usize): ([]u8)! {
        const buf = try unsafe { alloc.alloc(u8, len) };
        _._randInto(buf);
        return buf;
    }

    fn _randInto(out: []u8) {
        if (out.len == 0) return;
        if (src := _.source) {
            if (get_bytes := src.get_bytes) {
                get_bytes(src.ctx, out);
                return;
            }
            if (get_byte := src.get_byte) {
                for (i of 0..out.len) {
                    out[i] = get_byte(src.ctx);
                }
                return;
            }
        }
        fillRandom(out);
    }
}

pub fn rand(len: usize): []u8 {
    return Rand.init().generate(len);
}
