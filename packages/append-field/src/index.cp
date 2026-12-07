// Source: npm/append-field@2.0.0 (https://github.com/LinusU/node-append-field, MIT) | Upstream LOC: 130 -> CP LOC: 384 (295.4%)
//
// W3C HTML JSON forms spec compliant field appender (`parsePath`, `setValue`, `appendField`).
// Ported 1:1 from `append-field@2.0.0` (`index.js`, `lib/parse-path.js`, `lib/set-value.js`).

const std = @import("std");

/// Container kind for a path step or next step.
export enum StepType {
    object,
    array,
}

/// A single parsed step in a W3C HTML JSON form field path.
export struct PathStep {
    pub step_type: StepType,
    pub key: []const u8,
    pub index: usize = 0,
    pub next_type: StepType? = null,
    pub append: bool = false,
    pub last: bool = false,
}

/// Value type classification matching upstream `valueType(value)`.
export enum ValueKind {
    undef,
    scalar,
    array,
    object,
}

/// Dynamic form store value supporting undefined slots, scalars, arrays, and null-prototype objects.
export union(enum) FieldValue {
    undef: void,
    scalar: []u8,
    array: std.ArrayList(FieldValue),
    object: std.StringHashMapUnmanaged(FieldValue),

    /// Construct an empty object store (`Object.create(null)`).
    pub static fn initObject(): FieldValue {
        return FieldValue{ .object = .empty };
    }

    /// Construct an empty array store (`[]`).
    pub static fn initArray(): FieldValue {
        return FieldValue{ .array = .empty };
    }

    /// Construct a scalar value by duplicating `text`.
    pub static fn initScalar(alloc: std.mem.Allocator, text: []const u8): !FieldValue {
        const duped = try alloc.dupe(u8, text);
        return FieldValue{ .scalar = duped };
    }

    /// Return the value kind matching upstream `valueType(value)`.
    pub fn kind(): ValueKind {
        switch (_.*) {
            .undef => return ValueKind.undef,
            .scalar => return ValueKind.scalar,
            .array => return ValueKind.array,
            .object => return ValueKind.object,
        }
    }

    /// Look up a property on an object value.
    pub fn getObject(key: []const u8): (*FieldValue)? {
        switch (_.*) {
            .object => |*obj| return obj.getPtr(key),
            else => return null,
        }
    }

    /// Look up an element at `idx` on an array value.
    pub fn getArray(idx: usize): (*FieldValue)? {
        switch (_.*) {
            .array => |*arr| {
                if (idx < arr.items.len) {
                    return &arr.items[idx];
                }
                return null;
            },
            else => return null,
        }
    }

    /// Recursively free all owned memory within this `FieldValue`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .undef => {},
            .scalar => |s| {
                alloc.free(s);
            },
            .array => |*arr| {
                let i: usize = 0;
                while (i < arr.items.len) {
                    arr.items[i].deinit(alloc);
                    i += 1;
                }
                arr.deinit(alloc);
            },
            .object => |*obj| {
                let it = obj.iterator();
                while (entry := it.next()) {
                    alloc.free(entry.key_ptr.*);
                    entry.value_ptr.deinit(alloc);
                }
                obj.deinit(alloc);
            },
        }
        _.* = FieldValue{ .undef = {} };
    }
}

/// Return value kind classification matching upstream `valueType(value)`.
export fn valueType(val: *const FieldValue): ValueKind {
    switch (val.*) {
        .undef => return ValueKind.undef,
        .scalar => return ValueKind.scalar,
        .array => return ValueKind.array,
        .object => return ValueKind.object,
    }
}

/// Build the fallback single-step failure path `[{ type: 'object', key, last: true }]`.
fn makeFailurePath(alloc: std.mem.Allocator, key: []const u8): ![]PathStep {
    let steps: std.ArrayList(PathStep) = .empty;
    errdefer steps.deinit(alloc);
    try steps.append(alloc, PathStep{
        .step_type = StepType.object,
        .key = key,
        .index = 0,
        .next_type = null,
        .append = false,
        .last = true,
    });
    return try steps.toOwnedSlice(alloc);
}

/// Parse a W3C HTML JSON form field name into a sequence of `PathStep`s.
/// Slices inside returned `PathStep.key` borrow from `key`.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn parsePath(alloc: std.mem.Allocator, key: []const u8): ![]PathStep {
    // Match leading `^[^[]*`
    let first_end: usize = 0;
    while (first_end < key.len && key[first_end] != '[') {
        first_end += 1;
    }
    if (first_end == 0) {
        return try makeFailurePath(alloc, key);
    }

    const first_key = key[0..first_end];
    const len = key.len;
    let pos: usize = first_end;

    let steps: std.ArrayList(PathStep) = .empty;
    errdefer steps.deinit(alloc);
    try steps.append(alloc, PathStep{
        .step_type = StepType.object,
        .key = first_key,
        .index = 0,
        .next_type = null,
        .append = false,
        .last = false,
    });

    while (pos < len) {
        // Check `[]` append suffix
        if (key[pos] == '[' && pos + 1 < len && key[pos + 1] == ']') {
            pos += 2;
            steps.items[steps.items.len - 1].append = true;
            if (pos != len) {
                steps.deinit(alloc);
                return try makeFailurePath(alloc, key);
            }
            continue;
        }

        // Must start with '['
        if (key[pos] != '[') {
            steps.deinit(alloc);
            return try makeFailurePath(alloc, key);
        }

        // Find matching ']'
        let close_pos: usize = pos + 1;
        while (close_pos < len && key[close_pos] != ']') {
            close_pos += 1;
        }
        if (close_pos >= len || close_pos == pos + 1) {
            steps.deinit(alloc);
            return try makeFailurePath(alloc, key);
        }

        const inner = key[(pos + 1)..close_pos];
        pos = close_pos + 1;

        // Check if inner matches `^\d+$`
        let all_digits = true;
        let di: usize = 0;
        while (di < inner.len) {
            if (inner[di] < '0' || inner[di] > '9') {
                all_digits = false;
                break;
            }
            di += 1;
        }

        if (all_digits) {
            const parsed_idx = std.fmt.parseInt(usize, inner, 10) catch {
                steps.deinit(alloc);
                return try makeFailurePath(alloc, key);
            };
            steps.items[steps.items.len - 1].next_type = StepType.array;
            try steps.append(alloc, PathStep{
                .step_type = StepType.array,
                .key = inner,
                .index = parsed_idx,
                .next_type = null,
                .append = false,
                .last = false,
            });
            continue;
        }

        // Normal object key `^\[([^\]]+)\]`
        steps.items[steps.items.len - 1].next_type = StepType.object;
        try steps.append(alloc, PathStep{
            .step_type = StepType.object,
            .key = inner,
            .index = 0,
            .next_type = null,
            .append = false,
            .last = false,
        });
    }

    steps.items[steps.items.len - 1].last = true;
    return try steps.toOwnedSlice(alloc);
}

