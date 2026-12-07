// cap/test/testPkgGixHashtable.cp — Tests for gix-hashtable package
import { test, expect } from "cap:test";
import { Kind, ObjectId } from "gix-hash";
import { Hasher, Builder, ObjectHashMap, HashSet, ObjectIdMap } from "gix-hashtable";

const std = @import("std");

test("gix-hashtable: Hasher and Builder pre-hashed ObjectId", () => {
    const id = ObjectId.emptyBlob(Kind.Sha1);
    let h = Hasher.init();
    h.write(id.asSlice());
    const digest = h.finish();
    expect(digest != 0).toBe(true);
    expect(Hasher.hashObjectId(id) == digest).toBe(true);

    const b = Builder.default();
    expect(b.hashOne(id.asSlice()) == digest).toBe(true);
});

test("gix-hashtable: HashMap insert, get, remove, clear", () => {
    const alloc = std.testing.allocator;
    let m = ObjectHashMap<u32>.init();
    defer m.deinit(alloc);

    const id1 = ObjectId.emptyBlob(Kind.Sha1);
    const id2 = ObjectId.emptyTree(Kind.Sha1);

    expect(m.isEmpty()).toBe(true);
    const prev1 = try m.insert(alloc, id1, 42);
    expect(prev1 == null).toBe(true);
    expect(m.len() == 1).toBe(true);
    expect(m.containsKey(id1)).toBe(true);
    expect(m.get(id1).? == 42).toBe(true);

    const prev2 = try m.insert(alloc, id1, 99);
    expect(prev2.? == 42).toBe(true);
    expect(m.get(id1).? == 99).toBe(true);

    * = try m.insert(alloc, id2, 7);
    expect(m.len() == 2).toBe(true);
    const removed = m.remove(id1);
    expect(removed.? == 99).toBe(true);
    expect(m.len() == 1).toBe(true);
    m.clear();
    expect(m.isEmpty()).toBe(true);
});

test("gix-hashtable: HashSet insert, contains, remove", () => {
    const alloc = std.testing.allocator;
    let s = HashSet.init();
    defer s.deinit(alloc);

    const id1 = ObjectId.emptyBlob(Kind.Sha1);
    const id2 = ObjectId.emptyBlob(Kind.Sha256);

    expect(try s.insert(alloc, id1)).toBe(true);
    expect(try s.insert(alloc, id1)).toBe(false);
    expect(try s.insert(alloc, id2)).toBe(true);
    expect(s.len() == 2).toBe(true);
    expect(s.contains(id1)).toBe(true);
    expect(s.contains(id2)).toBe(true);
    expect(s.remove(id1)).toBe(true);
    expect(s.contains(id1)).toBe(false);
    expect(s.len() == 1).toBe(true);
});

test("gix-hashtable: sync ObjectIdMap sharded insert and get", () => {
    const alloc = std.testing.allocator;
    let sm = ObjectIdMap<u64>.default();
    defer sm.deinit(alloc);

    const id1 = ObjectId.emptyBlob(Kind.Sha1);
    const id2 = ObjectId.emptyTree(Kind.Sha1);

    const r1 = try sm.insert(alloc, id1, 100);
    expect(r1 == null).toBe(true);
    const r2 = try sm.insert(alloc, id1, 200);
    expect(r2.? == 100).toBe(true);
    * = try sm.insert(alloc, id2, 300);

    expect(sm.get(id1).? == 200).toBe(true);
    expect(sm.get(id2).? == 300).toBe(true);
});
