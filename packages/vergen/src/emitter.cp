// Core `Emitter` and `DefaultConfig` orchestration for `vergen` (1:1 port of `vergen-lib` Emitter API).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    VERGEN_IDEMPOTENT_OUTPUT,
    VERGEN_IDEMPOTENT_ENV,
    VERGEN_DEFAULT_ON_ERROR_ENV,
    SOURCE_DATE_EPOCH_ENV,
    VergenKey,
    EnvStore,
} from "./constants.cp";
import { Build } from "./build.cp";
import { Cargo } from "./cargo.cp";
import { Rustc } from "./rustc.cp";
import { Sysinfo } from "./si.cp";

/// Global configuration controlling error handling, idempotency, and warning emission.
pub struct DefaultConfig {
    /// When `true`, non-deterministic values emit `VERGEN_IDEMPOTENT_OUTPUT`.
    pub idempotent: bool = false,
    /// When `true`, errors abort emission instead of falling back to default outputs.
    pub fail_on_error: bool = false,
    /// When `true`, suppress `cargo:warning=...` lines.
    pub quiet: bool = false,

    pub static fn default(): DefaultConfig {
        return DefaultConfig{};
    }

    pub fn isIdempotent(): bool {
        return _.idempotent;
    }

    pub fn shouldFailOnError(): bool {
        return _.fail_on_error;
    }

    pub fn isQuiet(): bool {
        return _.quiet;
    }
}

/// A single `cargo:rustc-env=KEY=VALUE` instruction entry.
pub struct RustcEnvEntry {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

/// Ordered map of `cargo:rustc-env` key-value entries preserving deterministic key order.
pub struct CargoRustcEnvMap {
    pub entries: std.ArrayList(RustcEnvEntry) = .empty,

    pub static fn init(): CargoRustcEnvMap {
        return CargoRustcEnvMap{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit(alloc);
    }

    /// Insert or update `key` with `value`.
    pub fn put(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                const new_val = unsafe { alloc.dupe(u8, value) }?;
                unsafe { alloc.free(e.value); }
                e.value = new_val;
                return;
            }
        }
        const k = unsafe { alloc.dupe(u8, key) }?;
        errdefer { unsafe { alloc.free(k); } }
        const v = unsafe { alloc.dupe(u8, value) }?;
        errdefer { unsafe { alloc.free(v); } }
        _.entries.append(alloc, RustcEnvEntry{ .key = k, .value = v })?;
    }

    /// Look up an emitted value by key.
    pub fn get(key: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    /// Number of emitted env entries.
    pub fn len(): usize {
        return _.entries.items.len;
    }
}

/// List of `cargo:warning=...` messages.
pub struct CargoWarning {
    pub messages: std.ArrayList([]u8) = .empty,

    pub static fn init(): CargoWarning {
        return CargoWarning{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (m of _.messages.items) unsafe { alloc.free(m); }
        _.messages.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, msg: []const u8): !void {
        _.messages.append(alloc, unsafe { alloc.dupe(u8, msg) }?)?;
    }

    pub fn len(): usize {
        return _.messages.items.len;
    }
}

/// List of `cargo:rerun-if-changed=...` and `cargo:rerun-if-env-changed=...` directives.
pub struct CargoRerunIfChanged {
    pub paths: std.ArrayList([]u8) = .empty,
    pub envs: std.ArrayList([]u8) = .empty,

