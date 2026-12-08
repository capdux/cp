// Source: crates.io/linkme@0.3.38 (https://github.com/dtolnay/linkme, MIT OR Apache-2.0) | Upstream LOC: 457 -> CP LOC: 389 (85.1%)
// Distributed slice registry (`DistributedSlice(T)`, `StaticDistributedSlice(T, N)`, `SectionRegistry`) for modular plugin registration.

const std = @import("std");

pub const LinkmeError = error{
    CapacityExceeded,
    DuplicateSection,
    SectionNotFound,
    InvalidRange,
    OutOfMemory,
};

/// Linker section naming convention for distributed slices across object formats (ELF / Mach-O / PE-COFF).
pub const ObjectFormat = enum {
    elf,
    macho,
    coff,

    pub static fn host(): ObjectFormat {
        return switch (@import("builtin").os.tag) {
            .macos, .ios => .macho,
            .windows => .coff,
            else => .elf,
        };
    }

    pub fn formatSectionName(allocator: std.mem.Allocator, slice_name: []const u8): ![]u8 {
        return switch (_) {
            .elf => std.fmt.allocPrint(allocator, "linkme_{s}", .{slice_name}),
            .macho => std.fmt.allocPrint(allocator, "__DATA,__linkme_{s}", .{slice_name}),
            .coff => std.fmt.allocPrint(allocator, ".linkme${s}", .{slice_name}),
        };
    }

    pub fn startSymbolName(allocator: std.mem.Allocator, slice_name: []const u8): ![]u8 {
        return std.fmt.allocPrint(allocator, "__start_linkme_{s}", .{slice_name});
    }

    pub fn stopSymbolName(allocator: std.mem.Allocator, slice_name: []const u8): ![]u8 {
        return std.fmt.allocPrint(allocator, "__stop_linkme_{s}", .{slice_name});
    }
};

/// A distributed slice of elements of type `T` collected across modules without central boilerplate.
/// Mirrors `linkme::DistributedSlice<[T]>`.
pub fn DistributedSlice(comptime T: type): type {
    return struct {
        const Self = @This();

        pub name: []const u8,
        pub allocator: std.mem.Allocator,
        pub items_list: std.ArrayListUnmanaged(T),

        pub static fn init(allocator: std.mem.Allocator, name: []const u8): Self {
            return Self{
                .name = name,
                .allocator = allocator,
                .items_list = std.ArrayListUnmanaged(T).empty,
            };
        }

        pub static fn fromStatic(allocator: std.mem.Allocator, name: []const u8, initial: []const T): !Self {
            let s = Self.init(allocator, name);
            errdefer s.deinit();
            try s.registerSlice(initial);
            return s;
        }

        pub fn deinit(*_) {
            _.items_list.deinit(_.allocator);
        }

        pub fn register(*_, element: T): !void {
            try _.items_list.append(_.allocator, element);
        }

        pub fn registerSlice(*_, elements: []const T): !void {
            try _.items_list.appendSlice(_.allocator, elements);
        }

        pub fn asSlice(): []const T {
            return _.items_list.items;
        }

        pub fn len(): usize {
            return _.items_list.items.len;
        }

        pub fn isEmpty(): bool {
            return _.items_list.items.len == 0;
        }

        pub fn get(index: usize): T? {
            if (index >= _.items_list.items.len) return null;
            return _.items_list.items[index];
        }

        pub fn first(): T? {
            return _.get(0);
        }

        pub fn last(): T? {
            if (_.items_list.items.len == 0) return null;
            return _.items_list.items[_.items_list.items.len - 1];
        }

        pub fn iter(): SliceIterator(T) {
            return SliceIterator(T){
                .items = _.items_list.items,
                .pos = 0,
            };
        }

        pub fn clear(*_) {
            _.items_list.clearRetainingCapacity();
        }

        pub fn forEach(ctx: anytype, visitor: *const fn (@TypeOf(ctx), T) void) {
            let i: usize = 0;
            while (i < _.items_list.items.len) {
                visitor(ctx, _.items_list.items[i]);
                i += 1;
            }
        }

        pub fn findFirst(ctx: anytype, pred: *const fn (@TypeOf(ctx), T) bool): T? {
            let i: usize = 0;
            while (i < _.items_list.items.len) {
                if (pred(ctx, _.items_list.items[i])) {
                    return _.items_list.items[i];
                }
                i += 1;
            }
            return null;
        }

        pub fn countMatching(ctx: anytype, pred: *const fn (@TypeOf(ctx), T) bool): usize {
            let count: usize = 0;
            let i: usize = 0;
            while (i < _.items_list.items.len) {
                if (pred(ctx, _.items_list.items[i])) {
                    count += 1;
                }
                i += 1;
            }
            return count;
        }

        pub fn filterAlloc(
            allocator: std.mem.Allocator,
            ctx: anytype,
            pred: *const fn (@TypeOf(ctx), T) bool,
        ): ![]T {
            let out = std.ArrayListUnmanaged(T).empty;
            errdefer out.deinit(allocator);
            let i: usize = 0;
            while (i < _.items_list.items.len) {
                if (pred(ctx, _.items_list.items[i])) {
                    try out.append(allocator, _.items_list.items[i]);
                }
                i += 1;
            }
            return out.toOwnedSlice(allocator);
        }

        pub fn sectionName(allocator: std.mem.Allocator): ![]u8 {
            return ObjectFormat.host().formatSectionName(allocator, _.name);
        }
    };
}

