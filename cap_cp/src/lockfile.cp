// cap_cp/src/lockfile.cp
// Deterministic `cap.lock` reader, writer & `--frozen-lockfile` verifier (Strict-RAII, 0 leaks).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import { joinPath2, readFileOwned } from "./fastfs.cp";

pub err LockfileError {
    OutOfMemory,
    IoFailed,
    InvalidJson,
    FrozenLockfileMismatch,
}

pub struct LockEntry {
    pub name: OwnedBytes,
    pub version: OwnedBytes,
    pub resolved: OwnedBytes,
    pub integrity: OwnedBytes,

    ~init() {
        _.name.~init();
        _.version.~init();
        _.resolved.~init();
        _.integrity.~init();
    }
}

pub struct CapLockfile {
    pub lockfile_version: u32,
    pub entries: ManagedVec<LockEntry>,

    pub static fn init(alloc: std.mem.Allocator): CapLockfile {
        return CapLockfile{
            lockfile_version: 2,
            entries: ManagedVec<LockEntry>.init(alloc),
        };
    }

    ~init() {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].~init();
        }
        _.entries.~init();
    }

    pub fn findIdx(pkg_name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].name.asSlice(), pkg_name)) return i;
        }
        return null;
    }

    pub fn upsert(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        version: []const u8,
        resolved: []const u8,
        integrity: []const u8,
    ): void!LockfileError {
        if (idx := _.findIdx(name)) {
            let e = &_.entries.items[idx];
            e.version.~init();
            e.resolved.~init();
            e.integrity.~init();
            e.version = cloneBytes(alloc, version)?;
            e.resolved = cloneBytes(alloc, resolved)?;
            e.integrity = cloneBytes(alloc, integrity)?;
            return;
        }
        let entry = LockEntry{
            name: cloneBytes(alloc, name)?,
            version: cloneBytes(alloc, version)?,
            resolved: cloneBytes(alloc, resolved)?,
            integrity: cloneBytes(alloc, integrity)?,
        };
        _.entries.push(move entry) catch return LockfileError.OutOfMemory;
    }
}

fn cloneBytes(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!LockfileError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return LockfileError.OutOfMemory;
    return out;
}

pub fn loadLockfile(alloc: std.mem.Allocator, project_root: []const u8): CapLockfile!LockfileError {
    let lk = CapLockfile.init(alloc);
    const path = joinPath2(alloc, project_root, "cap.lock") catch return LockfileError.OutOfMemory;
    if (!exists(path.asSlice())) return lk;

    const raw = readFileOwned(alloc, path.asSlice()) catch return LockfileError.IoFailed;
    const parsed = std.json.parseFromSlice(std.json.Value, alloc, raw.asSlice(), .{}) catch {
        return LockfileError.InvalidJson;
    };
    defer parsed.deinit();

    if (parsed.value != .object) return LockfileError.InvalidJson;
    const root = parsed.value.object;
    if (pkgs_val := root.get("packages")) {
        if (pkgs_val == .object) {
            let it = pkgs_val.object.iterator();
            while (kv := it.next()) {
                if (kv.value_ptr.* != .object) continue;
                const obj = kv.value_ptr.*.object;
                let ver: []const u8 = "0.0.0";
                let res: []const u8 = "";
                let integ: []const u8 = "";
                if (v := obj.get("version")) {
                    if (v == .string) ver = v.string;
                }
                if (v := obj.get("resolved")) {
                    if (v == .string) res = v.string;
                }
                if (v := obj.get("integrity")) {
                    if (v == .string) integ = v.string;
                }
                lk.upsert(alloc, kv.key_ptr.*, ver, res, integ)?;
            }
        }
    }
    return lk;
}

pub fn saveLockfile(alloc: std.mem.Allocator, project_root: []const u8, lk: &CapLockfile): void!LockfileError {
    const path = joinPath2(alloc, project_root, "cap.lock") catch return LockfileError.OutOfMemory;
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{{\n  \"lockfileVersion\": {d},\n  \"packages\": {{\n", .{lk.lockfile_version}) catch {
        return LockfileError.OutOfMemory;
    };

    let i: usize = 0;
    while (i < lk.entries.items.len) : (i += 1) {
        const e = &lk.entries.items[i];
        out.appendFmt(
            "    \"{s}\": {{ \"version\": \"{s}\", \"resolved\": \"{s}\", \"integrity\": \"{s}\" }}",
            .{ e.name.asSlice(), e.version.asSlice(), e.resolved.asSlice(), e.integrity.asSlice() },
        ) catch return LockfileError.OutOfMemory;
        if (i + 1 < lk.entries.items.len) {
            out.appendSlice(",\n") catch return LockfileError.OutOfMemory;
        } else {
            out.appendByte('\n') catch return LockfileError.OutOfMemory;
        }
    }
    out.appendSlice("  }\n}\n") catch return LockfileError.OutOfMemory;
    writeFileSync(path.asSlice(), out.asSlice());
}

/// Checks whether two lockfiles have identical package sets and resolved targets (for `--frozen-lockfile`).
pub fn verifyFrozenMatch(existing: &CapLockfile, computed: &CapLockfile): void!LockfileError {
    if (existing.entries.items.len != computed.entries.items.len) {
        return LockfileError.FrozenLockfileMismatch;
    }
    let i: usize = 0;
    while (i < computed.entries.items.len) : (i += 1) {
        const c = &computed.entries.items[i];
        const idx = existing.findIdx(c.name.asSlice()) ?? return LockfileError.FrozenLockfileMismatch;
        const ex = &existing.entries.items[idx];
        if (!std.mem.eql(u8, ex.version.asSlice(), c.version.asSlice())) {
            return LockfileError.FrozenLockfileMismatch;
        }
        if (!std.mem.eql(u8, ex.resolved.asSlice(), c.resolved.asSlice())) {
            return LockfileError.FrozenLockfileMismatch;
        }
    }
}
