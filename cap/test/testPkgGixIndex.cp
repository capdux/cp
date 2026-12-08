// Comprehensive tests for gix-index (crates.io/gix-index@0.59.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { EwahVec } from "gix-bitmap";
import {
    Version,
    IndexErrorKind,
    FileTime,
    encodeVarInt,
    decodeVarInt,
    sliceEql,
    Metadata,
    SharedPermissions,
    S_IFREG,
    S_IXUSR,
    Stage,
    EntryMode,
    Flags,
    Time,
    Stat,
    StatOptions,
    Entry,
    Tree,
    IndexEntryOffset,
    writeIndexEntryOffsetTable,
    decodeIndexEntryOffsetTable,
    decodeEndOfIndexEntry,
    ResolveUndo,
    ResolveUndoPath,
    ResolveUndoStage,
    FsMonitor,
    FsMonitorToken,
    Link,
    LinkBitmaps,
    UntrackedCache,
    UntrackedDirectory,
    State,
    DecodeOptions,
    decodeStateFromBytes,
    verifyBytesChecksum,
    WriteOptions,
    WriteExtensions,
    writeIndexBytes,
    File,
} from "gix-index";

struct RemoveCtx {
    target: []const u8,
}

fn removeByPathCb(ctx: *RemoveCtx, idx: usize, path: []const u8, entry: *Entry): bool {
    * = idx;
    * = entry;
    return sliceEql(path, ctx.target);
}

fn makeSha1(fill: u8): ObjectId {
    let raw: [20]u8 = @splat(fill);
    return ObjectId.newSha1(raw);
}