    pub static fn init(): CargoRerunIfChanged {
        return CargoRerunIfChanged{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (p of _.paths.items) unsafe { alloc.free(p); }
        _.paths.deinit(alloc);
        for (e of _.envs.items) unsafe { alloc.free(e); }
        _.envs.deinit(alloc);
    }

    pub fn addPath(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        for (p of _.paths.items) {
            if (std.mem.eql(u8, p, path)) return;
        }
        _.paths.append(alloc, unsafe { alloc.dupe(u8, path) }?)?;
    }

    pub fn addEnv(*_, alloc: std.mem.Allocator, env_name: []const u8): !void {
        for (e of _.envs.items) {
            if (std.mem.eql(u8, e, env_name)) return;
        }
        _.envs.append(alloc, unsafe { alloc.dupe(u8, env_name) }?)?;
    }
}

/// Helper: insert a resolved entry for `key` into `map`.
pub fn addMapEntry(alloc: std.mem.Allocator, key: VergenKey, value: []const u8, map: *CargoRustcEnvMap): !void {
    map.put(alloc, key.name(), value)?;
}

/// Helper: insert `VERGEN_IDEMPOTENT_OUTPUT` for `key` and record a default warning.
pub fn addDefaultMapEntry(
    alloc: std.mem.Allocator,
    key: VergenKey,
    map: *CargoRustcEnvMap,
    warnings: *CargoWarning,
): !void {
    map.put(alloc, key.name(), VERGEN_IDEMPOTENT_OUTPUT)?;
    const msg = std.fmt.allocPrint(alloc, "{s} set to default", .{key.name()})?;
    defer { unsafe { alloc.free(msg); } }
    warnings.push(alloc, msg)?;
}

/// Helper: insert `VERGEN_IDEMPOTENT_OUTPUT` when a value is unavailable and record a warning.
pub fn addUnavailableMapEntry(
    alloc: std.mem.Allocator,
    key: VergenKey,
    map: *CargoRustcEnvMap,
    warnings: *CargoWarning,
): !void {
    map.put(alloc, key.name(), VERGEN_IDEMPOTENT_OUTPUT)?;
    const msg = std.fmt.allocPrint(alloc, "{s} set to default (unavailable)", .{key.name()})?;
    defer { unsafe { alloc.free(msg); } }
    warnings.push(alloc, msg)?;
}

/// Custom key-value pair supplied via `AddCustomEntries`.
pub struct CustomEntry {
    pub key: []const u8,
    pub value: []const u8,
}

/// Container for user-defined custom `cargo:rustc-env` entries.
pub struct AddCustomEntries {
    pub items: []const CustomEntry,

    pub static fn fromSlice(items: []const CustomEntry): AddCustomEntries {
        return AddCustomEntries{ .items = items };
    }
}

/// Primary `vergen` instruction emitter.
///
/// Collects instructions from `Build`, `Cargo`, `Rustc`, `Sysinfo`, and custom entries,
/// and renders them in Cargo build-script format (`cargo:rustc-env=...`, `cargo:warning=...`,
/// `cargo:rerun-if-changed=...`, `cargo:rerun-if-env-changed=...`).
pub struct Emitter {
    pub config: DefaultConfig = DefaultConfig{},
    pub env_map: CargoRustcEnvMap = CargoRustcEnvMap{},
    pub warnings: CargoWarning = CargoWarning{},
    pub rerun: CargoRerunIfChanged = CargoRerunIfChanged{},
    pub disable_buildrs: bool = false,
    pub env_store: EnvStore,

    /// Create a new `Emitter` backed by an isolated `EnvStore`.
    pub static fn new(alloc: std.mem.Allocator): Emitter {
        return Emitter{
            .env_store = EnvStore.init(alloc),
        };
    }

