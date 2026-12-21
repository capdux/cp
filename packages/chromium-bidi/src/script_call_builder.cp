// packages/chromium-bidi/src/script_call_builder.cp
// CDP `Runtime.callFunctionOn` request builder for W3C WebDriver BiDi `script.callFunction` (`Realm.js`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { LocalValueArg } from "./script_deep_serializer.cp";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Build a JavaScript wrapper expression invoking `functionDeclaration` with `thisArg` and `args`.
pub fn buildCallFunctionScript(
    alloc: std.mem.Allocator,
    functionDeclaration: string,
    thisArg: LocalValueArg?,
    args: []const LocalValueArg,
): []u8! {
    let out = OwnedBytes.init(alloc);

    try out.appendSlice("(");
    try out.appendSlice(functionDeclaration);
    try out.appendSlice(").call(");
    if (th := thisArg) {
        const expr = try th.toJsExpression(alloc);
        defer { unsafe { alloc.free(expr); } }
        try out.appendSlice(expr);
    } else {
        try out.appendSlice("undefined");
    }

    let i: usize = 0;
    while (i < args.len) {
        try out.appendSlice(", ");
        const expr = try args[i].toJsExpression(alloc);
        defer { unsafe { alloc.free(expr); } }
        try out.appendSlice(expr);
        i += 1;
    }
    try out.appendByte(')');
    return out.toOwnedSlice();
}

/// Build CDP `Runtime.callFunctionOn` JSON parameters targeting an executionContextId.
pub fn buildCdpCallFunctionOnParams(
    alloc: std.mem.Allocator,
    functionDeclaration: string,
    execCtxId: i64,
    awaitPromise: bool,
    userGesture: bool,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"functionDeclaration\":");
    try appendJsonQuoted(alloc, &out, functionDeclaration);
    const tail = try std.fmt.allocPrint(
        alloc,
        ",\"executionContextId\":{d},\"awaitPromise\":{s},\"userGesture\":{s},\"serializationOptions\":{{\"serialization\":\"deep\"}}}}",
        .{ execCtxId, if (awaitPromise) "true" else "false", if (userGesture) "true" else "false" },
    );
    defer { unsafe { alloc.free(tail); } }
    try out.appendSlice(alloc, tail);
    return out.toOwnedSlice(alloc);
}
