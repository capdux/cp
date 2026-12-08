import * as mu from "../../packages/maybe-uninit/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

fn squareGen(offset: u32, idx: usize): u32 {
    const i: u32 = @intCast(idx);
    return i * i + offset;
}

pub fn main() !void {
    if (!mu.isTransparent(u64)) return error.NotTransparent;

    let slot = mu.MaybeUninit(u32).uninit();
    const written_ptr = slot.write(42);
    if (written_ptr.* != 42 or slot.assumeInit() != 42) return error.WriteAssumeFailed;

    const z = mu.MaybeUninit(u64).zeroed();
    if (z.assumeInit() != 0 or !mu.isAllZeroBytes(u64, &z)) return error.ZeroedFailed;

    let checked = mu.CheckedMaybeUninit(i32).uninit();
    if (checked.isInitialized()) return error.ShouldBeUninit;
    * = checked.write(99);
    if ((try checked.take()) != 99 or checked.isInitialized()) return error.CheckedTakeFailed;

    const arr = mu.initArrayWith(u32, 4, @as(u32, 1), &squareGen);
    if (arr[0] != 1 or arr[1] != 2 or arr[2] != 5 or arr[3] != 10) return error.InitArrayFailed;

    let buf = mu.UninitBuffer(u32, 8).init();
    try buf.push(10);
    try buf.push(20);
    if (buf.len() != 2 or buf.asSlice()[1] != 20) return error.UninitBufFailed;
    if (buf.pop().? != 20 or buf.len() != 1) return error.UninitBufPopFailed;

    let raw_storage = mu.MaybeUninit(u8).uninitArray(16);
    let bbuf = mu.BorrowedBuf.init(&raw_storage);
    try bbuf.append("hello");
    try bbuf.append(" world");
    if (!std.mem.eql(u8, bbuf.filledSlice(), "hello world")) return error.BorrowedBufFailed;

    print("testPkgMaybeUninit: ALL PASSED\n");
}
