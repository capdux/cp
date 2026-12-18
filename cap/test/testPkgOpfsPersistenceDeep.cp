// Origin: Pure-CP @cap/opfs Deep Persistence, Recovery, Atomic Move & Cross-Handle Lock Test Suite | Created: 2026-12-03
// Comprehensive verification for:
//   1. Durable catalog.meta atomic persistence (.catalog.tmp + rename) & full restart recovery
//   2. Catalog corruption detection (bad magic, bad version, checksum mismatch, truncated file)
//   3. Crash recovery (recoverOrigin): orphan .staging/ files, stray .tmp, orphan blobs, missing entries, size sync & quota recomputation
//   4. FileSystemFileHandle.move() & moveTo(): same-dir rename, cross-dir move, atomic overwrite, reject dir overwrite, reject locked src/dst, persistence across restart
//   5. Cross-handle SyncAccessHandle exclusive lock conflict (ReadWrite blocks ReadWrite/ReadOnly/Writable/removeEntry/move; immediate acquire after close) & ReadOnly shared concurrent reads

import std from "std";
import { test, expect_eq, expect_true } from "cap:test";

import {
    OpfsError,
    EntryKind,
    WritableMode,
    SyncAccessMode,
    GetHandleOptions,
    RemoveOptions,
    CreateWritableOptions,
    CreateSyncAccessOptions,
    CATALOG_FILE_NAME,
    CATALOG_TMP_NAME,
    Catalog,
    OpfsStorage,
    formatBackingPath,
    freeEntries,
} from "cap:web/opfs";

fn deleteTreeAbs(path: []const u8) {
    const io = std.Io.Threaded.global_single_threaded.io();
    if (path.len > 1 and path[0] == '/') {
        let root = std.Io.Dir.openDirAbsolute(io, "/", .{}) catch return;
        defer root.close(io);
        root.deleteTree(io, path[1..]) catch {};
    } else {
        std.Io.Dir.cwd().deleteTree(io, path) catch {};
    }
}

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn joinPath2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): []u8 {
    let out = alloc.alloc(u8, a.len + 1 + b.len) catch unreachable;
    std.mem.copyForwards(u8, out[0..a.len], a);
    out[a.len] = '/';
    std.mem.copyForwards(u8, out[a.len + 1 ..], b);
    return out;
}

fn writeRawFile(path: []const u8, bytes: []const u8) {
    const io = std.Io.Threaded.global_single_threaded.io();
    let f = std.Io.Dir.createFileAbsolute(io, path, .{ .truncate = true }) catch unreachable;
    defer f.close(io);
    if (bytes.len > 0) {
        f.writeStreamingAll(io, bytes) catch unreachable;
    }
}

fn fileExists(path: []const u8): bool {
    const io = std.Io.Threaded.global_single_threaded.io();
    * = std.Io.Dir.cwd().statFile(io, path, .{}) catch return false;
    return true;
}

fn countDirEntries(dir_path: []const u8): usize {
    const io = std.Io.Threaded.global_single_threaded.io();
    let dir = std.Io.Dir.openDirAbsolute(io, dir_path, .{ .iterate = true }) catch return 0;
    defer dir.close(io);
    let count: usize = 0;
    let it = dir.iterate();
    while (true) {
        const entry = it.next(io) catch break;
        if (entry == null) break;
        count += 1;
    }
    return count;
}