    /// Create a new `Emitter` that also falls back to process environment variables.
    pub static fn default(alloc: std.mem.Allocator): Emitter {
        return Emitter{
            .env_store = EnvStore.initWithProcessEnv(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.env_map.deinit(alloc);
        _.warnings.deinit(alloc);
        _.rerun.deinit(alloc);
        _.env_store.deinit();
    }

    /// Enable idempotent output mode (non-deterministic entries emit `VERGEN_IDEMPOTENT_OUTPUT`).
    pub fn idempotent(*_): *Emitter {
        _.config.idempotent = true;
        return _;
    }

    /// Return errors instead of falling back to default placeholder values.
    pub fn failOnError(*_): *Emitter {
        _.config.fail_on_error = true;
        return _;
    }

    /// Suppress all `cargo:warning=` output lines.
    pub fn quiet(*_): *Emitter {
        _.config.quiet = true;
        return _;
    }

    /// Omit the default `cargo:rerun-if-changed=build.rs` directive.
    pub fn disableBuildrs(*_): *Emitter {
        _.disable_buildrs = true;
        return _;
    }

    /// Set an environment variable override on this emitter's `EnvStore`.
    pub fn withEnv(*_, key: []const u8, val: []const u8): !*Emitter {
        _.env_store.set(key, val)?;
        return _;
    }

    /// Effective idempotency taking `VERGEN_IDEMPOTENT` env var into account.
    pub fn effectiveIdempotent(): bool {
        if (_.config.idempotent) return true;
        return _.env_store.get(VERGEN_IDEMPOTENT_ENV) != null;
    }

    /// Effective fail-on-error setting taking `VERGEN_DEFAULT_ON_ERROR` env var into account.
    pub fn effectiveFailOnError(): bool {
        if (_.env_store.get(VERGEN_DEFAULT_ON_ERROR_ENV) != null) return false;
        return _.config.fail_on_error;
    }

    /// Add `VERGEN_BUILD_*` instructions from a `Build` config.
    pub fn addBuild(*_, alloc: std.mem.Allocator, build: Build): !*Emitter {
        const eff = DefaultConfig{
            .idempotent = _.effectiveIdempotent(),
            .fail_on_error = _.effectiveFailOnError(),
            .quiet = _.config.quiet,
        };
        build.addEntries(alloc, eff, &_.env_store, &_.env_map, &_.warnings, &_.rerun)?;
        return _;
    }

    /// Add `VERGEN_CARGO_*` instructions from a `Cargo` config.
    pub fn addCargo(*_, alloc: std.mem.Allocator, cargo: Cargo): !*Emitter {
        const eff = DefaultConfig{
            .idempotent = _.effectiveIdempotent(),
            .fail_on_error = _.effectiveFailOnError(),
            .quiet = _.config.quiet,
        };
        cargo.addEntries(alloc, eff, &_.env_store, &_.env_map, &_.warnings, &_.rerun)?;
        return _;
    }

    /// Add `VERGEN_RUSTC_*` instructions from a `Rustc` config.
    pub fn addRustc(*_, alloc: std.mem.Allocator, rustc: Rustc): !*Emitter {
        const eff = DefaultConfig{
            .idempotent = _.effectiveIdempotent(),
            .fail_on_error = _.effectiveFailOnError(),
            .quiet = _.config.quiet,
        };
        rustc.addEntries(alloc, eff, &_.env_store, &_.env_map, &_.warnings, &_.rerun)?;
        return _;
    }

    /// Add `VERGEN_SYSINFO_*` instructions from a `Sysinfo` config.
    pub fn addSysinfo(*_, alloc: std.mem.Allocator, si: Sysinfo): !*Emitter {
        const eff = DefaultConfig{
            .idempotent = _.effectiveIdempotent(),
            .fail_on_error = _.effectiveFailOnError(),
            .quiet = _.config.quiet,
        };
        si.addEntries(alloc, eff, &_.env_store, &_.env_map, &_.warnings, &_.rerun)?;
        return _;
    }

    /// Add user-defined custom `cargo:rustc-env` entries.
    pub fn addCustomEntries(*_, alloc: std.mem.Allocator, custom: AddCustomEntries): !*Emitter {
        for (item of custom.items) {
            _.env_map.put(alloc, item.key, item.value)?;
        }
        return _;
    }

    /// Look up an emitted `VERGEN_*` value by name.
    pub fn get(key: []const u8): ([]const u8)? {
        return _.env_map.get(key);
    }

    /// Render all accumulated Cargo build-script instructions into an owned UTF-8 buffer.
    pub fn emitToBuffer(*_, alloc: std.mem.Allocator): ![]u8 {
        if (!_.disable_buildrs) {
            _.rerun.addPath(alloc, "build.rs")?;
        }
        _.rerun.addEnv(alloc, VERGEN_IDEMPOTENT_ENV)?;
        _.rerun.addEnv(alloc, VERGEN_DEFAULT_ON_ERROR_ENV)?;
        _.rerun.addEnv(alloc, SOURCE_DATE_EPOCH_ENV)?;

        let out = OwnedBytes.init(alloc);

        for (e of _.env_map.entries.items) {
            out.appendSlice("cargo:rustc-env=")?;
            out.appendSlice(e.key)?;
            out.appendByte('=')?;
            out.appendSlice(e.value)?;
            out.appendByte('\n')?;
        }
        if (!_.config.quiet) {
            for (w of _.warnings.messages.items) {
                out.appendSlice("cargo:warning=")?;
                out.appendSlice(w)?;
                out.appendByte('\n')?;
            }
        }
        for (p of _.rerun.paths.items) {
            out.appendSlice("cargo:rerun-if-changed=")?;
            out.appendSlice(p)?;
            out.appendByte('\n')?;
        }
        for (ev of _.rerun.envs.items) {
            out.appendSlice("cargo:rerun-if-env-changed=")?;
            out.appendSlice(ev)?;
            out.appendByte('\n')?;
        }
        return out.toOwnedSlice();
    }
}