fn makeSha256(fill: u8): ObjectId {
    let raw: [32]u8 = @splat(fill);
    return ObjectId.newSha256(raw);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Varint roundtrip (Git offset-style varint)
    const varint_samples: [6]u64 = [ 0, 127, 128, 255, 16384, 1048576 ];
    let vi: usize = 0;
    while (vi < varint_samples.len) {
        let vbuf: std.ArrayList(u8) = .empty;
        defer vbuf.deinit(alloc);
        try encodeVarInt(alloc, &vbuf, varint_samples[vi]);
        const vdec = decodeVarInt(vbuf.items) ?? return error.VarintDecodeFailed;
        if (vdec.value != varint_samples[vi] || vdec.rest.len != 0) return error.VarintMismatch;
        vi += 1;
    }

    // 2. Entry sorting, lookup by path & stage, conflicts, prefix range, icase lookup, and removal
    let st = State.new(HashKind.Sha1);
    defer st.deinit(alloc);

    const sample_stat = Stat{
        mtime: Time.new(1700000100, 500),
        ctime: Time.new(1700000000, 100),
        dev: 1,
        ino: 42,
        uid: 1000,
        gid: 1000,
        size: 123,
    };

    try st.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x33), Flags.empty(), EntryMode.FILE_EXECUTABLE, "src/main.cp");
    try st.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x11), Flags.empty(), EntryMode.FILE, "README.md");
    try st.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x21), Flags.fromStage(Stage.Base), EntryMode.FILE, "conflict.txt");
    try st.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x23), Flags.fromStage(Stage.Theirs), EntryMode.FILE, "conflict.txt");
    try st.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x22), Flags.fromStage(Stage.Ours), EntryMode.FILE, "conflict.txt");
    try st.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x44), Flags.empty(), EntryMode.SYMLINK, "src/link");

    // Unsorted state fails verifyEntries
    if (st.verifyEntries().isOk()) return error.ExpectedUnsortedFailure;
    st.sortEntries();
    if (st.verifyEntries().isErr()) return error.SortedVerifyFailed;

    // Lookup by path (stage 0 or stage 2 for conflict)
    const readme = st.entryByPath("README.md") ?? return error.ReadmeNotFound;
    if (!readme.id.eql(makeSha1(0x11))) return error.ReadmeIdMismatch;

    const ours = st.entryByPath("conflict.txt") ?? return error.ConflictOursNotFound;
    if (ours.stage() != Stage.Ours || !ours.id.eql(makeSha1(0x22))) return error.ConflictStageMismatch;

    const base = st.entryByPathAndStage("conflict.txt", Stage.Base) ?? return error.BaseNotFound;
    if (!base.id.eql(makeSha1(0x21))) return error.BaseIdMismatch;

    const all_conflicts = st.entrySliceByPath("conflict.txt") ?? return error.ConflictSliceNotFound;
    if (all_conflicts.len != 3) return error.ConflictSliceLenMismatch;

    // Prefix lookup & directory check
    const src_entries = st.prefixedEntries("src/") ?? return error.PrefixLookupFailed;
    if (src_entries.len != 2) return error.PrefixCountMismatch;
    if (!st.pathIsDirectory("src") || st.pathIsDirectory("sr")) return error.PathIsDirFailed;

    // Case-insensitive accelerated lookup
    let icase = try st.prepareIcaseBacking(alloc);
    defer icase.deinit(alloc);
    if (st.entryByPathIcase("readme.md", false, icase) != null) return error.CaseSensitiveMismatch;
    if (st.entryByPathIcase("readme.md", true, icase) == null) return error.CaseInsensitiveFailed;
    if (!st.pathIsDirectoryIcase("SRC", true, icase)) return error.CaseInsensitiveDirFailed;

    // 3. V2 encode + decode roundtrip (SHA-1) + checksum verification
    let v2_bytes: std.ArrayList(u8) = .empty;
    defer v2_bytes.deinit(alloc);
    const v2_wres = writeIndexBytes(alloc, st, &v2_bytes, WriteOptions.default());
    if (!v2_wres.ok || v2_wres.version != Version.V2) return error.V2WriteFailed;
    if (verifyBytesChecksum(v2_bytes.items, HashKind.Sha1).isErr()) return error.V2ChecksumFailed;

    const v2_dres = decodeStateFromBytes(alloc, v2_bytes.items, FileTime.fromUnixSecs(1700000200), HashKind.Sha1, DecodeOptions.default());
    if (!v2_dres.ok) return error.V2DecodeFailed;
    let v2_state = v2_dres.state;
    defer v2_state.deinit(alloc);
    if (v2_state.version != Version.V2 || v2_state.entries().len != 6) return error.V2EntryCountMismatch;
    if (!sliceEql(v2_state.entryPath(0), "README.md")) return error.V2FirstPathMismatch;

    // 4. V3 encode + decode roundtrip with EXTENDED + INTENT_TO_ADD + SKIP_WORKTREE flags (SHA-256)
    let st3 = State.new(HashKind.Sha256);
    defer st3.deinit(alloc);
    const ext_flags = Flags.EXTENDED.bitOr(Flags.INTENT_TO_ADD).bitOr(Flags.SKIP_WORKTREE);
    try st3.dangerouslyPushEntry(alloc, sample_stat, makeSha256(0xaa), ext_flags, EntryMode.FILE, "dir/extended.txt");
    try st3.dangerouslyPushEntry(alloc, sample_stat, makeSha256(0xbb), Flags.ASSUME_VALID, EntryMode.COMMIT, "submod");
    st3.sortEntries();

    let v3_bytes: std.ArrayList(u8) = .empty;
    defer v3_bytes.deinit(alloc);
    const v3_wres = writeIndexBytes(alloc, st3, &v3_bytes, WriteOptions.default());
    if (!v3_wres.ok || v3_wres.version != Version.V3) return error.V3WriteFailed;
    if (verifyBytesChecksum(v3_bytes.items, HashKind.Sha256).isErr()) return error.V3ChecksumFailed;

    const v3_dres = decodeStateFromBytes(alloc, v3_bytes.items, FileTime.zero(), HashKind.Sha256, DecodeOptions.default());
    if (!v3_dres.ok) return error.V3DecodeFailed;
    let v3_state = v3_dres.state;
    defer v3_state.deinit(alloc);
    if (v3_state.version != Version.V3) return error.V3VersionMismatch;
    const ext_e = v3_state.entryByPath("dir/extended.txt") ?? return error.V3EntryMissing;
    if (!ext_e.flags.contains(Flags.INTENT_TO_ADD) || !ext_e.flags.contains(Flags.SKIP_WORKTREE)) {
        return error.V3ExtendedFlagsLost;
    }

    // 5. V4 encode + decode roundtrip with prefix-compressed delta paths
    let v4_opts = WriteOptions.default();
    v4_opts.version_override = Version.V4;
    let v4_bytes: std.ArrayList(u8) = .empty;
    defer v4_bytes.deinit(alloc);
    const v4_wres = writeIndexBytes(alloc, st, &v4_bytes, v4_opts);
    if (!v4_wres.ok || v4_wres.version != Version.V4) return error.V4WriteFailed;
    if (verifyBytesChecksum(v4_bytes.items, HashKind.Sha1).isErr()) return error.V4ChecksumFailed;

    const v4_dres = decodeStateFromBytes(alloc, v4_bytes.items, FileTime.zero(), HashKind.Sha1, DecodeOptions.default());
    if (!v4_dres.ok) return error.V4DecodeFailed;
    let v4_state = v4_dres.state;
    defer v4_state.deinit(alloc);
    if (v4_state.version != Version.V4 || v4_state.entries().len != 6) return error.V4CountMismatch;
    if (!sliceEql(v4_state.entryPath(5), "src/main.cp")) return error.V4DeltaPathMismatch;

    // 6. Extensions roundtrip: TREE + UNTR + REUC + FSMN + sdir + EOIE
    let st_ext = State.new(HashKind.Sha1);
    defer st_ext.deinit(alloc);
    try st_ext.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x01), Flags.empty(), EntryMode.FILE, "a/file.txt");
    try st_ext.dangerouslyPushEntry(alloc, sample_stat, makeSha1(0x02), Flags.empty(), EntryMode.DIR, "sparse_dir/");
    st_ext.sortEntries();

    // Attach TREE
    let root_tree = try Tree.new(alloc, "", makeSha1(0x90), 2);
    const child_tree = try Tree.new(alloc, "a", makeSha1(0x91), 1);
    try root_tree.children.append(alloc, child_tree);
    st_ext.tree_ext = root_tree;
    if (st_ext.verifyExtensions().isErr()) return error.TreeVerifyFailed;

    // Attach REUC
    let reuc = ResolveUndo.new();
    const reuc_name = try alloc.dupe(u8, "a/file.txt");
    try reuc.paths.append(alloc, ResolveUndoPath{
        name: reuc_name,
        stages: [
            ResolveUndoStage{ mode: 0o100644, id: makeSha1(0x51) },
            ResolveUndoStage{ mode: 0o100644, id: makeSha1(0x52) },
            null,
        ],
    });
    st_ext.resolve_undo_ext = reuc;

    // Attach FSMN
    const dirty_bits: [2]bool = [ false, true ];
    const fsmn_bm = (try EwahVec.fromBits(alloc, &dirty_bits)) ?? return error.EwahCreateFailed;
    const tok_str = try alloc.dupe(u8, "fsmon-token-v2");
    st_ext.fs_monitor_ext = FsMonitor{ token: FsMonitorToken.v2(tok_str), entry_dirty: fsmn_bm };

    // Attach UNTR
    let untr = try UntrackedCache.new(alloc, "test-host-id", ".gitignore", 0);
    let root_dir = try UntrackedDirectory.new(alloc, "");
    root_dir.stat = sample_stat;
    try root_dir.untracked_entries.append(alloc, try alloc.dupe(u8, "scratch.tmp"));
    try untr.directories.append(alloc, root_dir);
    st_ext.untracked_ext = untr;

    let ext_wopts = WriteOptions.default();
    ext_wopts.extensions = WriteExtensions.allUnconditionally();
    let ext_bytes: std.ArrayList(u8) = .empty;
    defer ext_bytes.deinit(alloc);
    const ext_wres = writeIndexBytes(alloc, st_ext, &ext_bytes, ext_wopts);
    if (!ext_wres.ok) return error.ExtWriteFailed;

    // Verify EOIE offset decodes cleanly
    if (decodeEndOfIndexEntry(ext_bytes.items, HashKind.Sha1) == null) return error.EoieDecodeFailed;

    const ext_dres = decodeStateFromBytes(alloc, ext_bytes.items, FileTime.zero(), HashKind.Sha1, DecodeOptions.default());
    if (!ext_dres.ok) return error.ExtDecodeFailed;
    let ext_dec = ext_dres.state;
    defer ext_dec.deinit(alloc);
    if (!ext_dec.isSparse()) return error.SparseMarkerLost;
    if (!ext_dec.hadEndOfIndexMarker()) return error.EoieMarkerLost;
    if (ext_dec.tree() == null || ext_dec.tree().?.children.items.len != 1) return error.TreeExtLost;
    if (ext_dec.resolveUndo() == null || ext_dec.resolveUndo().?.paths.items.len != 1) return error.ReucExtLost;
    if (ext_dec.fsMonitor() == null) return error.FsmnExtLost;
    if (ext_dec.untracked() == null || ext_dec.untracked().?.directories.items.len != 1) return error.UntrExtLost;

    // 7. IEOT & LINK extension encode/decode roundtrip
    const offsets: [2]IndexEntryOffset = [
        IndexEntryOffset{ from_beginning_of_file: 12, num_entries: 3 },
        IndexEntryOffset{ from_beginning_of_file: 256, num_entries: 3 },
    ];
    let ieot_buf: std.ArrayList(u8) = .empty;
    defer ieot_buf.deinit(alloc);
    try writeIndexEntryOffsetTable(alloc, &ieot_buf, &offsets);
    const ieot_dec = decodeIndexEntryOffsetTable(alloc, ieot_buf.items[8..]) ?? return error.IeotDecodeFailed;
    let ieot_list = ieot_dec;
    defer ieot_list.deinit(alloc);
    if (ieot_list.items.len != 2 || ieot_list.items[1].from_beginning_of_file != 256) return error.IeotMismatch;

    const link_del_bits: [2]bool = [ true, false ];
    const link_rep_bits: [2]bool = [ false, true ];
    const link_del = (try EwahVec.fromBits(alloc, &link_del_bits)) ?? return error.LinkDelFailed;
    const link_rep = (try EwahVec.fromBits(alloc, &link_rep_bits)) ?? return error.LinkRepFailed;
    let link_val = Link{
        shared_index_checksum: makeSha1(0x77),
        bitmaps: LinkBitmaps{ delete: link_del, replace: link_rep },
    };
    defer link_val.deinit(alloc);
    let link_buf: std.ArrayList(u8) = .empty;
    defer link_buf.deinit(alloc);
    try link_val.writeTo(alloc, &link_buf);
    const link_dres = Link.decode(alloc, link_buf.items[8..], HashKind.Sha1);
    if (!link_dres.ok || !link_dres.value.shared_index_checksum.eql(makeSha1(0x77))) return error.LinkDecodeFailed;
    let link_clean = link_dres.value;
    link_clean.deinit(alloc);

    // 8. Entry removal & Metadata/Stat/ModeChange
    let rctx = RemoveCtx{ target: "README.md" };
    st.removeEntries(RemoveCtx, &rctx, removeByPathCb);
    if (st.entries().len != 5) return error.RemoveEntriesFailed;

    const meta = Metadata.fromRaw(S_IFREG | S_IXUSR, 123, 1, 42, 1000, 1000, FileTime.fromUnixSecs(1700000100), FileTime.fromUnixSecs(1700000000));
    const fs_stat = Stat.fromFs(meta);
    if (!fs_stat.matches(sample_stat, StatOptions.default())) return error.StatMatchesFailed;
    const mode_chg = EntryMode.FILE.changeToMatchFs(meta, true, true) ?? return error.ExpectedModeChange;
    if (!mode_chg.apply(EntryMode.FILE).eql(EntryMode.FILE_EXECUTABLE)) return error.ModeApplyFailed;

    // 9. Corrupt input error handling
    let bad_magic: [32]u8 = @splat(0);
    bad_magic[0] = 'N';
    bad_magic[1] = 'O';
    bad_magic[2] = 'P';
    bad_magic[3] = 'E';
    bad_magic[7] = 2;
    const bad_magic_res = decodeStateFromBytes(alloc, &bad_magic, FileTime.zero(), HashKind.Sha1, DecodeOptions.default());
    if (bad_magic_res.ok || bad_magic_res.err.kind != IndexErrorKind.CorruptHeader) return error.ExpectedBadMagic;

    let bad_ver: [32]u8 = @splat(0);
    bad_ver[0] = 'D';
    bad_ver[1] = 'I';
    bad_ver[2] = 'R';
    bad_ver[3] = 'C';
    bad_ver[7] = 9;
    const bad_ver_res = decodeStateFromBytes(alloc, &bad_ver, FileTime.zero(), HashKind.Sha1, DecodeOptions.default());
    if (bad_ver_res.ok || bad_ver_res.err.kind != IndexErrorKind.UnsupportedVersion) return error.ExpectedBadVersion;

    // Corrupt checksum detection
    let corrupted_v2 = try alloc.dupe(u8, v2_bytes.items);
    defer alloc.free(corrupted_v2);
    corrupted_v2[corrupted_v2.len - 1] ^= 0xff;
    if (verifyBytesChecksum(corrupted_v2, HashKind.Sha1).kind != IndexErrorKind.ChecksumMismatch) {
        return error.ExpectedChecksumMismatch;
    }

    // 10. File on-disk write + open + verifyIntegrity roundtrip
    const tmp_path: [:0]const u8 = "/tmp/test_gix_index_roundtrip.idx";
    * = std.posix.system.unlink(tmp_path.ptr);
    let idx_file = try File.fromState(alloc, try st.clone(alloc), tmp_path);
    defer idx_file.deinit(alloc);
    if (idx_file.write(alloc, WriteOptions.default(), SharedPermissions.None).isErr()) return error.FileWriteFailed;
    if (idx_file.verifyIntegrity(alloc).isErr()) return error.FileVerifyIntegrityFailed;

    const opened_res = File.at(alloc, tmp_path, HashKind.Sha1, false, DecodeOptions.default());
    if (!opened_res.ok) return error.FileAtFailed;
    let opened = opened_res.file;
    defer opened.deinit(alloc);
    if (opened.state.entries().len != 5) return error.FileAtCountMismatch;
    * = std.posix.system.unlink(tmp_path.ptr);
}
