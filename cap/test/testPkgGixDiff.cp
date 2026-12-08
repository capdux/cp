// cap/test/testPkgGixDiff.cp — Tests for gix-diff package

const std = @import("std");
import { Kind as HashKind, Oid, ObjectId } from "gix-hash";
import { EntryMode } from "gix-object";
import { ObjectKind, FoundObject, ObjectFinder } from "gix-traverse";
import {
    Algorithm,
    MAX_SIMILARITY_SCORE,
    Similarity,
    Copies,
    CopySource,
    Rewrites,
    Signature,
    computeBytesSimilarity,
    isBinaryData,
    UnifiedDiffOptions,
    computeBlobLineStats,
    renderUnifiedDiffDetailed,
    BlobPlatformOptions,
    BlobPlatform,
    ResourceKind,
    TreeDiffState,
    TreeDiffOptions,
    TreeDiffRecorder,
    diffTrees,
    EmittedChangeKind,
    TreeWithRewritesOptions,
    diffTreesWithRewrites,
    IndexState,
    IndexDiffOptions,
    diffIndices,
    GitPatchOptions,
    renderNameStatus,
    renderRawFormat,
    computeFileDiffStats,
    renderNumstat,
    renderShortstat,
    renderGitPatch,
    DiffDriver,
    BinaryOverride,
    DriverRegistry,
    BlobCache,
    computeWordDiff,
    DiffChangeSummary,
    ChangeFilter,
    filterChanges,
    invertChanges,
    applyChangesToIndex,
    parseUnifiedPatch,
    applyParsedHunks,
    renderDiffStat,
} from "gix-diff";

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

