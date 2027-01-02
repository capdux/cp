// Regression test for task-bun-20270102-callconv-jsc-lower:
// Ensures @callconv(expr) / callconv(expr) preserves member paths, enum literals,
// strings, and comptime expressions on both top-level export/normal fns and local fns.

import std from "std";
import { test, expect_eq } from "cap:test";

const jsc = struct {
    pub const conv: std.builtin.CallingConvention = .c;
};

const bun = struct {
    pub const jsc = struct {
        pub const conv: std.builtin.CallingConvention = .c;
    };
};

@callconv(jsc.conv)
pub export fn cp_test_callconv_jsc_f1(a: i32): i32 {
    return a + 10;
}

@callconv(bun.jsc.conv)
pub export fn cp_test_callconv_jsc_f2(a: i32): i32 {
    return a * 2;
}

@callconv(.c)
pub fn cp_test_callconv_dot_c(a: i32): i32 {
    return a + 3;
}

@callconv("c")
pub fn cp_test_callconv_str_c(a: i32): i32 {
    return a + 4;
}

pub fn cp_test_callconv_postfix(a: i32) callconv(jsc.conv): i32 {
    return a + 5;
}

fn callLocalConv(x: i32): i32 {
    @callconv(jsc.conv)
    fn inner(v: i32): i32 {
        return v + 7;
    }
    return inner(x);
}

fn main()! {
    test("callconv preserves member/comptime expressions on export, normal, and local fns", fn()! {
        expect_eq(cp_test_callconv_jsc_f1(5), 15);
        expect_eq(cp_test_callconv_jsc_f2(6), 12);
        expect_eq(cp_test_callconv_dot_c(7), 10);
        expect_eq(cp_test_callconv_str_c(8), 12);
        expect_eq(cp_test_callconv_postfix(9), 14);
        expect_eq(callLocalConv(35), 42);
    });
}
