// Tests for assert (npm/assert@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AssertValue,
    AssertEntry,
    AssertMapEntry,
    AssertRegExp,
    AssertErrVal,
    AssertAssertionError,
    AssertErrorOptions,
    StrictAssert,
    ErrorExpectation,
    CallTracker,
    ok,
    equal,
    notEqual,
    strictEqual,
    notStrictEqual,
    deepEqual,
    notDeepEqual,
    deepStrictEqual,
    notDeepStrictEqual,
    fail,
    ifError,
    assertMatch,
    doesNotMatch,
    throws,
    doesNotThrow,
    rejects,
    doesNotReject,
} from "assert";

test("assert: ok, equal, notEqual, strictEqual, notStrictEqual", () => {
    const alloc = std.testing.allocator;

    let r1 = try ok(alloc, AssertValue.boolean(true), null);
    defer r1.deinit(alloc);
    expect(r1.passed).toBe(true);

    let r2 = try ok(alloc, AssertValue.int(0), "must be truthy");
    defer r2.deinit(alloc);
    expect(r2.passed).toBe(false);
    expect(std.mem.eql(u8, r2.message().?, "must be truthy")).toBe(true);

    // Loose equality: 1 == "1", null == undefined
    let r3 = try equal(alloc, AssertValue.int(1), AssertValue.str("1"), null);
    defer r3.deinit(alloc);
    expect(r3.passed).toBe(true);

    let r4 = try equal(alloc, AssertValue.nil(), AssertValue.undef(), null);
    defer r4.deinit(alloc);
    expect(r4.passed).toBe(true);

    // Strict equality: 1 !== "1", NaN === NaN (Object.is), +0 !== -0
    let r5 = try strictEqual(alloc, AssertValue.int(1), AssertValue.str("1"), null);
    defer r5.deinit(alloc);
    expect(r5.passed).toBe(false);
    expect(std.mem.eql(u8, r5.operator().?, "strictEqual")).toBe(true);

    let r6 = try strictEqual(alloc, AssertValue.nan(), AssertValue.nan(), null);
    defer r6.deinit(alloc);
    expect(r6.passed).toBe(true);

    let r7 = try notStrictEqual(alloc, AssertValue.float(0.0), AssertValue.float(-0.0), null);
    defer r7.deinit(alloc);
    expect(r7.passed).toBe(true);

    let r8 = try notEqual(alloc, AssertValue.int(1), AssertValue.int(2), null);
    defer r8.deinit(alloc);
    expect(r8.passed).toBe(true);
});

test("assert: deepEqual, deepStrictEqual, and AssertionError diff generation", () => {
    const alloc = std.testing.allocator;

    const a_entries: [2]AssertEntry = [
        AssertEntry { key: "x", value: AssertValue.int(1) },
        AssertEntry { key: "y", value: AssertValue.str("2") },
    ];
    const b_entries: [2]AssertEntry = [
        AssertEntry { key: "y", value: AssertValue.int(2) },
        AssertEntry { key: "x", value: AssertValue.int(1) },
    ];
    const obj_a = AssertValue.object(&a_entries);
    const obj_b = AssertValue.object(&b_entries);

    // Loose deep equal passes ("2" == 2)
    let r1 = try deepEqual(alloc, obj_a, obj_b, null);
    defer r1.deinit(alloc);
    expect(r1.passed).toBe(true);

    // Strict deep equal fails ("2" !== 2) and generates diff message
    let r2 = try deepStrictEqual(alloc, obj_a, obj_b, null);
    defer r2.deinit(alloc);
    expect(r2.passed).toBe(false);
    expect(r2.failure.?.generated_message).toBe(true);
    expect(std.mem.indexOf(u8, r2.message().?, "+ actual - expected") != null).toBe(true);

    let r3 = try notDeepStrictEqual(alloc, obj_a, obj_b, null);
    defer r3.deinit(alloc);
    expect(r3.passed).toBe(true);

    let r4 = try notDeepEqual(alloc, obj_a, obj_b, null);
    defer r4.deinit(alloc);
    expect(r4.passed).toBe(false);

    // Arrays, Sets, Maps
    const set_a: [2]AssertValue = [AssertValue.int(1), AssertValue.int(2)];
    const set_b: [2]AssertValue = [AssertValue.int(2), AssertValue.int(1)];
    let r5 = try deepStrictEqual(alloc, AssertValue.set(&set_a), AssertValue.set(&set_b), null);
    defer r5.deinit(alloc);
    expect(r5.passed).toBe(true);

    const map_a: [1]AssertMapEntry = [AssertMapEntry { key: AssertValue.str("k"), value: AssertValue.int(7) }];
    const map_b: [1]AssertMapEntry = [AssertMapEntry { key: AssertValue.str("k"), value: AssertValue.int(7) }];
    let r6 = try StrictAssert.deepEqual(alloc, AssertValue.map(&map_a), AssertValue.map(&map_b), null);
    defer r6.deinit(alloc);
    expect(r6.passed).toBe(true);
});