fn appendTreeEntry(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), mode_str: []const u8, name: []const u8, id: ObjectId): !void {
    try buf.appendSlice(alloc, mode_str);
    try buf.append(alloc, ' ');
    try buf.appendSlice(alloc, name);
    try buf.append(alloc, 0);
    try buf.appendSlice(alloc, id.asSlice());
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Git diffcore-delta Signature similarity (order-independent + CRLF normalized)
    const sim_reordered = try computeBytesSimilarity(
        alloc,
        "alpha\nbeta\ntail",
        "beta\nalpha\ntail",
        false,
    );
    assertTrue(sim_reordered.score() == MAX_SIMILARITY_SCORE);
    assertTrue(sim_reordered.percentage() == 100);

    const sim_partial = try computeBytesSimilarity(
        alloc,
        "line1\nline2\nline3\nline4\n",
        "line1\nline2\nline3\nCHANGED\n",
        false,
    );
    assertTrue(sim_partial.percentage() >= 60 && sim_partial.percentage() < 100);
    assertTrue(isBinaryData("abc\x00def"));
    assertTrue(!isBinaryData("plain utf8 text\n"));

    // 2. Blob unified diff + line stats + patch parse/apply round-trip
    const old_txt = "one\ntwo\nthree\nfour\nfive\n";
    const new_txt = "one\nTWO\nthree\nfour\nfive\nsix\n";

    const line_stats = try computeBlobLineStats(alloc, old_txt, new_txt, Algorithm.Histogram);
    assertTrue(!line_stats.is_binary);
    assertTrue(line_stats.removals == 1);
    assertTrue(line_stats.insertions == 2);

    const udiff = try renderUnifiedDiffDetailed(
        alloc,
        old_txt,
        new_txt,
        UnifiedDiffOptions.defaultValue().withHeaders("a/sample.txt", "b/sample.txt"),
    );
    defer alloc.free(udiff);
    assertTrue(std.mem.indexOf(u8, udiff, "-two\n+TWO\n") != null);

    let parsed_patches = try parseUnifiedPatch(alloc, udiff);
    defer {
        for (i of 0..parsed_patches.items.len) parsed_patches.items[i].deinit(alloc);
        parsed_patches.deinit(alloc);
    }
    assertTrue(parsed_patches.items.len == 1);
    const applied = try applyParsedHunks(alloc, old_txt, parsed_patches.items[0].hunks.items);
    defer alloc.free(applied);
    assertTrue(std.mem.eql(u8, applied, new_txt));

    // 3. Word diff
    const wdiff = try computeWordDiff(alloc, "hello old world", "hello new world", Algorithm.Myers);
    defer alloc.free(wdiff);
    assertTrue(std.mem.eql(u8, wdiff, "hello [-old-]{+new+} world"));

    // 4. Tree diff + Rename/Copy tracking + Directory renames + Git patch rendering
    const blob_v1 = makeId(0x11);
    const blob_v2 = makeId(0x12);
    const blob_same = makeId(0x13);
    const blob_added = makeId(0x14);
    const tree_old = makeId(0x21);
    const tree_new = makeId(0x22);
    const dir_old = makeId(0x23);
    const dir_new = makeId(0x24);

    let odb = MemOdb { entries: std.ArrayList(OdbEntry).empty };
    defer odb.entries.deinit(alloc);

    const content_v1 = "fn greet() {\n    print(\"hello\");\n    print(\"world\");\n    print(\"cp\");\n}\n";
    const content_v2 = "fn greet() {\n    print(\"hello\");\n    print(\"world\");\n    print(\"CP!\");\n}\n";
    const content_same = "unchanged file body\nwith multiple lines\n";
    const content_added = "brand new file\n";

    try odb.entries.append(alloc, OdbEntry { id: blob_v1, kind: ObjectKind.Blob, body: content_v1 });
    try odb.entries.append(alloc, OdbEntry { id: blob_v2, kind: ObjectKind.Blob, body: content_v2 });
    try odb.entries.append(alloc, OdbEntry { id: blob_same, kind: ObjectKind.Blob, body: content_same });
    try odb.entries.append(alloc, OdbEntry { id: blob_added, kind: ObjectKind.Blob, body: content_added });

    // old tree: old_dir/greet.cp (blob_v1), keep.txt (blob_same)
    let dir_old_buf = std.ArrayList(u8).empty;
    defer dir_old_buf.deinit(alloc);
    try appendTreeEntry(alloc, &dir_old_buf, "100644", "greet.cp", blob_v1);

    let tree_old_buf = std.ArrayList(u8).empty;
    defer tree_old_buf.deinit(alloc);
    try appendTreeEntry(alloc, &tree_old_buf, "100644", "keep.txt", blob_same);
    try appendTreeEntry(alloc, &tree_old_buf, "40000", "old_dir", dir_old);

    // new tree: keep.txt (blob_same), new_dir/greet_new.cp (blob_v2, fuzzy rename!), new.txt (blob_added)
    let dir_new_buf = std.ArrayList(u8).empty;
    defer dir_new_buf.deinit(alloc);
    try appendTreeEntry(alloc, &dir_new_buf, "100644", "greet_new.cp", blob_v2);

    let tree_new_buf = std.ArrayList(u8).empty;
    defer tree_new_buf.deinit(alloc);
    try appendTreeEntry(alloc, &tree_new_buf, "100644", "keep.txt", blob_same);
    try appendTreeEntry(alloc, &tree_new_buf, "100644", "new.txt", blob_added);
    try appendTreeEntry(alloc, &tree_new_buf, "40000", "new_dir", dir_new);

    try odb.entries.append(alloc, OdbEntry { id: dir_old, kind: ObjectKind.Tree, body: dir_old_buf.items });
    try odb.entries.append(alloc, OdbEntry { id: tree_old, kind: ObjectKind.Tree, body: tree_old_buf.items });
    try odb.entries.append(alloc, OdbEntry { id: dir_new, kind: ObjectKind.Tree, body: dir_new_buf.items });
    try odb.entries.append(alloc, OdbEntry { id: tree_new, kind: ObjectKind.Tree, body: tree_new_buf.items });

    const finder = ObjectFinder { ctx: &odb, find_fn: memFind };

    // Raw tree diff (no rewrites): 1 deletion (old_dir/greet.cp) + 2 additions (new.txt, new_dir/greet_new.cp)
    let td_state = TreeDiffState.init();
    defer td_state.deinit(alloc);
    let td_rec = TreeDiffRecorder.init();
    defer td_rec.deinit(alloc);
    try diffTrees(alloc, tree_old, tree_new, &td_state, finder, TreeDiffOptions.defaultValue(), &td_rec);
    assertTrue(td_rec.records.items.len == 3);

    // Tree diff WITH rewrites + directory rename detection:
    // old_dir/greet.cp -> new_dir/greet_new.cp detected as fuzzy rename + dir rename old_dir -> new_dir!
    let twr_opts = TreeWithRewritesOptions.defaultValue();
    twr_opts.detect_directory_renames = true;
    let twr = try diffTreesWithRewrites(alloc, tree_old, tree_new, finder, twr_opts);
    defer twr.deinit(alloc);

    const summary = DiffChangeSummary.fromChanges(twr.changes.items);
    assertTrue(summary.renames == 1);
    assertTrue(summary.additions == 1);
    assertTrue(summary.deletions == 0);
    assertTrue(std.mem.eql(u8, twr.directory_renames.findDestination("old_dir").?, "new_dir"));

    // Formatters: --name-status, --raw, --numstat, --shortstat, --stat, full git patch
    const ns = try renderNameStatus(alloc, twr.changes.items);
    defer alloc.free(ns);
    assertTrue(std.mem.indexOf(u8, ns, "old_dir/greet.cp\tnew_dir/greet_new.cp") != null);

    const raw_fmt = try renderRawFormat(alloc, twr.changes.items, 7);
    defer alloc.free(raw_fmt);
    assertTrue(std.mem.indexOf(u8, raw_fmt, ":100644 100644 ") != null);

    let fstats = try computeFileDiffStats(alloc, twr.changes.items, finder, Algorithm.Histogram);
    defer {
        for (i of 0..fstats.items.len) fstats.items[i].deinit(alloc);
        fstats.deinit(alloc);
    }
    const numstat = try renderNumstat(alloc, fstats.items);
    defer alloc.free(numstat);
    assertTrue(std.mem.indexOf(u8, numstat, "old_dir/greet.cp => new_dir/greet_new.cp") != null);

    const shortstat = try renderShortstat(alloc, fstats.items);
    defer alloc.free(shortstat);
    assertTrue(std.mem.indexOf(u8, shortstat, "2 files changed") != null);

    const stat_bar = try renderDiffStat(alloc, fstats.items, 20);
    defer alloc.free(stat_bar);
    assertTrue(std.mem.indexOf(u8, stat_bar, " | ") != null);

    const git_patch = try renderGitPatch(alloc, twr.changes.items, finder, GitPatchOptions.defaultValue());
    defer alloc.free(git_patch);
    assertTrue(std.mem.indexOf(u8, git_patch, "rename from old_dir/greet.cp\nrename to new_dir/greet_new.cp\n") != null);

    // 5. Index diff + applyChangesToIndex round-trip + invertChanges + ChangeFilter
    const blob_mode = EntryMode.fromRaw(0o100644);
    let idx_a = IndexState.init();
    defer idx_a.deinit(alloc);
    try idx_a.addEntry(alloc, "a.txt", blob_same, blob_mode, 10);
    try idx_a.addEntry(alloc, "b.txt", blob_v1, blob_mode, 20);
    idx_a.sort();

    let idx_b = IndexState.init();
    defer idx_b.deinit(alloc);
    try idx_b.addEntry(alloc, "a.txt", blob_same, blob_mode, 10);
    try idx_b.addEntry(alloc, "b_renamed.txt", blob_v2, blob_mode, 20);
    try idx_b.addEntry(alloc, "c.txt", blob_added, blob_mode, 15);
    idx_b.sort();

    let idx_opts = IndexDiffOptions.defaultValue();
    idx_opts.rewrites = Rewrites.defaultValue();
    let idx_diff = try diffIndices(alloc, &idx_a, &idx_b, finder, idx_opts);
    defer idx_diff.deinit(alloc);
    assertTrue(idx_diff.countKind(EmittedChangeKind.Rewrite) == 1);
    assertTrue(idx_diff.countKind(EmittedChangeKind.Addition) == 1);

    let rebuilt_b = try applyChangesToIndex(alloc, &idx_a, idx_diff.changes.items);
    defer rebuilt_b.deinit(alloc);
    let verify_empty = try diffIndices(alloc, &rebuilt_b, &idx_b, null, IndexDiffOptions.defaultValue());
    defer verify_empty.deinit(alloc);
    assertTrue(verify_empty.changes.items.len == 0);

    let inverted = try invertChanges(alloc, idx_diff.changes.items);
    defer {
        for (i of 0..inverted.items.len) inverted.items[i].deinit(alloc);
        inverted.deinit(alloc);
    }
    let only_renames = try filterChanges(alloc, inverted.items, ChangeFilter.fromGitSpec("R"));
    defer {
        for (i of 0..only_renames.items.len) only_renames.items[i].deinit(alloc);
        only_renames.deinit(alloc);
    }
    assertTrue(only_renames.items.len == 1);

    // 6. BlobPlatform, DriverRegistry, BlobCache
    let plat = BlobPlatform.init(BlobPlatformOptions.defaultValue());
    defer plat.deinit(alloc);
    try plat.setResourceFromOdb(alloc, blob_v1, blob_mode, "old.cp", ResourceKind.OldOrSource, finder);
    try plat.setResourceFromOdb(alloc, blob_v2, blob_mode, "new.cp", ResourceKind.NewOrDestination, finder);
    const plat_sim = try plat.similarity(alloc);
    assertTrue(plat_sim.percentage() >= 70);

    let reg = DriverRegistry.init();
    defer reg.deinit(alloc);
    try reg.registerDriver(alloc, DiffDriver.init("png").withBinaryOverride(BinaryOverride.ForceBinary));
    try reg.bindSuffix(alloc, ".png", "png");
    assertTrue(reg.resolveForPath("assets/logo.png").?.binary_override == BinaryOverride.ForceBinary);

    let cache = BlobCache.init(1024 * 1024);
    defer cache.deinit(alloc);
    assertTrue((try cache.getOrLoad(alloc, blob_v1, finder)) != null);
    assertTrue((try cache.getOrLoad(alloc, blob_v1, finder)) != null);
    assertTrue(cache.hits == 1 && cache.misses == 1);

    // Verify Copies & Similarity helpers
    assertTrue(Copies.defaultValue().source == CopySource.FromSetOfModifiedFiles);
    assertTrue(Similarity.fromScore(60001) == null);
    let s_direct = try Signature.init(alloc, content_v1, false);
    defer s_direct.deinit(alloc);
    assertTrue(s_direct.size() == content_v1.len);
}
