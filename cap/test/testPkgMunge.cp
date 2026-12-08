const std = @import("std");
import * as munge from "../../packages/munge/src/index.cp";

struct Example {
    pub a: u32,
    pub b: u8,
    pub c: f32,
}

struct TwoInts {
    pub left: i32,
    pub right: i32,
}

pub fn main(): !void {
    // 1. MaybeUninit struct field projection (Borrow destructuring)
    let mu = munge.MaybeUninit(Example).uninit();
    * = munge.projectMaybeUninitMut(Example, "a", &mu).write(10);
    * = munge.projectMaybeUninitMut(Example, "b", &mu).write('x');
    * = munge.projectMaybeUninitMut(Example, "c", &mu).write(3.5);
    const ex = mu.assumeInit();
    if (ex.a != 10 or ex.b != 'x' or ex.c != 3.5) return error.BadMaybeUninitStruct;

    // 2. MaybeUninit array destructuring
    let arr_mu = munge.MaybeUninit([3]u32).uninit();
    const filled = munge.fillMaybeUninitArray(u32, 3, &arr_mu, 77);
    if (filled[0] != 77 or filled[1] != 77 or filled[2] != 77) return error.BadMaybeUninitArray;

    // 3. Pair & Triple initialization
    let pair_mu = munge.MaybeUninit(munge.Pair(i32, u8)).uninit();
    const pair = munge.initMaybeUninitPair(i32, u8, &pair_mu, -5, 'z');
    if (pair.first != -5 or pair.second != 'z') return error.BadPair;

    // 4. Cell projection & swap
    let cell = munge.Cell(TwoInts).init(TwoInts{ .left = 1, .right = 2 });
    const old_left = munge.replaceCellField(TwoInts, "left", &cell, 10);
    if (old_left != 1) return error.BadCellReplace;
    munge.swapCellFields(TwoInts, "left", "right", &cell);
    if (munge.getCellField(TwoInts, "left", &cell) != 2) return error.BadCellSwapL;
    if (munge.getCellField(TwoInts, "right", &cell) != 10) return error.BadCellSwapR;

    // 5. UnsafeCell & ManuallyDrop projection
    let ucell = munge.UnsafeCell(TwoInts).init(TwoInts{ .left = 3, .right = 4 });
    munge.writeUnsafeCellField(TwoInts, "right", &ucell, 99);
    if (munge.readUnsafeCellField(TwoInts, "right", &ucell) != 99) return error.BadUnsafeCell;

    const md = munge.ManuallyDrop(TwoInts).init(TwoInts{ .left = 7, .right = 8 });
    const md_left = munge.moveManuallyDropField(TwoInts, "left", &md);
    if (md_left.intoInner() != 7) return error.BadManuallyDrop;

    // 6. Disjointness & introspection
    if (!munge.fieldsAreDisjoint(Example, "a", "b")) return error.BadDisjoint;
    if (munge.structFieldCount(Example) != 3) return error.BadFieldCount;
}
