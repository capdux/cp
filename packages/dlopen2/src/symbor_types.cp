// dlopen2::symbor — Complete SymBor pointer/reference/option/API/container types
const std = @import("std");
import { ManagedVec } from "cap:col";

import { DlopenError } from "./err.cp";
import { RawLibrary } from "./raw.cp";

/// Classification of a raw symbol conversion (`dlopen2::symbor::FromRawResult`).
pub const RawResultKind = enum {
    non_null_symbol,
    nullable_pointer,
    optional_missing,
};

/// Trait-like conversion helper for `dlopen2::symbor::FromRawResult`.
pub fn fromRawResult(comptime T: type, raw_opt: (*anyopaque)?, allow_null: bool): !T {
    if (@sizeOf(T) != @sizeOf(*anyopaque)) return DlopenError.InvalidSymbolSize;
    if (ptr := raw_opt) {
        unsafe {
            return @ptrCast(@alignCast(ptr));
        }
    }
    if (!allow_null) return DlopenError.NullSymbol;
    return DlopenError.NullSymbol;
}

/// Borrowed immutable symbol reference (`dlopen2::symbor::Ref<'lib, T>`).
pub fn SymBorRef(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: *const T,

        pub fn fromRaw(raw: *anyopaque): Self {
            unsafe {
                return .{ .ptr = @ptrCast(@alignCast(raw)) };
            }
        }

        pub fn fromPtr(p: *const T): Self {
            return .{ .ptr = p };
        }

        pub fn get(): *const T {
            return _.ptr;
        }

        pub fn read(): T {
            return _.ptr.*;
        }

        pub fn asRaw(): *const anyopaque {
            return unsafe { @ptrCast(_.ptr) };
        }

        pub fn addr(): usize {
            return unsafe { @intFromPtr(_.ptr) };
        }
    };
}

/// Borrowed mutable symbol reference (`dlopen2::symbor::RefMut<'lib, T>`).
pub fn SymBorRefMut(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: *T,

        pub fn fromRaw(raw: *anyopaque): Self {
            unsafe {
                return .{ .ptr = @ptrCast(@alignCast(raw)) };
            }
        }

        pub fn fromPtr(p: *T): Self {
            return .{ .ptr = p };
        }

        pub fn get(): *const T {
            return _.ptr;
        }

        pub fn getMut(*_): *T {
            return _.ptr;
        }

        pub fn read(): T {
            return _.ptr.*;
        }

        pub fn write(*_, value: T) {
            _.ptr.* = value;
        }

        pub fn asRef(): SymBorRef(T) {
            return SymBorRef(T).fromPtr(_.ptr);
        }

        pub fn addr(): usize {
            return unsafe { @intFromPtr(_.ptr) };
        }
    };
}

/// Borrowed nullable const pointer (`dlopen2::symbor::PtrOrNull<'lib, T>`).
pub fn SymBorPtrOrNull(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: (*const T)?,

        pub fn fromRaw(raw_opt: (*anyopaque)?): Self {
            if (raw := raw_opt) {
                unsafe {
                    return .{ .ptr = @ptrCast(@alignCast(raw)) };
                }
            }
            return .{ .ptr = null };
        }

        pub fn fromPtr(p: (*const T)?): Self {
            return .{ .ptr = p };
        }

        pub fn isNull(): bool {
            return _.ptr == null;
        }

        pub fn get(): (*const T)? {
            return _.ptr;
        }

        pub fn unwrapOr(fallback: T): T {
            if (p := _.ptr) return p.*;
            return fallback;
        }

        pub fn asRef(): (SymBorRef(T))? {
            if (p := _.ptr) return SymBorRef(T).fromPtr(p);
            return null;
        }
    };
}

/// Borrowed nullable mutable pointer (`dlopen2::symbor::PtrOrNullMut<'lib, T>`).
pub fn SymBorPtrOrNullMut(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: (*T)?,

        pub fn fromRaw(raw_opt: (*anyopaque)?): Self {
            if (raw := raw_opt) {
                unsafe {
                    return .{ .ptr = @ptrCast(@alignCast(raw)) };
                }
            }
            return .{ .ptr = null };
        }

        pub fn fromPtr(p: (*T)?): Self {
            return .{ .ptr = p };
        }

        pub fn isNull(): bool {
            return _.ptr == null;
        }

        pub fn get(): (*const T)? {
            return _.ptr;
        }

        pub fn getMut(*_): (*T)? {
            return _.ptr;
        }

        pub fn writeIfNonNull(*_, value: T): bool {
            if (p := _.ptr) {
                p.* = value;
                return true;
            }
            return false;
        }

        pub fn asRefMut(*_): (SymBorRefMut(T))? {
            if (p := _.ptr) return SymBorRefMut(T).fromPtr(p);
            return null;
        }
    };
}

/// Optional borrowed symbol (`dlopen2::symbor::Option<Symbol<T>>`).
pub fn OptionalSymbol(comptime T: type): type {
    return struct {
        const Self = @This();
        value: T?,

        pub fn some(val: T): Self {
            return .{ .value = val };
        }

        pub fn none(): Self {
            return .{ .value = null };
        }

        pub fn isPresent(): bool {
            return _.value != null;
        }

        pub fn get(): T? {
            return _.value;
        }

        pub fn expectPresent(): !T {
            return _.value orelse DlopenError.SymbolGettingError;
        }
    };
}

