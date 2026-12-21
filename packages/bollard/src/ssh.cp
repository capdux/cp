// SSH transport options, authority parser, master/channel pool, and `docker system dial-stdio` launcher.
// Mirrors `crates.io/bollard@0.22.0/src/ssh.rs` and `SshOptions` in `docker.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { BollardError } from "./errors.cp";

pub const SSH_DOCKER_LOG_TARGET: []const u8 = "bollard::ssh::docker";
pub const MAX_SSH_STDERR_LINE: usize = 4096;
pub const DEFAULT_CHANNELS_PER_MASTER: usize = 8;
pub const DEFAULT_MASTERS_PER_CLIENT: usize = 64;
pub const DEFAULT_ACQUIRE_TIMEOUT_SECS: u64 = 15;
pub const DEFAULT_CONNECT_TIMEOUT_SECS: u64 = 30;
pub const MASTER_IDLE_SECONDS: usize = 60;
pub const MASTER_CHECK_TIMEOUT_SECS: u64 = 5;
pub const SERVER_ALIVE_INTERVAL_SECS: u64 = 15;

/// Policy for checking remote SSH host keys against `known_hosts`.
pub enum KnownHostsPolicy: u8 {
    /// Reject unknown or mismatched host keys (`StrictHostKeyChecking=yes`).
    Strict,
    /// Accept new host keys on first connection (`StrictHostKeyChecking=accept-new`).
    Add,
    /// Accept any host key without checking (`StrictHostKeyChecking=no`).
    Accept,

    pub fn cliFlagValue(): []const u8 {
        if (_ == KnownHostsPolicy.Strict) return "yes";
        if (_ == KnownHostsPolicy.Add) return "accept-new";
        return "no";
    }
}

/// Configuration options for connecting to a Docker daemon over SSH (`ssh://[user@]host[:port]`).
pub struct SshOptions {
    pub keypair_path: ([]const u8)? = null,
    pub user_known_hosts_file: ([]const u8)? = null,
    pub config_file: ([]const u8)? = null,
    pub connect_timeout_secs: u64? = null,
    pub known_hosts_check: KnownHostsPolicy = KnownHostsPolicy.Strict,
    pub max_channels_per_master: usize = DEFAULT_CHANNELS_PER_MASTER,
    pub max_masters_per_client: usize = DEFAULT_MASTERS_PER_CLIENT,
    pub channel_acquire_timeout_secs: u64 = DEFAULT_ACQUIRE_TIMEOUT_SECS,

    pub static fn new(): SshOptions {
        return SshOptions {};
    }

    pub fn withKeypairPath(path: []const u8): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.keypair_path = path;
        return next;
    }

    pub fn withUserKnownHostsFile(path: []const u8): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.user_known_hosts_file = path;
        return next;
    }

    pub fn withConfigFile(path: []const u8): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.config_file = path;
        return next;
    }

    pub fn withConnectTimeoutSecs(secs: u64): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.connect_timeout_secs = secs;
        return next;
    }

    pub fn withKnownHostsCheck(policy: KnownHostsPolicy): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.known_hosts_check = policy;
        return next;
    }

    pub fn withMaxChannelsPerMaster(limit: usize): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.max_channels_per_master = if (limit == 0) 1 else limit;
        return next;
    }

    pub fn withMaxMastersPerClient(limit: usize): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.max_masters_per_client = if (limit == 0) 1 else limit;
        return next;
    }

    pub fn withChannelAcquireTimeoutSecs(secs: u64): SshOptions {
        let next = SshOptions { keypair_path: _.keypair_path, user_known_hosts_file: _.user_known_hosts_file, config_file: _.config_file, connect_timeout_secs: _.connect_timeout_secs, known_hosts_check: _.known_hosts_check, max_channels_per_master: _.max_channels_per_master, max_masters_per_client: _.max_masters_per_client, channel_acquire_timeout_secs: _.channel_acquire_timeout_secs };
        next.channel_acquire_timeout_secs = secs;
        return next;
    }

    pub fn effectiveConnectTimeoutSecs(): u64 {
        return _.connect_timeout_secs orelse DEFAULT_CONNECT_TIMEOUT_SECS;
    }
}

