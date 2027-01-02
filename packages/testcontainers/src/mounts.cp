// Container mount definitions: bind, volume, and tmpfs (src/core/mounts.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { TcErr } from "./error.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub enum MountType: u8 {
    Bind,
    Volume,
    Tmpfs,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Bind => "bind",
            .Volume => "volume",
            .Tmpfs => "tmpfs",
        };
    }

    pub static fn parse(s: []const u8): MountType? {
        if (strEq(s, "bind")) return .Bind;
        if (strEq(s, "volume")) return .Volume;
        if (strEq(s, "tmpfs")) return .Tmpfs;
        return null;
    }
}

pub enum AccessMode: u8 {
    ReadOnly,
    ReadWrite,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .ReadOnly => "ro",
            .ReadWrite => "rw",
        };
    }

    pub fn isReadOnly(): bool {
        return _ == .ReadOnly;
    }
}

pub enum BindPropagation: u8 {
    Private,
    RPrivate,
    Shared,
    RShared,
    Slave,
    RSlave,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Private => "private",
            .RPrivate => "rprivate",
            .Shared => "shared",
            .RShared => "rshared",
            .Slave => "slave",
            .RSlave => "rslave",
        };
    }
}

/// Options specific to `tmpfs` mounts (src/core/mounts.rs `MountTmpfsOptions`).
pub struct MountTmpfsOptions {
    size_bytes: i64? = null,
    mode: u32? = null,

    pub static fn init(): MountTmpfsOptions {
        return MountTmpfsOptions{};
    }

    pub fn withSizeBytes(*_, size_bytes: i64): *MountTmpfsOptions {
        _.size_bytes = size_bytes;
        return _;
    }

    pub fn withMode(*_, mode: u32): *MountTmpfsOptions {
        _.mode = mode;
        return _;
    }
}

/// Docker mount specification supporting bind, named volume, and tmpfs mounts.
pub struct Mount {
    mount_type: MountType = .Bind,
    source: ([]u8)? = null,
    target: ([]u8)? = null,
    access_mode: AccessMode = .ReadWrite,
    propagation: BindPropagation? = null,
    tmpfs_options: MountTmpfsOptions? = null,
    consistency: ([]u8)? = null,

    pub static fn bindMount(alloc: std.mem.Allocator, host_path: []const u8, container_path: []const u8): Mount! {
        const src = dupeBytes(alloc, host_path)?;
        errdefer freeBytes(alloc, src);
        return Mount{
            mount_type: .Bind,
            source: src,
            target: dupeBytes(alloc, container_path)?,
            access_mode: .ReadWrite,
        };
    }

    pub static fn volumeMount(alloc: std.mem.Allocator, volume_name: []const u8, container_path: []const u8): Mount! {
        const src = dupeBytes(alloc, volume_name)?;
        errdefer freeBytes(alloc, src);
        return Mount{
            mount_type: .Volume,
            source: src,
            target: dupeBytes(alloc, container_path)?,
            access_mode: .ReadWrite,
        };
    }

    pub static fn tmpfsMount(alloc: std.mem.Allocator, container_path: []const u8): Mount! {
        return Mount{
            mount_type: .Tmpfs,
            source: null,
            target: dupeBytes(alloc, container_path)?,
            access_mode: .ReadWrite,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (s := _.source) { freeBytes(alloc, s); _.source = null; }
        if (t := _.target) { freeBytes(alloc, t); _.target = null; }
        if (c := _.consistency) { freeBytes(alloc, c); _.consistency = null; }
    }

    pub fn clone(alloc: std.mem.Allocator): Mount! {
        let out = Mount{
            mount_type: _.mount_type,
            access_mode: _.access_mode,
            propagation: _.propagation,
            tmpfs_options: _.tmpfs_options,
        };
        errdefer out.deinit(alloc);
        if (s := _.source) out.source = dupeBytes(alloc, s)?;
        if (t := _.target) out.target = dupeBytes(alloc, t)?;
        if (c := _.consistency) out.consistency = dupeBytes(alloc, c)?;
        return out;
    }

    pub fn withAccessMode(*_, mode: AccessMode): *Mount {
        _.access_mode = mode;
        return _;
    }

    pub fn withReadOnly(*_): *Mount {
        _.access_mode = .ReadOnly;
        return _;
    }

    pub fn withPropagation(*_, prop: BindPropagation): *Mount {
        _.propagation = prop;
        return _;
    }

    pub fn withTmpfsOptions(*_, opts: MountTmpfsOptions): *Mount {
        _.tmpfs_options = opts;
        return _;
    }

    pub fn validate(): !void {
        const tgt = _.target orelse return TcErr.InvalidMount;
        if (tgt.len == 0 || tgt[0] != '/') return TcErr.InvalidMount;
        if (_.mount_type == .Bind || _.mount_type == .Volume) {
            const src = _.source orelse return TcErr.InvalidMount;
            if (src.len == 0) return TcErr.InvalidMount;
        }
    }

    /// Format as Docker Engine API JSON mount object.
    pub fn toDockerJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        const tgt = _.target orelse "";
        const head = std.fmt.allocPrint(alloc, "{{\"Type\":\"{s}\",\"Target\":\"{s}\",\"ReadOnly\":{s}", .{
            _.mount_type.asStr(),
            tgt,
            if (_.access_mode.isReadOnly()) "true" else "false",
        })?;
        defer freeBytes(alloc, head);
        buf.appendSlice(head)?;
        if (src := _.source) {
            const sp = std.fmt.allocPrint(alloc, ",\"Source\":\"{s}\"", .{src})?;
            defer freeBytes(alloc, sp);
            buf.appendSlice(sp)?;
        }
        if (opts := _.tmpfs_options) {
            if (sb := opts.size_bytes) {
                const tp = std.fmt.allocPrint(alloc, ",\"TmpfsOptions\":{{\"SizeBytes\":{d}}}", .{sb})?;
                defer freeBytes(alloc, tp);
                buf.appendSlice(tp)?;
            }
        }
        buf.appendByte('}')?;
        return buf.toOwnedSlice();
    }

    /// Format as `--mount` CLI flag value (`type=bind,source=...,target=...,readonly`).
    pub fn formatCliMount(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        const tgt = _.target orelse "";
        const p1 = std.fmt.allocPrint(alloc, "type={s}", .{_.mount_type.asStr()})?;
        defer freeBytes(alloc, p1);
        buf.appendSlice(p1)?;
        if (src := _.source) {
            const p2 = std.fmt.allocPrint(alloc, ",source={s}", .{src})?;
            defer freeBytes(alloc, p2);
            buf.appendSlice(p2)?;
        }
        const p3 = std.fmt.allocPrint(alloc, ",target={s}", .{tgt})?;
        defer freeBytes(alloc, p3);
        buf.appendSlice(p3)?;
        if (_.access_mode.isReadOnly()) {
            buf.appendSlice(",readonly")?;
        }
        return buf.toOwnedSlice();
    }
}
