// Source: npm/append-field@2.0.0 (https://github.com/LinusU/node-append-field, MIT) | Upstream LOC: 130 -> CP LOC: 153 (117.7%)
const std = @import("std");

export enum StepType { object, array }
export struct PathStep {
    pub step_type: StepType,
    pub key: []const u8,
    pub index: usize = 0,
    pub next_type: StepType? = null,
    pub append: bool = false,
    pub last: bool = false,
}

export fn deinitValue(alloc: std.mem.Allocator, val: *std.json.Value) {
    switch (val.*) {
        .string => |s| unsafe { alloc.free(s) },
        .array => |*arr| {
            let i: usize = 0;
            while (i < arr.items.len) { deinitValue(alloc, &arr.items[i]); i += 1; }
            arr.deinit();
        },
        .object => |*obj| {
            let it = obj.iterator();
            while (e := it.next()) { unsafe { alloc.free(e.key_ptr.*); } deinitValue(alloc, e.value_ptr); }
            obj.deinit(alloc);
        },
        else => {},
    }
    val.* = .null;
}

fn makeFailurePath(alloc: std.mem.Allocator, key: []const u8): ![]PathStep {
    let out = try unsafe { alloc.alloc(PathStep, 1) };
    out[0] = PathStep{ .step_type = StepType.object, .key = key, .last = true };
    return out;
}

export fn parsePath(alloc: std.mem.Allocator, key: []const u8): ![]PathStep {
    const first_end = std.mem.indexOfScalar(u8, key, '[') orelse key.len;
    if (first_end == 0) return makeFailurePath(alloc, key);

    let steps: std.ArrayList(PathStep) = .empty;
    errdefer steps.deinit(alloc);
    try steps.append(alloc, PathStep{ .step_type = StepType.object, .key = key[0..first_end] });

    let pos = first_end;
    while (pos < key.len) {
        if (key[pos] == '[' && pos + 1 < key.len && key[pos + 1] == ']') {
            pos += 2;
            steps.items[steps.items.len - 1].append = true;
            if (pos != key.len) { steps.deinit(alloc); return makeFailurePath(alloc, key); }
            continue;
        }
        if (key[pos] != '[') { steps.deinit(alloc); return makeFailurePath(alloc, key); }
        const close_pos = std.mem.indexOfScalarPos(u8, key, pos + 1, ']') orelse { steps.deinit(alloc); return makeFailurePath(alloc, key); };
        if (close_pos == pos + 1) { steps.deinit(alloc); return makeFailurePath(alloc, key); }

        const inner = key[pos + 1 .. close_pos];
        pos = close_pos + 1;
        let all_digits = true;
        for (c of inner) { if (c < '0' || c > '9') { all_digits = false; break; } }
        if (all_digits) {
            const idx = std.fmt.parseInt(usize, inner, 10) catch { steps.deinit(alloc); return makeFailurePath(alloc, key); };
            steps.items[steps.items.len - 1].next_type = StepType.array;
            try steps.append(alloc, PathStep{ .step_type = StepType.array, .key = inner, .index = idx });
        } else {
            steps.items[steps.items.len - 1].next_type = StepType.object;
            try steps.append(alloc, PathStep{ .step_type = StepType.object, .key = inner });
        }
    }
    steps.items[steps.items.len - 1].last = true;
    return steps.toOwnedSlice(alloc);
}

fn ensureSlot(alloc: std.mem.Allocator, context: *std.json.Value, step: PathStep): !*std.json.Value {
    switch (context.*) {
        .object => |*obj| {
            if (ptr := obj.getPtr(step.key)) return ptr;
            const k = try unsafe { alloc.dupe(u8, step.key) };
            errdefer { unsafe { alloc.free(k); } }
            try obj.put(alloc, k, .null);
            return obj.getPtr(k).?;
        },
        .array => |*arr| {
            while (arr.items.len <= step.index) try arr.append(.null);
            return &arr.items[step.index];
        },
        else => return context,
    }
}

fn setLastValue(alloc: std.mem.Allocator, context: *std.json.Value, step: PathStep, val: []const u8): !*std.json.Value {
    let slot = try ensureSlot(alloc, context, step);
    switch (slot.*) {
        .null => {
            const sv = std.json.Value{ .string = try unsafe { alloc.dupe(u8, val) } };
            if (step.append) {
                let arr = std.json.Array.init(alloc);
                errdefer arr.deinit();
                try arr.append(sv);
                slot.* = std.json.Value{ .array = arr };
            } else slot.* = sv;
        },
        .array => |*arr| try arr.append(std.json.Value{ .string = try unsafe { alloc.dupe(u8, val) } }),
        .object => return setLastValue(alloc, slot, PathStep{ .step_type = StepType.object, .key = "", .last = true }, val),
        .string => {
            let arr = std.json.Array.init(alloc);
            errdefer arr.deinit();
            try arr.append(slot.*);
            try arr.append(std.json.Value{ .string = try unsafe { alloc.dupe(u8, val) } });
            slot.* = std.json.Value{ .array = arr };
        },
        else => {},
    }
    return context;
}

export fn setValue(alloc: std.mem.Allocator, context: *std.json.Value, step: PathStep, val: []const u8): !*std.json.Value {
    if (step.last) return setLastValue(alloc, context, step, val);
    let slot = try ensureSlot(alloc, context, step);
    switch (slot.*) {
        .null => slot.* = if (step.next_type != null && step.next_type.? == StepType.array)
            std.json.Value{ .array = std.json.Array.init(alloc) }
        else
            std.json.Value{ .object = std.json.ObjectMap.empty },
        .object => {},
        .array => |*arr| {
            if (step.next_type != null && step.next_type.? == StepType.array) return slot;
            let obj = std.json.ObjectMap.empty;
            let i: usize = 0;
            while (i < arr.items.len) {
                if (arr.items[i] != .null) { try obj.put(alloc, try std.fmt.allocPrint(alloc, "{d}", .{i}), arr.items[i]); arr.items[i] = .null; }
                i += 1;
            }
            arr.deinit();
            slot.* = std.json.Value{ .object = obj };
        },
        .string => {
            let obj = std.json.ObjectMap.empty;
            try obj.put(alloc, try unsafe { alloc.dupe(u8, "") }, slot.*);
            slot.* = std.json.Value{ .object = obj };
        },
        else => {},
    }
    return slot;
}

export fn appendField(alloc: std.mem.Allocator, store: *std.json.Value, key: []const u8, value: []const u8): !void {
    const steps = try parsePath(alloc, key);
    defer { unsafe { alloc.free(steps); } }
    let ctx = store;
    for (step of steps) { ctx = try setValue(alloc, ctx, step, value); }
}
