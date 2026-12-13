// High-level wrapper API container, optional/multi-API symbol table, and batch loader mirroring `dlopen2::wrapper`.

const std = @import("std");
import { DlopenError } from "./err.cp";
import { RawLibrary } from "./raw.cp";
import { validateSymbolName } from "./utils.cp";

/// Descriptor for a single dynamically bound symbol in a `WrapperContainer`.
pub struct BoundSymbol {
    pub name: []u8,
    pub ptr: (*anyopaque)?,
    pub optional: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.name);
    }

    pub fn isLoaded(): bool {
        return _.ptr != null;
    }
}

/// Specification for batch-loading a symbol table (`required` vs `optional`).
pub struct SymbolSpec {
    pub name: []const u8,
    pub optional: bool,

    pub static fn required(name: []const u8): SymbolSpec {
        return .{ .name = name, .optional = false };
    }

    pub static fn opt(name: []const u8): SymbolSpec {
        return .{ .name = name, .optional = true };
    }
}

/// High-level RAII container owning both a `RawLibrary` and its resolved symbol table
/// (mirrors `dlopen2::wrapper::Container<T>`, `Optional<A, B>`, and `WrapperMultiApi`).
pub struct WrapperContainer {
    pub lib: RawLibrary,
    pub symbols: std.ArrayListUnmanaged(BoundSymbol),

    pub static fn load(
        allocator: std.mem.Allocator,
        lib_name: []const u8,
        specs: []const SymbolSpec,
    ): !WrapperContainer {
        let lib = try RawLibrary.open(allocator, lib_name);
        errdefer lib.deinit();
        return loadFromRaw(allocator, lib, specs);
    }

    pub static fn loadSelf(
        allocator: std.mem.Allocator,
        specs: []const SymbolSpec,
    ): !WrapperContainer {
        let lib = try RawLibrary.openSelfLib();
        errdefer lib.deinit();
        return loadFromRaw(allocator, lib, specs);
    }

    static fn loadFromRaw(
        allocator: std.mem.Allocator,
        lib: RawLibrary,
        specs: []const SymbolSpec,
    ): !WrapperContainer {
        let syms: std.ArrayListUnmanaged(BoundSymbol) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < syms.items.len) {
                syms.items[k].deinit(allocator);
                k += 1;
            }
            syms.deinit(allocator);
        }

        let i: usize = 0;
        while (i < specs.len) {
            const sp = specs[i];
            try validateSymbolName(sp.name);
            const dup_name = try allocator.dupe(u8, sp.name);
            errdefer allocator.free(dup_name);

            const resolved: (*anyopaque)? = lib.symbolRaw(allocator, sp.name) catch (e) {
                if (sp.optional) {
                    try syms.append(allocator, .{ .name = dup_name, .ptr = null, .optional = true });
                    i += 1;
                    continue;
                }
                return e;
            };
            try syms.append(allocator, .{ .name = dup_name, .ptr = resolved, .optional = sp.optional });
            i += 1;
        }

        return .{ .lib = lib, .symbols = syms };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.symbols.items.len) {
            _.symbols.items[i].deinit(allocator);
            i += 1;
        }
        _.symbols.deinit(allocator);
        _.lib.deinit();
    }

    /// Look up a previously bound symbol pointer by name.
    pub fn getRaw(name: []const u8): (*anyopaque)? {
        let i: usize = 0;
        while (i < _.symbols.items.len) {
            if (std.mem.eql(u8, _.symbols.items[i].name, name)) {
                return _.symbols.items[i].ptr;
            }
            i += 1;
        }
        return null;
    }

    /// Look up a bound symbol and cast it to function/data pointer type `T`.
    pub fn getTyped(comptime T: type, name: []const u8): !T {
        if (@sizeOf(T) != @sizeOf(*anyopaque)) return DlopenError.InvalidSymbolSize;
        const ptr = _.getRaw(name) orelse return DlopenError.SymbolNotBound;
        unsafe {
            return @ptrCast(@alignCast(ptr));
        }
    }

    /// Return true if an optional symbol was successfully resolved at load time.
    pub fn hasSymbol(name: []const u8): bool {
        return _.getRaw(name) != null;
    }

    /// Count how many symbols in this container were resolved (non-null).
    pub fn loadedCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.symbols.items.len) {
            if (_.symbols.items[i].isLoaded()) n += 1;
            i += 1;
        }
        return n;
    }
}

/// Multi-API loader trying a primary `SymbolSpec` set and optional extension sets
/// (mirrors `dlopen2::wrapper::Optional<Core, Ext>`).
pub struct OptionalExtensionResult {
    pub container: WrapperContainer,
    pub extension_fully_loaded: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.container.deinit(allocator);
    }
}

pub fn loadWithOptionalExtension(
    allocator: std.mem.Allocator,
    lib_name: []const u8,
    core_specs: []const SymbolSpec,
    ext_specs: []const SymbolSpec,
): !OptionalExtensionResult {
    let combined: std.ArrayListUnmanaged(SymbolSpec) = .empty;
    defer combined.deinit(allocator);
    let i: usize = 0;
    while (i < core_specs.len) {
        try combined.append(allocator, core_specs[i]);
        i += 1;
    }
    i = 0;
    while (i < ext_specs.len) {
        try combined.append(allocator, SymbolSpec.opt(ext_specs[i].name));
        i += 1;
    }
    let container = try WrapperContainer.load(allocator, lib_name, combined.items);
    let ext_ok = true;
    i = 0;
    while (i < ext_specs.len) {
        if (!container.hasSymbol(ext_specs[i].name)) {
            ext_ok = false;
            break;
        }
        i += 1;
    }
    return .{ .container = container, .extension_fully_loaded = ext_ok };
}
