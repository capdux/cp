// Constants, keys, error types, and environment lookup abstraction for `vergen`.
const std = @import("std");

/// Default placeholder emitted when `idempotent` mode is active and a non-deterministic value is requested.
pub const VERGEN_IDEMPOTENT_OUTPUT: []const u8 = "VERGEN_IDEMPOTENT_OUTPUT";
/// Environment variable name that enables idempotent output globally.
pub const VERGEN_IDEMPOTENT_ENV: []const u8 = "VERGEN_IDEMPOTENT";
/// Environment variable name that forces default fallback instead of failing on error.
pub const VERGEN_DEFAULT_ON_ERROR_ENV: []const u8 = "VERGEN_DEFAULT_ON_ERROR";
/// Reproducible builds standard epoch environment variable.
pub const SOURCE_DATE_EPOCH_ENV: []const u8 = "SOURCE_DATE_EPOCH";
/// Placeholder emitted when a field is unavailable and `fail_on_error` is disabled.
pub const UNAVAILABLE_OUTPUT: []const u8 = "VERGEN_IDEMPOTENT_OUTPUT";

// Build feature environment variable names
pub const BUILD_DATE_NAME: []const u8 = "VERGEN_BUILD_DATE";
pub const BUILD_TIMESTAMP_NAME: []const u8 = "VERGEN_BUILD_TIMESTAMP";
pub const BUILD_TIMESTAMP_UNIX_NAME: []const u8 = "VERGEN_BUILD_TIMESTAMP_UNIX";

// Cargo feature environment variable names
pub const CARGO_DEBUG: []const u8 = "VERGEN_CARGO_DEBUG";
pub const CARGO_FEATURES: []const u8 = "VERGEN_CARGO_FEATURES";
pub const CARGO_OPT_LEVEL: []const u8 = "VERGEN_CARGO_OPT_LEVEL";
pub const CARGO_TARGET_TRIPLE: []const u8 = "VERGEN_CARGO_TARGET_TRIPLE";
pub const CARGO_DEPENDENCIES: []const u8 = "VERGEN_CARGO_DEPENDENCIES";

// Rustc feature environment variable names
pub const RUSTC_CHANNEL_NAME: []const u8 = "VERGEN_RUSTC_CHANNEL";
pub const RUSTC_COMMIT_DATE: []const u8 = "VERGEN_RUSTC_COMMIT_DATE";
pub const RUSTC_COMMIT_HASH: []const u8 = "VERGEN_RUSTC_COMMIT_HASH";
pub const RUSTC_HOST_TRIPLE_NAME: []const u8 = "VERGEN_RUSTC_HOST_TRIPLE";
pub const RUSTC_LLVM_VERSION: []const u8 = "VERGEN_RUSTC_LLVM_VERSION";
pub const RUSTC_SEMVER_NAME: []const u8 = "VERGEN_RUSTC_SEMVER";

// Sysinfo feature environment variable names
pub const SYSINFO_NAME: []const u8 = "VERGEN_SYSINFO_NAME";
pub const SYSINFO_OS_VERSION: []const u8 = "VERGEN_SYSINFO_OS_VERSION";
pub const SYSINFO_USER: []const u8 = "VERGEN_SYSINFO_USER";
pub const SYSINFO_MEMORY: []const u8 = "VERGEN_SYSINFO_TOTAL_MEMORY";
pub const SYSINFO_CPU_VENDOR: []const u8 = "VERGEN_SYSINFO_CPU_VENDOR";
pub const SYSINFO_CPU_CORE_COUNT: []const u8 = "VERGEN_SYSINFO_CPU_CORE_COUNT";
pub const SYSINFO_CPU_NAME: []const u8 = "VERGEN_SYSINFO_CPU_NAME";
pub const SYSINFO_CPU_BRAND: []const u8 = "VERGEN_SYSINFO_CPU_BRAND";
pub const SYSINFO_CPU_FREQUENCY: []const u8 = "VERGEN_SYSINFO_CPU_FREQUENCY";

/// Error set returned by `vergen` builders and `Emitter`.
pub error VergenError {
    InvalidSourceDateEpoch,
    MissingCargoEnv,
    InvalidRegexFilter,
    RustcVersionParseFailed,
    SysinfoUnavailable,
    OutOfMemory,
}

/// Canonical identifier for every built-in `vergen` environment variable.
pub enum VergenKey {
    BuildDate,
    BuildTimestamp,
    BuildTimestampUnix,
    CargoDebug,
    CargoFeatures,
    CargoOptLevel,
    CargoTargetTriple,
    CargoDependencies,
    RustcChannel,
    RustcCommitDate,
    RustcCommitHash,
    RustcHostTriple,
    RustcLlvmVersion,
    RustcSemver,
    SysinfoName,
    SysinfoOsVersion,
    SysinfoUser,
    SysinfoTotalMemory,
    SysinfoCpuVendor,
    SysinfoCpuCoreCount,
    SysinfoCpuName,
    SysinfoCpuBrand,
    SysinfoCpuFrequency,

