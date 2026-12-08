// cap/test/testPkgGixTraverse.cp — Tests for gix-traverse package

const std = @import("std");
import { Kind as HashKind, Oid, ObjectId } from "gix-hash";
import { EntryMode, TreeRefIter } from "gix-object";
import {
    ObjectKind,
    FoundObject,
    ObjectFinder,
    Parents,
    CommitTimeOrder,
    SimpleSorting,
    Simple,
    TopoSorting,
    TopoBuilder,
    Location,
    Recorder,
    BreadthFirstState,
    breadthfirst,
    DepthFirstState,
    depthfirst,
} from "gix-traverse";

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

struct OdbEntry {
    pub id: ObjectId,
    pub kind: ObjectKind,
    pub body: []const u8,
}

struct MemOdb {
    pub entries: std.ArrayList(OdbEntry),
}

fn memFind(raw_ctx: *anyopaque, id: Oid, buf: *std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject? {
    const odb: *const MemOdb = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    for (e of odb.entries.items) {
        if (e.id.asOid().eql(id)) {
            buf.appendSlice(alloc, e.body) catch return null;
            return FoundObject { kind: e.kind, object_hash: HashKind.Sha1 };
        }
    }
    return null;
}

fn makeId(byte: u8): ObjectId {
    let raw: [20]u8 = undefined;
    for (i of 0..20) {
        raw[i] = byte;
    }
    return ObjectId.newSha1(raw);
}

fn makeCommitBody(
    alloc: std.mem.Allocator,
    tree: ObjectId,
    parents: []const ObjectId,
    ts: i64,
): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);
    let hex_buf: [40]u8 = undefined;
    try buf.appendSlice(alloc, "tree ");
    try buf.appendSlice(alloc, tree.hexToBuf(&hex_buf));
    try buf.append(alloc, '\n');
    for (p of parents) {
        try buf.appendSlice(alloc, "parent ");
        try buf.appendSlice(alloc, p.hexToBuf(&hex_buf));
        try buf.append(alloc, '\n');
    }
    let ts_buf: [64]u8 = undefined;
    const line = std.fmt.bufPrint(&ts_buf, "author A <a@b> {d} +0000\ncommitter A <a@b> {d} +0000\n\nmsg\n", .{ ts, ts }) catch @panic("fmt");
    try buf.appendSlice(alloc, line);
    return buf.toOwnedSlice(alloc);
}