/// Parsed SSH destination authority (`ssh://[user@]host[:port][/path]`).
pub struct SshAuthority {
    pub user: ([]const u8)?,
    pub host: []const u8,
    pub port: u16?,
    pub remote_path: ([]const u8)?,

    /// Parse an SSH URI or authority string into user, host, port, and optional remote socket path.
    pub static fn parse(raw: []const u8): SshAuthority? {
        let s = raw;
        if (std.mem.startsWith(u8, s, "ssh://")) {
            s = s[6..];
        }
        if (s.len == 0) return null;

        // Split off optional path component
        let authority = s;
        let remote_path: ([]const u8)? = null;
        if (slash_idx := std.mem.indexOfScalar(u8, s, '/')) {
            authority = s[0..slash_idx];
            const path_part = s[slash_idx..];
            if (path_part.len > 1) {
                remote_path = path_part;
            }
        }
        if (authority.len == 0) return null;

        // Split optional user@
        let user: ([]const u8)? = null;
        let hostport = authority;
        if (at_idx := std.mem.lastIndexOfScalar(u8, authority, '@')) {
            const u = authority[0..at_idx];
            if (u.len > 0) user = u;
            hostport = authority[at_idx + 1 ..];
        }
        if (hostport.len == 0) return null;

        // Handle IPv6 bracketed host `[::1]:2222` vs `host:port`
        let host: []const u8 = hostport;
        let port: u16? = null;
        if (hostport[0] == '[') {
            const close_idx = std.mem.indexOfScalar(u8, hostport, ']') orelse return null;
            host = hostport[1..close_idx];
            if (host.len == 0) return null;
            const after = hostport[close_idx + 1 ..];
            if (after.len > 0) {
                if (after[0] != ':') return null;
                port = std.fmt.parseInt(u16, after[1..], 10) catch return null;
            }
        } else {
            if (colon_idx := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
                const port_str = hostport[colon_idx + 1 ..];
                if (port_str.len == 0) return null;
                port = std.fmt.parseInt(u16, port_str, 10) catch return null;
                host = hostport[0..colon_idx];
                if (host.len == 0) return null;
            }
        }

        return SshAuthority {
            user: user,
            host: host,
            port: port,
            remote_path: remote_path,
        };
    }

    /// Format destination as `user@host` or `host` for the OpenSSH CLI.
    pub fn destinationAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (u := _.user) {
            return std.fmt.allocPrint(alloc, "{s}@{s}", .{ u, _.host });
        }
        return unsafe { alloc.dupe(u8, _.host) };
    }

    /// Format full normalized `ssh://...` URI.
    pub fn toUriAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("ssh://");
        if (u := _.user) {
            try out.appendSlice(u);
            try out.appendByte('@');
        }
        const is_ipv6 = std.mem.indexOfScalar(u8, _.host, ':') != null;
        if (is_ipv6) try out.appendByte('[');
        try out.appendSlice(_.host);
        if (is_ipv6) try out.appendByte(']');
        if (p := _.port) {
            let pbuf: [16]u8 = undefined;
            const ps = std.fmt.bufPrint(&pbuf, ":{d}", .{ p }) catch "";
            try out.appendSlice(ps);
        }
        if (rp := _.remote_path) {
            try out.appendSlice(rp);
        }
        return out.toOwnedSlice();
    }
}

