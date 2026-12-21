// packages/gix-config/src/file_init.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/file/init/{mod,from_paths,from_env,comfort}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";
import { InterpolateContext } from "gix-config-value";
import { Trust } from "gix-sec";
import { homeDir } from "gix-path";
import { Source, GLOBAL_SOURCE_KINDS, OptBytes, EnvVarFn, defaultProcessEnvVar } from "./source.cp";
import { KeyRef } from "./key.cp";
import { LookupError, Metadata } from "./lookup.cp";
import { Events } from "./parse_bytes.cp";
import { FileStorage } from "./file_storage.cp";
import { booleanVal } from "./file_access.cp";
import { sectionMutOrCreateNew } from "./file_mutate.cp";
import {
    ConditionalContext,
    IncludeOptions,
    InitOptions,
    isRegularFilePosix,
    readFilePosix,
    storageFromParseEventsNoIncludes,
    resolveIncludes,
} from "./file_includes.cp";

/// Result wrapper for `FileStorage` initialization routines.
pub struct StorageInitResult {
    pub storage: FileStorage? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_) {
        if (_.storage != null) {
            _.storage.?.deinit();
            _.storage = null;
        }
    }
}

/// Join `dir` and `leaf` with `/`.
fn joinDirLeaf(alloc: std.mem.Allocator, dir: []const u8, leaf: []const u8): ([]u8)? {
    if (dir.len == 0) return unsafe { alloc.dupe(u8, leaf) } catch null;
    if (dir[dir.len - 1] == '/') {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ dir, leaf }) catch null;
    }
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir, leaf }) catch null;
}

/// Parse `input` into a `FileStorage` without following include directives.
pub fn storageFromBytesNoIncludes(
    alloc: std.mem.Allocator,
    input: []const u8,
    meta: Metadata,
    options: InitOptions,
): StorageInitResult {
    let ev_res = Events.fromBytes(alloc, input, options.toEventFilter());
    if (!ev_res.isOk()) {
        const line = ev_res.err.lineNumber();
        ev_res.err.deinit(alloc);
        return StorageInitResult {
            err: LookupError.parseError("Could not parse configuration", line),
        };
    }
    const fs = storageFromParseEventsNoIncludes(alloc, &ev_res.value, meta);
    return StorageInitResult { storage: fs };
}

/// Parse `input` into a `FileStorage` and resolve includes according to `options`.
pub fn storageFromBytesOwned(
    alloc: std.mem.Allocator,
    input: []const u8,
    meta: Metadata,
    options: InitOptions,
): StorageInitResult {
    let res = storageFromBytesNoIncludes(alloc, input, meta, options);
    if (!res.isOk()) return res;

    let fs = res.storage.?;
    const inc_err = resolveIncludes(&fs, options);
    if (inc_err.isErr()) {
        fs.deinit();
        return StorageInitResult { err: inc_err };
    }
    return StorageInitResult { storage: fs };
}

/// Load a single git-config file at `path` with `source` without following includes,
/// deriving `Trust` from file ownership.
pub fn storageFromPathNoIncludes(
    alloc: std.mem.Allocator,
    path: []const u8,
    source: Source,
): StorageInitResult {
    const trust_res = Trust.fromPathOwnership(path);
    if (!trust_res.ok) {
        return StorageInitResult {
            err: LookupError.ioError("The configuration file could not be inspected"),
        };
    }

    const read_res = readFilePosix(alloc, path);
    const bytes = read_res.bytes ?? return StorageInitResult {
        err: LookupError.ioError("The configuration file could not be read"),
    };
    defer { unsafe { alloc.free(bytes); } }

    const meta = Metadata.fromSource(source).atBorrowed(path).withTrust(trust_res.value);
    return storageFromBytesOwned(alloc, bytes, meta, InitOptions.defaultOptions());
}

