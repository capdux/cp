// Tests for devalue (npm devalue@6.0.4 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    stringify,
    stringifyAsync,
    parse,
    uneval,
    Value,
    ValueArena,
    StringifyOptions,
    ParseOptions,
    DevalueErr,
    DevalueError,
    filterArrayIndices,
    getName,
    stringifyString,
    encode64,
    decode64,
    UNDEFINED,
    NAN,
    POSITIVE_INFINITY,
    NEGATIVE_INFINITY,
    NEGATIVE_ZERO,
} from "../../packages/devalue/src/index.cp";

test("1. devalue — primitives, sentinels, BigInt, Date, RegExp, URL, Temporal", () => {
    const allocator = std.heap.page_allocator;
    let arena = ValueArena.init(allocator);
    defer arena.deinit();

    // Negative sentinel root values
    const sUndef = try stringify(allocator, try arena.makeUndefined(), StringifyOptions{});
    defer allocator.free(sUndef);
    expect(std.mem.eql(u8, sUndef, "-1")).toBe(true);
    expect(UNDEFINED).toBe(-1);

    const sNan = try stringify(allocator, try arena.makeNumber(std.math.nan(f64)), StringifyOptions{});
    defer allocator.free(sNan);
    expect(std.mem.eql(u8, sNan, "-3")).toBe(true);
    expect(NAN).toBe(-3);

    const sInf = try stringify(allocator, try arena.makeNumber(std.math.inf(f64)), StringifyOptions{});
    defer allocator.free(sInf);
    expect(std.mem.eql(u8, sInf, "-4")).toBe(true);
    expect(POSITIVE_INFINITY).toBe(-4);

    const sNegInf = try stringify(allocator, try arena.makeNumber(-std.math.inf(f64)), StringifyOptions{});
    defer allocator.free(sNegInf);
    expect(std.mem.eql(u8, sNegInf, "-5")).toBe(true);
    expect(NEGATIVE_INFINITY).toBe(-5);

    const sNegZero = try stringify(allocator, try arena.makeNumber(-0.0), StringifyOptions{});
    defer allocator.free(sNegZero);
    expect(std.mem.eql(u8, sNegZero, "-6")).toBe(true);
    expect(NEGATIVE_ZERO).toBe(-6);

    // Round-trip Date, RegExp, BigInt, URL, Temporal
    const obj = try arena.makeObject(false);
    switch (obj.*) {
        .Object => |*o| {
            try o.setProp(arena.allocator(), "d", try arena.makeDate("2025-01-02T03:04:05.000Z", 1735787045000, true));
            try o.setProp(arena.allocator(), "r", try arena.makeRegExp("foo.*bar", "gi"));
            try o.setProp(arena.allocator(), "b", try arena.makeBigInt("9007199254740993"));
            try o.setProp(arena.allocator(), "u", try arena.makeUrl("https://svelte.dev/"));
            try o.setProp(arena.allocator(), "t", try arena.makeTemporal("Temporal.PlainDate", "2025-05-01"));
        },
        else => {},
    }

    const serialized = try stringify(allocator, obj, StringifyOptions{});
    defer allocator.free(serialized);

    const revived = try parse(allocator, &arena, serialized, ParseOptions{});
    switch (revived.*) {
        .Object => |o| {
            expect(o.props.items.len).toBe(5);
            if (dVal := o.getProp("d")) {
                switch (dVal.*) {
                    .Date => |dv| expect(std.mem.eql(u8, dv.iso, "2025-01-02T03:04:05.000Z")).toBe(true),
                    else => expect(false).toBe(true),
                }
            }
            if (bVal := o.getProp("b")) {
                switch (bVal.*) {
                    .BigInt => |bi| expect(std.mem.eql(u8, bi, "9007199254740993")).toBe(true),
                    else => expect(false).toBe(true),
                }
            }
        },
        else => expect(false).toBe(true),
    }
});

