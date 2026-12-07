// Tests for ts-interface-checker (npm/ts-interface-checker@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    TType,
    TProp,
    TParam,
    EnumMember,
    LiteralValue,
    NamedTypeEntry,
    CallCache,
    arrayEqual,
    name,
    litStr,
    litInt,
    array,
    tuple,
    unionType,
    enumtype,
    enumlit,
    iface,
    prop,
    optProp,
    param,
    func,
    createCheckers,
} from "ts-interface-checker";

test("ts-interface-checker: CallCache & arrayEqual", () => {
    const alloc = std.testing.allocator;
    const a: [2]usize = [1, 2];
    const b: [2]usize = [1, 2];
    const c: [2]usize = [1, 3];
    expect(arrayEqual(&a, &b)).toBe(true);
    expect(arrayEqual(&a, &c)).toBe(false);

    let cache = CallCache.init(alloc);
    defer cache.deinit();
    try cache.set(&a, 42);
    expect(cache.get(&b).?).toBe(42);
    expect(cache.get(&c) == null).toBe(true);
    expect(cache.delete(&a)).toBe(true);
    expect(cache.len()).toBe(0);
});

test("ts-interface-checker: interface, strictCheck, unions, arrays, enums", () => {
    const alloc = std.testing.allocator;

    const t_str = name("string");
    const t_num = name("number");
    const t_bool = name("boolean");
    const t_tags = array(&t_str);
    const role_members: [2]EnumMember = [
        EnumMember { name: "Admin", value: LiteralValue { .string = "admin" } },
        EnumMember { name: "User", value: LiteralValue { .string = "user" } },
    ];
    const t_role = enumtype(&role_members);
    const t_role_ref = name("Role");
    const t_admin_lit = enumlit("Role", "Admin");

    const user_props: [4]TProp = [
        prop("name", &t_str),
        prop("age", &t_num),
        optProp("active", &t_bool),
        optProp("tags", &t_tags),
    ];
    const t_user = iface(&.{}, &user_props, null);

    const entries: [3]NamedTypeEntry = [
        NamedTypeEntry { name: "Role", ttype: t_role },
        NamedTypeEntry { name: "User", ttype: t_user },
        NamedTypeEntry { name: "AdminOnly", ttype: t_admin_lit },
    ];

    let suite = try createCheckers(alloc, &entries);
    defer suite.deinit();

    let user_chk = suite.getPtr("User").?;
    user_chk.setReportedPath("user");

    const valid_json = "{\"name\":\"Alice\",\"age\":30,\"tags\":[\"dev\",\"cp\"]}";
    const p1 = try std.json.parseFromSlice(std.json.Value, alloc, valid_json, .{});
    defer p1.deinit();
    expect(try user_chk.testValue(p1.value)).toBe(true);
    expect(try user_chk.strictTest(p1.value)).toBe(true);

    // Extra property fails strictTest, passes testValue
    const extra_json = "{\"name\":\"Alice\",\"age\":30,\"extra\":123}";
    const p2 = try std.json.parseFromSlice(std.json.Value, alloc, extra_json, .{});
    defer p2.deinit();
    expect(try user_chk.testValue(p2.value)).toBe(true);
    expect(try user_chk.strictTest(p2.value)).toBe(false);

    // Missing required property produces VError message
    const bad_json = "{\"name\":\"Alice\"}";
    const p3 = try std.json.parseFromSlice(std.json.Value, alloc, bad_json, .{});
    defer p3.deinit();
    let outcome = try user_chk.checkOutcome(alloc, p3.value);
    defer outcome.deinit(alloc);
    expect(outcome.isOk()).toBe(false);
    switch (outcome) {
        .err => |e| {
            expect(std.mem.indexOf(u8, e.message, "user.age is missing") != null).toBe(true);
        },
        .ok => {},
    }

    // Enum and enumlit checks
    const role_chk = suite.get("Role").?;
    const admin_chk = suite.get("AdminOnly").?;
    const r_ok = std.json.Value { .string = "admin" };
    const r_user = std.json.Value { .string = "user" };
    const r_bad = std.json.Value { .string = "guest" };
    expect(try role_chk.testValue(r_ok)).toBe(true);
    expect(try role_chk.testValue(r_bad)).toBe(false);
    expect(try admin_chk.testValue(r_ok)).toBe(true);
    expect(try admin_chk.testValue(r_user)).toBe(false);
});

test("ts-interface-checker: tuple, union, and methodArgs", () => {
    const alloc = std.testing.allocator;

    const t_str = name("string");
    const t_num = name("number");
    const t_lit = litStr("ok");
    const union_mems: [2]*const TType = [&t_num, &t_lit];
    const t_u = unionType(&union_mems);
    const tup_elems: [2]*const TType = [&t_str, &t_num];
    const t_tup = tuple(&tup_elems, null);

    const fn_params: [2]TParam = [
        param("s", &t_str, false),
        param("pos", &t_num, true),
    ];
    const t_find = func(&t_num, &fn_params);
    const svc_props: [1]TProp = [prop("find", &t_find)];
    const t_svc = iface(&.{}, &svc_props, null);

    const entries: [3]NamedTypeEntry = [
        NamedTypeEntry { name: "NumOrOk", ttype: t_u },
        NamedTypeEntry { name: "Pair", ttype: t_tup },
        NamedTypeEntry { name: "Service", ttype: t_svc },
    ];
    let suite = try createCheckers(alloc, &entries);
    defer suite.deinit();

    const u_chk = suite.get("NumOrOk").?;
    expect(try u_chk.testValue(std.json.Value { .integer = 7 })).toBe(true);
    expect(try u_chk.testValue(std.json.Value { .string = "ok" })).toBe(true);
    expect(try u_chk.testValue(std.json.Value { .string = "no" })).toBe(false);

    const p_tup = try std.json.parseFromSlice(std.json.Value, alloc, "[\"hi\",42]", .{});
    defer p_tup.deinit();
    expect(try suite.get("Pair").?.strictTest(p_tup.value)).toBe(true);

    const args_chk = try suite.get("Service").?.methodArgs("find");
    const p_args = try std.json.parseFromSlice(std.json.Value, alloc, "[\"needle\"]", .{});
    defer p_args.deinit();
    expect(try args_chk.testValue(p_args.value)).toBe(true);
});
