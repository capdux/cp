// Multi-source environment configuration resolver and Docker context parser (src/core/env.rs, env/config.rs).

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { StringKV } from "./image.cp";
import { TcConfig, DEFAULT_DOCKER_HOST, ContainerDropCommand } from "./env_config.cp";
import { jsonExtractString } from "./json_codec.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Origin tier of a resolved configuration value (higher precedence overrides lower).
pub enum ConfigSourceTier: u8 {
    Default = 0,
    PropertiesFile = 1,
    DockerContext = 2,
    EnvironmentVar = 3,
    ExplicitOverride = 4,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Default => "default",
            .PropertiesFile => "properties_file",
            .DockerContext => "docker_context",
            .EnvironmentVar => "env_var",
            .ExplicitOverride => "explicit_override",
        };
    }
}

/// Recorded configuration key/value along with its provenance tier.
pub struct ProvenanceEntry {
    key: []u8 = [],
    value: []u8 = [],
    tier: ConfigSourceTier = .Default,

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, val: []const u8, tier: ConfigSourceTier): ProvenanceEntry! {
        const k = dupeBytes(alloc, key)?;
        errdefer freeBytes(alloc, k);
        return ProvenanceEntry{
            key: k,
            value: dupeBytes(alloc, val)?,
            tier: tier,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.key);
        freeBytes(alloc, _.value);
    }
}

/// Deterministic environment map mirroring `GetEnvValue` / `Os` in `src/core/env.rs`.
pub struct EnvMap {
    vars: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(): EnvMap { return EnvMap{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*kv of _.vars.items) kv.deinit(alloc);
        _.vars.deinit();
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*kv of _.vars.items) {
            if (strEq(kv.key, key)) {
                freeBytes(alloc, kv.value);
                kv.value = dupeBytes(alloc, val)?;
                return;
            }
        }
        if (_.vars.buf.len == 0) _.vars.alloc = alloc;
        _.vars.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (kv of _.vars.items) {
            if (strEq(kv.key, key)) return kv.value;
        }
        return null;
    }

    pub fn getBool(key: []const u8): bool? {
        const v = _.get(key) orelse return null;
        if (strEq(v, "1") || eqIgnoreCase(v, "true") || eqIgnoreCase(v, "yes")) return true;
        if (strEq(v, "0") || eqIgnoreCase(v, "false") || eqIgnoreCase(v, "no")) return false;
        return null;
    }

    pub fn getU64(key: []const u8): u64? {
        const v = _.get(key) orelse return null;
        return std.fmt.parseInt(u64, v, 10) catch null;
    }

    pub fn remove(*_, alloc: std.mem.Allocator, key: []const u8): bool {
        for (i of 0.._.vars.items.len) {
            if (strEq(_.vars.items[i].key, key)) {
                if (removed_val := _.vars.swapRemove(i)) {
                    let removed = removed_val;
                    removed.deinit(alloc);
                }
                return true;
            }
        }
        return false;
    }

    pub fn len(): usize { return _.vars.items.len; }
}

/// Parsed Docker CLI context metadata (`~/.docker/contexts/meta/<hash>/meta.json`).
pub struct DockerContextMeta {
    name: []u8 = [],
    host: []u8 = [],
    skip_tls_verify: bool = false,

    pub static fn parseJson(alloc: std.mem.Allocator, json: []const u8): DockerContextMeta! {
        const name = (jsonExtractString(alloc, json, "Name")?) orelse dupeBytes(alloc, "default")?;
        errdefer freeBytes(alloc, name);
        const host = (jsonExtractString(alloc, json, "Host")?) orelse dupeBytes(alloc, DEFAULT_DOCKER_HOST)?;
        return DockerContextMeta{
            name: name,
            host: host,
            skip_tls_verify: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.name);
        freeBytes(alloc, _.host);
    }
}

/// Multi-layer Testcontainers configuration resolver merging defaults,
/// `~/.testcontainers.properties`, Docker CLI context, environment variables,
/// and explicit overrides while preserving provenance for debugging.
pub struct LayeredConfigResolver {
    entries: ManagedVec<ProvenanceEntry> = ManagedVec<ProvenanceEntry>.init(std.heap.page_allocator),

    pub static fn init(): LayeredConfigResolver { return LayeredConfigResolver{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
    }

    pub fn put(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8, tier: ConfigSourceTier): !void {
        for (*e of _.entries.items) {
            if (strEq(e.key, key)) {
                if (@intFromEnum(tier) >= @intFromEnum(e.tier)) {
                    freeBytes(alloc, e.value);
                    e.value = dupeBytes(alloc, val)?;
                    e.tier = tier;
                }
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(ProvenanceEntry.init(alloc, key, val, tier)?)?;
    }

    pub fn loadEnv(*_, alloc: std.mem.Allocator, env: *const EnvMap): !void {
        for (kv of env.vars.items) {
            _.put(alloc, kv.key, kv.value, .EnvironmentVar)?;
        }
    }

    pub fn loadContext(*_, alloc: std.mem.Allocator, ctx: *const DockerContextMeta): !void {
        if (ctx.host.len > 0) {
            _.put(alloc, "DOCKER_HOST", ctx.host, .DockerContext)?;
        }
    }

    pub fn getEffective(key: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (strEq(e.key, key)) return e.value;
        }
        return null;
    }

    pub fn getSourceTier(key: []const u8): ConfigSourceTier? {
        for (e of _.entries.items) {
            if (strEq(e.key, key)) return e.tier;
        }
        return null;
    }

    /// Materialize the merged layers into a final `TcConfig`.
    pub fn buildConfig(alloc: std.mem.Allocator): TcConfig! {
        let cfg = TcConfig.defaultConfig(alloc)?;
        errdefer cfg.deinit(alloc);
        for (e of _.entries.items) {
            cfg.applyKeyValue(alloc, e.key, e.value)?;
        }
        return cfg;
    }
}
