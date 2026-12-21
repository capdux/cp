// Complete capability sandbox environment container combining preopened Dirs, CapPool,
// SystemClock/MonotonicClock, and scoped environment variables.
const std = @import("std");
import {
    AmbientAuthority,
    CapIoError,
    CapabilityRights,
    MonotonicClock,
    SandboxQuota,
    SystemClock,
    validateUtf8Path,
} from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";
import { CapPool } from "./net_pool.cp";

/// Mounted preopened directory inside a `SandboxEnv`.
pub struct PreopenMount {
    guest_path: []u8;
    dir: Dir;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.guest_path); }
        _.dir.close();
    }
}

/// Scoped key-value environment variable inside a `SandboxEnv` (no ambient `std.process.getEnvVarOwned`).
pub struct SandboxEnvVar {
    key: []u8;
    value: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// Resolution result matching a guest path against the deepest preopened mount.
pub struct ResolvedMount {
    dir: Dir;
    rel_path: []const u8;
}

/// Full capability-based runtime environment container (`SandboxEnv`).
/// Encapsulates all authorities granted to a sandboxed component: preopened directories,
/// network `CapPool`, clocks, environment variables, and resource quotas.
pub struct SandboxEnv {
    allocator: std.mem.Allocator;
    mounts: std.ArrayListUnmanaged(PreopenMount);
    env_vars: std.ArrayListUnmanaged(SandboxEnvVar);
    net_pool: CapPool;
    sys_clock: SystemClock?;
    mono_clock: MonotonicClock?;
    quota: SandboxQuota;

    pub static fn init(allocator: std.mem.Allocator): SandboxEnv {
        return .{
            .allocator = allocator,
            .mounts = .empty,
            .env_vars = .empty,
            .net_pool = CapPool.init(allocator),
            .sys_clock = null,
            .mono_clock = null,
            .quota = SandboxQuota.unlimited(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.mounts.items.len) {
            _.mounts.items[i].deinit(_.allocator);
            i += 1;
        }
        _.mounts.deinit(_.allocator);

        let j: usize = 0;
        while (j < _.env_vars.items.len) {
            _.env_vars.items[j].deinit(_.allocator);
            j += 1;
        }
        _.env_vars.deinit(_.allocator);

        _.net_pool.deinit();
    }

    /// Mount an already-opened capability `Dir` at `guest_path` (e.g. `"/work"` or `"/tmp"`).
    pub fn addPreopenDir(*_, guest_path: []const u8, dir: Dir): void! {
        try validateUtf8Path(guest_path);
        const gp = try unsafe { _.allocator.dupe(u8, guest_path) };
        errdefer { unsafe { _.allocator.free(gp); } }
        try _.mounts.append(_.allocator, .{
            .guest_path = gp,
            .dir = dir,
        });
    }

    /// Open a host directory using explicit `AmbientAuthority` and mount it at `guest_path`.
    pub fn mountAmbientDir(
        *_,
        guest_path: []const u8,
        host_path: []const u8,
        rights: CapabilityRights,
        auth: AmbientAuthority,
    ): void! {
        let full_dir = try Dir.openAmbientDir(_.allocator, host_path, auth);
        defer full_dir.close();
        let attenuated = try full_dir.tryCloneWithRights(rights);
        errdefer attenuated.close();
        try _.addPreopenDir(guest_path, attenuated);
    }

    pub fn mountCount(): usize {
        return _.mounts.items.len;
    }

    /// Resolve a guest path (e.g. `"/work/sub/a.txt"`) to its deepest matching preopened `Dir`
    /// and the remaining relative path inside that `Dir`.
    pub fn resolveGuestPath(guest_path: []const u8): ResolvedMount! {
        try validateUtf8Path(guest_path);
        let best_idx: usize? = null;
        let best_len: usize = 0;

        let i: usize = 0;
        while (i < _.mounts.items.len) {
            const mp = _.mounts.items[i].guest_path;
            if (std.mem.startsWith(u8, guest_path, mp)) {
                const boundary_ok = std.mem.eql(u8, mp, "/") ||
                    guest_path.len == mp.len ||
                    guest_path[mp.len] == '/';
                if (boundary_ok && mp.len >= best_len) {
                    best_idx = i;
                    best_len = mp.len;
                }
            }
            i += 1;
        }

        const idx = best_idx orelse return CapIoError.PermissionDenied;
        const mp = _.mounts.items[idx].guest_path;
        let rel: []const u8 = ".";
        if (guest_path.len > mp.len) {
            rel = guest_path[mp.len..];
            while (rel.len > 0 && rel[0] == '/') {
                rel = rel[1..];
            }
            if (rel.len == 0) rel = ".";
        }

        return .{
            .dir = _.mounts.items[idx].dir,
            .rel_path = rel,
        };
    }

    /// Open a file through the sandbox's preopened mount table.
    pub fn openFile(guest_path: []const u8): File! {
        const rm = try _.resolveGuestPath(guest_path);
        return rm.dir.open(rm.rel_path);
    }

    /// Write a file through the sandbox's preopened mount table.
    pub fn writeFile(guest_path: []const u8, data: []const u8): void! {
        const rm = try _.resolveGuestPath(guest_path);
        return rm.dir.write(rm.rel_path, data);
    }

    /// Read a file through the sandbox's preopened mount table.
    pub fn readFile(guest_path: []const u8): ([]u8)! {
        const rm = try _.resolveGuestPath(guest_path);
        return rm.dir.read(rm.rel_path);
    }

    /// Set a sandbox-scoped environment variable.
    pub fn setEnv(*_, key: []const u8, value: []const u8): void! {
        let i: usize = 0;
        while (i < _.env_vars.items.len) {
            if (std.mem.eql(u8, _.env_vars.items[i].key, key)) {
                const nv = try unsafe { _.allocator.dupe(u8, value) };
                unsafe { _.allocator.free(_.env_vars.items[i].value); }
                _.env_vars.items[i].value = nv;
                return;
            }
            i += 1;
        }
        const k_dup = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(k_dup); } }
        const v_dup = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v_dup); } }
        try _.env_vars.append(_.allocator, .{ .key = k_dup, .value = v_dup });
    }

    pub fn getEnv(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.env_vars.items.len) {
            if (std.mem.eql(u8, _.env_vars.items[i].key, key)) {
                return _.env_vars.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn removeEnv(*_, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.env_vars.items.len) {
            if (std.mem.eql(u8, _.env_vars.items[i].key, key)) {
                let removed = _.env_vars.swapRemove(i);
                removed.deinit(_.allocator);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn grantClocks(*_, auth: AmbientAuthority) {
        _.sys_clock = SystemClock.init(auth);
        _.mono_clock = MonotonicClock.init(auth);
    }

    pub fn systemClock(): SystemClock! {
        return _.sys_clock orelse CapIoError.PermissionDenied;
    }

    pub fn monotonicClock(): MonotonicClock! {
        return _.mono_clock orelse CapIoError.PermissionDenied;
    }

    pub fn netPoolMut(*_): *CapPool {
        return &_.net_pool;
    }

    pub fn setQuota(*_, quota: SandboxQuota) {
        _.quota = quota;
    }
}