// ============================================================================
// Test 1: Catalog Persistence Across Restart + Corruption Detection
// ============================================================================
test("opfs-deep: catalog.meta atomic persistence, full restart recovery, and corruption detection", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_deep_catalog_restart";
    deleteTreeAbs(base);
    defer deleteTreeAbs(base);

    const origin = "https://persist.example.com:8443";
    let origin_root_saved: []u8 = "";
    defer if (origin_root_saved.len > 0) alloc.free(origin_root_saved);

    // Session 1: create nested tree and write files via both WritableFileStream and SyncAccessHandle
    {
        let st = OpfsStorage.init(alloc, base, origin, 4096) catch unreachable;
        defer st.deinit();
        origin_root_saved = alloc.dupe(u8, st.origin_root) catch unreachable;

        let root = st.getRoot();
        defer root.deinit();

        let docs = root.getDirectoryHandle("docs", GetHandleOptions { create: true }) catch unreachable;
        defer docs.deinit();
        let y2026 = docs.getDirectoryHandle("2026", GetHandleOptions { create: true }) catch unreachable;
        defer y2026.deinit();
        let empty_dir = root.getDirectoryHandle("empty_dir", GetHandleOptions { create: true }) catch unreachable;
        defer empty_dir.deinit();

        let report = y2026.getFileHandle("report.txt", GetHandleOptions { create: true }) catch unreachable;
        defer report.deinit();
        let w = report.createWritable(CreateWritableOptions {}) catch unreachable;
        w.write("OPFS persistent report payload!") catch unreachable; // 31 bytes
        w.close() catch unreachable;

        let bin = root.getFileHandle("state.bin", GetHandleOptions { create: true }) catch unreachable;
        defer bin.deinit();
        let sah = bin.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch unreachable;
        * = sah.write("HEADER_0123456789", 0) catch unreachable; // 17 bytes
        sah.flush() catch unreachable;
        sah.close() catch unreachable;

        expect_eq(st.estimate().usage, @as(u64, 48));
        expect_eq(st.estimate().available, @as(u64, 4048));

        // Verify catalog.meta exists and .catalog.tmp was atomically renamed away
        const cat_path = joinPath2(alloc, st.origin_root, CATALOG_FILE_NAME);
        defer alloc.free(cat_path);
        const tmp_path = joinPath2(alloc, st.origin_root, CATALOG_TMP_NAME);
        defer alloc.free(tmp_path);
        expect_true(fileExists(cat_path));
        expect_true(!fileExists(tmp_path));
    }

    // Session 2: reopen same base + origin, verify full tree, contents, and exact quota
    {
        let st2 = OpfsStorage.init(alloc, base, origin, 4096) catch unreachable;
        defer st2.deinit();

        expect_eq(st2.estimate().usage, @as(u64, 48));
        expect_eq(st2.estimate().available, @as(u64, 4048));
        expect_eq(st2.last_recovery.cleaned_staging_files, @as(usize, 0));
        expect_eq(st2.last_recovery.cleaned_orphan_blobs, @as(usize, 0));
        expect_eq(st2.last_recovery.repaired_missing_entries, @as(usize, 0));
        expect_eq(st2.last_recovery.recalculated_bytes, @as(u64, 48));

        let root = st2.getRoot();
        defer root.deinit();

        const root_entries = root.entries(alloc) catch unreachable;
        defer freeEntries(alloc, root_entries);
        expect_eq(root_entries.len, @as(usize, 3));
        expect_true(strEq(root_entries[0].name, "docs"));
        expect_true(root_entries[0].kind == EntryKind.Directory);
        expect_true(strEq(root_entries[1].name, "empty_dir"));
        expect_true(root_entries[1].kind == EntryKind.Directory);
        expect_true(strEq(root_entries[2].name, "state.bin"));
        expect_true(root_entries[2].kind == EntryKind.File);

        let docs = root.getDirectoryHandle("docs", GetHandleOptions { create: false }) catch unreachable;
        defer docs.deinit();
        let y2026 = docs.getDirectoryHandle("2026", GetHandleOptions { create: false }) catch unreachable;
        defer y2026.deinit();
        let report = y2026.getFileHandle("report.txt", GetHandleOptions { create: false }) catch unreachable;
        defer report.deinit();

        let rf = report.getFile(alloc) catch unreachable;
        defer rf.deinit(alloc);
        expect_eq(rf.size, @as(u64, 31));
        expect_true(strEq(rf.bytes, "OPFS persistent report payload!"));
        expect_true(rf.last_modified > 0);

        let bin = root.getFileHandle("state.bin", GetHandleOptions { create: false }) catch unreachable;
        defer bin.deinit();
        let bf = bin.getFile(alloc) catch unreachable;
        defer bf.deinit(alloc);
        expect_eq(bf.size, @as(u64, 17));
        expect_true(strEq(bf.bytes, "HEADER_0123456789"));
    }

    // Corruption detection: bad magic, bad version, checksum bit-flip, truncated file
    const cat_path = joinPath2(alloc, origin_root_saved, CATALOG_FILE_NAME);
    defer alloc.free(cat_path);

    const io_r = std.Io.Threaded.global_single_threaded.io();
    const orig_bytes = std.Io.Dir.cwd().readFileAlloc(io_r, cat_path, alloc, .limited(1024 * 1024)) catch unreachable;
    defer alloc.free(orig_bytes);

    // 1) Bad magic
    {
        let bad = alloc.dupe(u8, orig_bytes) catch unreachable;
        defer alloc.free(bad);
        bad[0] = 'X';
        writeRawFile(cat_path, bad);
        let got_corrupt = false;
        * = OpfsStorage.init(alloc, base, origin, 4096) catch |e| {
            got_corrupt = (e == OpfsError.CorruptCatalog);
            undefined;
        };
        expect_true(got_corrupt);
    }

    // 2) Unsupported version
    {
        let bad = alloc.dupe(u8, orig_bytes) catch unreachable;
        defer alloc.free(bad);
        bad[4] = 99;
        let got_corrupt = false;
        * = Catalog.deserialize(alloc, bad) catch |e| {
            got_corrupt = (e == OpfsError.CorruptCatalog);
            undefined;
        };
        expect_true(got_corrupt);
    }

    // 3) Payload bit-flip -> checksum mismatch
    {
        let bad = alloc.dupe(u8, orig_bytes) catch unreachable;
        defer alloc.free(bad);
        bad[bad.len - 1] ^= 0xFF;
        writeRawFile(cat_path, bad);
        let got_corrupt = false;
        * = OpfsStorage.init(alloc, base, origin, 4096) catch |e| {
            got_corrupt = (e == OpfsError.CorruptCatalog);
            undefined;
        };
        expect_true(got_corrupt);
    }

    // 4) Truncated catalog.meta
    {
        writeRawFile(cat_path, orig_bytes[0..10]);
        let got_corrupt = false;
        * = OpfsStorage.init(alloc, base, origin, 4096) catch |e| {
            got_corrupt = (e == OpfsError.CorruptCatalog);
            undefined;
        };
        expect_true(got_corrupt);
    }
});

