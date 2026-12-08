import * as unty from "../../packages/unty/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    if (!unty.typeEqual(u8, u8)) return error.SameTypeFailed;
    if (unty.typeEqual(u8, u16)) return error.DiffTypeFailed;
    if (unty.typeId(u32) == unty.typeId(i32)) return error.TypeIdCollision;

    const r1 = unty.unty(u8, u8, 42);
    if (!r1.isOk() or r1.unwrap() != 42) return error.UntySameFailed;

    const r2 = unty.unty(u16, u8, 300);
    if (!r2.isErr() or r2.unwrapOr(99) != 99) return error.UntyDiffFailed;

    const v1: u32 = 123;
    if (unty.untyOpt(u32, v1) != 123) return error.UntyOptHitFailed;
    if (unty.untyOpt(i64, v1) != null) return error.UntyOptMissFailed;
    if (!unty.isType(u32, v1) or unty.isType(u64, v1)) return error.IsTypeFailed;

    let n: i32 = 7;
    if (p := unty.untyMut(i32, &n)) {
        p.* = 99;
    } else {
        return error.UntyMutFailed;
    }
    if (n != 99) return error.UntyMutWriteFailed;
    if (unty.untyRef(f64, &n) != null) return error.UntyRefMissFailed;

    print("testPkgUnty: ALL PASSED\n");
}
