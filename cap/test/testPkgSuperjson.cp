// Tests for superjson (npm/superjson@2.2.7)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SuperJSON,
    SuperJSONOptions,
    SuperJSONError,
    SuperValue,
    ObjectEntry,
    MapEntry,
    RegExpValue,
    ErrorValue,
    TypedArrayKind,
    TypedArrayValue,
    ClassInstance,
    CustomValue,
    CustomTransformer,
    stringify,
    parse,
    escapeKey,
    parsePath,
    freePath,
    toISOString,
    parseISOString,
} from "superjson";

test("superjson: path escaping, parsing, and ISO-8601 date roundtrip", () => {
    const alloc = std.testing.allocator;
    const esc = try escapeKey(alloc, "a.b\\c");
    defer alloc.free(esc);
    expect(std.mem.eql(u8, esc, "a\\.b\\\\c")).toBe(true);

    const segs = try parsePath(alloc, "foo.a\\.b\\\\c.bar", false);
    defer freePath(alloc, segs);
    expect(segs.len).toBe(3);
    expect(std.mem.eql(u8, segs[0], "foo")).toBe(true);
    expect(std.mem.eql(u8, segs[1], "a.b\\c")).toBe(true);
    expect(std.mem.eql(u8, segs[2], "bar")).toBe(true);

    const iso = try toISOString(alloc, 1700000000123);
    defer alloc.free(iso);
    expect(std.mem.eql(u8, iso, "2023-11-14T22:13:20.123Z")).toBe(true);
    expect(try parseISOString(iso)).toBe(1700000000123);
});

test("superjson: primitives, undefined, bigint, Date, RegExp, URL, special floats", () => {
    const alloc = std.testing.allocator;
    const entries: [9]ObjectEntry = [
        ObjectEntry { key: "u", val: .undefined_val },
        ObjectEntry { key: "bi", val: .{ .bigint_val = "9007199254740993123456789" } },
        ObjectEntry { key: "dt", val: .{ .date_val = 1700000000000 } },
        ObjectEntry { key: "re", val: .{ .regexp_val = RegExpValue { pattern: "^foo\\d+$", flags: "gi" } } },
        ObjectEntry { key: "url", val: .{ .url_val = "https://example.com/a?b=1" } },
        ObjectEntry { key: "nan", val: .{ .float_val = std.math.nan(f64) } },
        ObjectEntry { key: "inf", val: .{ .float_val = std.math.inf(f64) } },
        ObjectEntry { key: "ninf", val: .{ .float_val = -std.math.inf(f64) } },
        ObjectEntry { key: "nz", val: .{ .float_val = -0.0 } },
    ];
    const input = SuperValue { object_val: &entries };

    const wire = try stringify(alloc, input);
    defer alloc.free(wire);
    expect(std.mem.indexOf(u8, wire, "\"v\":1") != null).toBe(true);
    expect(std.mem.indexOf(u8, wire, "\"Date\"") != null).toBe(true);

    let parsed = try parse(alloc, wire);
    defer parsed.deinit();
    expect(parsed.value.eql(input)).toBe(true);
    expect(parsed.value.getField("nz").?.isNegativeZero()).toBe(true);
});

test("superjson: Set, Map with nested Date values, and dotted object keys", () => {
    const alloc = std.testing.allocator;
    const set_items: [3]SuperValue = [
        .{ .int_val = 1 },
        .{ .date_val = 1000 },
        .{ .string_val = "hello" },
    ];
    const map_entries: [2]MapEntry = [
        MapEntry { key: .{ .string_val = "created" }, val: .{ .date_val = 2000 } },
        MapEntry { key: .{ .bigint_val = "42" }, val: .{ .set_val = &set_items } },
    ];
    const root_entries: [1]ObjectEntry = [
        ObjectEntry { key: "a.b", val: .{ .map_val = &map_entries } },
    ];
    const input = SuperValue { object_val: &root_entries };

    const wire = try stringify(alloc, input);
    defer alloc.free(wire);

    let parsed = try parse(alloc, wire);
    defer parsed.deinit();
    expect(parsed.value.eql(input)).toBe(true);
});

