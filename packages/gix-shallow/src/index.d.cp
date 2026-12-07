// Type definitions for CP

import { Vec } from "cap:collections";
import { exists, readFileSync, writeFileSync, remove } from "cap:fs";
import { ObjectId, Ordering } from "gix-hash";
export enum ShallowErrorKind {
    None,
    Io,
    CorruptHex,
    RemoveFailed,
    WriteFailed
}

export enum UpdateKind {
    Shallow,
    Unshallow
}

export class Update {
    kind: UpdateKind,
    id: ObjectId,
    fn shallow(id: ObjectId): Update;
    fn unshallow(id: ObjectId): Update;
    fn eql(other: Update): bool;
}

export class ReadResult {
    ok: bool,
    has_commits: bool,
    commits: []ObjectId,
    err_kind: ShallowErrorKind,
    fn deinit();
}

export fn sortObjectIds(list: &mut []ObjectId);
export fn readFromBytes(buf: &[]u8): ReadResult;
export fn read(shallow_file: string): ReadResult;
export fn applyUpdates(shallow_commits: &[]ObjectId, updates: &[]Update): []ObjectId;
export fn write(shallow_file: string, shallow_commits: &[]ObjectId, updates: &[]Update): ShallowErrorKind;
