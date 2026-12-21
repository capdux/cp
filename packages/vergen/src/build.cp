// `VERGEN_BUILD_*` instruction generator (1:1 port of `src/feature/build.rs`).
const std = @import("std");
import {
    BUILD_DATE_NAME,
    BUILD_TIMESTAMP_NAME,
    BUILD_TIMESTAMP_UNIX_NAME,
    SOURCE_DATE_EPOCH_ENV,
    VergenKey,
    VergenError,
    EnvStore,
} from "./constants.cp";
import {
    DefaultConfig,
    CargoRustcEnvMap,
    CargoWarning,
    CargoRerunIfChanged,
    addMapEntry,
    addDefaultMapEntry,
} from "./emitter.cp";

/// Gregorian calendar breakdown computed from Unix timestamp seconds.
pub struct CivilDateTime {
    pub year: i64,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
}

/// Convert Unix epoch seconds (UTC) into a Gregorian `CivilDateTime` using
/// Howard Hinnant's civil-from-days algorithm (works across all proleptic Gregorian dates).
pub fn unixSecondsToCivil(epoch_secs: i64): CivilDateTime {
    const secs_per_day: i64 = 86400;
    const days = @divFloor(epoch_secs, secs_per_day);
    const rem = @mod(epoch_secs, secs_per_day);

    const hour: u8 = @as(u8, @intCast(@divTrunc(rem, 3600)));
    const minute: u8 = @as(u8, @intCast(@divTrunc(@mod(rem, 3600), 60)));
    const second: u8 = @as(u8, @intCast(@mod(rem, 60)));

    // Shift epoch from 1970-01-01 to 0000-03-01
    const z: i64 = days + 719468;
    const era: i64 = @divFloor(if (z >= 0) z else z - 146096, 146097);
    const doe: u64 = @as(u64, @intCast(z - era * 146097));
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const d: u8 = @as(u8, @intCast(doy - (153 * mp + 2) / 5 + 1));
    const m: u8 = @as(u8, @intCast(if (mp < 10) mp + 3 else mp - 9));
    const year: i64 = y + (if (m <= 2) @as(i64, 1) else @as(i64, 0));

    return CivilDateTime{
        .year = year,
        .month = m,
        .day = d,
        .hour = hour,
        .minute = minute,
        .second = second,
    };
}

