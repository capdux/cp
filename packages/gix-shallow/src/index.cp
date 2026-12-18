// Source: crates.io/gix-shallow@0.16.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 132 -> CP LOC: 147 (111.4%)
// Read and write Git shallow boundary files. 1:1 port of `crates.io/gix-shallow@0.16.0`.

import { CpVec } from "cap:col";
import { exists, readFileSync, writeFileSync, remove } from "cap:fs";
import { ObjectId, Ordering } from "gix-hash";

pub enum ShallowErrorKind {
    None,
    Io,
    CorruptHex,
    RemoveFailed,
    WriteFailed,
}

pub enum UpdateKind {
    Shallow,
    Unshallow,
}

/// An instruction on how to update a shallow boundary list (`gix_shallow::Update`).
pub struct Update {
    pub kind: UpdateKind = UpdateKind.Shallow;
    pub id: ObjectId = ObjectId {};

    pub static fn shallow(id: ObjectId): Update {
        return Update { kind: UpdateKind.Shallow, id: id };
    }

    pub static fn unshallow(id: ObjectId): Update {
        return Update { kind: UpdateKind.Unshallow, id: id };
    }

    pub fn eql(other: Update): bool {
        return _.kind == other.kind && _.id.eql(other.id);
    }
}

/// Result of reading a shallow boundary file (`Ok(None)` -> `ok=true, has_commits=false`).
pub struct ReadResult {
    pub ok: bool = true;
    pub has_commits: bool = false;
    pub commits: CpVec<ObjectId> = CpVec<ObjectId>.new();
    pub err_kind: ShallowErrorKind = ShallowErrorKind.None;

    pub fn deinit(*_) {
        _.commits.deinit();
    }
}

fn sortObjectIds(list: *CpVec<ObjectId>) {
    const n = list.len;
    if (n <= 1) return;
    let i: usize = 1;
    while (i < n) {
        const key = list.get(i).?;
        let j = i;
        while (j > 0) {
            const prev = list.get(j - 1).?;
            if (prev.cmp(key) == Ordering.Greater) {
                list.set(j, prev);
                j -= 1;
            } else {
                break;
            }
        }
        list.set(j, key);
        i += 1;
    }
}

/// Parse shallow commits from raw file bytes (one hex-encoded object ID per line).
pub fn readFromBytes(buf: []const u8): ReadResult {
    let commits: CpVec<ObjectId> = CpVec<ObjectId>.new();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= buf.len) {
        const at_end = (i == buf.len);
        if (at_end || buf[i] == '\n') {
            let end = i;
            if (end > start && buf[end - 1] == '\r') end -= 1;
            if (!at_end || end > start) {
                const decoded = ObjectId.fromHex(buf[start..end]);
                if (!decoded.ok) {
                    commits.deinit();
                    return ReadResult { ok: false, has_commits: false, commits: .{}, err_kind: ShallowErrorKind.CorruptHex };
                }
                commits.push(decoded.value);
            }
            start = i + 1;
        }
        i += 1;
    }
    sortObjectIds(&commits);
    const has_any = commits.len > 0;
    return ReadResult { ok: true, has_commits: has_any, commits: commits, err_kind: ShallowErrorKind.None };
}

/// Return a sorted list of shallow commits as read from `shallow_file`.
pub fn read(shallow_file: string): ReadResult {
    if (!exists(shallow_file)) {
        return ReadResult { ok: true, has_commits: false, commits: .{}, err_kind: ShallowErrorKind.None };
    }
    return readFromBytes(readFileSync(shallow_file));
}

/// Apply `updates` to `shallow_commits` and return the resulting sorted list.
pub fn applyUpdates(shallow_commits: []const ObjectId, updates: []const Update): CpVec<ObjectId> {
    let out: CpVec<ObjectId> = CpVec<ObjectId>.new();
    for (i of 0..shallow_commits.len) out.push(shallow_commits[i]);
    for (u_idx of 0..updates.len) {
        const upd = updates[u_idx];
        switch (upd.kind) {
            UpdateKind.Shallow => out.push(upd.id),
            UpdateKind.Unshallow => {
                let kept: CpVec<ObjectId> = CpVec<ObjectId>.new();
                for (k of 0..out.len) {
                    const oid = out.get(k).?;
                    if (!oid.eql(upd.id)) kept.push(oid);
                }
                out.deinit();
                out = kept;
            },
        }
    }
    sortObjectIds(&out);
    return out;
}

/// Write `shallow_commits` to `shallow_file` after applying all `updates`.
/// If the resulting list is empty, `shallow_file` is removed.
pub fn write(shallow_file: string, shallow_commits: []const ObjectId, updates: []const Update): ShallowErrorKind {
    let commits = applyUpdates(shallow_commits, updates);
    defer commits.deinit();
    if (commits.len == 0) {
        if (exists(shallow_file)) remove(shallow_file);
        return ShallowErrorKind.None;
    }
    let buf: CpVec<u8> = CpVec<u8>.new();
    defer buf.deinit();
    for (i of 0..commits.len) {
        commits.get(i).?.writeHexTo(&buf);
        buf.push('\n');
    }
    writeFileSync(shallow_file, buf.asSlice());
    return ShallowErrorKind.None;
}