    /// Return the canonical `VERGEN_*` environment variable name for this key.
    pub fn name(): []const u8 {
        return switch (_) {
            VergenKey.BuildDate => BUILD_DATE_NAME,
            VergenKey.BuildTimestamp => BUILD_TIMESTAMP_NAME,
            VergenKey.BuildTimestampUnix => BUILD_TIMESTAMP_UNIX_NAME,
            VergenKey.CargoDebug => CARGO_DEBUG,
            VergenKey.CargoFeatures => CARGO_FEATURES,
            VergenKey.CargoOptLevel => CARGO_OPT_LEVEL,
            VergenKey.CargoTargetTriple => CARGO_TARGET_TRIPLE,
            VergenKey.CargoDependencies => CARGO_DEPENDENCIES,
            VergenKey.RustcChannel => RUSTC_CHANNEL_NAME,
            VergenKey.RustcCommitDate => RUSTC_COMMIT_DATE,
            VergenKey.RustcCommitHash => RUSTC_COMMIT_HASH,
            VergenKey.RustcHostTriple => RUSTC_HOST_TRIPLE_NAME,
            VergenKey.RustcLlvmVersion => RUSTC_LLVM_VERSION,
            VergenKey.RustcSemver => RUSTC_SEMVER_NAME,
            VergenKey.SysinfoName => SYSINFO_NAME,
            VergenKey.SysinfoOsVersion => SYSINFO_OS_VERSION,
            VergenKey.SysinfoUser => SYSINFO_USER,
            VergenKey.SysinfoTotalMemory => SYSINFO_MEMORY,
            VergenKey.SysinfoCpuVendor => SYSINFO_CPU_VENDOR,
            VergenKey.SysinfoCpuCoreCount => SYSINFO_CPU_CORE_COUNT,
            VergenKey.SysinfoCpuName => SYSINFO_CPU_NAME,
            VergenKey.SysinfoCpuBrand => SYSINFO_CPU_BRAND,
            VergenKey.SysinfoCpuFrequency => SYSINFO_CPU_FREQUENCY,
        };
    }
}

/// Key-value environment pair.
pub struct EnvPair {
    pub key: []const u8,
    pub value: []const u8,
}

/// Environment provider supporting isolated override maps for deterministic builds and testing,
/// with optional fallback to process environment variables.
pub struct EnvStore {
    overrides: std.StringHashMap([]const u8),
    use_process_env: bool = false,

    pub static fn init(alloc: std.mem.Allocator): EnvStore {
        return EnvStore{
            .overrides = std.StringHashMap([]const u8).init(alloc),
            .use_process_env = false,
        };
    }

    pub static fn initWithProcessEnv(alloc: std.mem.Allocator): EnvStore {
        return EnvStore{
            .overrides = std.StringHashMap([]const u8).init(alloc),
            .use_process_env = true,
        };
    }

    pub fn deinit(*_) {
        _.overrides.deinit();
    }

    /// Set an override variable in this store.
    pub fn set(*_, key: []const u8, val: []const u8): !void {
        _.overrides.put(key, val)?;
    }

    /// Remove an override variable from this store.
    pub fn remove(*_, key: []const u8): bool {
        return _.overrides.remove(key);
    }

    /// Look up `key` in overrides first, then process environment if enabled.
    pub fn get(key: []const u8): ([]const u8)? {
        if (v := _.overrides.get(key)) {
            return v;
        }
        if (_.use_process_env) {
            return getProcessEnv(key);
        }
        return null;
    }

    /// Collect all key-value pairs whose key starts with `prefix`.
    pub fn collectWithPrefix(alloc: std.mem.Allocator, prefix: []const u8): !std.ArrayList(EnvPair) {
        let out: std.ArrayList(EnvPair) = .empty;
        errdefer out.deinit(alloc);
        let it = _.overrides.iterator();
        while (entry := it.next()) {
            const k = entry.key_ptr.*;
            if (std.mem.startsWith(u8, k, prefix)) {
                out.append(alloc, EnvPair{ .key = k, .value = entry.value_ptr.* })?;
            }
        }
        return out;
    }
}

/// Read a POSIX process environment variable via libc `getenv` (zero-copy).
pub fn getProcessEnv(key: []const u8): ([]const u8)? {
    if (key.len == 0 || key.len >= 256) return null;
    let zbuf: [256]u8 = undefined;
    @memcpy(zbuf[0..key.len], key);
    zbuf[key.len] = 0;
    let raw: [*:0]const u8? = null;
    unsafe {
        raw = std.c.getenv(@as([*:0]const u8, @ptrCast(&zbuf)));
    }
    if (p := raw) {
        return std.mem.span(p);
    }
    return null;
}
