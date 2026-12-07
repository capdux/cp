// Tests for serde-plain (crates.io/serde_plain@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    PlainError,
    ErrorKind,
    SerdePlainError,
    Serializer,
    Deserializer,
    toString,
    toStringBuf,
    toStringDetailed,
    fromStr,
    fromStrAlloc,
    fromStrDetailed,
    PlainCodec,
    Stringified,
    parseEnumIgnoreCase,
    enumToStr,
} from "serde-plain";

enum Color {
    Red,
    Green,
    Blue,
}

struct UserId {
    id: u64,
}

struct Pair {
    a: i32,
    b: i32,
}

test("serde-plain: primitives toString and fromStr", () => {
    const alloc = std.testing.allocator;

    const s_bool = try toString(alloc, true);
    defer alloc.free(s_bool);
    expect(std.mem.eql(u8, s_bool, "true")).toBe(true);
    expect(try fromStr(bool, "true")).toBe(true);
    expect(try fromStr(bool, "false")).toBe(false);

    const s_i32 = try toString(alloc, i32(-42));
    defer alloc.free(s_i32);
    expect(std.mem.eql(u8, s_i32, "-42")).toBe(true);
    expect(try fromStr(i32, "-42")).toBe(i32(-42));

    const s_u64 = try toString(alloc, u64(123456789));
    defer alloc.free(s_u64);
    expect(std.mem.eql(u8, s_u64, "123456789")).toBe(true);
    expect(try fromStr(u64, "123456789")).toBe(u64(123456789));

    const fval = try fromStr(f64, "3.25");
    expect(fval == 3.25).toBe(true);

    let stack_buf: [32]u8 = undefined;
    const fast = try toStringBuf(&stack_buf, i32(99));
    expect(std.mem.eql(u8, fast, "99")).toBe(true);
});

test("serde-plain: enums, optionals, newtypes, and char", () => {
    const alloc = std.testing.allocator;

    const s_enum = try toString(alloc, Color.Green);
    defer alloc.free(s_enum);
    expect(std.mem.eql(u8, s_enum, "Green")).toBe(true);
    expect(try fromStr(Color, "Blue") == Color.Blue).toBe(true);
    expect(try parseEnumIgnoreCase(Color, "red") == Color.Red).toBe(true);
    expect(std.mem.eql(u8, enumToStr(Color.Red), "Red")).toBe(true);

    const none_opt: i32? = null;
    const s_none = try toString(alloc, none_opt);
    defer alloc.free(s_none);
    expect(std.mem.eql(u8, s_none, "")).toBe(true);

    const parsed_none = try fromStr(i32?, "");
    expect(parsed_none == null).toBe(true);
    const parsed_some = try fromStr(i32?, "77");
    expect(parsed_some.?).toBe(i32(77));

    const uid = UserId { id: 4201 };
    const s_uid = try toString(alloc, uid);
    defer alloc.free(s_uid);
    expect(std.mem.eql(u8, s_uid, "4201")).toBe(true);
    const uid2 = try fromStr(UserId, "4201");
    expect(uid2.id).toBe(u64(4201));

    const ser = Serializer.new();
    const ch_str = try ser.serializeChar(alloc, 'Z');
    defer alloc.free(ch_str);
    expect(std.mem.eql(u8, ch_str, "Z")).toBe(true);
    const de = Deserializer.new("Z");
    expect(try de.deserializeChar()).toBe(u21('Z'));
});

test("serde-plain: PlainCodec, Stringified, and impossible errors", () => {
    const alloc = std.testing.allocator;

    const IntCodec = PlainCodec(i32);
    expect(try IntCodec.roundtrip(alloc, -512)).toBe(i32(-512));
    expect(IntCodec.parseOr("not_a_num", 7)).toBe(i32(7));

    const boxed = try Stringified(Color).parse("Green");
    expect(boxed.unwrap() == Color.Green).toBe(true);
    const boxed_s = try boxed.toPlainString(alloc);
    defer alloc.free(boxed_s);
    expect(std.mem.eql(u8, boxed_s, "Green")).toBe(true);

    let res_bad = toStringDetailed(alloc, Pair { a: 1, b: 2 });
    defer res_bad.deinit(alloc);
    expect(res_bad.isOk()).toBe(false);
    expect(res_bad.err.?.isImpossibleSerialization()).toBe(true);

    const msg = try res_bad.err.?.formatAlloc(alloc);
    defer alloc.free(msg);
    expect(std.mem.startsWith(u8, msg, "cannot serialize non primitive type")).toBe(true);

    const bad_parse = fromStrDetailed(i32, "xyz");
    expect(bad_parse.isOk()).toBe(false);
    expect(bad_parse.err.?.isParse()).toBe(true);
});
