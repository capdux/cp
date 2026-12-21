// Source: cp/lib/cel/types.cp (CEL Value System, Environment & Errors)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub const CelError = error{
    SyntaxError,
    MaxDepthExceeded,
    CostLimitExceeded,
    TypeMismatch,
    DivisionByZero,
    IntegerOverflow,
    IndexOutOfBounds,
    KeyNotFound,
    UndeclaredIdentifier,
    UnknownFunction,
    InvalidArgument,
    OutOfMemory,
};

pub struct CelMapEntry {
    key: []const u8,
    value: CelValue,
}

pub const CelValue = union(enum) {
    null_val: void,
    bool_val: bool,
    int_val: i64,
    uint_val: u64,
    double_val: f64,
    string_val: []const u8,
    list_val: []CelValue,
    map_val: []CelMapEntry,

    pub fn typeName(): []const u8 {
        return switch (_) {
            .null_val => "null_type",
            .bool_val => "bool",
            .int_val => "int",
            .uint_val => "uint",
            .double_val => "double",
            .string_val => "string",
            .list_val => "list",
            .map_val => "map",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .null_val, .bool_val, .int_val, .uint_val, .double_val => {},
            .string_val => |s| {
                unsafe {
                    alloc.free(s);
                }
            },
            .list_val => |items| {
                let i: usize = 0;
                while (i < items.len) {
                    items[i].deinit(alloc);
                    i += 1;
                }
                unsafe {
                    alloc.free(items);
                }
            },
            .map_val => |entries| {
                let i: usize = 0;
                while (i < entries.len) {
                    unsafe {
                        alloc.free(entries[i].key);
                    }
                    entries[i].value.deinit(alloc);
                    i += 1;
                }
                unsafe {
                    alloc.free(entries);
                }
            },
        }
        _.* = .null_val;
    }

    pub fn clone(alloc: std.mem.Allocator): CelError!CelValue {
        return switch (_) {
            .null_val => .null_val,
            .bool_val => |b| CelValue{ .bool_val = b },
            .int_val => |i| CelValue{ .int_val = i },
            .uint_val => |u| CelValue{ .uint_val = u },
            .double_val => |d| CelValue{ .double_val = d },
            .string_val => |s| blk: {
                const dup = unsafe { alloc.dupe(u8, s) } catch return error.OutOfMemory;
                break :blk CelValue{ .string_val = dup };
            },
            .list_val => |items| blk: {
                let out = ManagedVec<CelValue>.init(alloc);
                errdefer {
                    for (*it of out.items) {
                        it.deinit(alloc);
                    }
                    out.deinit();
                }
                for (it of items) {
                    const cloned_item = try it.clone(alloc);
                    out.push(cloned_item) catch return error.OutOfMemory;
                }
                const slice = unsafe { alloc.alloc(CelValue, out.items.len) } catch return error.OutOfMemory;
                @memcpy(slice, out.items);
                out.deinit();
                break :blk CelValue{ .list_val = slice };
            },
            .map_val => |entries| blk: {
                let out = ManagedVec<CelMapEntry>.init(alloc);
                errdefer {
                    for (*e of out.items) {
                        unsafe {
                            alloc.free(e.key);
                        }
                        e.value.deinit(alloc);
                    }
                    out.deinit();
                }
                for (e of entries) {
                    const kdup = unsafe { alloc.dupe(u8, e.key) } catch return error.OutOfMemory;
                    errdefer {
                        unsafe {
                            alloc.free(kdup);
                        }
                    }
                    const vdup = try e.value.clone(alloc);
                    out.push(CelMapEntry{ .key = kdup, .value = vdup }) catch return error.OutOfMemory;
                }
                const slice = unsafe { alloc.alloc(CelMapEntry, out.items.len) } catch return error.OutOfMemory;
                @memcpy(slice, out.items);
                out.deinit();
                break :blk CelValue{ .map_val = slice };
            },
        };
    }

    pub fn equals(other: *const CelValue): bool {
        switch (_) {
            .null_val => return other.* == .null_val,
            .bool_val => |a| {
                return switch (other.*) {
                    .bool_val => |b| a == b,
                    else => false,
                };
            },
            .int_val => |a| {
                return switch (other.*) {
                    .int_val => |b| a == b,
                    .uint_val => |b| a >= 0 and @as(u64, @intCast(a)) == b,
                    .double_val => |b| @as(f64, @floatFromInt(a)) == b,
                    else => false,
                };
            },
            .uint_val => |a| {
                return switch (other.*) {
                    .uint_val => |b| a == b,
                    .int_val => |b| b >= 0 and a == @as(u64, @intCast(b)),
                    .double_val => |b| @as(f64, @floatFromInt(a)) == b,
                    else => false,
                };
            },
            .double_val => |a| {
                return switch (other.*) {
                    .double_val => |b| a == b,
                    .int_val => |b| a == @as(f64, @floatFromInt(b)),
                    .uint_val => |b| a == @as(f64, @floatFromInt(b)),
                    else => false,
                };
            },
            .string_val => |a| {
                return switch (other.*) {
                    .string_val => |b| std.mem.eql(u8, a, b),
                    else => false,
                };
            },
            .list_val => |a| {
                return switch (other.*) {
                    .list_val => |b| blk: {
                        if (a.len != b.len) {
                            break :blk false;
                        }
                        let i: usize = 0;
                        while (i < a.len) {
                            if (!a[i].equals(&b[i])) {
                                break :blk false;
                            }
                            i += 1;
                        }
                        break :blk true;
                    },
                    else => false,
                };
            },
            .map_val => |a| {
                return switch (other.*) {
                    .map_val => |b| blk: {
                        if (a.len != b.len) {
                            break :blk false;
                        }
                        for (ea of a) {
                            let found = false;
                            for (eb of b) {
                                if (std.mem.eql(u8, ea.key, eb.key)) {
                                    if (!ea.value.equals(&eb.value)) {
                                        break :blk false;
                                    }
                                    found = true;
                                    break;
                                }
                            }
                            if (!found) {
                                break :blk false;
                            }
                        }
                        break :blk true;
                    },
                    else => false,
                };
            },
        }
    }

    pub fn mapGet(key: []const u8): (*const CelValue)? {
        switch (_) {
            .map_val => |entries| {
                let i: usize = 0;
                while (i < entries.len) {
                    if (std.mem.eql(u8, entries[i].key, key)) {
                        return &entries[i].value;
                    }
                    i += 1;
                }
                return null;
            },
            else => return null,
        }
    }
};