/// Load and merge multiple configuration files from `metas`.
/// Returns `storage == null` with `err.isOk()` if no readable paths were provided.
pub fn storageFromPathsMetadata(
    alloc: std.mem.Allocator,
    metas: []const Metadata,
    err_on_non_existing_paths: bool,
    options: InitOptions,
): StorageInitResult {
    let target: FileStorage? = null;
    let seen = ManagedVec<[]const u8>.init(alloc);

    for (i of 0..metas.len) {
        const meta = metas[i];
        const path = meta.path ?? continue;

        let already_seen = false;
        for (j of 0..seen.items.len) {
            if (strEq(seen.items[j], path)) {
                already_seen = true;
                break;
            }
        }
        if (already_seen) continue;
        seen.push(path) catch {
            if (target != null) target.?.deinit();
            return StorageInitResult { err: LookupError.outOfMemory() };
        };

        const read_res = readFilePosix(alloc, path);
        if (read_res.bytes == null) {
            if (!err_on_non_existing_paths && read_res.not_found) {
                continue;
            }
            if (options.ignore_io_errors) {
                continue;
            }
            if (target != null) target.?.deinit();
            return StorageInitResult {
                err: LookupError.ioError("The configuration file could not be read"),
            };
        }
        const bytes_opt = read_res.bytes.?;
        defer { unsafe { alloc.free(bytes_opt); } }

        let cfg_res = storageFromBytesOwned(alloc, bytes_opt, meta, options);
        if (!cfg_res.isOk()) {
            if (target != null) target.?.deinit();
            return cfg_res;
        }
        let cfg = cfg_res.storage.?;

        if (target == null) {
            target = cfg;
        } else {
            const app_err = target.?.appendOrInsert(&cfg, null);
            if (app_err.isErr()) {
                target.?.deinit();
                return StorageInitResult { err: app_err };
            }
        }
    }

    return StorageInitResult { storage: target };
}

/// Generate a configuration from `GIT_CONFIG_COUNT`, `GIT_CONFIG_KEY_N`, `GIT_CONFIG_VALUE_N`
/// using the supplied `env_lookup` callback.
/// Returns `storage == null` with `err.isOk()` if `GIT_CONFIG_COUNT` is unset, empty, or zero.
pub fn storageFromEnvWithLookup(
    alloc: std.mem.Allocator,
    options: InitOptions,
    env_lookup: *const fn (std.mem.Allocator, []const u8) OptBytes,
): StorageInitResult {
    const count_str_opt = env_lookup(alloc, "GIT_CONFIG_COUNT");
    if (count_str_opt == null) {
        return StorageInitResult { storage: null };
    }
    const count_str = count_str_opt.?;
    defer { unsafe { alloc.free(count_str); } }
    if (count_str.len == 0) {
        return StorageInitResult { storage: null };
    }

    const count = std.fmt.parseInt(usize, count_str, 10) catch {
        return StorageInitResult {
            err: LookupError.invalidKey("GIT_CONFIG_COUNT was not a positive integer"),
        };
    };
    if (count == 0) {
        return StorageInitResult { storage: null };
    }

    const meta = Metadata {
        path: null,
        path_owned: false,
        source: Source.Env,
        level: 0,
        trust: Trust.Full,
    };
    let config = FileStorage.new(alloc, meta);

    let key_name_buf: [64]u8 = undefined;
    let val_name_buf: [64]u8 = undefined;

    for (i of 0..count) {
        const env_key_name = std.fmt.bufPrint(&key_name_buf, "GIT_CONFIG_KEY_{d}", .{i}) catch {
            config.deinit();
            return StorageInitResult { err: LookupError.outOfMemory() };
        };
        const env_val_name = std.fmt.bufPrint(&val_name_buf, "GIT_CONFIG_VALUE_{d}", .{i}) catch {
            config.deinit();
            return StorageInitResult { err: LookupError.outOfMemory() };
        };

        const raw_key_opt = env_lookup(alloc, env_key_name);
        if (raw_key_opt == null) {
            config.deinit();
            return StorageInitResult {
                err: LookupError.keyMissing(),
            };
        }
        const raw_key = raw_key_opt.?;
        defer { unsafe { alloc.free(raw_key); } }

        const raw_val_opt = env_lookup(alloc, env_val_name);
        if (raw_val_opt == null) {
            config.deinit();
            return StorageInitResult {
                err: LookupError.keyMissing(),
            };
        }
        const raw_val = raw_val_opt.?;
        defer { unsafe { alloc.free(raw_val); } }

        const parsed_key_opt = KeyRef.parseUnvalidated(raw_key);
        if (parsed_key_opt == null) {
            config.deinit();
            return StorageInitResult {
                err: LookupError.invalidKey("GIT_CONFIG_KEY was set to an invalid value"),
            };
        }
        const parsed_key = parsed_key_opt.?;

        let sm_res = sectionMutOrCreateNew(&config, parsed_key.section_name, parsed_key.subsection_name);
        if (!sm_res.isOk()) {
            config.deinit();
            return StorageInitResult { err: sm_res.err };
        }
        const push_err = sm_res.section.?.push(parsed_key.value_name, raw_val);
        sm_res.deinit();
        if (push_err.isErr()) {
            config.deinit();
            return StorageInitResult { err: push_err };
        }
    }

    const inc_err = resolveIncludes(&config, options);
    if (inc_err.isErr()) {
        config.deinit();
        return StorageInitResult { err: inc_err };
    }
    return StorageInitResult { storage: config };
}