/// Build the OpenSSH argv command line for launching a Docker `system dial-stdio` tunnel.
pub fn buildSshDialStdioArgsAlloc(
    alloc: std.mem.Allocator,
    authority: SshAuthority,
    options: SshOptions,
    control_path: ([]const u8)?,
): !std.ArrayList([]u8) {
    let argv = std.ArrayList([]u8).empty;
    errdefer {
        let i: usize = 0;
        while (i < argv.items.len) {
            unsafe { alloc.free(argv.items[i]); }
            i += 1;
        }
        argv.deinit(alloc);
    }

    try argv.append(alloc, try unsafe { alloc.dupe(u8, "ssh") });
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
    try argv.append(alloc, try std.fmt.allocPrint(alloc, "StrictHostKeyChecking={s}", .{ options.known_hosts_check.cliFlagValue() }));
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
    try argv.append(alloc, try std.fmt.allocPrint(alloc, "ConnectTimeout={d}", .{ options.effectiveConnectTimeoutSecs() }));
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
    try argv.append(alloc, try std.fmt.allocPrint(alloc, "ServerAliveInterval={d}", .{ SERVER_ALIVE_INTERVAL_SECS }));
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "BatchMode=yes") });

    if (kp := options.keypair_path) {
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-i") });
        try argv.append(alloc, try unsafe { alloc.dupe(u8, kp) });
    }
    if (kh := options.user_known_hosts_file) {
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
        try argv.append(alloc, try std.fmt.allocPrint(alloc, "UserKnownHostsFile={s}", .{ kh }));
    }
    if (cfg := options.config_file) {
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-F") });
        try argv.append(alloc, try unsafe { alloc.dupe(u8, cfg) });
    }
    if (cp := control_path) {
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
        try argv.append(alloc, try std.fmt.allocPrint(alloc, "ControlPath={s}", .{ cp }));
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "ControlMaster=auto") });
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-o") });
        try argv.append(alloc, try std.fmt.allocPrint(alloc, "ControlPersist={d}", .{ MASTER_IDLE_SECONDS }));
    }
    if (p := authority.port) {
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-p") });
        try argv.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{ p }));
    }

    try argv.append(alloc, try unsafe { alloc.dupe(u8, "--") });
    try argv.append(alloc, try authority.destinationAlloc(alloc));
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "docker") });
    if (rp := authority.remote_path) {
        try argv.append(alloc, try unsafe { alloc.dupe(u8, "-H") });
        try argv.append(alloc, try std.fmt.allocPrint(alloc, "unix://{s}", .{ rp }));
    }
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "system") });
    try argv.append(alloc, try unsafe { alloc.dupe(u8, "dial-stdio") });
    return argv;
}

/// Entry representing an active or retired OpenSSH control master in the pool.
pub struct SshMasterEntry {
    pub id: u64,
    pub control_path: []u8,
    pub active_channels: usize,
    pub max_channels: usize,
    pub retired: bool,

    pub fn hasCapacity(): bool {
        return !_.retired && _.active_channels < _.max_channels;
    }

    pub fn isIdle(): bool {
        return _.active_channels == 0;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.control_path.len > 0) {
            unsafe { alloc.free(_.control_path); }
            _.control_path = [];
        }
    }
}

/// Lease referencing a channel slot on a pooled SSH master.
pub struct SshChannelLease {
    pub master_id: u64,
    pub active: bool,
}

/// Multiplexed SSH master connection pool (mirrors `SshPool` in upstream `ssh.rs`).
pub struct SshPool {
    pub masters: std.ArrayList(SshMasterEntry),
    pub next_master_id: u64,
    pub max_channels_per_master: usize,
    pub max_masters_per_client: usize,

    pub static fn init(max_channels: usize, max_masters: usize): SshPool {
        return SshPool {
            masters: std.ArrayList(SshMasterEntry).empty,
            next_master_id: 1,
            max_channels_per_master: if (max_channels == 0) 1 else max_channels,
            max_masters_per_client: if (max_masters == 0) 1 else max_masters,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.masters.items.len) {
            _.masters.items[i].deinit(alloc);
            i += 1;
        }
        _.masters.deinit(alloc);
    }

