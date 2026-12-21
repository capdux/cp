// Capability-confined incremental directory synchronization engine (planDirSync & executeDirSync).
const std = @import("std");
import {
    CapIoError,
    CopyOptions,
    DirDiff,
    DirDiffKind,
    DirSnapshot,
    computeDirDiff,
    copyWithOptions,
} from "cap-primitives";
import { Dir } from "./fs_dir.cp";

/// Synchronization action planned between a source `Dir` and a destination `Dir`.
pub const SyncActionKind = enum(u8) {
    create_dir,
    copy_file,
    update_file,
    delete_entry,
};

pub struct SyncAction {
    rel_path: []u8;
    kind: SyncActionKind;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rel_path); }
    }

    pub fn relPath(): []const u8 {
        return _.rel_path;
    }
}

/// Options controlling directory mirroring between two capability `Dir` handles.
pub struct SyncOptions {
    delete_extraneous: bool = false;
    preserve_permissions: bool = true;
    dry_run: bool = false;

    pub static fn mirror(): SyncOptions {
        return .{
            .delete_extraneous = true,
            .preserve_permissions = true,
            .dry_run = false,
        };
    }

    pub static fn additive(): SyncOptions {
        return .{
            .delete_extraneous = false,
            .preserve_permissions = true,
            .dry_run = false,
        };
    }
}

/// Planned sequence of actions to synchronize `src` into `dst`.
pub struct SyncPlan {
    allocator: std.mem.Allocator;
    actions: std.ArrayListUnmanaged(SyncAction);

    pub static fn init(allocator: std.mem.Allocator): SyncPlan {
        return .{
            .allocator = allocator,
            .actions = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.actions.items.len) {
            _.actions.items[i].deinit(_.allocator);
            i += 1;
        }
        _.actions.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.actions.items.len;
    }

    pub fn isEmpty(): bool {
        return _.actions.items.len == 0;
    }

    pub fn countByKind(kind: SyncActionKind): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.actions.items.len) {
            if (_.actions.items[i].kind == kind) c += 1;
            i += 1;
        }
        return c;
    }
}

/// Execution summary returned by `executeDirSync`.
pub struct SyncReport {
    dirs_created: u64 = 0;
    files_copied: u64 = 0;
    files_updated: u64 = 0;
    entries_deleted: u64 = 0;
    bytes_transferred: u64 = 0;
}

/// Compute a `SyncPlan` to bring `dst_dir` in sync with `src_dir` using content hashes.
pub fn planDirSync(
    allocator: std.mem.Allocator,
    src_dir: Dir,
    dst_dir: Dir,
    opts: SyncOptions,
): SyncPlan! {
    let src_snap = try DirSnapshot.capture(allocator, src_dir.innerHandle(), ".", true);
    defer src_snap.deinit();

    let dst_snap = try DirSnapshot.capture(allocator, dst_dir.innerHandle(), ".", true);
    defer dst_snap.deinit();

    let plan = SyncPlan.init(allocator);
    errdefer plan.deinit();

    // 1. Entries present in src that are missing or modified in dst.
    let i: usize = 0;
    while (i < src_snap.entries.items.len) {
        const s = src_snap.entries.items[i];
        if (d := dst_snap.find(s.rel_path)) {
            if (s.file_type.isFile() && (!d.file_type.isFile() || s.size != d.size || s.content_hash != d.content_hash)) {
                try plan.actions.append(allocator, .{
                    .rel_path = try unsafe { allocator.dupe(u8, s.rel_path) },
                    .kind = .update_file,
                });
            }
        } else {
            if (s.file_type.isDir()) {
                try plan.actions.append(allocator, .{
                    .rel_path = try unsafe { allocator.dupe(u8, s.rel_path) },
                    .kind = .create_dir,
                });
            } else if (s.file_type.isFile()) {
                try plan.actions.append(allocator, .{
                    .rel_path = try unsafe { allocator.dupe(u8, s.rel_path) },
                    .kind = .copy_file,
                });
            }
        }
        i += 1;
    }

    // 2. Extraneous entries in dst when delete_extraneous is enabled.
    if (opts.delete_extraneous) {
        let j: usize = 0;
        while (j < dst_snap.entries.items.len) {
            const d = dst_snap.entries.items[j];
            if (src_snap.find(d.rel_path) == null) {
                try plan.actions.append(allocator, .{
                    .rel_path = try unsafe { allocator.dupe(u8, d.rel_path) },
                    .kind = .delete_entry,
                });
            }
            j += 1;
        }
    }

    return plan;
}

/// Execute a previously computed `SyncPlan` strictly within the two capability `Dir` handles.
pub fn executeDirSync(
    allocator: std.mem.Allocator,
    src_dir: Dir,
    dst_dir: Dir,
    plan: *const SyncPlan,
    opts: SyncOptions,
): SyncReport! {
    let report: SyncReport = .{};
    if (opts.dry_run) {
        return report;
    }

    let copy_opts = CopyOptions.defaultOptions();
    copy_opts.preserve_permissions = opts.preserve_permissions;

    // Pass 1: create directories.
    let i: usize = 0;
    while (i < plan.actions.items.len) {
        const act = plan.actions.items[i];
        if (act.kind == .create_dir) {
            try dst_dir.createDirAll(act.rel_path);
            report.dirs_created += 1;
        }
        i += 1;
    }

    // Pass 2: copy / update files.
    let j: usize = 0;
    while (j < plan.actions.items.len) {
        const act = plan.actions.items[j];
        if (act.kind == .copy_file || act.kind == .update_file) {
            if (slash := std.mem.lastIndexOfScalar(u8, act.rel_path, '/')) {
                try dst_dir.createDirAll(act.rel_path[0..slash]);
            }
            const st = try copyWithOptions(allocator, src_dir.innerHandle(), act.rel_path, dst_dir.innerHandle(), act.rel_path, copy_opts);
            report.bytes_transferred += st.bytes_copied;
            if (act.kind == .copy_file) {
                report.files_copied += 1;
            } else {
                report.files_updated += 1;
            }
        }
        j += 1;
    }

    // Pass 3: delete extraneous files/dirs.
    let k: usize = 0;
    while (k < plan.actions.items.len) {
        const act = plan.actions.items[k];
        if (act.kind == .delete_entry) {
            if (dst_dir.isDir(act.rel_path)) {
                dst_dir.removeDirAll(act.rel_path) catch {};
            } else if (dst_dir.exists(act.rel_path)) {
                dst_dir.removeFile(act.rel_path) catch {};
            }
            report.entries_deleted += 1;
        }
        k += 1;
    }

    return report;
}
