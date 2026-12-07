// cap/test/testPkgGixCommitgraph.cp — Tests for gix-commitgraph package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Kind as HashKind,
    Oid,
    ObjectId,
    hasher,
} from "gix-hash";
import {
    Index as ChunkIndex,
    sizeForEntries,
} from "gix-chunk";
import {
    SIGNATURE,
    FAN_LEN,
    NO_PARENT,
    EXTENDED_EDGES_MASK,
    LAST_EXTENDED_EDGE_MASK,
    OID_FAN_CHUNK_ID,
    OID_LOOKUP_CHUNK_ID,
    COMMIT_DATA_CHUNK_ID,
    EXTENDED_EDGES_LIST_CHUNK_ID,
    GENERATION_DATA_CHUNK_ID,
    CommitGraphError,
    Position,
    FilePosition,
    File,
    Graph,
    fileLookup,
    fileNumCommits,
    fileCommitAt,
    fileVerifyChecksum,
    verifySplitChainFilenameHash,
    noopCommitProcessor,
} from "gix-commitgraph";

fn appendBeU32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u32) {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &buf) catch @panic("oom");
}

fn appendBeU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u64) {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &buf) catch @panic("oom");
}

fn makeOid(first_byte: u8, tag: u8): [20]u8 {
    let b: [20]u8 = [0; 20];
    b[0] = first_byte;
    b[19] = tag;
    return b;
}

/// Build a valid 4-commit SHA-1 commit-graph binary file:
///   commit 0 (oid 0x10..01): root commit, gen=1, ts=1000, no parents
///   commit 1 (oid 0x20..02): child of 0, gen=2, ts=2000
///   commit 2 (oid 0x30..03): child of 0, gen=2, ts=2500
///   commit 3 (oid 0x40..04): octopus merge of (0, 1, 2) via EDGE chunk, gen=3, ts=3000
fn buildSampleCommitGraph(alloc: std.mem.Allocator): std.ArrayList(u8) {
    const c0 = makeOid(0x10, 1);
    const c1 = makeOid(0x20, 2);
    const c2 = makeOid(0x30, 3);
    const c3 = makeOid(0x40, 4);
    const tree = makeOid(0xaa, 9);

    let oidf: std.ArrayList(u8) = .empty;
    defer oidf.deinit(alloc);
    for (b of 0..FAN_LEN) {
        let count: u32 = 0;
        if (b >= 0x10) count += 1;
        if (b >= 0x20) count += 1;
        if (b >= 0x30) count += 1;
        if (b >= 0x40) count += 1;
        appendBeU32(&oidf, alloc, count);
    }

    let oidl: std.ArrayList(u8) = .empty;
    defer oidl.deinit(alloc);
    oidl.appendSlice(alloc, &c0) catch @panic("oom");
    oidl.appendSlice(alloc, &c1) catch @panic("oom");
    oidl.appendSlice(alloc, &c2) catch @panic("oom");
    oidl.appendSlice(alloc, &c3) catch @panic("oom");

    let cdat: std.ArrayList(u8) = .empty;
    defer cdat.deinit(alloc);
    // commit 0: root, gen=1, ts=1000
    cdat.appendSlice(alloc, &tree) catch @panic("oom");
    appendBeU32(&cdat, alloc, NO_PARENT);
    appendBeU32(&cdat, alloc, NO_PARENT);
    appendBeU64(&cdat, alloc, (@as(u64, 1) << 34) | 1000);
    // commit 1: parent 0, gen=2, ts=2000
    cdat.appendSlice(alloc, &tree) catch @panic("oom");
    appendBeU32(&cdat, alloc, 0);
    appendBeU32(&cdat, alloc, NO_PARENT);
    appendBeU64(&cdat, alloc, (@as(u64, 2) << 34) | 2000);
    // commit 2: parent 0, gen=2, ts=2500
    cdat.appendSlice(alloc, &tree) catch @panic("oom");
    appendBeU32(&cdat, alloc, 0);
    appendBeU32(&cdat, alloc, NO_PARENT);
    appendBeU64(&cdat, alloc, (@as(u64, 2) << 34) | 2500);
    // commit 3: octopus merge (parent1=0, parent2=EDGE[0] -> [1, LAST|2]), gen=3, ts=3000
    cdat.appendSlice(alloc, &tree) catch @panic("oom");
    appendBeU32(&cdat, alloc, 0);
    appendBeU32(&cdat, alloc, EXTENDED_EDGES_MASK | 0);
    appendBeU64(&cdat, alloc, (@as(u64, 3) << 34) | 3000);

    let edge: std.ArrayList(u8) = .empty;
    defer edge.deinit(alloc);
    appendBeU32(&edge, alloc, 1);
    appendBeU32(&edge, alloc, LAST_EXTENDED_EDGE_MASK | 2);

    let gda2: std.ArrayList(u8) = .empty;
    defer gda2.deinit(alloc);
    appendBeU32(&gda2, alloc, 0);
    appendBeU32(&gda2, alloc, 10);
    appendBeU32(&gda2, alloc, 20);
    appendBeU32(&gda2, alloc, 30);

    let idx = ChunkIndex.forWriting();
    idx.planChunk(alloc, OID_FAN_CHUNK_ID, oidf.items.len) catch @panic("oom");
    idx.planChunk(alloc, OID_LOOKUP_CHUNK_ID, oidl.items.len) catch @panic("oom");
    idx.planChunk(alloc, COMMIT_DATA_CHUNK_ID, cdat.items.len) catch @panic("oom");
    idx.planChunk(alloc, EXTENDED_EDGES_LIST_CHUNK_ID, edge.items.len) catch @panic("oom");
    idx.planChunk(alloc, GENERATION_DATA_CHUNK_ID, gda2.items.len) catch @panic("oom");

    let out: std.ArrayList(u8) = .empty;
    out.appendSlice(alloc, &SIGNATURE) catch @panic("oom");
    out.append(alloc, 1) catch @panic("oom"); // version 1
    out.append(alloc, 1) catch @panic("oom"); // SHA-1
    out.append(alloc, 5) catch @panic("oom"); // 5 chunks
    out.append(alloc, 0) catch @panic("oom"); // 0 base graphs

    let writer = idx.intoWrite(alloc, out, 8) catch @panic("oom");
    writer.writeAll(alloc, oidf.items) catch @panic("oom");
    writer.writeAll(alloc, oidl.items) catch @panic("oom");
    writer.writeAll(alloc, cdat.items) catch @panic("oom");
    writer.writeAll(alloc, edge.items) catch @panic("oom");
    writer.writeAll(alloc, gda2.items) catch @panic("oom");
    let final_buf = writer.intoInner(alloc);

    let h = hasher(HashKind.Sha1);
    h.update(final_buf.items);
    const digest = h.tryFinalize();
    final_buf.appendSlice(alloc, digest.asSlice()) catch @panic("oom");
    return final_buf;
}

