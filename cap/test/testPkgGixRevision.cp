// Tests for packages/gix-revision (crates.io/gix-revision@0.53.0)
const std = @import("std");
import { ObjectId, Oid } from "../../packages/gix-hash/src/index.cp";
import {
    GraphObjectKind,
    FoundObject,
    ObjectFinder,
    Spec,
    SpecKind,
    SpecRange,
    SpecMerge,
    RevisionErrorKind,
    RecordingDelegate,
    DelegateEventKind,
    SiblingBranch,
    PeelToTag,
    parse,
    longDescribePrefix,
    shortDescribePrefix,
    Flags,
    FlaggedCommit,
    MergeBaseGraph,
    deinitMergeBaseGraph,
    mergeBase,
    isAncestor,
    octopus,
    aheadBehindCounts,
    DescribeGraph,
    NameByOidMap,
    DescribeOptions,
    describe,
} from "../../packages/gix-revision/src/index.cp";

struct FakeCommit {
    pub id: ObjectId,
    pub raw: []const u8,
}

struct FakeDb {
    pub commits: []const FakeCommit,
}

fn fakeFind(ctx: *anyopaque, id: Oid, buf: *std.ArrayList(u8), alloc: std.mem.Allocator): FoundObject? {
    const db: *const FakeDb = unsafe { @ptrCast(@alignCast(ctx)) };
    for (c of db.commits) {
        if (c.id.asOid().eql(id)) {
            buf.clearRetainingCapacity();
            buf.appendSlice(alloc, c.raw) catch return null;
            return FoundObject { kind: GraphObjectKind.Commit, data: buf.items };
        }
    }
    return null;
}

