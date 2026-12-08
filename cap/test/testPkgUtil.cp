const std = @import("std");
import {
    JsValueKind,
    JsProp,
    JsValue,
    InspectOptions,
    format,
    inspect,
    debuglogEnabled,
    formatDebuglog,
    DeprecateGuard,
    timestamp,
    extendProps,
    callbackifyWrapReason,
    isArray,
    isBoolean,
    isNull,
    isNullOrUndefined,
    isNumber,
    isString,
    isUndefined,
    isRegExp,
    isDate,
    isError,
    isFunction,
    isPrimitive,
    isObject,
    isBuffer,
    isTypedArray,
    isArrayBufferView,
    isBoxedPrimitive,
    whichTypedArray,
    objectToStringTag,
} from "../../packages/util/src/index.cp";

fn testTypes(): !void {
    try std.testing.expect(isUndefined(JsValue.undef()));
    try std.testing.expect(isNull(JsValue.nullVal()));
    try std.testing.expect(isNullOrUndefined(JsValue.undef()));
    try std.testing.expect(isNullOrUndefined(JsValue.nullVal()));
    try std.testing.expect(isBoolean(JsValue.boolean(true)));
    try std.testing.expect(isNumber(JsValue.number(42.0)));
    try std.testing.expect(isString(JsValue.string("hi")));
    try std.testing.expect(isPrimitive(JsValue.string("hi")));
    try std.testing.expect(!isObject(JsValue.nullVal()));
    try std.testing.expect(isFunction(JsValue.func("foo")));
    try std.testing.expect(isRegExp(JsValue.regexp("/abc/g")));
    try std.testing.expect(isDate(JsValue.date("2026-12-08")));
    try std.testing.expect(isError(JsValue.errVal("TypeError", "bad")));
    try std.testing.expect(isBuffer(JsValue.buffer("abc")));

    const u8a = JsValue{ kind: JsValueKind.Uint8Array };
    try std.testing.expect(isTypedArray(u8a));
    try std.testing.expect(isArrayBufferView(u8a));
    try std.testing.expectEqualStrings("Uint8Array", whichTypedArray(u8a).?);
    try std.testing.expectEqualStrings("[object Uint8Array]", objectToStringTag(u8a));

    const boxed = JsValue{ kind: JsValueKind.BoxedNumber, num_val: 7.0 };
    try std.testing.expect(isBoxedPrimitive(boxed));
    try std.testing.expectEqualStrings("[object Number]", objectToStringTag(boxed));
}

fn testFormatAndInspect(alloc: std.mem.Allocator): !void {
    const props: [2]JsProp = [
        JsProp{ key: "a", value: JsValue.number(1.0) },
        JsProp{ key: "hidden-key", value: JsValue.string("val"), enumerable: false },
    ];
    const obj = JsValue.object(1, &props);

    const f1_args: [4]JsValue = [
        JsValue.string("Hello %s, count=%d, json=%j, %%"),
        JsValue.string("CP"),
        JsValue.number(42.0),
        obj,
    ];
    const f1 = try format(alloc, &f1_args);
    defer alloc.free(f1);
    try std.testing.expectEqualStrings("Hello CP, count=42, json={\"a\":1}, %", f1);

    const f2_args: [2]JsValue = [ JsValue.number(1.0), JsValue.number(2.0) ];
    const f2 = try format(alloc, &f2_args);
    defer alloc.free(f2);
    try std.testing.expectEqualStrings("1 2", f2);

    const ins1 = try inspect(alloc, obj, InspectOptions{});
    defer alloc.free(ins1);
    try std.testing.expectEqualStrings("{ a: 1 }", ins1);

    const ins2 = try inspect(alloc, obj, InspectOptions{ show_hidden: true });
    defer alloc.free(ins2);
    try std.testing.expect(std.mem.indexOf(u8, ins2, "[hidden-key]: 'val'") != null);

    const ins3 = try inspect(alloc, JsValue.string("hi"), InspectOptions{ colors: true });
    defer alloc.free(ins3);
    try std.testing.expectEqualStrings("\x1b[32m'hi'\x1b[39m", ins3);

    const raw_bytes: [4]u8 = [ 0xde, 0xad, 0xbe, 0xef ];
    const buf_str = try inspect(alloc, JsValue.buffer(&raw_bytes), InspectOptions{});
    defer alloc.free(buf_str);
    try std.testing.expectEqualStrings("<Buffer de ad be ef>", buf_str);
}

fn testDebuglogDeprecateTimestampExtend(alloc: std.mem.Allocator): !void {
    try std.testing.expect(debuglogEnabled("foo*,bar", "foobar"));
    try std.testing.expect(debuglogEnabled("foo*,bar", "BAR"));
    try std.testing.expect(!debuglogEnabled("foo*,bar", "baz"));

    const dargs: [2]JsValue = [ JsValue.string("port=%d"), JsValue.number(8080.0) ];
    const dmsg = try formatDebuglog(alloc, "http*", "http_srv", 1234, &dargs);
    defer if (m := dmsg) alloc.free(m);
    try std.testing.expectEqualStrings("HTTP_SRV 1234: port=8080", dmsg.?);

    let guard = DeprecateGuard{ msg: "use newFn() instead" };
    const w1 = try guard.invoke();
    try std.testing.expectEqualStrings("use newFn() instead", w1.?);
    const w2 = try guard.invoke();
    try std.testing.expect(w2 == null);

    const ts = try timestamp(alloc, 26, 1, 16, 9, 4);
    defer alloc.free(ts);
    try std.testing.expectEqualStrings("26 Feb 16:09:04", ts);

    const p1: [1]JsProp = [ JsProp{ key: "a", value: JsValue.number(1.0) } ];
    const p2: [2]JsProp = [
        JsProp{ key: "a", value: JsValue.number(2.0) },
        JsProp{ key: "b", value: JsValue.string("x") },
    ];
    const merged = try extendProps(alloc, &p1, &p2);
    defer alloc.free(merged);
    try std.testing.expectEqual(@as(usize, 2), merged.len);
    try std.testing.expectEqual(@as(f64, 2.0), merged[0].value.num_val);

    try std.testing.expectEqualStrings("Promise was rejected with a falsy value", callbackifyWrapReason(null));
    try std.testing.expectEqualStrings("boom", callbackifyWrapReason("boom"));
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testTypes();
    try testFormatAndInspect(alloc);
    try testDebuglogDeprecateTimestampExtend(alloc);
}
