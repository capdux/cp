// Linux openat2(2) RESOLVE_* policy engine, mount-boundary checker, magic-link detector,
// and step-by-step resolution audit trace (mirrors src/rustix/linux/fs/open_impl.rs).
const std = @import("std");
import { ManagedVec } from "cap:col";

import { CapIoError } from "./errors.cp";
import { FollowSymlinks, OpenOptions } from "./fs_types.cp";
import { MAX_SYMLINK_EXPANSIONS, PathComponentIter, containsNullByte, isAbsolutePath } from "./path_sandbox.cp";
import { OFlags, OpenHow, ResolveFlags, computeOFlags } from "./posix_flags.cp";

/// Filesystem mount table entry used to enforce `RESOLVE_NO_XDEV` and detect procfs magic-links.
pub struct MountEntry {
    mount_point: []u8;
    fs_type: []u8;
    dev_id: u64;
    read_only: bool;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.mount_point); }
        unsafe { allocator.free(_.fs_type); }
    }

    pub fn isProcfs(): bool {
        return std.mem.eql(u8, _.fs_type, "proc");
    }

    pub fn isSysfs(): bool {
        return std.mem.eql(u8, _.fs_type, "sysfs");
    }
}

/// Virtual mount table for validating cross-device (`RESOLVE_NO_XDEV`) and magic-link (`RESOLVE_NO_MAGICLINKS`) rules.
pub struct MountTable {
    allocator: std.mem.Allocator;
    mounts: std.ArrayListUnmanaged(MountEntry);

    pub static fn init(allocator: std.mem.Allocator): MountTable {
        return .{
            .allocator = allocator,
            .mounts = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.mounts.items.len) {
            _.mounts.items[i].deinit(_.allocator);
            i += 1;
        }
        _.mounts.deinit(_.allocator);
    }

    pub fn addMount(*_, mount_point: []const u8, fs_type: []const u8, dev_id: u64, read_only: bool): void! {
        const mp = try unsafe { _.allocator.dupe(u8, mount_point) };
        errdefer { unsafe { _.allocator.free(mp); } }
        const ft = try unsafe { _.allocator.dupe(u8, fs_type) };
        errdefer { unsafe { _.allocator.free(ft); } }
        try _.mounts.append(_.allocator, .{
            .mount_point = mp,
            .fs_type = ft,
            .dev_id = dev_id,
            .read_only = read_only,
        });
    }

    /// Find the deepest mount point covering `abs_path`.
    pub fn findMount(abs_path: []const u8): MountEntry? {
        let best: MountEntry? = null;
        let best_len: usize = 0;
        let i: usize = 0;
        while (i < _.mounts.items.len) {
            const m = _.mounts.items[i];
            if (std.mem.startsWith(u8, abs_path, m.mount_point)) {
                const ok = std.mem.eql(u8, m.mount_point, "/") ||
                    abs_path.len == m.mount_point.len ||
                    abs_path[m.mount_point.len] == '/';
                if (ok && m.mount_point.len >= best_len) {
                    best = m;
                    best_len = m.mount_point.len;
                }
            }
            i += 1;
        }
        return best;
    }

    pub fn count(): usize {
        return _.mounts.items.len;
    }
}

/// Detect Linux procfs "magic-link" paths (such as `/proc/self/fd/3`, `/proc/1234/root`, `/proc/1234/cwd`, `/proc/1234/exe`).
pub fn isProcMagicLink(abs_path: []const u8): bool {
    if (!std.mem.startsWith(u8, abs_path, "/proc/")) {
        return false;
    }
    const rest = abs_path[6..];
    const slash = std.mem.indexOfScalar(u8, rest, '/') orelse return false;
    const pid_seg = rest[0..slash];
    let valid_pid = std.mem.eql(u8, pid_seg, "self") || std.mem.eql(u8, pid_seg, "thread-self");
    if (!valid_pid && pid_seg.len > 0) {
        valid_pid = true;
        let i: usize = 0;
        while (i < pid_seg.len) {
            if (pid_seg[i] < '0' || pid_seg[i] > '9') {
                valid_pid = false;
                break;
            }
            i += 1;
        }
    }
    if (!valid_pid) {
        return false;
    }
    const tail = rest[slash + 1..];
    if (std.mem.eql(u8, tail, "root") || std.mem.eql(u8, tail, "cwd") || std.mem.eql(u8, tail, "exe")) {
        return true;
    }
    if (std.mem.startsWith(u8, tail, "fd/") || std.mem.startsWith(u8, tail, "map_files/")) {
        return true;
    }
    return false;
}

/// Single recorded step inside an `OpenAt2Plan` resolution trace.
pub const ResolutionStepKind = enum(u8) {
    enter_component,
    pop_parent,
    stay_current,
    clamp_in_root,
    reject_escape,
    reject_magiclink,
    reject_xdev,
    reject_symlink,
};

pub struct ResolutionTraceStep {
    kind: ResolutionStepKind;
    component: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.component); }
    }
}

/// Full outcome of evaluating a path against `OpenHow` (`RESOLVE_BENEATH`, `RESOLVE_IN_ROOT`, `RESOLVE_NO_XDEV`, `RESOLVE_NO_MAGICLINKS`).
pub struct OpenAt2Evaluation {
    allocator: std.mem.Allocator;
    resolved_rel: []u8;
    effective_how: OpenHow;
    steps: std.ArrayListUnmanaged(ResolutionTraceStep);

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.resolved_rel); }
        let i: usize = 0;
        while (i < _.steps.items.len) {
            _.steps.items[i].deinit(_.allocator);
            i += 1;
        }
        _.steps.deinit(_.allocator);
    }

    pub fn resolvedPath(): []const u8 {
        return _.resolved_rel;
    }

    pub fn stepCount(): usize {
        return _.steps.items.len;
    }
}

