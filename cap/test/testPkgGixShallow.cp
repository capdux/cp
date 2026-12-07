// cap/test/testPkgGixShallow.cp — Tests for gix-shallow package
import { test, expect } from "cap:test";
import { exists, remove } from "cap:fs";
import { ObjectId } from "gix-hash";
import {
    ShallowErrorKind,
    UpdateKind,
    Update,
    ReadResult,
    read,
    readFromBytes,
    applyUpdates,
    write,
} from "gix-shallow";

test("gix-shallow: read missing file returns has_commits=false", () => {
    const path = "/tmp/cp_test_gix_shallow_missing_file";
    if (exists(path)) remove(path);
    let res = read(path);
    defer res.deinit();
    expect(res.ok).toBe(true);
    expect(res.has_commits).toBe(false);
    expect(res.commits.len == 0).toBe(true);
});

test("gix-shallow: write, read, update shallow/unshallow, and remove when empty", () => {
    const path = "/tmp/cp_test_gix_shallow_boundary";
    if (exists(path)) remove(path);

    const first = ObjectId.fromHex("1111111111111111111111111111111111111111").value;
    const second = ObjectId.fromHex("2222222222222222222222222222222222222222").value;
    const third = ObjectId.fromHex("0000000000000000000000000000000000000001").value;

    const empty_ids: [0]ObjectId = [];
    const init_updates: [2]Update = [Update.shallow(second), Update.shallow(first)];
    const err1 = write(path, &empty_ids, &init_updates);
    expect(err1 == ShallowErrorKind.None).toBe(true);
    expect(exists(path)).toBe(true);

    let r1 = read(path);
    defer r1.deinit();
    expect(r1.ok).toBe(true);
    expect(r1.has_commits).toBe(true);
    expect(r1.commits.len == 2).toBe(true);
    // Sorted order: first < second
    expect(r1.commits.get(0).?.eql(first)).toBe(true);
    expect(r1.commits.get(1).?.eql(second)).toBe(true);

    // Add third and remove first
    const upd2: [2]Update = [Update.shallow(third), Update.unshallow(first)];
    const err2 = write(path, r1.commits.asSlice(), &upd2);
    expect(err2 == ShallowErrorKind.None).toBe(true);

    let r2 = read(path);
    defer r2.deinit();
    expect(r2.ok).toBe(true);
    expect(r2.commits.len == 2).toBe(true);
    expect(r2.commits.get(0).?.eql(third)).toBe(true);
    expect(r2.commits.get(1).?.eql(second)).toBe(true);

    // Unshallow remaining -> file should be removed
    const upd3: [2]Update = [Update.unshallow(third), Update.unshallow(second)];
    const err3 = write(path, r2.commits.asSlice(), &upd3);
    expect(err3 == ShallowErrorKind.None).toBe(true);
    expect(exists(path)).toBe(false);
});

test("gix-shallow: corrupt hex returns CorruptHex error", () => {
    let res = readFromBytes("not-a-valid-hex-oid\n");
    defer res.deinit();
    expect(res.ok).toBe(false);
    expect(res.err_kind == ShallowErrorKind.CorruptHex).toBe(true);
});
