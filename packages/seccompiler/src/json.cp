// JSON seccomp policy frontend compiling JSON documents into BpfMap.
// Mirrors crates.io/seccompiler src/frontend/json.rs.

const std = @import("std");
import { TargetArch, SeccompAction } from "./bpf.cp";
import { SeccompCmpArgLen, SeccompCmpOp, SeccompCondition } from "./condition.cp";
import { SeccompRule, SeccompFilter, BpfMap } from "./filter.cp";
import { SyscallTable } from "./syscall_table.cp";

/// Compiles a seccompiler JSON policy string into a `BpfMap` for `arch`.
///
/// Expected JSON schema (matching crates.io/seccompiler):
/// ```json
/// {
///   "thread_name": {
///     "default_action": "trap" | "allow" | "kill_thread" | "kill_process" | "log" | { "errno": 1 } | { "trace": 1 },
///     "filter_action": "allow" | ...,
///     "filter": [
///       {
///         "syscall": "read",
///         "args": [
///           { "index": 0, "type": "dword"|"qword", "op": "eq"|"ne"|"gt"|"ge"|"lt"|"le"|"masked_eq", "val": 0, "mask": 255 }
///         ]
///       }
///     ]
///   }
/// }
/// ```
pub fn compileFromJson(allocator: std.mem.Allocator, jsonSrc: string, arch: TargetArch): !BpfMap {
    let parsed = std.json.parseFromSlice(std.json.Value, allocator, jsonSrc, .{}) catch return error.InvalidJson;
    defer parsed.deinit();

    if (parsed.value != .object) {
        return error.InvalidJson;
    }

    const table = SyscallTable.init(arch);
    let map = BpfMap.init(allocator);
    errdefer map.deinit();

    let it = parsed.value.object.iterator();
    while (entry := it.next()) {
        const threadName = entry.key_ptr.*;
        const threadVal = entry.value_ptr.*;
        if (threadVal != .object) {
            return error.InvalidJson;
        }
        const obj = threadVal.object;

        const defVal = obj.get("default_action") orelse return error.InvalidJson;
        const filtActVal = obj.get("filter_action") orelse return error.InvalidJson;
        const defaultAction = try parseAction(defVal);
        const filterAction = try parseAction(filtActVal);

        let filter = try SeccompFilter.init(allocator, defaultAction, filterAction, arch);
        defer filter.deinit();

        if (rulesVal := obj.get("filter")) {
            if (rulesVal != .array) {
                return error.InvalidJson;
            }
            let ri: usize = 0;
            while (ri < rulesVal.array.items.len) : (ri += 1) {
                const ruleObjVal = rulesVal.array.items[ri];
                if (ruleObjVal != .object) {
                    return error.InvalidJson;
                }
                const ruleObj = ruleObjVal.object;
                const scVal = ruleObj.get("syscall") orelse return error.InvalidJson;
                if (scVal != .string) {
                    return error.InvalidJson;
                }
                const scNr = table.getSyscall(scVal.string) orelse return error.UnknownSyscall;

                if (argsVal := ruleObj.get("args")) {
                    if (argsVal == .null) {
                        try filter.addSyscall(scNr);
                        continue;
                    }
                    if (argsVal != .array) {
                        return error.InvalidJson;
                    }
                    if (argsVal.array.items.len == 0) {
                        try filter.addSyscall(scNr);
                        continue;
                    }
                    let conds = std.ArrayListUnmanaged(SeccompCondition).empty;
                    defer conds.deinit(allocator);

                    let ai: usize = 0;
                    while (ai < argsVal.array.items.len) : (ai += 1) {
                        const cond = try parseCondition(argsVal.array.items[ai]);
                        try conds.append(allocator, cond);
                    }
                    let rule = try SeccompRule.init(allocator, conds.items);
                    defer rule.deinit();
                    try filter.addRule(scNr, rule);
                } else {
                    try filter.addSyscall(scNr);
                }
            }
        }

        const prog = try filter.compileToBpf(allocator);
        defer allocator.free(prog);
        try map.insert(threadName, prog);
    }

    return map;
}

fn parseAction(val: std.json.Value): !SeccompAction {
    if (val == .string) {
        const s = val.string;
        if (std.mem.eql(u8, s, "allow")) {
            return .Allow;
        }
        if (std.mem.eql(u8, s, "trap")) {
            return .Trap;
        }
        if (std.mem.eql(u8, s, "log")) {
            return .Log;
        }
        if (std.mem.eql(u8, s, "kill_thread")) {
            return .KillThread;
        }
        if (std.mem.eql(u8, s, "kill_process")) {
            return .KillProcess;
        }
        return error.InvalidAction;
    }
    if (val == .object) {
        if (ev := val.object.get("errno")) {
            if (ev == .integer and ev.integer >= 0) {
                return SeccompAction.errno(@as(u32, @intCast(ev.integer)));
            }
            return error.InvalidAction;
        }
        if (tv := val.object.get("trace")) {
            if (tv == .integer and tv.integer >= 0) {
                return SeccompAction.trace(@as(u32, @intCast(tv.integer)));
            }
            return error.InvalidAction;
        }
    }
    return error.InvalidAction;
}

fn parseCondition(val: std.json.Value): !SeccompCondition {
    if (val != .object) {
        return error.InvalidJson;
    }
    const obj = val.object;

    const idxVal = obj.get("index") orelse return error.InvalidJson;
    if (idxVal != .integer or idxVal.integer < 0 or idxVal.integer > 255) {
        return error.InvalidArgumentNumber;
    }
    const argIndex: u8 = @as(u8, @intCast(idxVal.integer));

    const typeVal = obj.get("type") orelse return error.InvalidJson;
    if (typeVal != .string) {
        return error.InvalidArgLen;
    }
    const argLen = try SeccompCmpArgLen.fromStr(typeVal.string);

    const valNode = obj.get("val") orelse return error.InvalidJson;
    if (valNode != .integer or valNode.integer < 0) {
        return error.InvalidJson;
    }
    const cmpVal: u64 = @as(u64, @intCast(valNode.integer));

    const opVal = obj.get("op") orelse return error.InvalidJson;
    let op: SeccompCmpOp = .Eq;
    if (opVal == .string) {
        const s = opVal.string;
        if (std.mem.eql(u8, s, "eq")) {
            op = .Eq;
        } else if (std.mem.eql(u8, s, "ne")) {
            op = .Ne;
        } else if (std.mem.eql(u8, s, "gt")) {
            op = .Gt;
        } else if (std.mem.eql(u8, s, "ge")) {
            op = .Ge;
        } else if (std.mem.eql(u8, s, "lt")) {
            op = .Lt;
        } else if (std.mem.eql(u8, s, "le")) {
            op = .Le;
        } else if (std.mem.eql(u8, s, "masked_eq")) {
            const maskNode = obj.get("mask") orelse return error.InvalidOperator;
            if (maskNode != .integer or maskNode.integer < 0) {
                return error.InvalidOperator;
            }
            op = SeccompCmpOp.maskedEq(@as(u64, @intCast(maskNode.integer)));
        } else {
            return error.InvalidOperator;
        }
    } else if (opVal == .object) {
        if (meq := opVal.object.get("masked_eq")) {
            if (meq == .integer and meq.integer >= 0) {
                op = SeccompCmpOp.maskedEq(@as(u64, @intCast(meq.integer)));
            } else {
                return error.InvalidOperator;
            }
        } else {
            return error.InvalidOperator;
        }
    } else {
        return error.InvalidOperator;
    }

    return SeccompCondition.init(argIndex, argLen, op, cmpVal);
}
