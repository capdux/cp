// Regression test for cpc codegen (Batch 63a):
// 1. `x << @intCast(s)` / `x >> @intCast(s)` / `x <<= @intCast(s)` / `x >>= @intCast(s)`
//    on u32/u64/u128/usize without Zig failing to infer result type of `@intCast`.
// 2. `export fn` taking/returning plain enum (without explicit integer backing type)
//    falling back to `pub fn` instead of invalid C-ABI `pub export fn`, while keeping
//    C-ABI scalar `export fn` intact.

import { test, expect_eq } from "cap:test";

export enum CharsetKind {
    utf8,
    latin1,
    utf16le,
}

export enum StatusCode {
    ok = 0,
    err = 1,
}

export fn isAsciiSuperset(kind: CharsetKind): bool {
    return match (kind) {
        .utf8 => true,
        .latin1 => true,
        .utf16le => false,
    };
}

export fn nextCharset(kind: CharsetKind): CharsetKind {
    return match (kind) {
        .utf8 => CharsetKind.latin1,
        .latin1 => CharsetKind.utf16le,
        .utf16le => CharsetKind.utf8,
    };
}

export fn optCharset(flag: bool): CharsetKind? {
    if (flag) {
        return CharsetKind.utf8;
    }
    return null;
}

export fn statusToInt(code: StatusCode): u32 {
    return @intFromEnum(code);
}

export fn cAddScalars(a: i32, b: i32): i32 {
    return a + b;
}

test("shift operators with @intCast rhs on u32/u64/u128/usize", () => {
    const s32: usize = 4;
    const s64: i32 = 8;
    const s128: u32 = 16;
    const susz: usize = 3;

    const a32: u32 = 0x12;
    expect_eq(a32 << @intCast(s32), @as(u32, 0x120));
    expect_eq((@as(u32, 0x120)) >> @intCast(s32), @as(u32, 0x12));

    let m32: u32 = 3;
    m32 <<= @intCast(s32);
    expect_eq(m32, @as(u32, 48));
    m32 >>= @intCast(s32);
    expect_eq(m32, @as(u32, 3));

    const a64: u64 = 0x1234;
    expect_eq(a64 << @intCast(s64), @as(u64, 0x123400));
    expect_eq((@as(u64, 0x123400)) >> @intCast(s64), @as(u64, 0x1234));

    let m64: u64 = 0x55;
    m64 <<= @intCast(s64);
    expect_eq(m64, @as(u64, 0x5500));
    m64 >>= @intCast(s64);
    expect_eq(m64, @as(u64, 0x55));

    const a128: u128 = 1;
    expect_eq(a128 << @intCast(s128), @as(u128, 65536));
    expect_eq((@as(u128, 65536)) >> @intCast(s128), @as(u128, 1));

    const aus: usize = 5;
    expect_eq(aus << @intCast(susz), @as(usize, 40));
    expect_eq((@as(usize, 40)) >> @intCast(susz), @as(usize, 5));

    let mus: usize = 7;
    mus <<= @intCast(susz);
    expect_eq(mus, @as(usize, 56));
    mus >>= @intCast(susz);
    expect_eq(mus, @as(usize, 7));

    const c_shift: i64 = 1 << @intCast(susz);
    expect_eq(c_shift, @as(i64, 8));
});

test("export fn with plain enum and C-ABI scalar coexistence", () => {
    expect_eq(isAsciiSuperset(CharsetKind.utf8), true);
    expect_eq(isAsciiSuperset(CharsetKind.latin1), true);
    expect_eq(isAsciiSuperset(CharsetKind.utf16le), false);

    expect_eq(nextCharset(CharsetKind.utf8), CharsetKind.latin1);
    expect_eq(nextCharset(CharsetKind.latin1), CharsetKind.utf16le);
    expect_eq(nextCharset(CharsetKind.utf16le), CharsetKind.utf8);

    const some_cs = optCharset(true);
    expect_eq(some_cs != null, true);
    expect_eq(optCharset(false) == null, true);

    expect_eq(statusToInt(StatusCode.ok), @as(u32, 0));
    expect_eq(statusToInt(StatusCode.err), @as(u32, 1));
    expect_eq(cAddScalars(19, 23), 42);
});