/// Generate a configuration from process `GIT_CONFIG_*` environment variables.
pub fn storageFromEnv(alloc: std.mem.Allocator, options: InitOptions): StorageInitResult {
    return storageFromEnvWithLookup(alloc, options, defaultProcessEnvVar);
}

/// Load all global configuration files (`GitInstallation`, `System`, `Git`, `User`).
pub fn storageFromGlobals(alloc: std.mem.Allocator): StorageInitResult {
    let metas = ManagedVec<Metadata>.init(alloc);
    defer {
        for (k of 0..metas.items.len) metas.items[k].deinit(alloc);
        metas.deinit();
    }

    for (k_idx of 0..GLOBAL_SOURCE_KINDS.len) {
        const srcs = GLOBAL_SOURCE_KINDS[k_idx].sources();
        for (s_idx of 0..srcs.len) {
            const src = srcs[s_idx];
            if (loc := src.storageLocation(alloc)) {
                if (isRegularFilePosix(loc)) {
                    metas.push(Metadata {
                        path: loc,
                        path_owned: true,
                        source: src,
                        level: 0,
                        trust: Trust.Full,
                    }) catch {
                        unsafe { alloc.free(loc); }
                        return StorageInitResult { err: LookupError.outOfMemory() };
                    };
                } else {
                    unsafe { alloc.free(loc); }
                }
            }
        }
    }

    const home = homeDir(alloc);
    defer if (h := home) unsafe { alloc.free(h); }

    const options = InitOptions {
        includes: IncludeOptions.followWithoutConditional(home),
        lossy: false,
        ignore_io_errors: false,
    };

    const res = storageFromPathsMetadata(alloc, metas.items, true, options);
    if (!res.isOk()) return res;
    if (res.storage == null) {
        return StorageInitResult { storage: FileStorage.defaultStorage(alloc) };
    }
    return res;
}

/// Load environment override configuration (`GIT_CONFIG_*`), returning an empty `FileStorage` if unset.
pub fn storageFromEnvironmentOverrides(alloc: std.mem.Allocator): StorageInitResult {
    const home = homeDir(alloc);
    defer if (h := home) unsafe { alloc.free(h); }

    const options = InitOptions {
        includes: IncludeOptions.followWithoutConditional(home),
        lossy: false,
        ignore_io_errors: false,
    };
    const res = storageFromEnv(alloc, options);
    if (!res.isOk()) return res;
    if (res.storage == null) {
        return StorageInitResult { storage: FileStorage.defaultStorage(alloc) };
    }
    return res;
}

