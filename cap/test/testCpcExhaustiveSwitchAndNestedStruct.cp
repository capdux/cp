// Regression tests for:
// 1. Exhaustive switch on small unsigned integers (u1..u8) and bool without auto-appending `else => unreachable,`
// 2. Nested struct inside struct emitting normal struct fields (not `pub var` container globals)

import { test, expect_eq } from "cap:test";

struct Header {
    major: u3;
    flag: bool;
}

struct Outer {
    struct Inner {
        x: u8;
        y: u32;
    }

    tag: u8;
}

fn classifyMajorExpr(major: u3): u32 {
    return switch (major) {
        0, 1, 7 => 10,
        2, 3 => 20,
        4 => 40,
        5 => 50,
        6 => 60,
    };
}

fn classifyMajorStmt(h: Header): u32 {
    let out: u32 = 0;
    switch (h.major) {
        0, 1, 7 => { out = 100; }
        2, 3 => { out = 200; }
        4 => { out = 400; }
        5 => { out = 500; }
        6 => { out = 600; }
    }
    return out;
}

fn classifyMajorRange(major: u3): u32 {
    return switch (major) {
        0..=3 => 1,
        4..=7 => 2,
    };
}

fn classifyByteRange(b: u8): u32 {
    return switch (b) {
        0..=127 => 1,
        128..=255 => 2,
    };
}

fn classifyBoolExpr(flag: bool): u32 {
    return switch (flag) {
        true => 1,
        false => 0,
    };
}

fn classifyBoolStmt(flag: bool): u32 {
    let out: u32 = 99;
    switch (flag) {
        true => { out = 7; }
        false => { out = 8; }
    }
    return out;
}

test("exhaustive switch on u3 (expr, stmt, range) without else", () => {
    expect_eq(classifyMajorExpr(0), 10);
    expect_eq(classifyMajorExpr(1), 10);
    expect_eq(classifyMajorExpr(2), 20);
    expect_eq(classifyMajorExpr(3), 20);
    expect_eq(classifyMajorExpr(4), 40);
    expect_eq(classifyMajorExpr(5), 50);
    expect_eq(classifyMajorExpr(6), 60);
    expect_eq(classifyMajorExpr(7), 10);

    let h0 = Header{ major: 0, flag: true };
    let h3 = Header{ major: 3, flag: false };
    let h6 = Header{ major: 6, flag: true };
    expect_eq(classifyMajorStmt(h0), 100);
    expect_eq(classifyMajorStmt(h3), 200);
    expect_eq(classifyMajorStmt(h6), 600);

    expect_eq(classifyMajorRange(0), 1);
    expect_eq(classifyMajorRange(3), 1);
    expect_eq(classifyMajorRange(4), 2);
    expect_eq(classifyMajorRange(7), 2);

    expect_eq(classifyByteRange(0), 1);
    expect_eq(classifyByteRange(127), 1);
    expect_eq(classifyByteRange(128), 2);
    expect_eq(classifyByteRange(255), 2);
});

test("exhaustive switch on bool (expr and stmt) without else", () => {
    expect_eq(classifyBoolExpr(true), 1);
    expect_eq(classifyBoolExpr(false), 0);
    expect_eq(classifyBoolStmt(true), 7);
    expect_eq(classifyBoolStmt(false), 8);
});

test("nested struct inside struct emits normal struct fields", () => {
    let inner = Outer.Inner{ x: 1, y: 42 };
    expect_eq(inner.x, 1);
    expect_eq(inner.y, 42);

    let inner2 = Outer.Inner{ x: 9, y: 1234 };
    expect_eq(inner2.x, 9);
    expect_eq(inner2.y, 1234);
    // Ensure fields are per-instance (not static globals)
    expect_eq(inner.x, 1);
    expect_eq(inner.y, 42);

    let outer = Outer{ tag: 7 };
    expect_eq(outer.tag, 7);
});
