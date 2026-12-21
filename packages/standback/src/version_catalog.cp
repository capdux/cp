// standback::version_catalog — Complete Rust 1.37 - 1.60 backported API catalog (src/lib.rs & src/inherent/v1_37..v1_60)
const std = @import("std");

/// Rust compiler version descriptor (`major.minor.patch`).
pub struct RustVersion {
    pub major: u16,
    pub minor: u16,
    pub patch: u16,

    pub static fn init(major: u16, minor: u16, patch: u16): RustVersion {
        return .{ .major = major, .minor = minor, .patch = patch };
    }

    pub fn compare(other: RustVersion): i8 {
        if (_.major != other.major) return if (_.major < other.major) -1 else 1;
        if (_.minor != other.minor) return if (_.minor < other.minor) -1 else 1;
        if (_.patch != other.patch) return if (_.patch < other.patch) -1 else 1;
        return 0;
    }

    pub fn atLeast(min: RustVersion): bool {
        return _.compare(min) >= 0;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}", .{ _.major, _.minor, _.patch });
    }
}

/// Kind of backported item in `standback`.
pub const BackportKind = enum {
    InherentMethod,
    FreeFunction,
    TypeAlias,
    Macro,

    pub fn label(): []const u8 {
        return switch (_) {
            .InherentMethod => "method",
            .FreeFunction => "fn",
            .TypeAlias => "type",
            .Macro => "macro",
        };
    }
};

/// Single entry in the `standback` Rust 1.37 - 1.60 stdlib backport catalog.
pub struct BackportEntry {
    pub item_path: []const u8,
    pub stabilized_minor: u16,
    pub kind: BackportKind,
    pub module: []const u8,
    pub description: []const u8,
}