// ============================================================================
// Test 2: Crash Recovery (recoverOrigin) — Staging, Stray .tmp, Orphan Blobs, Missing Entries
// ============================================================================
test("opfs-deep: crash recovery cleans staging/tmp/orphan blobs, repairs missing entries, recalculates quota", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_deep_crash_recovery";
    deleteTreeAbs(base);
    defer deleteTreeAbs(base);

    const origin = "https://recover.example.com";
    let origin_root_saved: []u8 = "";
    let blobs_root_saved: []u8 = "";
    let staging_root_saved: []u8 = "";
    let doomed_backing_id: u64 = 0;
    let resized_backing_id: u64 = 0;
    defer {
        if (origin_root_saved.len > 0) alloc.free(origin_root_saved);
        if (blobs_root_saved.len > 0) alloc.free(blobs_root_saved);
        if (staging_root_saved.len > 0) alloc.free(staging_root_saved);
    }

    // Session 1: populate two files and verify staging file lifecycle
    {
        let st = OpfsStorage.init(alloc, base, origin, 8192) catch unreachable;
        defer st.deinit();
        origin_root_saved = alloc.dupe(u8, st.origin_root) catch unreachable;
        blobs_root_saved = alloc.dupe(u8, st.blobs_root) catch unreachable;
        staging_root_saved = alloc.dupe(u8, st.staging_root) catch unreachable;

        let root = st.getRoot();
        defer root.deinit();

        let keep = root.getFileHandle("keep.txt", GetHandleOptions { create: true }) catch unreachable;
        defer keep.deinit();
        let w1 = keep.createWritable(CreateWritableOptions {}) catch unreachable;
        // While writable stream is open, staging directory must contain a tracked .tmp file
        expect_eq(countDirEntries(st.staging_root), @as(usize, 1));
        w1.write("INITIAL_10") catch unreachable; // 10 bytes
        w1.close() catch unreachable;
        expect_eq(countDirEntries(st.staging_root), @as(usize, 0));

        let doomed = root.getFileHandle("doomed.txt", GetHandleOptions { create: true }) catch unreachable;
        defer doomed.deinit();
        let w2 = doomed.createWritable(CreateWritableOptions {}) catch unreachable;
        w2.write("WILL_GO_MISSING") catch unreachable; // 15 bytes
        w2.close() catch unreachable;

        const keep_id = st.catalog.resolve(&keep.path) catch unreachable;
        resized_backing_id = (st.catalog.entry(keep_id) catch unreachable).backing_id;
        const doomed_id = st.catalog.resolve(&doomed.path) catch unreachable;
        doomed_backing_id = (st.catalog.entry(doomed_id) catch unreachable).backing_id;
        expect_eq(st.estimate().usage, @as(u64, 25));
    }

    // Simulate crash artifacts on disk:
    // 1) 2 orphan staging files + 1 orphan directory in `.staging/`
    const stg1 = joinPath2(alloc, staging_root_saved, "deadbeef-0001.tmp");
    defer alloc.free(stg1);
    const stg2 = joinPath2(alloc, staging_root_saved, "deadbeef-0002.tmp");
    defer alloc.free(stg2);
    const stg_dir = joinPath2(alloc, staging_root_saved, "orphan_sub");
    defer alloc.free(stg_dir);
    writeRawFile(stg1, "uncommitted bytes");
    writeRawFile(stg2, "more uncommitted");
    std.Io.Dir.createDirAbsolute(std.Io.Threaded.global_single_threaded.io(), stg_dir, .default_dir) catch unreachable;

    // 2) Stray `.tmp` files in `origin_root`
    const stray_cat_tmp = joinPath2(alloc, origin_root_saved, CATALOG_TMP_NAME);
    defer alloc.free(stray_cat_tmp);
    const stray_other_tmp = joinPath2(alloc, origin_root_saved, "partial.tmp");
    defer alloc.free(stray_other_tmp);
    writeRawFile(stray_cat_tmp, "partial catalog");
    writeRawFile(stray_other_tmp, "partial temp");

    // 3) 2 orphan backing blobs in `blobs/`
    const orphan_blob1 = formatBackingPath(alloc, blobs_root_saved, 9999) catch unreachable;
    defer alloc.free(orphan_blob1);
    const orphan_blob2 = joinPath2(alloc, blobs_root_saved, "stray_blob.dat");
    defer alloc.free(orphan_blob2);
    writeRawFile(orphan_blob1, "orphan blob payload");
    writeRawFile(orphan_blob2, "garbage blob");

    // 4) Delete doomed.txt's backing blob to simulate missing backing file
    const doomed_blob = formatBackingPath(alloc, blobs_root_saved, doomed_backing_id) catch unreachable;
    defer alloc.free(doomed_blob);
    std.Io.Dir.deleteFileAbsolute(std.Io.Threaded.global_single_threaded.io(), doomed_blob) catch unreachable;

    // 5) Mutate keep.txt's backing blob on disk to 20 bytes (simulating in-place sync crash before catalog flush)
    const keep_blob = formatBackingPath(alloc, blobs_root_saved, resized_backing_id) catch unreachable;
    defer alloc.free(keep_blob);
    writeRawFile(keep_blob, "UPDATED_IN_PLACE_20!"); // 20 bytes

    // Session 2: reopen triggers automatic recoverOrigin()
    {
        let st2 = OpfsStorage.init(alloc, base, origin, 8192) catch unreachable;
        defer st2.deinit();

        const rep = st2.last_recovery;
        expect_eq(rep.cleaned_staging_files, @as(usize, 5));
        expect_eq(rep.cleaned_orphan_blobs, @as(usize, 2));
        expect_eq(rep.repaired_missing_entries, @as(usize, 1));
        expect_eq(rep.recalculated_bytes, @as(u64, 20));
        expect_eq(st2.estimate().usage, @as(u64, 20));

        // Verify disk is completely clean
        expect_eq(countDirEntries(staging_root_saved), @as(usize, 0));
        expect_true(!fileExists(stray_cat_tmp));
        expect_true(!fileExists(stray_other_tmp));
        expect_true(!fileExists(orphan_blob1));
        expect_true(!fileExists(orphan_blob2));
        expect_eq(countDirEntries(blobs_root_saved), @as(usize, 1));

        let root = st2.getRoot();
        defer root.deinit();

        // Missing entry was repaired/removed
        let doomed_gone = false;
        * = root.getFileHandle("doomed.txt", GetHandleOptions { create: false }) catch |e| {
            doomed_gone = (e == OpfsError.NotFoundError);
            undefined;
        };
        expect_true(doomed_gone);

        // Surviving file has reconciled size and intact data
        let keep = root.getFileHandle("keep.txt", GetHandleOptions { create: false }) catch unreachable;
        defer keep.deinit();
        let kf = keep.getFile(alloc) catch unreachable;
        defer kf.deinit(alloc);
        expect_eq(kf.size, @as(u64, 20));
        expect_true(strEq(kf.bytes, "UPDATED_IN_PLACE_20!"));
    }
});