test("2. devalue — cyclical objects, Set, Map, sparse arrays & TypedArrays", () => {
    const allocator = std.heap.page_allocator;
    let arena = ValueArena.init(allocator);
    defer arena.deinit();

    // Self-referential object
    const cyc = try arena.makeObject(false);
    switch (cyc.*) {
        .Object => |*o| {
            try o.setProp(arena.allocator(), "name", try arena.makeString("self"));
            try o.setProp(arena.allocator(), "self", cyc);
        },
        else => {},
    }

    const cycJson = try stringify(allocator, cyc, StringifyOptions{});
    defer allocator.free(cycJson);
    expect(std.mem.eql(u8, cycJson, "[{\"name\":1,\"self\":0},\"self\"]")).toBe(true);

    const cycRevived = try parse(allocator, &arena, cycJson, ParseOptions{});
    switch (cycRevived.*) {
        .Object => |o| {
            if (selfRef := o.getProp("self")) {
                const p1 = unsafe { @intFromPtr(selfRef) };
                const p2 = unsafe { @intFromPtr(cycRevived) };
                expect(p1 == p2).toBe(true);
            }
        },
        else => expect(false).toBe(true),
    }

    const cycJs = try uneval(allocator, cyc);
    defer allocator.free(cycJs);
    expect(std.mem.eql(u8, cycJs, "(function(){let a={};a.name=\"self\";a.self=a;return a}())")).toBe(true);

    // Sparse array encoding ([-7, 1000, 999, 1])
    const sparse = try arena.makeArray(1000);
    switch (sparse.*) {
        .Array => |*a| {
            try a.setIndex(arena.allocator(), 999, try arena.makeNumber(42.0));
        },
        else => {},
    }
    const sparseJson = try stringify(allocator, sparse, StringifyOptions{});
    defer allocator.free(sparseJson);
    expect(std.mem.eql(u8, sparseJson, "[[-7,1000,999,1],42]")).toBe(true);

    const sparseRevived = try parse(allocator, &arena, sparseJson, ParseOptions{});
    switch (sparseRevived.*) {
        .Array => |a| {
            expect(a.length).toBe(1000);
            expect(a.entries.items.len).toBe(1);
            expect(a.entries.items[0].index).toBe(999);
        },
        else => expect(false).toBe(true),
    }

    // ArrayBuffer + Uint8Array
    const bytes: [3]u8 = [1, 2, 3];
    const ab = try arena.makeArrayBuffer(bytes[0..3]);
    const u8a = try arena.makeTypedArray("Uint8Array", ab, 0, 3, 3);
    const taJson = try stringify(allocator, u8a, StringifyOptions{});
    defer allocator.free(taJson);
    const taRevived = try parse(allocator, &arena, taJson, ParseOptions{});
    switch (taRevived.*) {
        .TypedArray => |ta| {
            expect(std.mem.eql(u8, ta.tag, "Uint8Array")).toBe(true);
            expect(ta.length).toBe(3);
        },
        else => expect(false).toBe(true),
    }
});

test("3. devalue — utils, stringifyAsync, base64 & error paths", () => {
    const allocator = std.heap.page_allocator;
    let arena = ValueArena.init(allocator);
    defer arena.deinit();

    // filterArrayIndices
    const keys: [4][]const u8 = ["0", "2", "foo", "bar"];
    const filtered = try filterArrayIndices(allocator, keys[0..4]);
    defer allocator.free(filtered);
    expect(filtered.len).toBe(2);
    expect(std.mem.eql(u8, filtered[0], "0")).toBe(true);
    expect(std.mem.eql(u8, filtered[1], "2")).toBe(true);

    // getName & stringifyString (<script> escaping)
    const n0 = try getName(allocator, 0);
    defer allocator.free(n0);
    expect(std.mem.eql(u8, n0, "a")).toBe(true);

    const escaped = try stringifyString(allocator, "</script>");
    defer allocator.free(escaped);
    expect(std.mem.eql(u8, escaped, "\"\\u003C/script>\"")).toBe(true);

    // base64 round-trip
    const raw: [3]u8 = [10, 20, 30];
    const b64 = try encode64(allocator, raw[0..3]);
    defer allocator.free(b64);
    const decoded = try decode64(allocator, b64);
    defer allocator.free(decoded);
    expect(decoded.len).toBe(3);
    expect(decoded[1]).toBe(20);

    // Promise rejected in stringify, accepted in stringifyAsync
    const prom = try arena.allocValue(Value{ .Promise = try arena.makeString("resolved") });
    const syncRes = stringify(allocator, prom, StringifyOptions{});
    expect(syncRes == DevalueErr.CannotStringifyPromise).toBe(true);

    const asyncRes = try stringifyAsync(allocator, prom, StringifyOptions{});
    defer allocator.free(asyncRes);
    expect(std.mem.eql(u8, asyncRes, "[\"resolved\"]")).toBe(true);

    // DevalueError path formatting
    const segs: [2][]const u8 = [".foo", "[0]"];
    const derr = try DevalueError.init(allocator, "Cannot stringify a function", segs[0..2]);
    defer derr.deinit(allocator);
    expect(std.mem.eql(u8, derr.path, ".foo[0]")).toBe(true);
});
