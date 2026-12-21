// dlopen2::wrapper — WrapperMultiApi, OptionalWrapper, fallback chains & dispatch table
const std = @import("std");
import { DlopenError } from "./err.cp";
import { RawLibrary } from "./raw.cp";
import { platformFileName } from "./utils.cp";

/// Represents an optional API group loaded into a `WrapperMultiApi`
/// (`dlopen2::wrapper::Optional<T>`).
pub fn OptionalWrapper(comptime T: type): type {
    return struct {
        const Self = @This();
        inner: T?,

        pub fn loaded(val: T): Self {
            return .{ .inner = val };
        }

        pub fn absent(): Self {
            return .{ .inner = null };
        }

        pub fn isLoaded(): bool {
            return _.inner != null;
        }

        pub fn get(): T? {
            return _.inner;
        }

        pub fn unwrapOrError(): !T {
            return _.inner orelse DlopenError.SymbolGettingError;
        }
    };
}

/// Semantic version range for matching optional API tiers in `WrapperMultiApi`.
pub struct ApiVersion {
    pub major: u32,
    pub minor: u32,
    pub patch: u32,

    pub static fn init(major: u32, minor: u32, patch: u32): ApiVersion {
        return .{ .major = major, .minor = minor, .patch = patch };
    }

    pub fn compare(other: ApiVersion): i8 {
        if (_.major != other.major) return if (_.major < other.major) -1 else 1;
        if (_.minor != other.minor) return if (_.minor < other.minor) -1 else 1;
        if (_.patch != other.patch) return if (_.patch < other.patch) -1 else 1;
        return 0;
    }

    pub fn atLeast(min: ApiVersion): bool {
        return _.compare(min) >= 0;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}", .{ _.major, _.minor, _.patch });
    }
}

/// Descriptor for a single symbol slot in a `WrapperApi` or `WrapperMultiApi` group.
pub struct WrapperSymbolSpec {
    pub alias: []const u8,
    pub symbol_name: []const u8,
    pub group_name: []const u8 = "default",
    pub required: bool = true,
    pub min_version: ApiVersion = .{ .major = 1, .minor = 0, .patch = 0 },
}

/// Resolved entry inside a `DynamicDispatchTable`.
pub struct DispatchEntry {
    pub alias: []u8,
    pub symbol_name: []u8,
    pub group_name: []u8,
    pub ptr: (*anyopaque)?,
    pub required: bool,
    pub loaded: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.alias); }
        unsafe { allocator.free(_.symbol_name); }
        unsafe { allocator.free(_.group_name); }
    }

    pub fn isCallable(): bool {
        return _.loaded and _.ptr != null;
    }

    pub fn asFn(comptime FnPtr: type): !FnPtr {
        if (@sizeOf(FnPtr) != @sizeOf(*anyopaque)) return DlopenError.InvalidSymbolSize;
        const p = _.ptr orelse return DlopenError.NullSymbol;
        unsafe {
            return @ptrCast(@alignCast(p));
        }
    }
}

/// Group status summary for `WrapperMultiApi`.
pub struct ApiGroupStatus {
    pub group_name: []u8,
    pub total_symbols: usize,
    pub loaded_symbols: usize,
    pub required_missing: usize,

    pub fn isComplete(): bool {
        return _.required_missing == 0 and _.loaded_symbols == _.total_symbols;
    }

    pub fn isUsable(): bool {
        return _.required_missing == 0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.group_name); }
    }
}

/// Multi-API dynamic dispatch table supporting required + optional API groups
/// (`dlopen2::wrapper::WrapperMultiApi`).
pub struct DynamicDispatchTable {
    pub entries: std.ArrayList(DispatchEntry),
    pub library_name: []u8,

    pub static fn init(allocator: std.mem.Allocator, library_name: []const u8): !DynamicDispatchTable {
        return .{
            .entries = .empty,
            .library_name = try unsafe { allocator.dupe(u8, library_name) },
        };
    }

    pub fn loadGroup(*_, allocator: std.mem.Allocator, lib: *const RawLibrary, specs: []const WrapperSymbolSpec, group_optional: bool): !bool {
        let group_start = _.entries.items.len;
        let all_required_ok = true;

        for (spec of specs) {
            let resolved_ptr: (*anyopaque)? = null;
            let loaded_ok = false;

            const ptr_opt: (*anyopaque)? = lib.symbolRawOrNull(allocator, spec.symbol_name) catch null;
            if (ptr_opt != null) {
                resolved_ptr = ptr_opt;
                loaded_ok = true;
            }

            if (!loaded_ok and spec.required) {
                all_required_ok = false;
                if (!group_optional) {
                    // Roll back entries added in this group on hard failure
                    while (_.entries.items.len > group_start) {
                        let popped = _.entries.pop().?;
                        popped.deinit(allocator);
                    }
                    return DlopenError.SymbolGettingError;
                }
            }

            try _.entries.append(allocator, .{
                .alias = try unsafe { allocator.dupe(u8, spec.alias) },
                .symbol_name = try unsafe { allocator.dupe(u8, spec.symbol_name) },
                .group_name = try unsafe { allocator.dupe(u8, spec.group_name) },
                .ptr = resolved_ptr,
                .required = spec.required,
                .loaded = loaded_ok,
            });
        }

        return all_required_ok;
    }