    pub fn liveMasterCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.masters.items.len) {
            if (!_.masters.items[i].retired) count += 1;
            i += 1;
        }
        return count;
    }

    /// Acquire a channel lease from an existing master with free capacity, or register a new master.
    pub fn acquire(*_, alloc: std.mem.Allocator): !SshChannelLease? {
        let i: usize = 0;
        while (i < _.masters.items.len) {
            if (_.masters.items[i].hasCapacity()) {
                _.masters.items[i].active_channels += 1;
                return SshChannelLease {
                    master_id: _.masters.items[i].id,
                    active: true,
                };
            }
            i += 1;
        }

        if (_.liveMasterCount() >= _.max_masters_per_client) {
            return null;
        }

        const mid = _.next_master_id;
        _.next_master_id += 1;
        const cp = try std.fmt.allocPrint(alloc, "/tmp/bollard-ssh-mux-{d}.sock", .{ mid });
        try _.masters.append(alloc, SshMasterEntry {
            id: mid,
            control_path: cp,
            active_channels: 1,
            max_channels: _.max_channels_per_master,
            retired: false,
        });
        return SshChannelLease { master_id: mid, active: true };
    }

    /// Release a previously acquired channel lease and garbage-collect retired idle masters.
    pub fn releaseLease(*_, alloc: std.mem.Allocator, lease: *SshChannelLease) {
        if (!lease.active) return;
        lease.active = false;
        let i: usize = 0;
        while (i < _.masters.items.len) {
            if (_.masters.items[i].id == lease.master_id) {
                if (_.masters.items[i].active_channels > 0) {
                    _.masters.items[i].active_channels -= 1;
                }
                if (_.masters.items[i].retired && _.masters.items[i].active_channels == 0) {
                    _.masters.items[i].deinit(alloc);
                    * = _.masters.swapRemove(i);
                }
                return;
            }
            i += 1;
        }
    }

    /// Mark a master as retired so no new channels are leased from it.
    pub fn retireMaster(*_, alloc: std.mem.Allocator, master_id: u64) {
        let i: usize = 0;
        while (i < _.masters.items.len) {
            if (_.masters.items[i].id == master_id) {
                _.masters.items[i].retired = true;
                if (_.masters.items[i].active_channels == 0) {
                    _.masters.items[i].deinit(alloc);
                    * = _.masters.swapRemove(i);
                }
                return;
            }
            i += 1;
        }
    }
}

/// High-level SSH connector pairing `SshOptions`, authority, and `SshPool`.
pub struct SshConnector {
    pub options: SshOptions,
    pub authority: []const u8,
    pub pool: SshPool,

    pub static fn init(options: SshOptions, authority: []const u8): SshConnector {
        return SshConnector {
            options: options,
            authority: authority,
            pool: SshPool.init(options.max_channels_per_master, options.max_masters_per_client),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pool.deinit(alloc);
    }

    pub fn parsedAuthority(): SshAuthority? {
        return SshAuthority.parse(_.authority);
    }
}

/// Split stderr output from SSH processes on `\n` or `\r`, capping line length at `MAX_SSH_STDERR_LINE`.
pub fn extractSshStderrLineAlloc(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !([]u8)? {
    if (buf.items.len == 0) return null;
    let i: usize = 0;
    const limit = if (buf.items.len < MAX_SSH_STDERR_LINE) buf.items.len else MAX_SSH_STDERR_LINE;
    while (i < limit) {
        if (buf.items[i] == '\n' || buf.items[i] == '\r') {
            const line = try unsafe { alloc.dupe(u8, buf.items[0..i]) };
            const drop_len = i + 1;
            const rem = buf.items.len - drop_len;
            if (rem > 0) {
                std.mem.copyForwards(u8, buf.items[0..rem], buf.items[drop_len..]);
            }
            buf.shrinkRetainingCapacity(rem);
            return line;
        }
        i += 1;
    }
    if (buf.items.len >= MAX_SSH_STDERR_LINE) {
        const line = try unsafe { alloc.dupe(u8, buf.items[0..MAX_SSH_STDERR_LINE]) };
        const rem = buf.items.len - MAX_SSH_STDERR_LINE;
        if (rem > 0) {
            std.mem.copyForwards(u8, buf.items[0..rem], buf.items[MAX_SSH_STDERR_LINE..]);
        }
        buf.shrinkRetainingCapacity(rem);
        return line;
    }
    return null;
}

/// Free an argv list returned by `buildSshDialStdioArgsAlloc`.
pub fn freeArgv(alloc: std.mem.Allocator, argv: *std.ArrayList([]u8)) {
    let i: usize = 0;
    while (i < argv.items.len) {
        unsafe { alloc.free(argv.items[i]); }
        i += 1;
    }
    argv.deinit(alloc);
}