test("gix-commitgraph parses valid commit-graph, lookup, octopus parents, GDA2, verifyIntegrity", () => {
    const alloc = std.testing.allocator;
    let buf = buildSampleCommitGraph(alloc);
    defer buf.deinit(alloc);

    const gres = Graph.fromBytes(alloc, buf.items, "objects/info/commit-graph", HashKind.Sha1);
    let g = switch (gres) {
        .ok => |graph| graph,
        .err => {
            expect(false).toBe(true);
            return;
        },
    };
    defer g.deinit(alloc);

    expect(g.numCommits()).toBe(4);
    expect(g.generationNumbersAvailable()).toBe(true);
    expect(g.correctedCommitDatesAvailable()).toBe(true);

    const c3_bytes = makeOid(0x40, 4);
    const c3_pos = g.lookup(Oid.fromBytesUnchecked(&c3_bytes));
    expect(c3_pos != null).toBe(true);
    expect(c3_pos.?.value).toBe(3);

    const c3 = g.commitAt(c3_pos.?);
    expect(c3.generation()).toBe(3);
    expect(c3.committerTimestamp()).toBe(3000);

    switch (c3.correctedCommitDate()) {
        .ok => |d| expect(d.?).toBe(3030),
        .err => expect(false).toBe(true),
    }

    // Verify octopus merge parents: 0, 1, 2
    let pit = c3.iterParents();
    let parents_seen: [3]u32 = [99, 99, 99];
    let pcount: usize = 0;
    while (pres := pit.next()) {
        switch (pres) {
            .ok => |p| {
                parents_seen[pcount] = p.value;
                pcount += 1;
            },
            .err => expect(false).toBe(true),
        }
    }
    expect(pcount).toBe(3);
    expect(parents_seen[0]).toBe(0);
    expect(parents_seen[1]).toBe(1);
    expect(parents_seen[2]).toBe(2);

    // Verify graph integrity
    let dummy: u8 = 0;
    const vres = g.verifyIntegrity(alloc, unsafe { @ptrCast(&dummy) }, noopCommitProcessor);
    switch (vres) {
        .ok => |outcome| {
            let out_mut = outcome;
            defer out_mut.deinit(alloc);
            expect(out_mut.num_commits).toBe(4);
            expect(out_mut.longest_path_length.?).toBe(2);
            expect(out_mut.getParentCount(0)).toBe(1);
            expect(out_mut.getParentCount(1)).toBe(2);
            expect(out_mut.getParentCount(3)).toBe(1);
        },
        .err => expect(false).toBe(true),
    }
});

test("gix-commitgraph detects bad signature, checksum mismatch, and split filename", () => {
    const alloc = std.testing.allocator;
    let buf = buildSampleCommitGraph(alloc);
    defer buf.deinit(alloc);

    // Corrupt last byte -> checksum mismatch
    buf.items[buf.items.len - 1] ^= 0xff;
    const fres = File.fromBytes(alloc, buf.items, "commit-graph", false, false);
    switch (fres) {
        .ok => |f| {
            switch (fileVerifyChecksum(&f)) {
                .ok => expect(false).toBe(true),
                .err => |e| expect(e == CommitGraphError.ChecksumMismatch).toBe(true),
            }
        },
        .err => expect(false).toBe(true),
    }

    // Corrupt signature
    buf.items[0] = 'X';
    const fres2 = File.fromBytes(alloc, buf.items, "commit-graph", false, false);
    switch (fres2) {
        .ok => expect(false).toBe(true),
        .err => |e| expect(e == CommitGraphError.InvalidSignature).toBe(true),
    }

    // Split filename hash verification
    const oid_bytes = makeOid(0xab, 0xcd);
    const oid = Oid.fromBytesUnchecked(&oid_bytes);
    expect(verifySplitChainFilenameHash("objects/info/commit-graph", oid) == CommitGraphError.None).toBe(true);
    expect(verifySplitChainFilenameHash("graph-0000000000000000000000000000000000000000.graph", oid) == CommitGraphError.FilenameChecksumMismatch).toBe(true);
});