/// Format Unix epoch seconds as `YYYY-MM-DD` (UTC).
pub fn formatIsoDate(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8 {
    const dt = unixSecondsToCivil(epoch_secs);
    return std.fmt.allocPrint(alloc, "{d:0>4}-{d:0>2}-{d:0>2}", .{
        @as(u64, @intCast(if (dt.year >= 0) dt.year else 0)),
        dt.month,
        dt.day,
    });
}

/// Format Unix epoch seconds as ISO-8601 `YYYY-MM-DDTHH:MM:SS.000000000Z` (UTC).
pub fn formatIsoTimestamp(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8 {
    const dt = unixSecondsToCivil(epoch_secs);
    return std.fmt.allocPrint(alloc, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.000000000Z", .{
        @as(u64, @intCast(if (dt.year >= 0) dt.year else 0)),
        dt.month,
        dt.day,
        dt.hour,
        dt.minute,
        dt.second,
    });
}

/// Format Unix epoch seconds as decimal integer string.
pub fn formatUnixTimestamp(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8 {
    return std.fmt.allocPrint(alloc, "{d}", .{epoch_secs});
}

/// Read the current wall-clock Unix timestamp in seconds using `clock_gettime`.
pub fn currentUnixSeconds(): i64 {
    let ts: std.posix.timespec = undefined;
    const rc = std.c.clock_gettime(std.c.CLOCK.REALTIME, &ts);
    if (rc != 0) return 0;
    return @as(i64, @intCast(ts.sec));
}

/// Builder for `Build` configuration (`VERGEN_BUILD_*` instructions).
pub struct BuildBuilder {
    all_flag: bool = false,
    opt_build_date: bool? = null,
    opt_build_timestamp: bool? = null,
    opt_build_timestamp_unix: bool? = null,
    opt_use_local: bool = false,

    pub static fn init(): BuildBuilder {
        return BuildBuilder{};
    }

    /// Enable all standard `VERGEN_BUILD_*` defaults (`build_date` and `build_timestamp`).
    pub fn all(*_): *BuildBuilder {
        _.all_flag = true;
        return _;
    }

    /// Enable or disable `VERGEN_BUILD_DATE`.
    pub fn buildDate(*_, enable: bool): *BuildBuilder {
        _.opt_build_date = enable;
        return _;
    }

    /// Enable or disable `VERGEN_BUILD_TIMESTAMP`.
    pub fn buildTimestamp(*_, enable: bool): *BuildBuilder {
        _.opt_build_timestamp = enable;
        return _;
    }

    /// Enable or disable `VERGEN_BUILD_TIMESTAMP_UNIX` (opt-in, not enabled by `all()`).
    pub fn buildTimestampUnix(*_, enable: bool): *BuildBuilder {
        _.opt_build_timestamp_unix = enable;
        return _;
    }

    /// Enable or disable local timezone offset formatting.
    pub fn useLocal(*_, enable: bool): *BuildBuilder {
        _.opt_use_local = enable;
        return _;
    }

    /// Finalize into a `Build` configuration.
    pub fn build(): Build {
        return Build{
            .all = _.all_flag,
            .build_date = _.opt_build_date orelse _.all_flag,
            .build_timestamp = _.opt_build_timestamp orelse _.all_flag,
            .build_timestamp_unix = _.opt_build_timestamp_unix orelse false,
            .use_local = _.opt_use_local,
        };
    }
}

/// Configuration for `VERGEN_BUILD_*` build-time instructions.
pub struct Build {
    pub all: bool = false,
    pub build_date: bool = false,
    pub build_timestamp: bool = false,
    pub build_timestamp_unix: bool = false,
    pub use_local: bool = false,

    /// Create a fresh `BuildBuilder` with all flags disabled.
    pub static fn builder(): BuildBuilder {
        return BuildBuilder.init();
    }

    /// Convenience method: return a `Build` with `build_date` and `build_timestamp` enabled.
    pub static fn allBuild(): Build {
        let b = BuildBuilder.init();
        return b.all().build();
    }

    /// Convenience method: return a `BuildBuilder` pre-configured with `.all()`.
    pub static fn allBuilder(): BuildBuilder {
        let b = BuildBuilder.init();
        * = b.all();
        return b;
    }

    /// Returns `true` if any `VERGEN_BUILD_*` flag is enabled.
    pub fn any(): bool {
        return _.build_date || _.build_timestamp || _.build_timestamp_unix;
    }

    /// Populate `VERGEN_BUILD_*` entries into `env_map` and `warnings`.
    ///
    /// Precedence order (matching upstream `vergen` 10.1.0):
    /// 1. Explicit env override (`VERGEN_BUILD_DATE`, `VERGEN_BUILD_TIMESTAMP`, `VERGEN_BUILD_TIMESTAMP_UNIX`)
    /// 2. `SOURCE_DATE_EPOCH` (deterministic, takes precedence over `idempotent`)
    /// 3. `idempotent` flag -> `VERGEN_IDEMPOTENT_OUTPUT` + warning
    /// 4. Current UTC wall-clock timestamp
    pub fn addEntries(
        alloc: std.mem.Allocator,
        config: DefaultConfig,
        env_store: *const EnvStore,
        env_map: *CargoRustcEnvMap,
        warnings: *CargoWarning,
        rerun: *CargoRerunIfChanged,
    ): !void {
        if (!_.any()) return;
        rerun.addEnv(alloc, SOURCE_DATE_EPOCH_ENV)?;

        // Check SOURCE_DATE_EPOCH
        let epoch_override: i64? = null;
        if (sde_str := env_store.get(SOURCE_DATE_EPOCH_ENV)) {
            const parsed = std.fmt.parseInt(i64, sde_str, 10) catch {
                if (config.fail_on_error) {
                    return VergenError.InvalidSourceDateEpoch;
                }
                const w = std.fmt.allocPrint(alloc, "invalid SOURCE_DATE_EPOCH '{s}', using defaults", .{sde_str})?;
                defer { unsafe { alloc.free(w); } }
                warnings.push(alloc, w)?;
                _.addAllDefaults(alloc, env_map, warnings)?;
                return;
            };
            epoch_override = parsed;
        }

        // Resolve timestamp or idempotent default
        let resolved_epoch: i64? = epoch_override;
        if (resolved_epoch == null && !config.idempotent) {
            resolved_epoch = currentUnixSeconds();
        }

        if (_.build_date) {
            if (ov := env_store.get(BUILD_DATE_NAME)) {
                addMapEntry(alloc, VergenKey.BuildDate, ov, env_map)?;
            } else if (ep := resolved_epoch) {
                const s = formatIsoDate(alloc, ep)?;
                defer { unsafe { alloc.free(s); } }
                addMapEntry(alloc, VergenKey.BuildDate, s, env_map)?;
            } else {
                addDefaultMapEntry(alloc, VergenKey.BuildDate, env_map, warnings)?;
            }
        }

        if (_.build_timestamp) {
            if (ov := env_store.get(BUILD_TIMESTAMP_NAME)) {
                addMapEntry(alloc, VergenKey.BuildTimestamp, ov, env_map)?;
            } else if (ep := resolved_epoch) {
                const s = formatIsoTimestamp(alloc, ep)?;
                defer { unsafe { alloc.free(s); } }
                addMapEntry(alloc, VergenKey.BuildTimestamp, s, env_map)?;
            } else {
                addDefaultMapEntry(alloc, VergenKey.BuildTimestamp, env_map, warnings)?;
            }
        }

        if (_.build_timestamp_unix) {
            if (ov := env_store.get(BUILD_TIMESTAMP_UNIX_NAME)) {
                addMapEntry(alloc, VergenKey.BuildTimestampUnix, ov, env_map)?;
            } else if (ep := resolved_epoch) {
                const s = formatUnixTimestamp(alloc, ep)?;
                defer { unsafe { alloc.free(s); } }
                addMapEntry(alloc, VergenKey.BuildTimestampUnix, s, env_map)?;
            } else {
                addDefaultMapEntry(alloc, VergenKey.BuildTimestampUnix, env_map, warnings)?;
            }
        }
    }

    fn addAllDefaults(
        alloc: std.mem.Allocator,
        env_map: *CargoRustcEnvMap,
        warnings: *CargoWarning,
    ): !void {
        if (_.build_date) addDefaultMapEntry(alloc, VergenKey.BuildDate, env_map, warnings)?;
        if (_.build_timestamp) addDefaultMapEntry(alloc, VergenKey.BuildTimestamp, env_map, warnings)?;
        if (_.build_timestamp_unix) addDefaultMapEntry(alloc, VergenKey.BuildTimestampUnix, env_map, warnings)?;
    }
}