test("assert: fail, ifError, match, doesNotMatch, throws, rejects, CallTracker", () => {
    const alloc = std.testing.allocator;

    let rf = try fail(alloc, null);
    defer rf.deinit(alloc);
    expect(rf.passed).toBe(false);
    expect(std.mem.eql(u8, rf.message().?, "Failed")).toBe(true);

    let rie1 = try ifError(alloc, AssertValue.nil());
    defer rie1.deinit(alloc);
    expect(rie1.passed).toBe(true);

    let rie2 = try ifError(alloc, AssertValue.err("Error", "bad"));
    defer rie2.deinit(alloc);
    expect(rie2.passed).toBe(false);

    let rm1 = try assertMatch(alloc, "hello 123 world", AssertRegExp { source: "^hello \\d+ world$", flags: "" }, null);
    defer rm1.deinit(alloc);
    expect(rm1.passed).toBe(true);

    let rm2 = try assertMatch(alloc, "HELLO", AssertRegExp { source: "hello", flags: "i" }, null);
    defer rm2.deinit(alloc);
    expect(rm2.passed).toBe(true);

    let rnm = try doesNotMatch(alloc, "abc", AssertRegExp { source: "\\d+", flags: "" }, null);
    defer rnm.deinit(alloc);
    expect(rnm.passed).toBe(true);

    const err_val = AssertErrVal { name: "TypeError", msg: "invalid arg 42", code: "ERR_INVALID_ARG_TYPE" };
    let rt = try throws(alloc, err_val, ErrorExpectation.regex("arg \\d+", ""), null);
    defer rt.deinit(alloc);
    expect(rt.passed).toBe(true);

    let rnt = try doesNotThrow(alloc, null, null, null);
    defer rnt.deinit(alloc);
    expect(rnt.passed).toBe(true);

    let rrej = try rejects(alloc, err_val, ErrorExpectation.code("ERR_INVALID_ARG_TYPE"), null);
    defer rrej.deinit(alloc);
    expect(rrej.passed).toBe(true);

    let rnr = try doesNotReject(alloc, null, null, null);
    defer rnr.deinit(alloc);
    expect(rnr.passed).toBe(true);

    let tracker = CallTracker.init(alloc);
    defer tracker.deinit();
    const cid = try tracker.calls("onData", 2);
    * = tracker.record(cid);
    * = tracker.record(cid);
    let rv = try tracker.verify(alloc);
    defer rv.deinit(alloc);
    expect(rv.passed).toBe(true);

    let ae = try AssertAssertionError.init(alloc, AssertErrorOptions {
        actual: AssertValue.int(1),
        expected: AssertValue.int(2),
        operator: "strictEqual",
    });
    defer ae.deinit(alloc);
    expect(std.mem.eql(u8, ae.codeString(), "ERR_ASSERTION")).toBe(true);
});
