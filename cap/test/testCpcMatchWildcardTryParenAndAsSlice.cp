// Regression test for Batch 36b cpc codegen fixes:
// 1. match wildcard err(_) / ok(_) / some(_) without emitting `const _ = ...; _ = &_;`
// 2. (try expr).method() / (try expr).field / (try expr)[idx] preserving grouping parens
// 3. @as([]const u8, "") and @as([]const u8, "hello") without @ptrCast(@alignCast("".ptr))
const std = @import("std");
import { test, expect_eq } from "cap:test";

error TestErr {
    Boom,
}

struct CustomErr {
    code: i32,
}

struct Holder {
    val: i32,

    fn getValue(): i32 {
        return _.val * 2;
    }
}

fn makeNativeRes(ok_flag: bool): !i32 {
    if (!ok_flag) return error.Boom;
    return 42;
}

fn makeCpResult(ok_flag: bool): i32 ! CustomErr {
    if (!ok_flag) return err(CustomErr{ code: 500 });
    return 99;
}

fn makeOpt(has_val: bool): i32? {
    if (!has_val) return null;
    return 7;
}

fn getHolder(ok_flag: bool): !Holder {
    if (!ok_flag) return error.Boom;
    return Holder{ val: 21 };
}

fn getSlice(ok_flag: bool): ![]const u8 {
    if (!ok_flag) return error.Boom;
    return "xyz";
}

fn callHolderMethod(ok_flag: bool): !i32 {
    return (try getHolder(ok_flag)).getValue();
}

fn readHolderField(ok_flag: bool): !i32 {
    return (try getHolder(ok_flag)).val;
}

fn indexTrySlice(ok_flag: bool): !u8 {
    return (try getSlice(ok_flag))[1];
}

test("Bug 1: match wildcard ok(_), err(_), some(_) on native error union, CpResult, and optional", () => {
    const r_ok = makeNativeRes(true);
    const r_err = makeNativeRes(false);

    const n1: i32 = match (r_ok) {
        ok(_) => 10,
        err(_) => 20,
    };
    const n2: i32 = match (r_err) {
        ok(_) => 10,
        err(_) => 20,
    };
    expect_eq(n1, 10);
    expect_eq(n2, 20);

    const cr_ok = makeCpResult(true);
    const cr_err = makeCpResult(false);

    const c1: i32 = match (cr_ok) {
        ok(_) => 100,
        err(_) => 200,
    };
    const c2: i32 = match (cr_err) {
        ok(_) => 100,
        err(_) => 200,
    };
    expect_eq(c1, 100);
    expect_eq(c2, 200);

    const o_some = makeOpt(true);
    const o_null = makeOpt(false);

    const o1: i32 = match (o_some) {
        some(_) => 1,
        null => 0,
    };
    const o2: i32 = match (o_null) {
        some(_) => 1,
        null => 0,
    };
    expect_eq(o1, 1);
    expect_eq(o2, 0);
});

test("Bug 2: (try expr).method(), (try expr).field, and (try expr)[idx] preserve grouping parens", () => {
    const v1 = try callHolderMethod(true);
    expect_eq(v1, 42);

    const v2 = try readHolderField(true);
    expect_eq(v2, 21);

    const b1 = try indexTrySlice(true);
    expect_eq(b1, 'y');

    const fail_m = callHolderMethod(false);
    const m_is_err: bool = match (fail_m) {
        ok(_) => false,
        err(_) => true,
    };
    expect_eq(m_is_err, true);

    const fail_f = readHolderField(false);
    const f_is_err: bool = match (fail_f) {
        ok(_) => false,
        err(_) => true,
    };
    expect_eq(f_is_err, true);
});

test("Bug 3: @as([]const u8, \"\") and @as([]const u8, \"hello\") emit clean slice coercion", () => {
    const empty = @as([]const u8, "");
    const hello = @as([]const u8, "hello");

    expect_eq(empty.len, 0);
    expect_eq(hello.len, 5);
    expect_eq(std.mem.eql(u8, empty, ""), true);
    expect_eq(std.mem.eql(u8, hello, "hello"), true);
    expect_eq(@TypeOf(@as([]const u8, "")) == []const u8, true);
    expect_eq(@TypeOf(@as([]const u8, "hello")) == []const u8, true);
});
