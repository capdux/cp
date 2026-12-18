// cap/test/testPkgGixRevwalk.cp — Tests for gix-revwalk package
const std = @import("std");
import { test, expect } from "cap:test";
import { Kind as HashKind, Oid, ObjectId } from "gix-hash";
import {
    PriorityQueue,
    ObjectKind,
    FoundObject,
    ObjectFinder,
    Graph,
    RevwalkError,
    SecondsSinceUnixEpoch,
    parseRawCommitterTimestamp,
} from "gix-revwalk";

struct MemOdbEntry {
    pub id: ObjectId,
    pub body: []const u8,
}

struct MemOdb {
    pub entries: []const MemOdbEntry,
}

fn memFindFn(raw_ctx: *anyopaque, id: Oid, buf: *std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject? {
    const odb: *const MemOdb = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    for (entry of odb.entries) {
        if (entry.id.asOid().eql(id)) {
            buf.appendSlice(alloc, entry.body) catch return null;
            return FoundObject { kind: ObjectKind.Commit, object_hash: HashKind.Sha1 };
        }
    }
    return null;
}

fn makeTestId(hex: []const u8): ObjectId {
    return ObjectId.fromHex(hex).value;
}

fn markSeen(_ctx: *anyopaque, val: *u32) {
    val.* += 1;
}

fn newParentFlag(_ctx: *anyopaque, _pid: ObjectId, ts: SecondsSinceUnixEpoch): u32 {
    return @as(u32, @intCast(ts));
}

fn bumpParentFlag(_ctx: *anyopaque, _pid: ObjectId, val: *u32) {
    val.* += 100;
}

test("gix-revwalk PriorityQueue max-heap ordering and operations", () => {
    const alloc = std.testing.allocator;
    let pq = PriorityQueue(i64, u32).new();
    defer pq.deinit(alloc);

    expect(pq.isEmpty()).toBe(true);
    pq.insert(alloc, 100, 1) catch @panic("oom");
    pq.insert(alloc, 500, 5) catch @panic("oom");
    pq.insert(alloc, 300, 3) catch @panic("oom");
    pq.insert(alloc, 200, 2) catch @panic("oom");
    pq.insert(alloc, 400, 4) catch @panic("oom");

    expect(pq.len()).toBe(5);
    expect(pq.peek().?.key).toBe(500);
    expect(pq.peek().?.value).toBe(5);

    let copy = pq.clone(alloc) catch @panic("oom");
    defer copy.deinit(alloc);
    expect(copy.len()).toBe(5);

    expect(pq.popValue().?).toBe(5);
    expect(pq.popValue().?).toBe(4);
    expect(pq.pop().?.key).toBe(300);
    expect(pq.popValue().?).toBe(2);
    expect(pq.popValue().?).toBe(1);
    expect(pq.pop() == null).toBe(true);
    expect(pq.isEmpty()).toBe(true);

    copy.clear();
    expect(copy.isEmpty()).toBe(true);
});

test("gix-revwalk Graph lookup, LazyCommit, toOwned, and insertParents", () => {
    const alloc = std.testing.allocator;

    const hex0 = "1111111111111111111111111111111111111111";
    const hex1 = "2222222222222222222222222222222222222222";
    const hex2 = "3333333333333333333333333333333333333333";

    const id0 = makeTestId(hex0);
    const id1 = makeTestId(hex1);
    const id2 = makeTestId(hex2);

    const body0 = "tree 0000000000000000000000000000000000000001\nauthor A <a@b> 1000 +0000\ncommitter A <a@b> 1000 +0000\n\nroot\n";
    const body1 = "tree 0000000000000000000000000000000000000001\nparent 1111111111111111111111111111111111111111\nauthor A <a@b> 2000 +0000\ncommitter A <a@b> 2000 +0000\n\nc1\n";
    const body2 = "tree 0000000000000000000000000000000000000001\nparent 2222222222222222222222222222222222222222\nparent 1111111111111111111111111111111111111111\nauthor A <a@b> 3000 +0000\ncommitter A <a@b> 3000 +0000\n\nmerge\n";

    let entries: [3]MemOdbEntry = [
        MemOdbEntry { id: id0, body: body0 },
        MemOdbEntry { id: id1, body: body1 },
        MemOdbEntry { id: id2, body: body2 },
    ];
    let odb = MemOdb { entries: &entries };
    const finder = ObjectFinder { ctx: unsafe { @ptrCast(&odb) }, find_fn: memFindFn };

    let g = Graph(u32).new(finder, null);
    defer g.deinit(alloc);

    // Raw timestamp parser
    switch (parseRawCommitterTimestamp(body2)) {
        .ok => |ts| expect(ts).toBe(3000),
        .err => expect(false).toBe(true),
    }

    // Lookup merge commit and convert toOwned
    switch (g.lookup(alloc, id2.asOid())) {
        .ok => |lazy| {
            let owned = lazy.toOwned(u32, alloc, 42) catch @panic("toOwned failed");
            defer owned.deinit(alloc);
            expect(owned.commit_time).toBe(3000);
            expect(owned.parents.items.len).toBe(2);
            expect(owned.parents.items[0].asOid().eql(id1.asOid())).toBe(true);
            expect(owned.parents.items[1].asOid().eql(id0.asOid())).toBe(true);
            expect(owned.data).toBe(42);
        },
        .err => expect(false).toBe(true),
    }

    // tryLookupOrInsertDefault
    let dummy: u8 = 0;
    const r = g.tryLookupOrInsertDefault(alloc, id2, 10, unsafe { @ptrCast(&dummy) }, markSeen);
    switch (r) {
        .ok => |maybe| expect(maybe != null).toBe(true),
        .err => expect(false).toBe(true),
    }
    expect(g.get(id2).?).toBe(11);

    // insertParents on id2 -> inserts id1 (ts=2000) and id0 (ts=1000)
    const err = g.insertParents(alloc, id2.asOid(), unsafe { @ptrCast(&dummy) }, newParentFlag, bumpParentFlag, false);
    expect(err == RevwalkError.None).toBe(true);
    expect(g.len()).toBe(3);
    expect(g.get(id1).?).toBe(2000);
    expect(g.get(id0).?).toBe(1000);

    // Calling insertParents again bumps existing parents by 100
    const err2 = g.insertParents(alloc, id2.asOid(), unsafe { @ptrCast(&dummy) }, newParentFlag, bumpParentFlag, true);
    expect(err2 == RevwalkError.None).toBe(true);
    expect(g.get(id1).?).toBe(2100);
    expect(g.get(id0).?).toBe(1000);

    // Detach map
    let detached = g.detach();
    defer detached.deinit(alloc);
    expect(detached.count()).toBe(3);
    expect(g.isEmpty()).toBe(true);
});