/// Ensure slot exists at `context[step]` and return a mutable pointer to it.
fn ensureSlot(alloc: std.mem.Allocator, context: *FieldValue, step: PathStep): !*FieldValue {
    switch (context.*) {
        .object => |*obj| {
            if (ptr := obj.getPtr(step.key)) {
                return ptr;
            }
            const owned_key = try alloc.dupe(u8, step.key);
            errdefer alloc.free(owned_key);
            try obj.put(alloc, owned_key, FieldValue{ .undef = {} });
            return obj.getPtr(owned_key).?;
        },
        .array => |*arr| {
            while (arr.items.len <= step.index) {
                try arr.append(alloc, FieldValue{ .undef = {} });
            }
            return &arr.items[step.index];
        },
        else => {
            return context;
        },
    }
}

/// Set the terminal value at `context[step]` following W3C HTML JSON forms rules.
fn setLastValue(
    alloc: std.mem.Allocator,
    context: *FieldValue,
    step: PathStep,
    entry_value: []const u8,
): !*FieldValue {
    let slot = try ensureSlot(alloc, context, step);
    switch (slot.*) {
        .undef => {
            if (step.append) {
                let arr: std.ArrayList(FieldValue) = .empty;
                errdefer arr.deinit(alloc);
                const sv = try FieldValue.initScalar(alloc, entry_value);
                try arr.append(alloc, sv);
                slot.* = FieldValue{ .array = arr };
            } else {
                slot.* = try FieldValue.initScalar(alloc, entry_value);
            }
        },
        .array => |*arr| {
            const sv = try FieldValue.initScalar(alloc, entry_value);
            try arr.append(alloc, sv);
        },
        .object => {
            const empty_step = PathStep{
                .step_type = StepType.object,
                .key = "",
                .index = 0,
                .next_type = null,
                .append = false,
                .last = true,
            };
            return try setLastValue(alloc, slot, empty_step, entry_value);
        },
        .scalar => {
            const old_val = slot.*;
            let arr: std.ArrayList(FieldValue) = .empty;
            errdefer arr.deinit(alloc);
            try arr.append(alloc, old_val);
            const sv = try FieldValue.initScalar(alloc, entry_value);
            try arr.append(alloc, sv);
            slot.* = FieldValue{ .array = arr };
        },
    }
    return context;
}

/// Apply one step to `context`, returning the next nested container pointer.
export fn setValue(
    alloc: std.mem.Allocator,
    context: *FieldValue,
    step: PathStep,
    entry_value: []const u8,
): !*FieldValue {
    if (step.last) {
        return try setLastValue(alloc, context, step, entry_value);
    }

    let slot = try ensureSlot(alloc, context, step);
    switch (slot.*) {
        .undef => {
            if (step.next_type != null && step.next_type.? == StepType.array) {
                slot.* = FieldValue.initArray();
            } else {
                slot.* = FieldValue.initObject();
            }
            return slot;
        },
        .object => {
            return slot;
        },
        .array => |*arr| {
            if (step.next_type != null && step.next_type.? == StepType.array) {
                return slot;
            }

            let obj: std.StringHashMapUnmanaged(FieldValue) = .empty;
            let i: usize = 0;
            while (i < arr.items.len) {
                if (valueType(&arr.items[i]) != ValueKind.undef) {
                    const key_str = try std.fmt.allocPrint(alloc, "{d}", .{i});
                    try obj.put(alloc, key_str, arr.items[i]);
                    arr.items[i] = FieldValue{ .undef = {} };
                }
                i += 1;
            }
            arr.deinit(alloc);
            slot.* = FieldValue{ .object = obj };
            return slot;
        },
        .scalar => {
            const old_val = slot.*;
            let obj: std.StringHashMapUnmanaged(FieldValue) = .empty;
            const empty_key = try alloc.dupe(u8, "");
            try obj.put(alloc, empty_key, old_val);
            slot.* = FieldValue{ .object = obj };
            return slot;
        },
    }
}

/// Append a form field `(key, value)` into `store` according to the W3C HTML JSON forms spec.
export fn appendField(
    alloc: std.mem.Allocator,
    store: *FieldValue,
    key: []const u8,
    value: []const u8,
): !void {
    const steps = try parsePath(alloc, key);
    defer alloc.free(steps);

    let ctx = store;
    let i: usize = 0;
    while (i < steps.len) {
        ctx = try setValue(alloc, ctx, steps[i], value);
        i += 1;
    }
}