fn makeOid(hex: []const u8): ObjectId {
    const res = ObjectId.fromHex(hex);
    if (!res.ok) @panic("bad hex oid");
    return res.value;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Spec kinds & formatting
    const oid_a = makeOid("1111111111111111111111111111111111111111");
    const oid_b = makeOid("2222222222222222222222222222222222222222");
    const s_inc = Spec { Include: oid_a };
    try std.testing.expect(s_inc.kind() == SpecKind.IncludeReachable);
    const s_rng = Spec { Range: SpecRange { from: oid_a, to: oid_b } };
    try std.testing.expect(s_rng.kind() == SpecKind.RangeBetween);
    const fmt_rng = try s_rng.format(alloc);
    defer alloc.free(fmt_rng);
    try std.testing.expectEqualStrings(
        "1111111111111111111111111111111111111111..2222222222222222222222222222222222222222",
        fmt_rng,
    );

    const s_mrg = Spec { Merge: SpecMerge { theirs: oid_a, ours: oid_b } };
    try std.testing.expect(s_mrg.kind() == SpecKind.ReachableToMergeBase);
    const fmt_mrg = try s_mrg.format(alloc);
    defer alloc.free(fmt_mrg);
    try std.testing.expect(std.mem.indexOf(u8, fmt_mrg, "...") != null);

    // 2. Describe prefix helpers
    const ld = longDescribePrefix("v1.2.3-4-gabcdef0").?;
    try std.testing.expectEqualStrings("abcdef0", ld.prefix);
    switch (ld.hint) {
        .DescribeAnchor => |a| {
            try std.testing.expectEqualStrings("v1.2.3", a.ref_name);
            try std.testing.expect(a.generation == 4);
        },
        else => @panic("expected DescribeAnchor"),
    }
    const sd = shortDescribePrefix("deadbeef-dirty").?;
    try std.testing.expectEqualStrings("deadbeef", sd);

    // 3. Revspec parser tests
    let rec = RecordingDelegate.init(alloc);
    defer rec.deinit();
    let del = rec.asDelegate();

    // Simple ref + ~2 + ^1
    let err = parse(alloc, "main~2^1", &del);
    try std.testing.expect(err.isOk());
    try std.testing.expect(rec.events.items.len == 4);
    try std.testing.expect(rec.events.items[0].event_kind == DelegateEventKind.FindRef);
    try std.testing.expectEqualStrings("main", rec.events.items[0].text);
    try std.testing.expect(rec.events.items[1].event_kind == DelegateEventKind.Traverse);
    try std.testing.expect(!rec.events.items[1].traversal_is_parent);
    try std.testing.expect(rec.events.items[1].number == 2);
    try std.testing.expect(rec.events.items[2].event_kind == DelegateEventKind.Traverse);
    try std.testing.expect(rec.events.items[2].traversal_is_parent);
    try std.testing.expect(rec.events.items[2].number == 1);

    // Range `..feature` (implicit HEAD on left)
    rec.clear();
    err = parse(alloc, "..feature", &del);
    try std.testing.expect(err.isOk());
    try std.testing.expectEqualStrings("HEAD", rec.events.items[0].text);
    try std.testing.expect(rec.events.items[1].event_kind == DelegateEventKind.Kind);
    try std.testing.expect(rec.events.items[1].spec_kind == SpecKind.RangeBetween);
    try std.testing.expectEqualStrings("feature", rec.events.items[2].text);

    // Peel `v1.0^{commit}` and `:2:src/main.cp`
    rec.clear();
    err = parse(alloc, "v1.0^{commit}", &del);
    try std.testing.expect(err.isOk());
    try std.testing.expect(rec.events.items[1].event_kind == DelegateEventKind.PeelUntil);
    try std.testing.expect(rec.events.items[1].peel_tag == PeelToTag.ObjectKind);

    rec.clear();
    err = parse(alloc, ":2:src/main.cp", &del);
    try std.testing.expect(err.isOk());
    try std.testing.expect(rec.events.items[0].event_kind == DelegateEventKind.IndexLookup);
    try std.testing.expect(rec.events.items[0].stage == 2);
    try std.testing.expectEqualStrings("src/main.cp", rec.events.items[0].text);

    // Sibling branch + reflog `main@{upstream}@{0}`
    rec.clear();
    err = parse(alloc, "main@{upstream}@{0}", &del);
    try std.testing.expect(err.isOk());
    try std.testing.expect(rec.events.items[1].event_kind == DelegateEventKind.SiblingBranch);
    try std.testing.expect(rec.events.items[1].sibling == SiblingBranch.Upstream);
    try std.testing.expect(rec.events.items[2].event_kind == DelegateEventKind.Reflog);
    try std.testing.expect(rec.events.items[2].number == 0);

    // Exclusion `^main` and invalid `^a..b`
    rec.clear();
    err = parse(alloc, "^main", &del);
    try std.testing.expect(err.isOk());
    try std.testing.expect(rec.events.items[0].spec_kind == SpecKind.ExcludeReachable);

    rec.clear();
    err = parse(alloc, "^a..b", &del);
    try std.testing.expect(err.kind == RevisionErrorKind.DuplicateSpecKind);

    // 4. Commit graph: c0 <- c1 <- c2 (branch A), c1 <- c3 (branch B)
    const c0 = makeOid("0000000000000000000000000000000000000001");
    const c1 = makeOid("0000000000000000000000000000000000000002");
    const c2 = makeOid("0000000000000000000000000000000000000003");
    const c3 = makeOid("0000000000000000000000000000000000000004");

    const raw_c0 = "tree 0000000000000000000000000000000000000000\nauthor A <a@b> 100 +0000\ncommitter A <a@b> 100 +0000\n\nc0\n";
    const raw_c1 = "tree 0000000000000000000000000000000000000000\nparent 0000000000000000000000000000000000000001\nauthor A <a@b> 200 +0000\ncommitter A <a@b> 200 +0000\n\nc1\n";
    const raw_c2 = "tree 0000000000000000000000000000000000000000\nparent 0000000000000000000000000000000000000002\nauthor A <a@b> 300 +0000\ncommitter A <a@b> 300 +0000\n\nc2\n";
    const raw_c3 = "tree 0000000000000000000000000000000000000000\nparent 0000000000000000000000000000000000000002\nauthor A <a@b> 350 +0000\ncommitter A <a@b> 350 +0000\n\nc3\n";

    const fake_commits: [4]FakeCommit = [
        FakeCommit { id: c0, raw: raw_c0 },
        FakeCommit { id: c1, raw: raw_c1 },
        FakeCommit { id: c2, raw: raw_c2 },
        FakeCommit { id: c3, raw: raw_c3 },
    ];
    const db = FakeDb { commits: &fake_commits };
    const finder = ObjectFinder { ctx: unsafe { @ptrCast(@constCast(&db)) }, find_fn: fakeFind };

    let mb_graph = MergeBaseGraph.new(finder);
    defer deinitMergeBaseGraph(alloc, &mb_graph);

    const others_c3: [1]ObjectId = [c3];
    let mb_res = mergeBase(alloc, c2, &others_c3, &mb_graph);
    defer mb_res.deinit(alloc);
    try std.testing.expect(mb_res.isOk());
    try std.testing.expect(mb_res.bases.items.len == 1);
    try std.testing.expect(mb_res.bases.items[0].eql(c1));

    const anc1 = isAncestor(alloc, c0, c2, &mb_graph);
    try std.testing.expect(anc1.isOk() && anc1.is_ancestor);
    const anc2 = isAncestor(alloc, c2, c3, &mb_graph);
    try std.testing.expect(anc2.isOk() && !anc2.is_ancestor);

    const oct = octopus(alloc, c2, &others_c3, &mb_graph);
    try std.testing.expect(oct.isOk() && oct.base != null && oct.base.?.eql(c1));

    const ab = aheadBehindCounts(alloc, c2, c3, &mb_graph);
    try std.testing.expect(ab.isOk());
    try std.testing.expect(ab.ahead == 1);
    try std.testing.expect(ab.behind == 1);

    // 5. Describe
    let d_graph = DescribeGraph.new(finder);
    defer d_graph.deinit(alloc);
    let names: NameByOidMap = .{};
    defer names.deinit(alloc);
    try names.put(alloc, c0, "v0.1.0");

    const dres = describe(alloc, c2.asOid(), &d_graph, DescribeOptions {
        name_by_oid: &names,
        max_candidates: 10,
        fallback_to_oid: true,
        first_parent: false,
    });
    try std.testing.expect(dres.isOk());
    const dout = dres.outcome.?;
    try std.testing.expectEqualStrings("v0.1.0", dout.name.?);
    try std.testing.expect(dout.depth == 2);
    const dstr = try dout.intoFormat(7).format(alloc);
    defer alloc.free(dstr);
    try std.testing.expectEqualStrings("v0.1.0-2-g0000000", dstr);

    std.debug.print("PASS testPkgGixRevision\n", .{});
}
