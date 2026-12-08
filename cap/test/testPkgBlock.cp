import * as block from "../../packages/block/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

fn addWithOffset(offset: *const i32, x: i32): i32 {
    return offset.* + x;
}

fn mulPair(scale: *const i32, a: i32, b: i32): i32 {
    return scale.* * (a + b);
}

fn getConst(val: *const i32): i32 {
    return val.*;
}

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    const b1 = block.ConcreteBlock(i32, i32, i32).init(10, &addWithOffset);
    if (!block.isStackBlock(&b1.header)) return error.ExpectedStackBlock;
    if (b1.call(32) != 42) return error.BlockCallFailed;

    let rc1 = try b1.copy(alloc);
    if (!block.isMallocBlock(rc1.headerPtr())) return error.ExpectedMallocBlock;
    if (rc1.refCount() != 1) return error.RefCountInitFailed;

    let rc2 = rc1.clone();
    if (rc1.refCount() != 2) return error.RefCountCloneFailed;
    if (rc2.call(5) != 15) return error.RcCallFailed;

    rc2.release();
    if (rc1.refCount() != 1) return error.RefCountReleaseFailed;
    rc1.release();

    const g1 = block.ConcreteBlock(i32, i32, i32).initGlobal(100, &addWithOffset);
    if (!g1.isGlobal() or g1.call(23) != 123) return error.GlobalBlockFailed;

    const z1 = block.ZeroArgBlock(i32, i32).init(77, &getConst);
    if (z1.call() != 77) return error.ZeroArgFailed;

    const t1 = block.TwoArgBlock(i32, i32, i32, i32).init(3, &mulPair);
    if (t1.call(4, 6) != 30) return error.TwoArgFailed;

    print("testPkgBlock: ALL PASSED\n");
}