test("superjson: TypedArrays (Float64Array special floats + BigInt64Array) and Error", () => {
    const alloc = std.testing.allocator;
    let sj = SuperJSON.init(alloc, SuperJSONOptions.default());
    defer sj.deinit();
    const allowed: [1][]const u8 = ["code"];
    try sj.allowErrorProps(&allowed);

    const f_nums: [4]f64 = [1.5, std.math.nan(f64), std.math.inf(f64), -0.0];
    const bi_nums: [2][]const u8 = ["-9223372036854775808", "9223372036854775807"];
    const err_extra: [1]ObjectEntry = [
        ObjectEntry { key: "code", val: .{ .int_val = 404 } },
    ];
    const entries: [3]ObjectEntry = [
        ObjectEntry { key: "f64", val: .{ .typed_array_val = TypedArrayValue { kind: .Float64Array, numbers: &f_nums } } },
        ObjectEntry { key: "bi64", val: .{ .typed_array_val = TypedArrayValue { kind: .BigInt64Array, bigints: &bi_nums } } },
        ObjectEntry { key: "err", val: .{ .error_val = ErrorValue { name: "NotFoundError", message: "missing", extra: &err_extra } } },
    ];
    const input = SuperValue { object_val: &entries };

    const wire = try sj.stringify(input);
    defer alloc.free(wire);

    let parsed = try sj.parse(wire);
    defer parsed.deinit();
    expect(parsed.value.eql(input)).toBe(true);
});

fn serPoint(arena: std.mem.Allocator, val: SuperValue): anyerror!std.json.Value {
    const x = val.getField("x").?.int_val;
    const y = val.getField("y").?.int_val;
    return .{ .string = try std.fmt.allocPrint(arena, "{d},{d}", .{ x, y }) };
}

fn deserPoint(arena: std.mem.Allocator, jv: std.json.Value): anyerror!SuperValue {
    const s = jv.string;
    const comma = std.mem.indexOfScalar(u8, s, ',').?;
    const x = try std.fmt.parseInt(i64, s[0..comma], 10);
    const y = try std.fmt.parseInt(i64, s[(comma + 1)..], 10);
    let fields = try arena.alloc(ObjectEntry, 2);
    fields[0] = ObjectEntry { key: "x", val: .{ .int_val = x } };
    fields[1] = ObjectEntry { key: "y", val: .{ .int_val = y } };
    let payload = try arena.create(SuperValue);
    payload.* = .{ .object_val = fields };
    return .{ .custom_val = CustomValue { type_name: "Point", payload: payload } };
}

test("superjson: registered Symbol, Class (allowed_props), CustomTransformer, prototype pollution", () => {
    const alloc = std.testing.allocator;
    let sj = SuperJSON.init(alloc, SuperJSONOptions.default());
    defer sj.deinit();

    const cls_allowed: [1][]const u8 = ["name"];
    try sj.registerSymbol("my.sym", "sym1");
    try sj.registerClass("User", "UserClass", &cls_allowed);
    try sj.registerCustom(CustomTransformer {
        name: "Point",
        serialize_fn: &serPoint,
        deserialize_fn: &deserPoint,
    });

    const cls_fields: [2]ObjectEntry = [
        ObjectEntry { key: "name", val: .{ .string_val = "Alice" } },
        ObjectEntry { key: "secret", val: .{ .string_val = "hidden" } },
    ];
    const pt_fields: [2]ObjectEntry = [
        ObjectEntry { key: "x", val: .{ .int_val = 10 } },
        ObjectEntry { key: "y", val: .{ .int_val = 20 } },
    ];
    let pt_payload = SuperValue { object_val: &pt_fields };
    const root_fields: [3]ObjectEntry = [
        ObjectEntry { key: "sym", val: .{ .symbol_val = "my.sym" } },
        ObjectEntry { key: "user", val: .{ .class_val = ClassInstance { class_name: "User", fields: &cls_fields } } },
        ObjectEntry { key: "pt", val: .{ .custom_val = CustomValue { type_name: "Point", payload: &pt_payload } } },
    ];
    const wire = try sj.stringify(SuperValue { object_val: &root_fields });
    defer alloc.free(wire);
    expect(std.mem.indexOf(u8, wire, "hidden") == null).toBe(true);

    let parsed = try sj.parse(wire);
    defer parsed.deinit();
    expect(std.mem.eql(u8, parsed.value.getField("sym").?.symbol_val, "my.sym")).toBe(true);
    expect(std.mem.eql(u8, parsed.value.getField("user").?.class_val.class_name, "User")).toBe(true);
    expect(parsed.value.getField("pt").?.custom_val.payload.getField("x").?.int_val).toBe(10);

    // Prototype pollution check
    const bad = sj.parse("{\"json\":{\"__proto__\":{}},\"meta\":{\"values\":{\"__proto__\":[\"Date\"]},\"v\":1}}");
    expect(bad == SuperJSONError.PrototypePollution).toBe(true);
});