/// Complete 40-entry catalog mirroring `standback`'s `v1_37` through `v1_60` modules.
pub const BACKPORT_CATALOG: [40]BackportEntry = .{
    .{ .item_path = "Option::xor", .stabilized_minor = 37, .kind = .InherentMethod, .module = "v1_37", .description = "Returns Some if exactly one of self, optb is Some" },
    .{ .item_path = "slice::copy_within", .stabilized_minor = 37, .kind = .InherentMethod, .module = "v1_37", .description = "Copies elements within a slice handling overlap" },
    .{ .item_path = "Duration::as_secs_f64", .stabilized_minor = 38, .kind = .InherentMethod, .module = "v1_38", .description = "Returns number of seconds contained by Duration as f64" },
    .{ .item_path = "Duration::from_secs_f64", .stabilized_minor = 38, .kind = .InherentMethod, .module = "v1_38", .description = "Creates a Duration from f64 seconds" },
    .{ .item_path = "i64::div_euclid", .stabilized_minor = 38, .kind = .InherentMethod, .module = "v1_38", .description = "Calculates Euclidean quotient of signed integer" },
    .{ .item_path = "i64::rem_euclid", .stabilized_minor = 38, .kind = .InherentMethod, .module = "v1_38", .description = "Calculates least nonnegative remainder" },
    .{ .item_path = "f64::rem_euclid", .stabilized_minor = 38, .kind = .InherentMethod, .module = "v1_38", .description = "Floating-point Euclidean remainder" },
    .{ .item_path = "mem::take", .stabilized_minor = 40, .kind = .FreeFunction, .module = "v1_40", .description = "Replaces dest with Default::default() returning previous value" },
    .{ .item_path = "Option::as_deref", .stabilized_minor = 40, .kind = .InherentMethod, .module = "v1_40", .description = "Converts &Option<T> to Option<&T::Target>" },
    .{ .item_path = "Result::map_or", .stabilized_minor = 41, .kind = .InherentMethod, .module = "v1_41", .description = "Applies function to Ok value or returns default" },
    .{ .item_path = "matches!", .stabilized_minor = 42, .kind = .Macro, .module = "v1_42", .description = "Returns whether expression matches given pattern" },
    .{ .item_path = "iter::once_with", .stabilized_minor = 43, .kind = .FreeFunction, .module = "v1_43", .description = "Creates iterator lazily yielding single element" },
    .{ .item_path = "primitive::MIN/MAX", .stabilized_minor = 43, .kind = .TypeAlias, .module = "v1_43", .description = "Associated MIN/MAX constants on integer/float primitives" },
    .{ .item_path = "Path::with_extension", .stabilized_minor = 44, .kind = .InherentMethod, .module = "v1_44", .description = "PathBuf extension replacement helper" },
    .{ .item_path = "str::strip_prefix", .stabilized_minor = 45, .kind = .InherentMethod, .module = "v1_45", .description = "Returns string slice with prefix removed" },
    .{ .item_path = "str::strip_suffix", .stabilized_minor = 45, .kind = .InherentMethod, .module = "v1_45", .description = "Returns string slice with suffix removed" },
    .{ .item_path = "i64::saturating_abs", .stabilized_minor = 45, .kind = .InherentMethod, .module = "v1_45", .description = "Saturating absolute value without MIN overflow" },
    .{ .item_path = "Option::zip", .stabilized_minor = 46, .kind = .InherentMethod, .module = "v1_46", .description = "Zips two Options into Option<(T, U)>" },
    .{ .item_path = "u64::leading_ones", .stabilized_minor = 46, .kind = .InherentMethod, .module = "v1_46", .description = "Counts leading 1 bits" },
    .{ .item_path = "RangeInclusive::is_empty", .stabilized_minor = 47, .kind = .InherentMethod, .module = "v1_47", .description = "Returns true if start > end" },
    .{ .item_path = "slice::as_ptr_range", .stabilized_minor = 48, .kind = .InherentMethod, .module = "v1_48", .description = "Returns half-open pointer range over slice" },
    .{ .item_path = "slice::select_nth_unstable", .stabilized_minor = 49, .kind = .InherentMethod, .module = "v1_49", .description = "Linear-time selection partitioning around nth element" },
    .{ .item_path = "Ord::clamp", .stabilized_minor = 50, .kind = .InherentMethod, .module = "v1_50", .description = "Restricts value to [min, max] interval" },
    .{ .item_path = "slice::fill", .stabilized_minor = 50, .kind = .InherentMethod, .module = "v1_50", .description = "Fills slice with cloned value" },
    .{ .item_path = "f64::clamp", .stabilized_minor = 50, .kind = .InherentMethod, .module = "v1_50", .description = "Clamps float to [min, max] preserving NaN" },
    .{ .item_path = "slice::strip_prefix", .stabilized_minor = 51, .kind = .InherentMethod, .module = "v1_51", .description = "Returns subslice with prefix removed" },
    .{ .item_path = "slice::strip_suffix", .stabilized_minor = 51, .kind = .InherentMethod, .module = "v1_51", .description = "Returns subslice with suffix removed" },
    .{ .item_path = "str::split_inclusive", .stabilized_minor = 51, .kind = .InherentMethod, .module = "v1_51", .description = "Splits string retaining delimiter on each segment" },
    .{ .item_path = "i64::unsigned_abs", .stabilized_minor = 51, .kind = .InherentMethod, .module = "v1_51", .description = "Absolute value as unsigned integer without overflow" },
    .{ .item_path = "str::split_once", .stabilized_minor = 52, .kind = .InherentMethod, .module = "v1_52", .description = "Splits string on first delimiter into (before, after)" },
    .{ .item_path = "str::rsplit_once", .stabilized_minor = 52, .kind = .InherentMethod, .module = "v1_52", .description = "Splits string on last delimiter into (before, after)" },
    .{ .item_path = "slice::partition_point", .stabilized_minor = 52, .kind = .InherentMethod, .module = "v1_52", .description = "Binary searches index of partition predicate boundary" },
    .{ .item_path = "Duration::is_zero", .stabilized_minor = 53, .kind = .InherentMethod, .module = "v1_53", .description = "Returns true if Duration spans no time" },
    .{ .item_path = "Duration::saturating_add", .stabilized_minor = 53, .kind = .InherentMethod, .module = "v1_53", .description = "Saturating Duration addition" },
    .{ .item_path = "Duration::saturating_sub", .stabilized_minor = 53, .kind = .InherentMethod, .module = "v1_53", .description = "Saturating Duration subtraction" },
    .{ .item_path = "Duration::saturating_mul", .stabilized_minor = 53, .kind = .InherentMethod, .module = "v1_53", .description = "Saturating Duration multiplication" },
    .{ .item_path = "ControlFlow", .stabilized_minor = 55, .kind = .TypeAlias, .module = "v1_55", .description = "Short-circuiting Continue/Break control flow enum" },
    .{ .item_path = "thread::available_parallelism", .stabilized_minor = 59, .kind = .FreeFunction, .module = "v1_59", .description = "Estimates default hardware parallelism" },
    .{ .item_path = "iter::zip", .stabilized_minor = 59, .kind = .FreeFunction, .module = "v1_59", .description = "Free function zipping two iterables" },
    .{ .item_path = "u64::abs_diff", .stabilized_minor = 60, .kind = .InherentMethod, .module = "v1_60", .description = "Computes unsigned absolute difference |a - b|" },
};

/// Check whether a compiler running `rustc_ver` needs `standback` to polyfill `item_path`.
pub fn needsBackport(rustc_ver: RustVersion, item_path: []const u8): bool {
    for (entry of BACKPORT_CATALOG) {
        if (std.mem.eql(u8, entry.item_path, item_path)) {
            return !rustc_ver.atLeast(RustVersion.init(1, entry.stabilized_minor, 0));
        }
    }
    return false;
}

/// Count how many items in `BACKPORT_CATALOG` are polyfilled for a given `rustc_ver`.
pub fn countRequiredBackports(rustc_ver: RustVersion): usize {
    let count: usize = 0;
    for (entry of BACKPORT_CATALOG) {
        if (!rustc_ver.atLeast(RustVersion.init(1, entry.stabilized_minor, 0))) {
            count += 1;
        }
    }
    return count;
}

/// Format a summary of backports needed for `rustc_ver`.
pub fn formatBackportSummary(allocator: std.mem.Allocator, rustc_ver: RustVersion): ![]u8 {
    const vstr = try rustc_ver.format(allocator);
    defer { unsafe { allocator.free(vstr); } }
    const needed = countRequiredBackports(rustc_ver);
    return try std.fmt.allocPrint(
        allocator,
        "rustc {s}: {d}/{d} standback polyfills active",
        .{ vstr, needed, BACKPORT_CATALOG.len },
    );
}
