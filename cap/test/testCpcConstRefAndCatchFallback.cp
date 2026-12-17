import { test, expect_eq } from "cap:test";

const DEFAULT_STOPWORDS: [3][]const u8 = ["the", "and", "for"];
const MAX_LEN: usize = 64;
const UNTYPED_CONST = 123;
const DEFAULT_NUM = 77;

const STOPWORDS_PTR: *const [3][]const u8 = &DEFAULT_STOPWORDS;
const MAX_LEN_PTR: *const usize = &MAX_LEN;
const UNTYPED_PTR = &UNTYPED_CONST;

struct Point {
    x: i32,
    y: i32,
}

struct HTTP {
    code: i32,
}

const PointPtrType = &Point;
const HttpPtrType = &HTTP;
const U8PtrType = &u8;

error CatchErr {
    Boom,
}

fn takeStopwordsSlice(s: []const []const u8) -> usize {
    return s.len;
}

fn takeUsizePtr(p: *const usize) -> usize {
    return p.*;
}

fn getStopwordsSlice() -> []const []const u8 {
    return &DEFAULT_STOPWORDS;
}

fn getMaxLenPtr() -> *const usize {
    return &MAX_LEN;
}

fn getPointX(p: PointPtrType) -> i32 {
    return p.x;
}

fn getHttpCode(p: HttpPtrType) -> i32 {
    return p.code;
}

fn readFirstByte(p: U8PtrType) -> u8 {
    return p.*;
}

fn mayFailUsize(ok: bool) -> CatchErr!usize {
    if (!ok) return CatchErr.Boom;
    return 42;
}

fn mayFailStr(ok: bool) -> CatchErr![]const u8 {
    if (!ok) return CatchErr.Boom;
    return "ok";
}

fn retMayFailFallback(ok: bool) -> usize {
    return mayFailUsize(ok) catch 0;
}

fn retParseIntLiteral(s: []const u8) -> usize {
    return std.fmt.parseInt(usize, s, 10) catch 0;
}

fn retParseIntVar(s: []const u8, k: usize) -> usize {
    return std.fmt.parseInt(usize, s, 10) catch k;
}

fn retParseIntBlockLit(s: []const u8) -> usize {
    return std.fmt.parseInt(usize, s, 10) catch |e| {
        * = e;
        0
    };
}

fn retParseIntBlockVar(s: []const u8, k: usize) -> usize {
    return std.fmt.parseInt(usize, s, 10) catch |e| {
        * = e;
        k
    };
}

fn retParseIntExpr(s: []const u8) -> usize {
    return std.fmt.parseInt(usize, s, 10) catch 10 + 5;
}

fn retParseU64Const(s: []const u8) -> u64 {
    return std.fmt.parseInt(u64, s, 10) catch DEFAULT_NUM;
}

fn retParseF64Block(s: []const u8) -> f64 {
    return std.fmt.parseFloat(f64, s) catch |_| {
        1.5
    };
}

fn mayFailMutSlice(ok: bool, buf: []u8) -> CatchErr![]u8 {
    if (!ok) return CatchErr.Boom;
    return buf;
}

test("address-of ALL_CAPS_CONST in expressions and real type contexts", () => {
    let a = takeStopwordsSlice(&DEFAULT_STOPWORDS);
    let b = takeUsizePtr(&MAX_LEN);
    let c = getStopwordsSlice().len;
    let d = getMaxLenPtr().*;
    let e = STOPWORDS_PTR.len;
    let f = MAX_LEN_PTR.*;
    let g: []const []const u8 = &DEFAULT_STOPWORDS;
    let h: *const usize = &MAX_LEN;
    const u = UNTYPED_PTR.*;

    expect_eq(a, 3);
    expect_eq(b, 64);
    expect_eq(c, 3);
    expect_eq(d, 64);
    expect_eq(e, 3);
    expect_eq(f, 64);
    expect_eq(g.len, 3);
    expect_eq(g[0], "the");
    expect_eq(h.*, 64);
    expect_eq(u, 123);

    // Ensure genuine type contexts (&Type, &HTTP, &u8) remain unaffected
    let pt = Point { x: 11, y: 22 };
    let http = HTTP { code: 200 };
    let byte_val: u8 = 9;
    expect_eq(getPointX(&pt), 11);
    expect_eq(getHttpCode(&http), 200);
    expect_eq(readFirstByte(&byte_val), 9);
});

test("catch fallback constant narrowing and cp_val compatibility", () => {
    let v_typed: usize = mayFailUsize(false) catch 0;
    let v_inferred = mayFailUsize(false) catch 0;
    let v_ok: usize = mayFailUsize(true) catch 0;
    const default_val: usize = 99;
    const c_fallback = mayFailUsize(false) catch default_val;
    const c_parse = std.fmt.parseInt(usize, "bad", 10) catch default_val;

    expect_eq(v_typed, 0);
    expect_eq(v_inferred, 0);
    expect_eq(v_ok, 42);
    expect_eq(c_fallback, 99);
    expect_eq(c_parse, 99);

    expect_eq(retMayFailFallback(false), 0);
    expect_eq(retMayFailFallback(true), 42);
    expect_eq(retParseIntLiteral("bad"), 0);
    expect_eq(retParseIntLiteral("123"), 123);
    expect_eq(retParseIntVar("bad", 7), 7);
    expect_eq(retParseIntBlockLit("bad"), 0);
    expect_eq(retParseIntBlockVar("bad", 8), 8);
    expect_eq(retParseIntExpr("bad"), 15);
    expect_eq(retParseU64Const("bad"), 77);

    let f_val = retParseF64Block("not_a_float");
    expect_eq(f_val == 1.5, true);

    let s1 = mayFailStr(false) catch "fallback";
    let s2 = mayFailStr(false) catch |_| {
        "fallback2"
    };
    expect_eq(s1, "fallback");
    expect_eq(s2, "fallback2");

    // Mutable slice []u8 fallback must not be coerced to []const u8 by cp_val
    let fallback_arr: [2]u8 = [65, 66];
    let ok_arr: [2]u8 = [67, 68];
    let mut_s: []u8 = mayFailMutSlice(false, ok_arr[0..]) catch fallback_arr[0..];
    expect_eq(mut_s.len, 2);
    expect_eq(mut_s[0], 65);
    let mut_s_blk: []u8 = mayFailMutSlice(false, ok_arr[0..]) catch |_| {
        fallback_arr[0..]
    };
    expect_eq(mut_s_blk[1], 66);
});