pub fn celString(alloc: std.mem.Allocator, s: []const u8): CelError!CelValue {
    const dup = unsafe { alloc.dupe(u8, s) } catch return error.OutOfMemory;
    return CelValue{ .string_val = dup };
}

pub fn celInt(v: i64): CelValue {
    return CelValue{ .int_val = v };
}

pub fn celUint(v: u64): CelValue {
    return CelValue{ .uint_val = v };
}

pub fn celDouble(v: f64): CelValue {
    return CelValue{ .double_val = v };
}

pub fn celBool(v: bool): CelValue {
    return CelValue{ .bool_val = v };
}

pub fn celNull(): CelValue {
    return .null_val;
}

pub struct CelEnv {
    bindings: ManagedVec<CelMapEntry>,

    pub static fn init(): CelEnv {
        return CelEnv{
            .bindings = ManagedVec<CelMapEntry>{
                alloc: undefined,
                buf: &.{},
                len: 0,
                items: &.{},
            },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*entry of _.bindings.items) {
            unsafe {
                alloc.free(entry.key);
            }
            entry.value.deinit(alloc);
        }
        _.bindings.alloc = alloc;
        _.bindings.deinit();
    }

    pub fn bind(*_, alloc: std.mem.Allocator, name: []const u8, val: CelValue): CelError!void {
        const cloned = try val.clone(alloc);
        errdefer {
            let tmp = cloned;
            tmp.deinit(alloc);
        }
        try _.bindOwned(alloc, name, cloned);
    }

    pub fn bindOwned(*_, alloc: std.mem.Allocator, name: []const u8, val: CelValue): CelError!void {
        _.bindings.alloc = alloc;
        for (*entry of _.bindings.items) {
            if (std.mem.eql(u8, entry.key, name)) {
                entry.value.deinit(alloc);
                entry.value = val;
                return;
            }
        }
        const kdup = unsafe { alloc.dupe(u8, name) } catch return error.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(kdup);
            }
        }
        _.bindings.push(CelMapEntry{
            .key = kdup,
            .value = val,
        }) catch return error.OutOfMemory;
    }

    pub fn get(name: []const u8): (*const CelValue)? {
        const items = _.bindings.items;
        let i: usize = 0;
        while (i < items.len) {
            if (std.mem.eql(u8, items[i].key, name)) {
                return &items[i].value;
            }
            i += 1;
        }
        return null;
    }
}
