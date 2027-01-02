// packages/chromium-bidi/src/console_log_formatter.cp
// Pure-CP port of `src/bidiMapper/modules/log/logHelper.js` (167L upstream):
// WHATWG Console printf-style format specifier engine (`%s`, `%d`, `%i`, `%f`, `%o`, `%O`, `%%`),
// and console timer/counter state tracker.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { RemoteValue, BidiValueType } from "./serialization_engine.cp";

/// Convert a single `RemoteValue` to its WHATWG Console display string (`getRemoteValueAsString`).
pub fn remoteValueToConsoleText(alloc: std.mem.Allocator, v: RemoteValue): []u8! {
    return switch (v.valueType) {
        BidiValueType.Undefined => unsafe { alloc.dupe(u8, "undefined") },
        BidiValueType.Null => unsafe { alloc.dupe(u8, "null") },
        BidiValueType.String => unsafe { alloc.dupe(u8, v.stringVal) },
        BidiValueType.Boolean => unsafe { alloc.dupe(u8, if (v.boolVal) "true" else "false") },
        BidiValueType.Number => std.fmt.allocPrint(alloc, "{d}", .{ v.numberVal }),
        BidiValueType.BigInt => std.fmt.allocPrint(alloc, "{s}n", .{ v.stringVal }),
        BidiValueType.Array => unsafe { alloc.dupe(u8, "Array") },
        BidiValueType.Object => unsafe { alloc.dupe(u8, "Object") },
        BidiValueType.Node => std.fmt.allocPrint(alloc, "Node({s})", .{ v.sharedId }),
        BidiValueType.Error => unsafe { alloc.dupe(u8, "Error") },
        else => unsafe { alloc.dupe(u8, "") },
    };
}

/// Format console API arguments following WHATWG Console specification (`logHelper.js` `getRemoteValuesText`).
/// Supports `%s` (string), `%d`/`%i` (integer), `%f` (float), `%o`/`%O` (object), and `%%` (literal `%`).
pub fn formatConsoleArgs(alloc: std.mem.Allocator, args: []const RemoteValue): []u8! {
    let out = OwnedBytes.init(alloc);
    if (args.len == 0) return out.toOwnedSlice();

    let argIdx: usize = 0;
    if (args[0].valueType == BidiValueType.String && args.len > 1) {
        const fmt = args[0].stringVal;
        argIdx = 1;
        let i: usize = 0;
        while (i < fmt.len) {
            if (fmt[i] == '%' && i + 1 < fmt.len) {
                const spec = fmt[i + 1];
                if (spec == '%') {
                    try out.appendByte('%');
                    i += 2;
                    continue;
                }
                if (argIdx < args.len && (spec == 's' || spec == 'd' || spec == 'i' || spec == 'f' || spec == 'o' || spec == 'O')) {
                    const a = args[argIdx];
                    argIdx += 1;
                    if (spec == 'd' || spec == 'i') {
                        const intv: i64 = @intFromFloat(a.numberVal);
                        const s = try std.fmt.allocPrint(alloc, "{d}", .{ intv });
                        defer { unsafe { alloc.free(s); } }
                        try out.appendSlice(s);
                    } else {
                        const s = try remoteValueToConsoleText(alloc, a);
                        defer { unsafe { alloc.free(s); } }
                        try out.appendSlice(s);
                    }
                    i += 2;
                    continue;
                }
            }
            try out.appendByte(fmt[i]);
            i += 1;
        }
    }

    // Append any remaining unconsumed arguments separated by spaces
    while (argIdx < args.len) {
        if (out.items.len > 0) try out.appendByte(' ');
        const s = try remoteValueToConsoleText(alloc, args[argIdx]);
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(s);
        argIdx += 1;
    }
    return out.toOwnedSlice();
}

/// Named console counter entry (`console.count(label)`).
pub struct ConsoleCounter {
    pub label: string = "default";
    pub value: u64 = 0;
}

/// Named console timer entry (`console.time(label)` / `console.timeEnd(label)`).
pub struct ConsoleTimer {
    pub label: string = "default";
    pub startTimeMs: u64 = 0;
    pub active: bool = true;
}

/// Tracks per-realm `console.count` and `console.time` state.
pub struct ConsoleStateTracker {
    pub counters: ManagedVec<ConsoleCounter>;
    pub timers: ManagedVec<ConsoleTimer>;

    pub static fn init(): ConsoleStateTracker {
        return ConsoleStateTracker{
            counters: ManagedVec<ConsoleCounter>.init(std.heap.page_allocator),
            timers: ManagedVec<ConsoleTimer>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.counters.deinit();
        _.timers.deinit();
    }

    pub fn count(*_, alloc: std.mem.Allocator, label: string): u64! {
        const lbl = if (label.len > 0) label else "default";
        let i: usize = 0;
        while (i < _.counters.items.len) {
            if (std.mem.eql(u8, _.counters.items[i].label, lbl)) {
                _.counters.items[i].value += 1;
                return _.counters.items[i].value;
            }
            i += 1;
        }
        if (_.counters.capacity() == 0) _.counters.alloc = alloc;
        try _.counters.push(ConsoleCounter{ label: lbl, value: 1 });
        return 1;
    }

    pub fn timeStart(*_, alloc: std.mem.Allocator, label: string, nowMs: u64): void! {
        const lbl = if (label.len > 0) label else "default";
        if (_.timers.capacity() == 0) _.timers.alloc = alloc;
        try _.timers.push(ConsoleTimer{ label: lbl, startTimeMs: nowMs, active: true });
    }

    pub fn timeEnd(*_, label: string, nowMs: u64): u64? {
        const lbl = if (label.len > 0) label else "default";
        let i: usize = 0;
        while (i < _.timers.items.len) {
            if (_.timers.items[i].active && std.mem.eql(u8, _.timers.items[i].label, lbl)) {
                _.timers.items[i].active = false;
                return if (nowMs >= _.timers.items[i].startTimeMs) nowMs - _.timers.items[i].startTimeMs else 0;
            }
            i += 1;
        }
        return null;
    }
}
