// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/locks.rs | Synced: 2026-12-03
// Hierarchical OPFS lock table enforcing exclusive/shared access semantics
// across ancestors, descendants, and sibling paths.

import std from "std";
import { ManagedVec } from "cap:col";
import { LockMode, OpfsError } from "./types.cp";

struct LockRecord {
    owner_id: u64,
    path: []u8,
    mode: LockMode,
}

fn isPathAncestorOrEqual(ancestor: []const u8, target: []const u8): bool {
    if (std.mem.eql(u8, ancestor, "/")) return true;
    if (std.mem.eql(u8, ancestor, target)) return true;
    if (target.len > ancestor.len && std.mem.startsWith(u8, target, ancestor)) {
        return target[ancestor.len] == '/';
    }
    return false;
}

pub fn pathsOverlap(left: []const u8, right: []const u8): bool {
    return isPathAncestorOrEqual(left, right) || isPathAncestorOrEqual(right, left);
}

pub fn modesConflict(left: LockMode, right: LockMode): bool {
    if (left == LockMode.SiloedWriter && right == LockMode.SiloedWriter) return false;
    if (left == LockMode.SyncReadOnly && right == LockMode.SyncReadOnly) return false;
    if (left == LockMode.SyncReadWriteUnsafe && right == LockMode.SyncReadWriteUnsafe) return false;
    return true;
}

pub struct LockTable {
    alloc: std.mem.Allocator,
    records: ManagedVec<LockRecord> = undefined,
    next_owner_id: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator): LockTable {
        return LockTable {
            alloc: alloc,
            records: ManagedVec<LockRecord>.init(alloc),
            next_owner_id: 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            if (_.records.items[i].path.len > 0) {
                unsafe {
                    _.alloc.free(_.records.items[i].path);
                }
            }
        }
        _.records.deinit();
    }

    pub fn nextOwner(*_): u64 {
        const id = _.next_owner_id;
        _.next_owner_id += 1;
        return id;
    }

    pub fn hasConflict(owner_id: u64, virtual_path: []const u8, mode: LockMode): bool {
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            const rec = _.records.items[i];
            if (rec.owner_id != owner_id && pathsOverlap(rec.path, virtual_path) && modesConflict(rec.mode, mode)) {
                return true;
            }
        }
        return false;
    }

    pub fn acquire(*_, virtual_path: []const u8, mode: LockMode): u64! {
        const owner_id = _.nextOwner();
        if (_.hasConflict(owner_id, virtual_path, mode)) {
            return OpfsError.NoModificationAllowedError;
        }
        const dup = unsafe { _.alloc.dupe(u8, virtual_path) } catch return OpfsError.OutOfMemory;
        _.records.push(LockRecord {
            owner_id: owner_id,
            path: dup,
            mode: mode,
        }) catch {
            unsafe {
                _.alloc.free(dup);
            }
            return OpfsError.OutOfMemory;
        };
        return owner_id;
    }

    pub fn release(*_, owner_id: u64) {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (_.records.items[i].owner_id == owner_id) {
                if (_.records.items[i].path.len > 0) {
                    unsafe {
                        _.alloc.free(_.records.items[i].path);
                    }
                }
                * = _.records.swapRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn activeLockCount(): usize {
        return _.records.items.len;
    }
}
