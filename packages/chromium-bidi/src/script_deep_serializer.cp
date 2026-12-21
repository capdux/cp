// packages/chromium-bidi/src/script_deep_serializer.cp
// W3C WebDriver BiDi `script.LocalValue` -> JS expression compiler, CDP `Runtime.RemoteObject`
// -> BiDi `RemoteValue` translator, and `script.StackTrace` JSON serializer (`Realm.js`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { BidiValueType, RemoteValue } from "./serialization_engine.cp";
import { JsStackFrame } from "./script_realm.cp";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// W3C WebDriver BiDi `script.LocalValue` argument passed to `script.callFunction`.
pub struct LocalValueArg {
    pub valueType: BidiValueType = BidiValueType.Undefined;
    pub stringVal: string = "";
    pub numberVal: f64 = 0.0;
    pub boolVal: bool = false;
    pub specialNumber: string = ""; // "NaN" | "-0" | "Infinity" | "-Infinity"
    pub regexPattern: string = "";
    pub regexFlags: string = "";
    pub handle: string = "";
    pub sharedId: string = "";

    /// Compile this `LocalValueArg` into an inline JavaScript expression string for CDP `Runtime.callFunctionOn`.
    pub fn toJsExpression(alloc: std.mem.Allocator): []u8! {
        return switch (_.valueType) {
            BidiValueType.Undefined => unsafe { alloc.dupe(u8, "undefined") },
            BidiValueType.Null => unsafe { alloc.dupe(u8, "null") },
            BidiValueType.Boolean => unsafe { alloc.dupe(u8, if (_.boolVal) "true" else "false") },
            BidiValueType.Number => blk: {
                if (_.specialNumber.len > 0) break :blk unsafe { alloc.dupe(u8, _.specialNumber) };
                break :blk std.fmt.allocPrint(alloc, "{d}", .{ _.numberVal });
            },
            BidiValueType.String => blk: {
                let out: std.ArrayListUnmanaged(u8) = .empty;
                errdefer out.deinit(alloc);
                try appendJsonQuoted(alloc, &out, _.stringVal);
                break :blk out.toOwnedSlice(alloc);
            },
            BidiValueType.BigInt => std.fmt.allocPrint(alloc, "BigInt(\"{s}\")", .{ _.stringVal }),
            BidiValueType.Date => std.fmt.allocPrint(alloc, "new Date(\"{s}\")", .{ _.stringVal }),
            BidiValueType.RegExp => std.fmt.allocPrint(alloc, "new RegExp(\"{s}\", \"{s}\")", .{ _.regexPattern, _.regexFlags }),
            else => unsafe { alloc.dupe(u8, "undefined") },
        };
    }
}

/// CDP `Runtime.RemoteObject` summary passed into BiDi serialization.
pub struct CdpRemoteObject {
    pub cdpType: string = "undefined";
    pub subtype: string = "";
    pub valueStr: string = "";
    pub numberVal: f64 = 0.0;
    pub boolVal: bool = false;
    pub unserializableValue: string = "";
    pub objectId: string = "";
    pub description: string = "";
}

/// Translate a CDP `Runtime.RemoteObject` into a W3C WebDriver BiDi `RemoteValue` (`Realm.js`).
pub fn cdpRemoteObjectToBidi(obj: CdpRemoteObject, handle: string, sharedId: string): RemoteValue {
    if (eqIgnoreCase(obj.cdpType, "undefined")) {
        return RemoteValue{ valueType: BidiValueType.Undefined };
    }
    if (eqIgnoreCase(obj.cdpType, "boolean")) {
        return RemoteValue.fromBool(obj.boolVal);
    }
    if (eqIgnoreCase(obj.cdpType, "string")) {
        return RemoteValue.fromString(obj.valueStr);
    }
    if (eqIgnoreCase(obj.cdpType, "number")) {
        if (std.mem.eql(u8, obj.unserializableValue, "NaN")) return RemoteValue.fromNumber(std.math.nan(f64));
        if (std.mem.eql(u8, obj.unserializableValue, "Infinity")) return RemoteValue.fromNumber(std.math.inf(f64));
        if (std.mem.eql(u8, obj.unserializableValue, "-Infinity")) return RemoteValue.fromNumber(-std.math.inf(f64));
        return RemoteValue.fromNumber(obj.numberVal);
    }
    if (eqIgnoreCase(obj.cdpType, "bigint")) {
        return RemoteValue{ valueType: BidiValueType.BigInt, stringVal: obj.unserializableValue };
    }
    if (eqIgnoreCase(obj.cdpType, "function")) {
        return RemoteValue{ valueType: BidiValueType.Function, handle: handle };
    }
    if (eqIgnoreCase(obj.cdpType, "object")) {
        if (eqIgnoreCase(obj.subtype, "null")) return RemoteValue{ valueType: BidiValueType.Null };
        if (eqIgnoreCase(obj.subtype, "array")) return RemoteValue{ valueType: BidiValueType.Array, handle: handle };
        if (eqIgnoreCase(obj.subtype, "regexp")) return RemoteValue{ valueType: BidiValueType.RegExp, handle: handle };
        if (eqIgnoreCase(obj.subtype, "date")) return RemoteValue{ valueType: BidiValueType.Date, stringVal: obj.description, handle: handle };
        if (eqIgnoreCase(obj.subtype, "map")) return RemoteValue{ valueType: BidiValueType.Map, handle: handle };
        if (eqIgnoreCase(obj.subtype, "set")) return RemoteValue{ valueType: BidiValueType.Set, handle: handle };
        if (eqIgnoreCase(obj.subtype, "node")) return RemoteValue.fromNode(sharedId, handle);
        if (eqIgnoreCase(obj.subtype, "error")) return RemoteValue{ valueType: BidiValueType.Error, handle: handle };
        return RemoteValue{ valueType: BidiValueType.Object, handle: handle };
    }
    return RemoteValue{ valueType: BidiValueType.Undefined };
}

/// Format a list of `JsStackFrame`s into W3C WebDriver BiDi `script.StackTrace` JSON.
pub fn formatStackTraceJson(alloc: std.mem.Allocator, frames: []const JsStackFrame): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"callFrames\":[");
    let i: usize = 0;
    while (i < frames.len) {
        if (i > 0) try out.append(alloc, ',');
        const f = frames[i];
        try out.appendSlice(alloc, "{\"url\":");
        try appendJsonQuoted(alloc, &out, f.url);
        try out.appendSlice(alloc, ",\"functionName\":");
        try appendJsonQuoted(alloc, &out, f.functionName);
        const nums = try std.fmt.allocPrint(alloc, ",\"lineNumber\":{d},\"columnNumber\":{d}}}", .{ f.lineNumber, f.columnNumber });
        defer { unsafe { alloc.free(nums); } }
        try out.appendSlice(alloc, nums);
        i += 1;
    }
    try out.appendSlice(alloc, "]}");
    return out.toOwnedSlice(alloc);
}