/// Load complete repository configuration from `git_dir` (`.git` directory):
/// globals -> `<git_dir>/config` -> `<git_dir>/config.worktree` (if enabled) -> env overrides.
pub fn storageFromGitDir(alloc: std.mem.Allocator, git_dir: []const u8): StorageInitResult {
    const local_rel = Source.Local.storageLocation(alloc) ?? return StorageInitResult {
        err: LookupError.outOfMemory(),
    };
    defer { unsafe { alloc.free(local_rel); } }
    const local_path = joinDirLeaf(alloc, git_dir, local_rel) ?? return StorageInitResult {
        err: LookupError.outOfMemory(),
    };
    defer { unsafe { alloc.free(local_path); } }

    let local_res = storageFromPathNoIncludes(alloc, local_path, Source.Local);
    if (!local_res.isOk()) return local_res;
    let local = local_res.storage.?;

    // Check `extensions.worktreeConfig`
    let worktree: FileStorage? = null;
    const wt_bool = booleanVal(&local, "extensions.worktreeConfig");
    if (wt_bool.isOk()) {
        if (wt_enabled := wt_bool.value) {
            if (wt_enabled) {
                const wt_rel_opt = Source.Worktree.storageLocation(alloc);
                if (wt_rel_opt == null) {
                    local.deinit();
                    return StorageInitResult { err: LookupError.outOfMemory() };
                }
                const wt_rel = wt_rel_opt.?;
                defer { unsafe { alloc.free(wt_rel); } }
                const wt_path_opt = joinDirLeaf(alloc, git_dir, wt_rel);
                if (wt_path_opt == null) {
                    local.deinit();
                    return StorageInitResult { err: LookupError.outOfMemory() };
                }
                const wt_path = wt_path_opt.?;
                defer { unsafe { alloc.free(wt_path); } }
                let wt_res = storageFromPathNoIncludes(alloc, wt_path, Source.Worktree);
                if (!wt_res.isOk()) {
                    local.deinit();
                    return wt_res;
                }
                worktree = wt_res.storage;
            }
        }
    }

    const home = homeDir(alloc);
    defer if (h := home) unsafe { alloc.free(h); }

    const options = InitOptions {
        includes: IncludeOptions.follow(
            InterpolateContext {
                git_install_dir: null,
                home_dir: home,
                home_for_user: null,
            },
            ConditionalContext {
                git_dir: git_dir,
                branch_name: null,
            },
        ),
        lossy: false,
        ignore_io_errors: false,
    };

    let globals_res = storageFromGlobals(alloc);
    if (!globals_res.isOk()) {
        local.deinit();
        if (worktree != null) worktree.?.deinit();
        return globals_res;
    }
    let globals = globals_res.storage.?;

    const g_inc = resolveIncludes(&globals, options);
    if (g_inc.isErr()) {
        globals.deinit();
        local.deinit();
        if (worktree != null) worktree.?.deinit();
        return StorageInitResult { err: g_inc };
    }

    const l_inc = resolveIncludes(&local, options);
    if (l_inc.isErr()) {
        globals.deinit();
        local.deinit();
        if (worktree != null) worktree.?.deinit();
        return StorageInitResult { err: l_inc };
    }

    const app_local = globals.appendOrInsert(&local, null);
    if (app_local.isErr()) {
        globals.deinit();
        if (worktree != null) worktree.?.deinit();
        return StorageInitResult { err: app_local };
    }

    if (worktree != null) {
        let wt = worktree.?;
        const w_inc = resolveIncludes(&wt, options);
        if (w_inc.isErr()) {
            globals.deinit();
            wt.deinit();
            return StorageInitResult { err: w_inc };
        }
        const app_wt = globals.appendOrInsert(&wt, null);
        if (app_wt.isErr()) {
            globals.deinit();
            return StorageInitResult { err: app_wt };
        }
    }

    let env_res = storageFromEnvironmentOverrides(alloc);
    if (!env_res.isOk()) {
        globals.deinit();
        return env_res;
    }
    let env_cfg = env_res.storage.?;
    const app_env = globals.appendOrInsert(&env_cfg, null);
    if (app_env.isErr()) {
        globals.deinit();
        return StorageInitResult { err: app_env };
    }

    return StorageInitResult { storage: globals };
}