/// Forward iterator over elements of a `DistributedSlice(T)`.
pub fn SliceIterator(comptime T: type): type {
    return struct {
        pub items: []const T,
        pub pos: usize,

        pub fn next(*_): T? {
            if (_.pos >= _.items.len) return null;
            const item = _.items[_.pos];
            _.pos += 1;
            return item;
        }

        pub fn remaining(): usize {
            if (_.pos >= _.items.len) return 0;
            return _.items.len - _.pos;
        }

        pub fn reset(*_) {
            _.pos = 0;
        }
    };
}

/// Zero-allocation fixed-capacity distributed slice for `no_std` / comptime-bounded registries.
pub fn StaticDistributedSlice(comptime T: type, comptime MAX_LEN: usize): type {
    return struct {
        const Self = @This();

        pub name: []const u8,
        pub storage: [MAX_LEN]T,
        pub count: usize,

        pub static fn init(name: []const u8): Self {
            return Self{
                .name = name,
                .storage = undefined,
                .count = 0,
            };
        }

        pub fn register(*_, element: T): !void {
            if (_.count >= MAX_LEN) return LinkmeError.CapacityExceeded;
            _.storage[_.count] = element;
            _.count += 1;
        }

        pub fn asSlice(): []const T {
            return _.storage[0.._.count];
        }

        pub fn len(): usize {
            return _.count;
        }

        pub fn capacity(): usize {
            return MAX_LEN;
        }

        pub fn isEmpty(): bool {
            return _.count == 0;
        }

        pub fn isFull(): bool {
            return _.count == MAX_LEN;
        }

        pub fn get(index: usize): T? {
            if (index >= _.count) return null;
            return _.storage[index];
        }

        pub fn clear(*_) {
            _.count = 0;
        }
    };
}

/// Read-only view over a contiguous `[start_ptr, stop_ptr)` linker section range (mirrors `DistributedSlice::private_new`).
pub fn LinkedSectionView(comptime T: type): type {
    return struct {
        const Self = @This();

        pub name: []const u8,
        pub slice: []const T,

        pub static fn fromSlice(name: []const u8, slice: []const T): Self {
            return Self{
                .name = name,
                .slice = slice,
            };
        }

        pub fn len(): usize {
            return _.slice.len;
        }

        pub fn isEmpty(): bool {
            return _.slice.len == 0;
        }

        pub fn get(index: usize): T? {
            if (index >= _.slice.len) return null;
            return _.slice[index];
        }

        pub fn iter(): SliceIterator(T) {
            return SliceIterator(T){
                .items = _.slice,
                .pos = 0,
            };
        }
    };
}

/// Metadata entry tracking a named distributed section in a `SectionRegistry`.
pub struct SectionMeta {
    pub name: []const u8,
    pub element_size: usize,
    pub element_align: usize,
    pub count: usize,
}

/// Central catalog of registered distributed sections for introspection & diagnostics.
pub struct SectionRegistry {
    pub allocator: std.mem.Allocator,
    pub sections: std.ArrayListUnmanaged(SectionMeta),

    pub static fn init(allocator: std.mem.Allocator): SectionRegistry {
        return SectionRegistry{
            .allocator = allocator,
            .sections = std.ArrayListUnmanaged(SectionMeta).empty,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
    }

    pub fn registerSection(*_, name: []const u8, element_size: usize, element_align: usize, count: usize): !void {
        let i: usize = 0;
        while (i < _.sections.items.len) {
            if (std.mem.eql(u8, _.sections.items[i].name, name)) {
                return LinkmeError.DuplicateSection;
            }
            i += 1;
        }
        try _.sections.append(_.allocator, SectionMeta{
            .name = name,
            .element_size = element_size,
            .element_align = element_align,
            .count = count,
        });
    }

    pub fn updateCount(*_, name: []const u8, count: usize): !void {
        let i: usize = 0;
        while (i < _.sections.items.len) {
            if (std.mem.eql(u8, _.sections.items[i].name, name)) {
                _.sections.items[i].count = count;
                return;
            }
            i += 1;
        }
        return LinkmeError.SectionNotFound;
    }

    pub fn getSection(name: []const u8): SectionMeta? {
        let i: usize = 0;
        while (i < _.sections.items.len) {
            if (std.mem.eql(u8, _.sections.items[i].name, name)) {
                return _.sections.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn totalSections(): usize {
        return _.sections.items.len;
    }

    pub fn totalElements(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.sections.items.len) {
            total += _.sections.items[i].count;
            i += 1;
        }
        return total;
    }
}

/// Compute the byte span of `count` elements of type `T` in a linker section.
pub fn sectionByteSpan(comptime T: type, count: usize): usize {
    return @sizeOf(T) * count;
}

/// Validate that a section byte size is an exact multiple of `@sizeOf(T)`.
pub fn isValidSectionByteSize(comptime T: type, byte_len: usize): bool {
    const elem_size = @sizeOf(T);
    if (elem_size == 0) return byte_len == 0;
    return (byte_len % elem_size) == 0;
}

/// Validate that a section name contains only ASCII alphanumeric or underscore characters.
pub fn isValidSectionName(name: []const u8): bool {
    if (name.len == 0) return false;
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
        if (!ok) return false;
        i += 1;
    }
    return true;
}