    pub fn lookup(*_, alias: []const u8): (*const DispatchEntry)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].alias, alias)) return &_.entries.items[i];
        }
        return null;
    }

    pub fn lookupInGroup(*_, group_name: []const u8, alias: []const u8): (*const DispatchEntry)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].group_name, group_name) and std.mem.eql(u8, _.entries.items[i].alias, alias)) {
                return &_.entries.items[i];
            }
        }
        return null;
    }

    pub fn groupStatus(allocator: std.mem.Allocator, group_name: []const u8): !ApiGroupStatus {
        let total: usize = 0;
        let loaded: usize = 0;
        let req_missing: usize = 0;
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.group_name, group_name)) {
                total += 1;
                if (entry.loaded) {
                    loaded += 1;
                } else if (entry.required) {
                    req_missing += 1;
                }
            }
        }
        return .{
            .group_name = try unsafe { allocator.dupe(u8, group_name) },
            .total_symbols = total,
            .loaded_symbols = loaded,
            .required_missing = req_missing,
        };
    }

    pub fn loadedCount(): usize {
        let n: usize = 0;
        for (entry of _.entries.items) {
            if (entry.loaded) n += 1;
        }
        return n;
    }

    pub fn totalCount(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
        unsafe { allocator.free(_.library_name); }
    }
}

/// Ordered fallback search chain for opening a shared library across multiple candidate names
/// (e.g. `["libfoo.so.2", "libfoo.so.1", "libfoo.so"]`).
pub struct LibraryFallbackChain {
    pub candidates: std.ArrayList([]u8),

    pub static fn init(): LibraryFallbackChain {
        return .{ .candidates = .empty };
    }

    pub fn addCandidate(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        try _.candidates.append(allocator, try unsafe { allocator.dupe(u8, name) });
    }

    pub fn addPlatformBaseName(*_, allocator: std.mem.Allocator, base_name: []const u8): !void {
        const formatted = try platformFileName(allocator, base_name);
        try _.candidates.append(allocator, formatted);
    }

    pub fn openFirst(allocator: std.mem.Allocator): !RawLibrary {
        if (_.candidates.items.len == 0) return DlopenError.OpeningLibraryError;
        for (cand of _.candidates.items) {
            const lib_opt: RawLibrary? = RawLibrary.open(allocator, cand) catch null;
            if (lib := lib_opt) {
                return lib;
            }
        }
        return DlopenError.OpeningLibraryError;
    }

    pub fn candidateCount(): usize {
        return _.candidates.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (c of _.candidates.items) unsafe { allocator.free(c); }
        _.candidates.deinit(allocator);
    }
}

/// Self-contained Multi-API container owning both the `RawLibrary` and `DynamicDispatchTable`.
pub struct MultiApiContainer {
    pub library: RawLibrary,
    pub dispatch: DynamicDispatchTable,

    pub static fn openSelf(allocator: std.mem.Allocator): !MultiApiContainer {
        let lib = try RawLibrary.openSelf();
        errdefer lib.deinit();
        const dispatch = try DynamicDispatchTable.init(allocator, "<self>");
        return .{
            .library = lib,
            .dispatch = dispatch,
        };
    }

    pub static fn open(allocator: std.mem.Allocator, path: []const u8): !MultiApiContainer {
        let lib = try RawLibrary.open(allocator, path);
        errdefer lib.deinit();
        const dispatch = try DynamicDispatchTable.init(allocator, path);
        return .{
            .library = lib,
            .dispatch = dispatch,
        };
    }

    pub fn loadRequiredGroup(*_, allocator: std.mem.Allocator, specs: []const WrapperSymbolSpec): !void {
        * = try _.dispatch.loadGroup(allocator, &_.library, specs, false);
    }

    pub fn loadOptionalGroup(*_, allocator: std.mem.Allocator, specs: []const WrapperSymbolSpec): !bool {
        return try _.dispatch.loadGroup(allocator, &_.library, specs, true);
    }

    pub fn hasAlias(*_, alias: []const u8): bool {
        if (e := _.dispatch.lookup(alias)) return e.isCallable();
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.dispatch.deinit(allocator);
        _.library.deinit();
    }
}