fn appendTreeEntry(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), mode_str: []const u8, name: []const u8, id: ObjectId): !void {
    try buf.appendSlice(alloc, mode_str);
    try buf.append(alloc, ' ');
    try buf.appendSlice(alloc, name);
    try buf.append(alloc, 0);
    try buf.appendSlice(alloc, id.asSlice());
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Build sample DAG from gix-traverse docs:
    // ---1----2----4----7 <- second parent of 8
    //     \              \
    //      3----5----6----8
    const tree_root = makeId(0xAA);
    const tree_sub = makeId(0xAB);
    const blob_a = makeId(0xB1);
    const blob_b = makeId(0xB2);
    const blob_c = makeId(0xB3);

    const c1 = makeId(1);
    const c2 = makeId(2);
    const c3 = makeId(3);
    const c4 = makeId(4);
    const c5 = makeId(5);
    const c6 = makeId(6);
    const c7 = makeId(7);
    const c8 = makeId(8);

    let odb = MemOdb { entries: std.ArrayList(OdbEntry).empty };
    defer odb.entries.deinit(alloc);

    const empty_parents: [0]ObjectId = [];
    const p1: [1]ObjectId = [c1];
    const p2: [1]ObjectId = [c2];
    const p3: [1]ObjectId = [c3];
    const p4: [1]ObjectId = [c4];
    const p5: [1]ObjectId = [c5];
    const p8: [2]ObjectId = [c6, c7];

    try odb.entries.append(alloc, OdbEntry { id: c1, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &empty_parents, 100) });
    try odb.entries.append(alloc, OdbEntry { id: c2, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &p1, 200) });
    try odb.entries.append(alloc, OdbEntry { id: c3, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &p1, 300) });
    try odb.entries.append(alloc, OdbEntry { id: c4, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &p2, 400) });
    try odb.entries.append(alloc, OdbEntry { id: c5, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &p3, 500) });
    try odb.entries.append(alloc, OdbEntry { id: c6, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &p5, 600) });
    try odb.entries.append(alloc, OdbEntry { id: c7, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &p4, 700) });
    try odb.entries.append(alloc, OdbEntry { id: c8, kind: ObjectKind.Commit, body: try makeCommitBody(alloc, tree_root, &p8, 800) });

    // Build trees: root = { a.txt (blob_a), dir (tree_sub), z.txt (blob_c) }, dir = { b.txt (blob_b) }
    let sub_buf = std.ArrayList(u8).empty;
    defer sub_buf.deinit(alloc);
    try appendTreeEntry(alloc, &sub_buf, "100644", "b.txt", blob_b);

    let root_buf = std.ArrayList(u8).empty;
    defer root_buf.deinit(alloc);
    try appendTreeEntry(alloc, &root_buf, "100644", "a.txt", blob_a);
    try appendTreeEntry(alloc, &root_buf, "40000", "dir", tree_sub);
    try appendTreeEntry(alloc, &root_buf, "100644", "z.txt", blob_c);

    try odb.entries.append(alloc, OdbEntry { id: tree_root, kind: ObjectKind.Tree, body: root_buf.items });
    try odb.entries.append(alloc, OdbEntry { id: tree_sub, kind: ObjectKind.Tree, body: sub_buf.items });

    const finder = ObjectFinder { ctx: &odb, find_fn: memFind };
    const tip8: [1]ObjectId = [c8];

    // 1. Simple BreadthFirst: 8, 6, 7, 5, 4, 3, 2, 1
    let s_bfs = try Simple.init(alloc, &tip8, finder);
    defer s_bfs.deinit(alloc);
    let bfs_res = try s_bfs.collectAll(alloc);
    defer {
        for (i of 0..bfs_res.items.len) bfs_res.items[i].deinit(alloc);
        bfs_res.deinit(alloc);
    }
    assertTrue(bfs_res.items.len == 8);
    assertTrue(bfs_res.items[0].id.eql(c8));
    assertTrue(bfs_res.items[1].id.eql(c6));
    assertTrue(bfs_res.items[2].id.eql(c7));
    assertTrue(bfs_res.items[7].id.eql(c1));

    // 2. Simple ByCommitTime NewestFirst: 8, 7, 6, 5, 4, 3, 2, 1
    let s_time = try Simple.init(alloc, &tip8, finder);
    defer s_time.deinit(alloc);
    try s_time.setSorting(alloc, SimpleSorting { by_commit_time: CommitTimeOrder.NewestFirst });
    let time_res = try s_time.collectAll(alloc);
    defer {
        for (i of 0..time_res.items.len) time_res.items[i].deinit(alloc);
        time_res.deinit(alloc);
    }
    assertTrue(time_res.items.len == 8);
    assertTrue(time_res.items[0].id.eql(c8));
    assertTrue(time_res.items[1].id.eql(c7));
    assertTrue(time_res.items[2].id.eql(c6));
    assertTrue(time_res.items[7].id.eql(c1));

    // 3. Simple ByCommitTimeCutoff (cutoff = 400): 8, 7, 6, 5, 4
    let s_cut = try Simple.init(alloc, &tip8, finder);
    defer s_cut.deinit(alloc);
    try s_cut.setSorting(alloc, SimpleSorting {
        by_commit_time_cutoff: .{ .order = CommitTimeOrder.NewestFirst, .seconds = 400 },
    });
    let cut_res = try s_cut.collectAll(alloc);
    defer {
        for (i of 0..cut_res.items.len) cut_res.items[i].deinit(alloc);
        cut_res.deinit(alloc);
    }
    assertTrue(cut_res.items.len == 5);
    assertTrue(cut_res.items[4].id.eql(c4));

    // 4. Simple with Parents.First: 8, 6, 5, 3, 1
    let s_first = try Simple.init(alloc, &tip8, finder);
    defer s_first.deinit(alloc);
    s_first.setParents(Parents.First);
    let first_res = try s_first.collectAll(alloc);
    defer {
        for (i of 0..first_res.items.len) first_res.items[i].deinit(alloc);
        first_res.deinit(alloc);
    }
    assertTrue(first_res.items.len == 5);
    assertTrue(first_res.items[0].id.eql(c8));
    assertTrue(first_res.items[1].id.eql(c6));
    assertTrue(first_res.items[4].id.eql(c1));

    // 5. Simple with hide(c7): hides 7, 4, 2, 1 -> yields 8, 6, 5, 3
    let s_hide = try Simple.init(alloc, &tip8, finder);
    defer s_hide.deinit(alloc);
    const hide7: [1]ObjectId = [c7];
    try s_hide.hide(alloc, &hide7);
    let hide_res = try s_hide.collectAll(alloc);
    defer {
        for (i of 0..hide_res.items.len) hide_res.items[i].deinit(alloc);
        hide_res.deinit(alloc);
    }
    assertTrue(hide_res.items.len == 4);
    assertTrue(hide_res.items[0].id.eql(c8));
    assertTrue(hide_res.items[1].id.eql(c6));
    assertTrue(hide_res.items[2].id.eql(c5));
    assertTrue(hide_res.items[3].id.eql(c3));

    // 6. Topo TopoOrder: 8, 7, 4, 2, 6, 5, 3, 1 (no parent before children, branches not intermixed)
    let tb = TopoBuilder.init(finder);
    defer tb.deinit(alloc);
    try tb.withTips(alloc, &tip8);
    tb.setSorting(TopoSorting.TopoOrder);
    let topo = try tb.build(alloc);
    defer topo.deinit(alloc);
    let topo_res = try topo.collectAll(alloc);
    defer {
        for (i of 0..topo_res.items.len) topo_res.items[i].deinit(alloc);
        topo_res.deinit(alloc);
    }
    assertTrue(topo_res.items.len == 8);
    assertTrue(topo_res.items[0].id.eql(c8));
    assertTrue(topo_res.items[7].id.eql(c1));

    // 7. Tree breadthfirst traversal
    let bf_rec = Recorder.init();
    defer bf_rec.deinit(alloc);
    let bf_state = BreadthFirstState.init();
    defer bf_state.deinit(alloc);
    const root_iter = TreeRefIter.fromBytes(root_buf.items, HashKind.Sha1);
    try breadthfirst(alloc, root_iter, &bf_state, finder, bf_rec.asVisit());
    assertTrue(bf_rec.records.items.len == 4);
    assertTrue(std.mem.eql(u8, bf_rec.records.items[0].filepath, "a.txt"));
    assertTrue(std.mem.eql(u8, bf_rec.records.items[1].filepath, "dir"));
    assertTrue(std.mem.eql(u8, bf_rec.records.items[2].filepath, "z.txt"));
    assertTrue(std.mem.eql(u8, bf_rec.records.items[3].filepath, "dir/b.txt"));

    // 8. Tree depthfirst traversal (natural order, immediate descent into dir)
    let df_rec = Recorder.init();
    defer df_rec.deinit(alloc);
    df_rec.trackLocation(Location.Path);
    let df_state = DepthFirstState.init();
    defer df_state.deinit(alloc);
    try depthfirst(alloc, tree_root, &df_state, finder, df_rec.asVisit());
    assertTrue(df_rec.records.items.len == 4);
    assertTrue(std.mem.eql(u8, df_rec.records.items[0].filepath, "a.txt"));
    assertTrue(std.mem.eql(u8, df_rec.records.items[1].filepath, "dir"));
    assertTrue(std.mem.eql(u8, df_rec.records.items[2].filepath, "dir/b.txt"));
    assertTrue(std.mem.eql(u8, df_rec.records.items[3].filepath, "z.txt"));
    assertTrue(df_rec.records.items[1].mode.isTree());
}
