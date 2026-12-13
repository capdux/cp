// Borrow-checked symbol wrapper layer mirroring `dlopen2::symbor`.

const std = @import("std");
import { DlopenError } from "./err.cp";
import { RawLibrary } from "./raw.cp";

/// Borrowed non-null symbol wrapper (`dlopen2::symbor::Symbol<'lib, T>`).
pub fn Symbol(comptime T: type): type {
    return struct {
        const Self = @This();
        value: T,

        pub static fn fromRaw(raw: *anyopaque): !Self {
            if (@sizeOf(T) != @sizeOf(*anyopaque)) return DlopenError.InvalidSymbolSize;
            return .{ .value = @ptrCast(@alignCast(raw)) };
        }

        pub fn get(): T {
            return _.value;
        }
    };
}

/// Borrowed immutable reference to a static data symbol (`dlopen2::symbor::Ref<'lib, T>`).
pub fn SymRef(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: *const T,

        pub static fn fromRaw(raw: *anyopaque): Self {
            return .{ .ptr = @ptrCast(@alignCast(raw)) };
        }

        pub fn get(): *const T {
            return _.ptr;
        }
    };
}

/// Borrowed mutable reference to a static data symbol (`dlopen2::symbor::RefMut<'lib, T>`).
pub fn SymRefMut(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: *T,

        pub static fn fromRaw(raw: *anyopaque): Self {
            return .{ .ptr = @ptrCast(@alignCast(raw)) };
        }

        pub fn get(): *const T {
            return _.ptr;
        }

        pub fn getMut(*_): *T {
            return _.ptr;
        }
    };
}

/// Borrowed nullable const pointer symbol (`dlopen2::symbor::PtrOrNull<'lib, T>`).
pub fn PtrOrNull(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: (*const T)?,

        pub static fn fromRaw(raw: (*anyopaque)?): Self {
            if (p := raw) return .{ .ptr = @ptrCast(@alignCast(p)) };
            return .{ .ptr = null };
        }

        pub fn isNull(): bool {
            return _.ptr == null;
        }

        pub fn get(): (*const T)? {
            return _.ptr;
        }
    };
}

/// Borrowed nullable mutable pointer symbol (`dlopen2::symbor::PtrOrNullMut<'lib, T>`).
pub fn PtrOrNullMut(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: (*T)?,

        pub static fn fromRaw(raw: (*anyopaque)?): Self {
            if (p := raw) return .{ .ptr = @ptrCast(@alignCast(p)) };
            return .{ .ptr = null };
        }

        pub fn isNull(): bool {
            return _.ptr == null;
        }

        pub fn get(): (*T)? {
            return _.ptr;
        }
    };
}

/// Safe borrowed-symbol library handle (`dlopen2::symbor::Library`).
pub struct SymborLibrary {
    pub raw: RawLibrary,

    pub static fn open(allocator: std.mem.Allocator, name: []const u8): !SymborLibrary {
        return .{ .raw = try RawLibrary.open(allocator, name) };
    }

    pub static fn openWithFlags(allocator: std.mem.Allocator, name: []const u8, flags: c_int?): !SymborLibrary {
        return .{ .raw = try RawLibrary.openWithFlags(allocator, name, flags) };
    }

    pub static fn openSelf(): !SymborLibrary {
        return .{ .raw = try RawLibrary.openSelfLib() };
    }

    pub fn isOpen(): bool {
        return _.raw.isOpen();
    }

    pub fn symbol(comptime T: type, allocator: std.mem.Allocator, name: []const u8): !Symbol(T) {
        const ptr = try _.raw.symbolRaw(allocator, name);
        return Symbol(T).fromRaw(ptr);
    }

    pub fn reference(comptime T: type, allocator: std.mem.Allocator, name: []const u8): !SymRef(T) {
        const ptr = try _.raw.symbolRaw(allocator, name);
        return SymRef(T).fromRaw(ptr);
    }

    pub fn referenceMut(comptime T: type, allocator: std.mem.Allocator, name: []const u8): !SymRefMut(T) {
        const ptr = try _.raw.symbolRaw(allocator, name);
        return SymRefMut(T).fromRaw(ptr);
    }

    pub fn ptrOrNull(comptime T: type, allocator: std.mem.Allocator, name: []const u8): !PtrOrNull(T) {
        const ptr = try _.raw.symbolRawOrNull(allocator, name);
        return PtrOrNull(T).fromRaw(ptr);
    }

    pub fn ptrOrNullMut(comptime T: type, allocator: std.mem.Allocator, name: []const u8): !PtrOrNullMut(T) {
        const ptr = try _.raw.symbolRawOrNull(allocator, name);
        return PtrOrNullMut(T).fromRaw(ptr);
    }

    pub fn deinit(*_) {
        _.raw.deinit();
    }
}