// ============================================================================
// Test 3: Atomic move() & moveTo() (Rename, Cross-Dir, Overwrite, Dir Reject, Lock Reject, Persist)
// ============================================================================
test("opfs-deep: atomic move() and moveTo() with overwrite, directory rejection, lock enforcement, and restart persistence", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_deep_move";
    deleteTreeAbs(base);
    defer deleteTreeAbs(base);

    const origin = "https://move.example.com";

    {
        let st = OpfsStorage.init(alloc, base, origin, 4096) catch unreachable;
        defer st.deinit();
        let root = st.getRoot();
        defer root.deinit();

        let dir_a = root.getDirectoryHandle("dirA", GetHandleOptions { create: true }) catch unreachable;
        defer dir_a.deinit();
        let dir_b = root.getDirectoryHandle("dirB", GetHandleOptions { create: true }) catch unreachable;
        defer dir_b.deinit();
        let sub_dir = dir_b.getDirectoryHandle("sub", GetHandleOptions { create: true }) catch unreachable;
        defer sub_dir.deinit();

        // Create source file in dirA (12 bytes)
        let f_src = dir_a.getFileHandle("orig.txt", GetHandleOptions { create: true }) catch unreachable;
        defer f_src.deinit();
        let w1 = f_src.createWritable(CreateWritableOptions {}) catch unreachable;
        w1.write("SRC_DATA_12!") catch unreachable; // 12 bytes
        w1.close() catch unreachable;

        // Create destination file in dirB (30 bytes)
        let f_dst = dir_b.getFileHandle("target.txt", GetHandleOptions { create: true }) catch unreachable;
        defer f_dst.deinit();
        let w2 = f_dst.createWritable(CreateWritableOptions {}) catch unreachable;
        w2.write("OLD_TARGET_CONTENT_30_BYTES!!!") catch unreachable; // 30 bytes
        w2.close() catch unreachable;

        expect_eq(st.estimate().usage, @as(u64, 42));

        // 1) Reject move when source is locked
        let lock_src = f_src.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch unreachable;
        let src_locked_err = false;
        f_src.move("blocked.txt") catch |e| {
            src_locked_err = (e == OpfsError.NoModificationAllowedError);
        };
        expect_true(src_locked_err);
        lock_src.close() catch unreachable;

        // 2) Reject moveTo when destination is locked
        let lock_dst = f_dst.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch unreachable;
        let dst_locked_err = false;
        f_src.moveTo(&dir_b, "target.txt") catch |e| {
            dst_locked_err = (e == OpfsError.NoModificationAllowedError);
        };
        expect_true(dst_locked_err);
        lock_dst.close() catch unreachable;

        // 3) Reject overwriting a directory
        let dir_reject = false;
        f_src.moveTo(&dir_b, "sub") catch |e| {
            dir_reject = (e == OpfsError.TypeMismatchError);
        };
        expect_true(dir_reject);

        // 4) Same-directory rename: orig.txt -> renamed.txt
        f_src.move("renamed.txt") catch unreachable;
        expect_true(strEq(f_src.name(), "renamed.txt"));
        let old_gone = false;
        * = dir_a.getFileHandle("orig.txt", GetHandleOptions { create: false }) catch |e| {
            old_gone = (e == OpfsError.NotFoundError);
            undefined;
        };
        expect_true(old_gone);
        expect_eq(st.estimate().usage, @as(u64, 42));

        // 5) Cross-directory atomic move + overwrite target.txt
        f_src.moveTo(&dir_b, "target.txt") catch unreachable;
        expect_true(strEq(f_src.name(), "target.txt"));
        // Old dirA/renamed.txt is gone
        let dir_a_entries = dir_a.entries(alloc) catch unreachable;
        defer freeEntries(alloc, dir_a_entries);
        expect_eq(dir_a_entries.len, @as(usize, 0));

        // Overwritten target's 30 bytes are reclaimed, usage is now exactly 12 bytes
        expect_eq(st.estimate().usage, @as(u64, 12));
        // Overwritten blob file was deleted from blobs/
        expect_eq(countDirEntries(st.blobs_root), @as(usize, 1));

        let snap = f_src.getFile(alloc) catch unreachable;
        defer snap.deinit(alloc);
        expect_true(strEq(snap.bytes, "SRC_DATA_12!"));
    }

    // Reopen and confirm atomic move & quota persisted cleanly
    {
        let st2 = OpfsStorage.init(alloc, base, origin, 4096) catch unreachable;
        defer st2.deinit();
        expect_eq(st2.estimate().usage, @as(u64, 12));
        expect_eq(st2.last_recovery.cleaned_orphan_blobs, @as(usize, 0));

        let root = st2.getRoot();
        defer root.deinit();
        let dir_b = root.getDirectoryHandle("dirB", GetHandleOptions { create: false }) catch unreachable;
        defer dir_b.deinit();
        let f_moved = dir_b.getFileHandle("target.txt", GetHandleOptions { create: false }) catch unreachable;
        defer f_moved.deinit();
        let snap = f_moved.getFile(alloc) catch unreachable;
        defer snap.deinit(alloc);
        expect_true(strEq(snap.bytes, "SRC_DATA_12!"));
    }
});