/// Metadata entry for a declarative `SymBorApi` field (`#[derive(SymBorApi)]`).
pub struct SymBorFieldSpec {
    pub field_name: []const u8,
    pub symbol_name: []const u8,
    pub optional: bool = false,
    pub nullable: bool = false,
    pub is_mutable: bool = false,
}

/// Bound symbol entry inside a loaded `SymBorApiTable`.
pub struct BoundSymbol {
    pub field_name: []u8,
    pub symbol_name: []u8,
    pub address: (*anyopaque)?,
    pub optional: bool,
    pub resolved: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.field_name); }
        unsafe { allocator.free(_.symbol_name); }
    }

    pub fn isNonNull(): bool {
        return _.resolved and _.address != null;
    }

    pub fn asTyped(comptime T: type): !T {
        if (@sizeOf(T) != @sizeOf(*anyopaque)) return DlopenError.InvalidSymbolSize;
        const addr = _.address orelse return DlopenError.NullSymbol;
        unsafe {
            return @ptrCast(@alignCast(addr));
        }
    }
}

/// Runtime loader & table backing `dlopen2::symbor::SymBorApi` and `Container`.
pub struct SymBorApiTable {
    pub entries: std.ArrayList(BoundSymbol),
    pub lib_path: []u8,

    pub static fn load(allocator: std.mem.Allocator, lib: *const RawLibrary, lib_path: []const u8, specs: []const SymBorFieldSpec): !SymBorApiTable {
        let entries = ManagedVec<BoundSymbol>.init(allocator);
        errdefer {
            let i: usize = 0;
            while (i < entries.items.len) : (i += 1) entries.items[i].deinit(allocator);
            entries.deinit();
        }

        for (spec of specs) {
            let found_ok = true;
            const raw_opt: (*anyopaque)? = blk: {
                const res = lib.symbolRawOrNull(allocator, spec.symbol_name) catch (e) {
                    if (!spec.optional) return e;
                    found_ok = false;
                    break :blk null;
                };
                break :blk res;
            };
            if (!found_ok) {
                try entries.push(.{
                    .field_name = try unsafe { allocator.dupe(u8, spec.field_name) },
                    .symbol_name = try unsafe { allocator.dupe(u8, spec.symbol_name) },
                    .address = null,
                    .optional = true,
                    .resolved = false,
                });
            } else if (raw_opt == null and !spec.nullable) {
                if (!spec.optional) return DlopenError.NullSymbol;
                try entries.push(.{
                    .field_name = try unsafe { allocator.dupe(u8, spec.field_name) },
                    .symbol_name = try unsafe { allocator.dupe(u8, spec.symbol_name) },
                    .address = null,
                    .optional = spec.optional,
                    .resolved = false,
                });
            } else {
                try entries.push(.{
                    .field_name = try unsafe { allocator.dupe(u8, spec.field_name) },
                    .symbol_name = try unsafe { allocator.dupe(u8, spec.symbol_name) },
                    .address = raw_opt,
                    .optional = spec.optional,
                    .resolved = true,
                });
            }
        }

        return .{
            .entries = entries,
            .lib_path = try unsafe { allocator.dupe(u8, lib_path) },
        };
    }

    pub fn findByField(*_, field_name: []const u8): (*const BoundSymbol)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].field_name, field_name)) return &_.entries.items[i];
        }
        return null;
    }

    pub fn findBySymbol(*_, symbol_name: []const u8): (*const BoundSymbol)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].symbol_name, symbol_name)) return &_.entries.items[i];
        }
        return null;
    }

    pub fn resolvedCount(): usize {
        let count: usize = 0;
        for (entry of _.entries.items) {
            if (entry.resolved) count += 1;
        }
        return count;
    }

    pub fn missingOptionalCount(): usize {
        let count: usize = 0;
        for (entry of _.entries.items) {
            if (entry.optional and !entry.resolved) count += 1;
        }
        return count;
    }

    pub fn totalCount(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
        unsafe { allocator.free(_.lib_path); }
    }
}

/// Self-owning container binding a `RawLibrary` together with its `SymBorApiTable`
/// (`dlopen2::symbor::Container<T>`).
pub struct SymBorOwnedContainer {
    pub library: RawLibrary,
    pub api: SymBorApiTable,

    pub static fn load(allocator: std.mem.Allocator, lib_path: []const u8, specs: []const SymBorFieldSpec): !SymBorOwnedContainer {
        let lib = try RawLibrary.open(allocator, lib_path);
        errdefer lib.deinit();
        const api = try SymBorApiTable.load(allocator, &lib, lib_path, specs);
        return .{
            .library = lib,
            .api = api,
        };
    }

    pub static fn loadSelf(allocator: std.mem.Allocator, specs: []const SymBorFieldSpec): !SymBorOwnedContainer {
        let lib = try RawLibrary.openSelf();
        errdefer lib.deinit();
        const api = try SymBorApiTable.load(allocator, &lib, "<self>", specs);
        return .{
            .library = lib,
            .api = api,
        };
    }

    pub fn hasSymbol(*_, field_name: []const u8): bool {
        if (entry := _.api.findByField(field_name)) {
            return entry.resolved;
        }
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.api.deinit(allocator);
        _.library.deinit();
    }
}
