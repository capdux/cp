// Tests for destr (npm destr@2.0.5 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    DestrError,
    DestrKind,
    DestrOptions,
    DestrValue,
    destr,
    safeDestr,
    isSuspectProto,
    isSuspectConstructor,
    hasJsonSignature,
} from "../../packages/destr/src/index.cp";

test("1. destr — literal fast-paths & unescaped quoted strings", () => {
    const alloc = std.testing.allocator;

    let v_true = try destr(alloc, "true", DestrOptions {});
    defer v_true.deinit();
    expect(v_true.isBool()).toBe(true);
    expect(v_true.asBool() ?? false).toBe(true);

    let v_false = try destr(alloc, "  FALSE  ", DestrOptions {});
    defer v_false.deinit();
    expect(v_false.isBool()).toBe(true);
    expect(v_false.asBool() ?? true).toBe(false);

    let v_null = try destr(alloc, "null", DestrOptions {});
    defer v_null.deinit();
    expect(v_null.isNull()).toBe(true);

    let v_undef = try destr(alloc, " undefined ", DestrOptions {});
    defer v_undef.deinit();
    expect(v_undef.isUndefined()).toBe(true);

    let v_nan = try destr(alloc, "NaN", DestrOptions {});
    defer v_nan.deinit();
    expect(v_nan.isNumber()).toBe(true);
    expect(std.math.isNan(v_nan.asNumber() ?? 0.0)).toBe(true);

    let v_inf = try destr(alloc, "Infinity", DestrOptions {});
    defer v_inf.deinit();
    expect(std.math.isPositiveInf(v_inf.asNumber() ?? 0.0)).toBe(true);

    let v_ninf = try destr(alloc, "-Infinity", DestrOptions {});
    defer v_ninf.deinit();
    expect(std.math.isNegativeInf(v_ninf.asNumber() ?? 0.0)).toBe(true);

    let v_str = try destr(alloc, "\"hello world\"", DestrOptions {});
    defer v_str.deinit();
    expect(v_str.isString()).toBe(true);
    expect(std.mem.eql(u8, v_str.asString() ?? "", "hello world")).toBe(true);
});

test("2. destr — JSON numbers, objects, arrays & non-JSON fallback", () => {
    const alloc = std.testing.allocator;

    expect(hasJsonSignature("42")).toBe(true);
    expect(hasJsonSignature("-3.14e+2")).toBe(true);
    expect(hasJsonSignature("  {\"a\":1}")).toBe(true);
    expect(hasJsonSignature("plain text")).toBe(false);

    let v_num = try destr(alloc, "42.5", DestrOptions {});
    defer v_num.deinit();
    expect(v_num.isNumber()).toBe(true);
    expect(v_num.asNumber() ?? 0.0).toBe(42.5);

    let v_obj = try destr(alloc, "{\"name\":\"cp\",\"ok\":true}", DestrOptions {});
    defer v_obj.deinit();
    expect(v_obj.isJson()).toBe(true);
    expect(v_obj.dropped_keys).toBe(0);

    // Non-JSON returns original string in non-strict mode
    let v_raw = try destr(alloc, "not-json-at-all", DestrOptions {});
    defer v_raw.deinit();
    expect(v_raw.isString()).toBe(true);
    expect(std.mem.eql(u8, v_raw.asString() ?? "", "not-json-at-all")).toBe(true);

    // Invalid JSON with strict / safeDestr returns error
    let failed_strict = false;
    * = safeDestr(alloc, "not-json-at-all", DestrOptions {}) catch {
        failed_strict = true;
    };
    expect(failed_strict).toBe(true);
});

test("3. destr — prototype-pollution guard (__proto__, constructor, unicode escapes)", () => {
    const alloc = std.testing.allocator;

    const proto_payload = "{\"__proto__\":{\"admin\":true},\"safe\":1}";
    const escaped_proto = "{\"\\u005f\\u005fproto\\u005f\\u005f\":{\"admin\":true},\"safe\":2}";
    const ctor_payload = "{\"constructor\":{\"prototype\":{\"polluted\":true}},\"ok\":3}";
    const benign_ctor = "{\"constructor\":\"string-value\",\"ok\":4}";

    expect(isSuspectProto(proto_payload)).toBe(true);
    expect(isSuspectProto(escaped_proto)).toBe(true);
    expect(isSuspectConstructor(ctor_payload)).toBe(true);
    expect(isSuspectProto("{\"normal\":1}")).toBe(false);

    // Non-strict mode strips __proto__ and constructor.prototype
    let clean1 = try destr(alloc, proto_payload, DestrOptions {});
    defer clean1.deinit();
    expect(clean1.isJson()).toBe(true);
    expect(clean1.dropped_keys).toBe(1);

    let clean2 = try destr(alloc, ctor_payload, DestrOptions {});
    defer clean2.deinit();
    expect(clean2.isJson()).toBe(true);
    expect(clean2.dropped_keys).toBe(1);

    // Benign constructor without prototype is preserved
    let benign = try destr(alloc, benign_ctor, DestrOptions {});
    defer benign.deinit();
    expect(benign.dropped_keys).toBe(0);

    // Strict mode (safeDestr) rejects suspect payloads
    let blocked_proto = false;
    * = safeDestr(alloc, proto_payload, DestrOptions {}) catch |e| {
        if (e == DestrError.PossiblePrototypePollution) {
            blocked_proto = true;
        }
    };
    expect(blocked_proto).toBe(true);

    let blocked_ctor = false;
    * = safeDestr(alloc, ctor_payload, DestrOptions {}) catch |e| {
        if (e == DestrError.PossiblePrototypePollution) {
            blocked_ctor = true;
        }
    };
    expect(blocked_ctor).toBe(true);
});
