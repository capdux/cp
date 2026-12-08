import * as alloca from "../../packages/alloca/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

fn fillAndSum(seed: u8, mem: []u8): usize {
    let sum: usize = 0;
    let i: usize = 0;
    while (i < mem.len) {
        mem[i] = seed +% @as(u8, @intCast(i & 0xFF));
        sum += mem[i];
        i += 1;
    }
    return sum;
}

fn checkZeroed(expected_len: usize, mem: []u8): bool {
    if (mem.len != expected_len) return false;
    let i: usize = 0;
    while (i < mem.len) {
        if (mem[i] != 0) return false;
        i += 1;
    }
    return true;
}

struct Pair {
    pub a: u32,
    pub b: u32,
}

fn usePair(mult: u32, p: *Pair): u32 {
    p.a = 3 * mult;
    p.b = 7 * mult;
    return p.a + p.b;
}

pub fn main() !void {
    const s1 = alloca.withAlloca(usize, 10, @as(u8, 1), &fillAndSum);
    // 1+2+...+10 = 55
    if (s1 != 55) return error.WithAllocaFailed;

    const z1 = alloca.withAllocaZeroed(bool, 128, @as(usize, 128), &checkZeroed);
    if (!z1) return error.WithAllocaZeroedFailed;

    const z2 = alloca.withAllocaZeroed(bool, 10000, @as(usize, 10000), &checkZeroed);
    if (!z2) return error.WithAllocaLargeFailed;

    const res = alloca.alloca(Pair, u32, @as(u32, 4), &usePair);
    if (res != 40) return error.AllocaStructFailed;

    print("testPkgAlloca: ALL PASSED\n");
}