/// Evaluate `rel_path` against Linux `openat2(2)` `ResolveFlags` rules, optionally checking `mounts`
/// for `RESOLVE_NO_XDEV` and `RESOLVE_NO_MAGICLINKS`.
pub fn evaluateOpenAt2(
    allocator: std.mem.Allocator,
    root_abs: []const u8,
    rel_path: []const u8,
    opts: OpenOptions,
    resolve_flags: ResolveFlags,
    mounts: (*const MountTable)?,
): OpenAt2Evaluation! {
    if (containsNullByte(rel_path)) {
        return CapIoError.NullByteInPath;
    }
    if (rel_path.len == 0) {
        return CapIoError.InvalidInput;
    }

    const oflags = try computeOFlags(opts);
    const how = OpenHow.init(oflags, opts.mode, resolve_flags);
    if (!how.isValid()) {
        return CapIoError.InvalidInput;
    }

    const in_root = resolve_flags.contains(ResolveFlags.IN_ROOT);
    const beneath = resolve_flags.contains(ResolveFlags.BENEATH);
    const no_xdev = resolve_flags.contains(ResolveFlags.NO_XDEV);
    const no_magic = resolve_flags.contains(ResolveFlags.NO_MAGICLINKS);

    if (beneath && in_root) {
        // Linux openat2 rejects combining RESOLVE_BENEATH with RESOLVE_IN_ROOT (EINVAL).
        return CapIoError.InvalidInput;
    }

    if (isAbsolutePath(rel_path) && beneath) {
        return CapIoError.EscapeAttempt;
    }

    let root_dev: u64? = null;
    if (mt := mounts) {
        if (rm := mt.findMount(root_abs)) {
            root_dev = rm.dev_id;
        }
    }

    let stack = ManagedVec<[]const u8>.init(allocator);

    let steps = ManagedVec<ResolutionTraceStep>.init(allocator);
    errdefer {
        let i: usize = 0;
        while (i < steps.items.len) {
            steps.items[i].deinit(allocator);
            i += 1;
        }
        steps.deinit();
    }

    let iter = PathComponentIter.init(rel_path);
    while (comp := iter.next()) {
        switch (comp) {
            .root_dir => {
                if (in_root) {
                    stack.clearRetainingCapacity();
                    const seg = try unsafe { allocator.dupe(u8, "/") };
                    try steps.push(.{ .kind = .clamp_in_root, .component = seg });
                } else {
                    return CapIoError.EscapeAttempt;
                }
            },
            .cur_dir => {
                const seg = try unsafe { allocator.dupe(u8, ".") };
                try steps.push(.{ .kind = .stay_current, .component = seg });
            },
            .parent_dir => {
                if (stack.items.len == 0) {
                    if (in_root) {
                        const seg = try unsafe { allocator.dupe(u8, "..") };
                        try steps.push(.{ .kind = .clamp_in_root, .component = seg });
                    } else {
                        return CapIoError.EscapeAttempt;
                    }
                } else {
                    * = stack.pop();
                    const seg = try unsafe { allocator.dupe(u8, "..") };
                    try steps.push(.{ .kind = .pop_parent, .component = seg });
                }
            },
            .normal => |name| {
                try stack.push(name);
                const seg = try unsafe { allocator.dupe(u8, name) };
                try steps.push(.{ .kind = .enter_component, .component = seg });

                // Reconstruct candidate absolute path for mount & magic-link checks.
                if (no_xdev || no_magic) {
                    const cand = try joinStackWithRoot(allocator, root_abs, stack.items);
                    defer { unsafe { allocator.free(cand); } }
                    if (no_magic && isProcMagicLink(cand)) {
                        return CapIoError.CrossesDevices;
                    }
                    if (no_xdev) {
                        if (mt := mounts) {
                            if (rdev := root_dev) {
                                if (cm := mt.findMount(cand)) {
                                    if (cm.dev_id != rdev) {
                                        return CapIoError.CrossesDevices;
                                    }
                                }
                            }
                        }
                    }
                }
            },
        }
    }

    const rel_out = try joinStackRel(allocator, stack.items);
    return .{
        .allocator = allocator,
        .resolved_rel = rel_out,
        .effective_how = how,
        .steps = steps,
    };
}

fn joinStackRel(allocator: std.mem.Allocator, items: []const []const u8): ([]u8)! {
    if (items.len == 0) {
        return unsafe { allocator.dupe(u8, ".") };
    }
    let total: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) total += 1;
        total += items[i].len;
        i += 1;
    }
    let out = try unsafe { allocator.alloc(u8, total) };
    let cur: usize = 0;
    let j: usize = 0;
    while (j < items.len) {
        if (j > 0) {
            out[cur] = '/';
            cur += 1;
        }
        @memcpy(out[cur..cur + items[j].len], items[j]);
        cur += items[j].len;
        j += 1;
    }
    return out;
}

fn joinStackWithRoot(allocator: std.mem.Allocator, root_abs: []const u8, items: []const []const u8): ([]u8)! {
    const rel = try joinStackRel(allocator, items);
    defer { unsafe { allocator.free(rel); } }
    if (std.mem.eql(u8, rel, ".")) {
        return unsafe { allocator.dupe(u8, root_abs) };
    }
    if (std.mem.eql(u8, root_abs, "/")) {
        return std.fmt.allocPrint(allocator, "/{s}", .{rel});
    }
    return std.fmt.allocPrint(allocator, "{s}/{s}", .{ root_abs, rel });
}
