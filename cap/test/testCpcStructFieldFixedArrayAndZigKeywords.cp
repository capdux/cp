// Regression test for cpc codegen:
// 1. Struct field defaults & struct literal fields with `[v; N]` / `[a, b, ...]` for `[N]T` fields
// 2. Escaping Zig reserved keywords (`packed`, `align`, `opaque`, `linksection`, etc.) in locals & struct fields

import { test, expect_eq } from "cap:test";

struct Buf {
    words: [4]u64 = [0; 4];
    bytes: [4]u8 = [1, 2, 3, 4];
}

pub fn FixedWords(comptime N: usize): type {
    return struct {
        const Self = @This();
        words: [N]u64 = [0; N];

        pub static fn initZero(): Self {
            return Self{
                words: [0; N],
            };
        }

        pub static fn initFilled(v: u64): Self {
            return Self{
                words: [v; N],
            };
        }
    };
}

struct KwFields {
    packed: u64 = 0;
    align: u32 = 8;
    opaque: i32 = 1;
    linksection: u16 = 2;
}

test("cpc codegen - struct field defaults & struct literals for fixed arrays", () => {
    const def_buf = Buf{};
    expect_eq(def_buf.words[0], 0 as u64);
    expect_eq(def_buf.words[3], 0 as u64);
    expect_eq(def_buf.bytes[0], 1 as u8);
    expect_eq(def_buf.bytes[1], 2 as u8);
    expect_eq(def_buf.bytes[2], 3 as u8);
    expect_eq(def_buf.bytes[3], 4 as u8);

    const lit_buf = Buf{
        words: [7; 4],
        bytes: [9, 8, 7, 6],
    };
    expect_eq(lit_buf.words[0], 7 as u64);
    expect_eq(lit_buf.words[3], 7 as u64);
    expect_eq(lit_buf.bytes[0], 9 as u8);
    expect_eq(lit_buf.bytes[1], 8 as u8);
    expect_eq(lit_buf.bytes[2], 7 as u8);
    expect_eq(lit_buf.bytes[3], 6 as u8);

    const fw_zero = FixedWords(4).initZero();
    expect_eq(fw_zero.words[0], 0 as u64);
    expect_eq(fw_zero.words[3], 0 as u64);

    const fw_fill = FixedWords(4).initFilled(99);
    expect_eq(fw_fill.words[0], 99 as u64);
    expect_eq(fw_fill.words[3], 99 as u64);
});

test("cpc codegen - Zig reserved keywords as locals and struct fields", () => {
    const packed: u64 = 100;
    const align: u32 = 16;
    const opaque: i32 = -5;
    const linksection: u16 = 42;

    expect_eq(packed + (align as u64), 116 as u64);
    expect_eq(opaque + (linksection as i32), 37 as i32);

    const kw = KwFields{
        packed: packed + 1,
        align: align * 2,
        opaque: opaque + 10,
        linksection: linksection + 3,
    };
    expect_eq(kw.packed, 101 as u64);
    expect_eq(kw.align, 32 as u32);
    expect_eq(kw.opaque, 5 as i32);
    expect_eq(kw.linksection, 45 as u16);

    let mut_kw = KwFields{};
    mut_kw.packed = 777;
    mut_kw.align = 64;
    mut_kw.opaque = 99;
    mut_kw.linksection = 12;
    expect_eq(mut_kw.packed, 777 as u64);
    expect_eq(mut_kw.align, 64 as u32);
    expect_eq(mut_kw.opaque, 99 as i32);
    expect_eq(mut_kw.linksection, 12 as u16);
});