// ============================================================================
// Test 4: Cross-Handle Exclusive Lock Conflict & ReadOnly Shared Concurrent Reads
// ============================================================================
test("opfs-deep: cross-handle SyncAccessHandle exclusive lock conflict and ReadOnly shared concurrency", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_deep_locks";
    deleteTreeAbs(base);
    defer deleteTreeAbs(base);

    const origin = "https://locks.example.com";

    {
        let st = OpfsStorage.init(alloc, base, origin, 4096) catch unreachable;
        defer st.deinit();
        let root = st.getRoot();
        defer root.deinit();

        // Create two independent handles to the exact same file
        let fh_a = root.getFileHandle("shared.db", GetHandleOptions { create: true }) catch unreachable;
        defer fh_a.deinit();
        let fh_b = root.getFileHandle("shared.db", GetHandleOptions { create: false }) catch unreachable;
        defer fh_b.deinit();
        let fh_c = root.getFileHandle("shared.db", GetHandleOptions { create: false }) catch unreachable;
        defer fh_c.deinit();
        expect_true(fh_a.isSameEntry(&fh_b));

        // Handle A acquires ReadWrite exclusive lock
        let sah_a = fh_a.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch unreachable;

        // Handle B is blocked on ReadWrite, ReadOnly, Writable (Siloed & Exclusive), removeEntry, and move
        let blk_rw = false;
        * = fh_b.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch |e| {
            blk_rw = (e == OpfsError.NoModificationAllowedError);
            undefined;
        };
        expect_true(blk_rw);

        let blk_ro = false;
        * = fh_b.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadOnly }) catch |e| {
            blk_ro = (e == OpfsError.NoModificationAllowedError);
            undefined;
        };
        expect_true(blk_ro);

        let blk_w = false;
        * = fh_b.createWritable(CreateWritableOptions {}) catch |e| {
            blk_w = (e == OpfsError.NoModificationAllowedError);
            undefined;
        };
        expect_true(blk_w);

        let blk_rm = false;
        root.removeEntry("shared.db", RemoveOptions {}) catch |e| {
            blk_rm = (e == OpfsError.NoModificationAllowedError);
        };
        expect_true(blk_rm);

        let blk_mv = false;
        fh_b.move("other.db") catch |e| {
            blk_mv = (e == OpfsError.NoModificationAllowedError);
        };
        expect_true(blk_mv);

        // Handle A performs real offset I/O, truncate, flush
        * = sah_a.write("AAAABBBBCCCC", 0) catch unreachable;
        * = sah_a.write("XXXX", 4) catch unreachable; // "AAAAXXXXCCCC"
        expect_eq(sah_a.getSize() catch unreachable, @as(u64, 12));
        sah_a.truncate(10) catch unreachable; // "AAAAXXXXCC"
        sah_a.flush() catch unreachable;
        sah_a.close() catch unreachable;

        // Immediately after A closes, B can acquire ReadWrite exclusive lock
        let sah_b = fh_b.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch unreachable;
        let buf: [16]u8 = undefined;
        const n = sah_b.read(buf[0..], 0) catch unreachable;
        expect_eq(n, @as(usize, 10));
        expect_true(strEq(buf[0..10], "AAAAXXXXCC"));
        // Read past EOF returns 0
        expect_eq(sah_b.read(buf[0..], 100) catch unreachable, @as(usize, 0));
        * = sah_b.write("ZZ", 8) catch unreachable; // "AAAAXXXXZZ"
        sah_b.close() catch unreachable;

        // ReadOnly shared locks: A and B read concurrently while C's writes/moves/deletes are blocked
        let ro_a = fh_a.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadOnly }) catch unreachable;
        let ro_b = fh_b.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadOnly }) catch unreachable;

        let buf_a: [10]u8 = undefined;
        let buf_b: [10]u8 = undefined;
        expect_eq(ro_a.read(buf_a[0..], 0) catch unreachable, @as(usize, 10));
        expect_eq(ro_b.read(buf_b[0..], 4) catch unreachable, @as(usize, 6));
        expect_true(strEq(buf_a[0..10], "AAAAXXXXZZ"));
        expect_true(strEq(buf_b[0..6], "XXXXZZ"));

        // ReadOnly handles reject writes & truncates
        let ro_trunc_err = false;
        ro_a.truncate(5) catch |e| {
            ro_trunc_err = (e == OpfsError.NoModificationAllowedError);
        };
        expect_true(ro_trunc_err);

        // Handle C cannot acquire ReadWrite, Writable, move, or remove while ReadOnly locks exist
        let c_rw_err = false;
        * = fh_c.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch |e| {
            c_rw_err = (e == OpfsError.NoModificationAllowedError);
            undefined;
        };
        expect_true(c_rw_err);

        let c_w_err = false;
        * = fh_c.createWritable(CreateWritableOptions {}) catch |e| {
            c_w_err = (e == OpfsError.NoModificationAllowedError);
            undefined;
        };
        expect_true(c_w_err);

        let c_mv_err = false;
        fh_c.move("nope.db") catch |e| {
            c_mv_err = (e == OpfsError.NoModificationAllowedError);
        };
        expect_true(c_mv_err);

        ro_a.close() catch unreachable;
        // Still blocked while ro_b is open
        let still_blk = false;
        * = fh_c.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch |e| {
            still_blk = (e == OpfsError.NoModificationAllowedError);
            undefined;
        };
        expect_true(still_blk);

        ro_b.close() catch unreachable;

        // Now all shared locks are released -> C immediately acquires ReadWrite
        let sah_c = fh_c.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch unreachable;
        expect_eq(sah_c.getSize() catch unreachable, @as(u64, 10));
        sah_c.close() catch unreachable;
    }

    // Verify SyncAccessHandle writes persisted across restart
    {
        let st2 = OpfsStorage.init(alloc, base, origin, 4096) catch unreachable;
        defer st2.deinit();
        expect_eq(st2.estimate().usage, @as(u64, 10));
        let root = st2.getRoot();
        defer root.deinit();
        let fh = root.getFileHandle("shared.db", GetHandleOptions { create: false }) catch unreachable;
        defer fh.deinit();
        let snap = fh.getFile(alloc) catch unreachable;
        defer snap.deinit(alloc);
        expect_true(strEq(snap.bytes, "AAAAXXXXZZ"));
    }
});
