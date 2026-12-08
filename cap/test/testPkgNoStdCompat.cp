import * as nsc from "../../packages/no-std-compat/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    let v = nsc.Vec(i32).init(alloc);
    defer v.deinit();
    try v.push(10);
    try v.push(20);
    if (v.len() != 2 or v.pop().? != 20) return error.VecFailed;

    let s = try nsc.String.from(alloc, "hello");
    defer s.deinit();
    try s.pushStr(" no_std");
    if (!std.mem.eql(u8, s.asStr(), "hello no_std")) return error.StringFailed;

    let b = try nsc.Box(u64).init(alloc, 42);
    defer b.deinit();
    if (b.get() != 42) return error.BoxFailed;

    let cow1 = nsc.CowStr.borrowed("static");
    if (!cow1.isBorrowed()) return error.CowBorrowedFailed;
    let cow2 = try nsc.CowStr.fromOwned(alloc, "owned");
    defer cow2.deinit();
    if (!cow2.isOwned() or !std.mem.eql(u8, cow2.asStr(), "owned")) return error.CowOwnedFailed;

    let a1 = try nsc.Arc(i32).init(alloc, 99);
    let a2 = a1.clone();
    if (a1.strongCount() != 2 or a2.get() != 99) return error.ArcFailed;
    a2.release();
    a1.release();

    nsc.noopPrint("ignored");
    if (nsc.dbgValue(i32, 7) != 7) return error.DbgFailed;

    print("testPkgNoStdCompat: ALL PASSED\n");
}
