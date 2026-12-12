// cap/test/testPkgGixPack.cp — Comprehensive tests for gix-pack (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { remove as fsRemove, rmdir as fsRmdir, exists as fsExists } from "cap:fs";
import { Kind as HashKind, ObjectId, Prefix } from "gix-hash";
import { ObjectKind, computeObjectId } from "gix-object";
import {
    Offset,
    PackVersion,
    IndexVersion,
    MultiIndexVersion,
    PackList,
    PackErrorKind,
    Location,
    PrefixLookupStatus,
    TraversalAlgorithm,
    VerificationMode,
    InputMode,
    InputCompressionMode,
    InterruptFlag,
    ProgressCounter,
    PACK_HEADER_SIZE,
    decodePackHeader,
    encodePackHeader,
    leb64Encode,
    leb64Decode,
    EntryHeader,
    EntryHeaderKind,
    decodePackEntryFromBytes,
    decodeDeltaHeaderSize,
    encodeDeltaHeaderSize,
    applyDelta,
    createDelta,
    inflateZlibPrefix,
    deflateZlibAlloc,
    computeCrc32,
    NeverCache,
    StaticLinkedListCache,
    MemoryCappedDecodeCache,
    MemoryCappedObjectCache,
    DecodeCache,
    DeltaTree,
    DeltaTraversalStep,
    DataFile,
    RefBaseMap,
    InputEntry,
    BytesToEntriesIter,
    encodeInputEntriesToPack,
    PackBytesBuilder,
    IndexEntry,
    IndexFile,
    encodeIndex,
    writeIndexFromPackBytes,
    TraverseOptions,
    VerifyIntegrityOptions,
    traverseWithLookup,
    traverseWithIndex,
    verifyIndexIntegrity,
    MultiIndexFile,
    MultiIndexInput,
    writeMultiIndex,
    verifyMultiIndexIntegrity,
    Bundle,
    BundleWriteOptions,
    writeBundleToDirectory,
    MultiPackBundle,
    PackStore,
    freeBytes,
} from "gix-pack";

test("gix-pack: pack header, LEB64, and entry header codec", () => {
    const hdr_v2 = encodePackHeader(PackVersion.V2, 42);
    const dec_v2 = decodePackHeader(hdr_v2[0..PACK_HEADER_SIZE]);
    expect(dec_v2.ok).toBe(true);
    expect(dec_v2.version == PackVersion.V2).toBe(true);
    expect(dec_v2.num_objects).toBe(42);

    const hdr_v3 = encodePackHeader(PackVersion.V3, 7);
    const dec_v3 = decodePackHeader(hdr_v3[0..PACK_HEADER_SIZE]);
    expect(dec_v3.ok).toBe(true);
    expect(dec_v3.version == PackVersion.V3).toBe(true);
    expect(dec_v3.num_objects).toBe(7);

    const bad_sig = "NOPE\x00\x00\x00\x02\x00\x00\x00\x00";
    const dec_bad = decodePackHeader(bad_sig);
    expect(dec_bad.ok).toBe(false);
    expect(dec_bad.err.kind == PackErrorKind.CorruptHeader).toBe(true);

    // LEB64 encode/decode including u64::MAX (10 bytes)
    let buf: [10]u8 = @splat(0);
    const enc_max = leb64Encode(std.math.maxInt(u64), &buf);
    expect(enc_max.len).toBe(10);
    const dec_max = leb64Decode(enc_max);
    expect(dec_max.ok).toBe(true);
    expect(dec_max.value).toBe(std.math.maxInt(u64));
    expect(dec_max.consumed).toBe(10);

    const enc_mid = leb64Encode(16384, &buf);
    const dec_mid = leb64Decode(enc_mid);
    expect(dec_mid.ok).toBe(true);
    expect(dec_mid.value).toBe(16384);

    // verifiedBasePackOffset rejects pack header and zero distance
    expect(EntryHeader.verifiedBasePackOffset(13, 1) == 12).toBe(true);
    expect(EntryHeader.verifiedBasePackOffset(13, 0) == null).toBe(true);
    expect(EntryHeader.verifiedBasePackOffset(12, 1) == null).toBe(true);

    // EntryHeader writeTo & decodePackEntryFromBytes roundtrip (including non-canonical size)
    let out = PackList<u8>.init();
    defer out.deinit();
    const ofs_hdr = EntryHeader.ofsDelta(512);
    const written = ofs_hdr.writeTo(1024, &out);
    expect(written).toBe(ofs_hdr.canonicalSize(1024));
    const dec_entry = decodePackEntryFromBytes(out.asSlice(), 600, HashKind.Sha1);
    expect(dec_entry.ok).toBe(true);
    expect(dec_entry.entry.decompressed_size).toBe(1024);
    expect(dec_entry.entry.header.kind == EntryHeaderKind.OfsDelta).toBe(true);
    expect(dec_entry.entry.header.base_distance).toBe(512);
    expect(dec_entry.entry.packOffset()).toBe(600);

    // Non-canonical overlong size encoding: 0xb3 0x00 = blob of size 3 in 2 bytes
    const overlong: [2]u8 = [0xb3, 0x00];
    const dec_ol = decodePackEntryFromBytes(overlong[0..2], 12, HashKind.Sha1);
    expect(dec_ol.ok).toBe(true);
    expect(dec_ol.entry.decompressed_size).toBe(3);
    expect(dec_ol.entry.encoded_header_size).toBe(2);
    expect(dec_ol.entry.headerSize()).toBe(2);
    expect(dec_ol.entry.packOffset()).toBe(12);
});

test("gix-pack: Git delta codec and streaming zlib prefix inflate", () => {
    const base = "The quick brown fox jumps over the lazy dog. Repeated content for delta copy matching!";
    const target = "The quick brown fox leaps over the lazy dog. Repeated content for delta copy matching! Plus suffix.";

    const delta = createDelta(base, target);
    defer freeBytes(delta);

    let reconstructed = PackList<u8>.init();
    defer reconstructed.deinit();
    const err = applyDelta(base, delta, &reconstructed, null);
    expect(err.isOk()).toBe(true);
    expect(std.mem.eql(u8, reconstructed.asSlice(), target)).toBe(true);

    // Reject reserved command 0
    let bad_delta = PackList<u8>.init();
    defer bad_delta.deinit();
    encodeDeltaHeaderSize(2, &bad_delta);
    encodeDeltaHeaderSize(1, &bad_delta);
    bad_delta.push(0x00);
    const bad_err = applyDelta("ab", bad_delta.asSlice(), &reconstructed, null);
    expect(bad_err.isErr()).toBe(true);
    expect(bad_err.kind == PackErrorKind.CorruptDelta).toBe(true);

    // Streaming zlib prefix inflate on two concatenated zlib streams
    const part1 = "Hello from pack entry one! Repeating repeating repeating.";
    const part2 = "Second entry payload right after the first zlib trailer.";
    const z1 = deflateZlibAlloc(part1) ?? unreachable;
    defer freeBytes(z1);
    const z2 = deflateZlibAlloc(part2) ?? unreachable;
    defer freeBytes(z2);

    let concat = PackList<u8>.init();
    defer concat.deinit();
    concat.pushSlice(z1);
    concat.pushSlice(z2);

    let inf1 = inflateZlibPrefix(concat.asSlice(), null);
    defer inf1.deinit();
    expect(inf1.ok).toBe(true);
    expect(inf1.bytes_consumed).toBe(z1.len);
    expect(std.mem.eql(u8, inf1.data, part1)).toBe(true);

    let inf2 = inflateZlibPrefix(concat.asSlice()[inf1.bytes_consumed..concat.len()], null);
    defer inf2.deinit();
    expect(inf2.ok).toBe(true);
    expect(inf2.bytes_consumed).toBe(z2.len);
    expect(std.mem.eql(u8, inf2.data, part2)).toBe(true);
});

test("gix-pack: LRU decode caches and object cache", () => {
    let out = PackList<u8>.init();
    defer out.deinit();

    // NeverCache always misses
    let never = NeverCache.new();
    never.put(1, 12, "abc", ObjectKind.Blob, 10);
    expect(never.get(1, 12, &out) == null).toBe(true);

    // StaticLinkedListCache: zero limit => unlimited, small cap => LRU eviction
    let unlim = StaticLinkedListCache.new(10, 0);
    defer unlim.deinit();
    expect(unlim.memoryLimit()).toBe(std.math.maxInt(usize));

    let slru = StaticLinkedListCache.new(2, 1024);
    defer slru.deinit();
    slru.put(1, 12, "first", ObjectKind.Blob, 5);
    slru.put(1, 24, "second", ObjectKind.Tree, 6);
    // Touch offset 12 so offset 24 becomes LRU
    if (hit := slru.get(1, 12, &out)) {
        expect(hit.kind == ObjectKind.Blob).toBe(true);
        expect(std.mem.eql(u8, out.asSlice(), "first")).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    slru.put(1, 36, "third", ObjectKind.Commit, 7);
    expect(slru.len()).toBe(2);
    expect(slru.get(1, 24, &out) == null).toBe(true);
    expect(slru.get(1, 36, &out) != null).toBe(true);

    // MemoryCappedObjectCache
    let ocache = MemoryCappedObjectCache.new(256);
    defer ocache.deinit();
    const id1 = computeObjectId(HashKind.Sha1, ObjectKind.Blob, "payload-1");
    const id2 = computeObjectId(HashKind.Sha1, ObjectKind.Blob, "payload-2");
    ocache.put(id1, ObjectKind.Blob, "payload-1");
    ocache.put(id2, ObjectKind.Blob, "payload-2");
    if (k := ocache.get(id1, &out)) {
        expect(k == ObjectKind.Blob).toBe(true);
        expect(std.mem.eql(u8, out.asSlice(), "payload-1")).toBe(true);
    } else {
        expect(false).toBe(true);
    }
});

test("gix-pack: PackBytesBuilder, DataFile delta chains, streaming I/O, IndexFile v1/v2, and DeltaTree traversal", () => {
    const blob_v1 = "fn main() {\n    println!(\"hello world v1\");\n    let x = 42;\n}\n";
    const blob_v2 = "fn main() {\n    println!(\"hello world v2\");\n    let x = 42;\n    let y = 99;\n}\n";
    const blob_v3 = "fn main() {\n    println!(\"hello world v3\");\n    let x = 42;\n    let y = 100;\n}\n";
    const commit_payload = "tree 4b825dc642cb6eb9a060e54bf8d69288fbee4904\nauthor Test <t@example.com> 1700000000 +0000\ncommitter Test <t@example.com> 1700000000 +0000\n\nInitial commit\n";

    const id_v1 = computeObjectId(HashKind.Sha1, ObjectKind.Blob, blob_v1);
    const id_v2 = computeObjectId(HashKind.Sha1, ObjectKind.Blob, blob_v2);
    const id_v3 = computeObjectId(HashKind.Sha1, ObjectKind.Blob, blob_v3);
    const id_commit = computeObjectId(HashKind.Sha1, ObjectKind.Commit, commit_payload);

    let builder = PackBytesBuilder.init(PackVersion.V2, HashKind.Sha1);
    defer builder.deinit();

    const idx_v1 = builder.addObject(ObjectKind.Blob, blob_v1) ?? unreachable;
    const idx_v2 = builder.addOfsDelta(ObjectKind.Blob, idx_v1, blob_v1, blob_v2) ?? unreachable;
    * = builder.addOfsDelta(ObjectKind.Blob, idx_v2, blob_v2, blob_v3) ?? unreachable;
    * = builder.addRefDelta(ObjectKind.Blob, id_v1, blob_v1, "ref-delta target based on v1") ?? unreachable;
    * = builder.addObject(ObjectKind.Commit, commit_payload) ?? unreachable;

    let built = builder.build();
    defer built.deinit();
    expect(built.ok).toBe(true);
    expect(built.entries.len()).toBe(5);

    // Stream pack with BytesToEntriesIter and re-encode with encodeInputEntriesToPack
    let sinit = BytesToEntriesIter.init(
        built.pack_bytes,
        InputMode.Verify,
        InputCompressionMode.KeepCompressed,
        HashKind.Sha1,
    );
    expect(sinit.ok).toBe(true);
    let iter = sinit.iter;
    let streamed = PackList<InputEntry>.init();
    defer {
        let si: usize = 0;
        while (si < streamed.len()) {
            if (p := streamed.getPtr(si)) p.deinit();
            si += 1;
        }
        streamed.deinit();
    }
    while (true) {
        const nxt = iter.next();
        expect(nxt.err.isOk()).toBe(true);
        if (!nxt.has_entry) break;
        streamed.push(nxt.entry);
    }
    expect(streamed.len()).toBe(5);

    let reenc = encodeInputEntriesToPack(streamed.asSlice(), PackVersion.V2, HashKind.Sha1);
    defer reenc.deinit();
    expect(reenc.ok).toBe(true);
    expect(reenc.checksum.eql(built.checksum)).toBe(true);
    expect(std.mem.eql(u8, reenc.pack_bytes, built.pack_bytes)).toBe(true);

    // Generate .idx v2 directly from pack bytes
    let interrupt = InterruptFlag.new();
    let idx_gen = writeIndexFromPackBytes(built.pack_bytes, IndexVersion.V2, HashKind.Sha1, null, &interrupt);
    defer idx_gen.deinit();
    expect(idx_gen.ok).toBe(true);
    expect(idx_gen.num_objects).toBe(5);
    expect(idx_gen.pack_checksum.eql(built.checksum)).toBe(true);

    // Open IndexFile v2 & DataFile and test both traversal algorithms
    let idx_open = IndexFile.fromBytes(idx_gen.index_bytes, "test.idx", HashKind.Sha1);
    expect(idx_open.ok).toBe(true);
    let idx_file = idx_open.file;
    defer idx_file.deinit();

    let pack_open = DataFile.fromBytes(built.pack_bytes, "test.pack", HashKind.Sha1, 1);
    expect(pack_open.ok).toBe(true);
    let pack_file = pack_open.file;
    defer pack_file.deinit();

    expect(idx_file.lookup(id_v1) != null).toBe(true);
    expect(idx_file.lookup(id_v2) != null).toBe(true);
    expect(idx_file.lookup(id_v3) != null).toBe(true);
    expect(idx_file.lookup(id_commit) != null).toBe(true);

    // Prefix lookup & disambiguation
    let hex_buf: [64]u8 = @splat(0);
    const v3_hex = id_v3.hexToBuf(hex_buf[0..64]);
    const pfx_res = Prefix.fromHex(v3_hex[0..8]);
    expect(pfx_res.ok).toBe(true);
    const plook = idx_file.lookupPrefix(pfx_res.value);
    expect(plook.status == PrefixLookupStatus.Unique).toBe(true);
    const min_len = idx_file.disambiguatePrefix(id_v3, 4) ?? unreachable;
    expect(min_len >= 4).toBe(true);

    // Traverse with DeltaTree (traverseWithIndex) and Lookup (traverseWithLookup)
    let progress = ProgressCounter.discard();
    let dcache = DecodeCache.memoryCapped(1024 * 1024);
    defer dcache.deinit();

    const t_index = traverseWithIndex(&idx_file, &pack_file, TraverseOptions.defaultOptions(), &progress, &interrupt);
    expect(t_index.ok).toBe(true);
    expect(t_index.statistics.totalObjects()).toBe(5);
    expect(t_index.statistics.num_blobs).toBe(4);
    expect(t_index.statistics.num_commits).toBe(1);

    const t_lookup = traverseWithLookup(&idx_file, &pack_file, &dcache, TraverseOptions.defaultOptions(), &progress, &interrupt);
    expect(t_lookup.ok).toBe(true);
    expect(t_lookup.statistics.totalObjects()).toBe(5);

    // V1 index encoding roundtrip
    let entries_list = PackList<IndexEntry>.init();
    defer entries_list.deinit();
    idx_file.collectEntries(&entries_list);
    let v1_enc = encodeIndex(entries_list.asSlice(), built.checksum, IndexVersion.V1, HashKind.Sha1);
    defer v1_enc.deinit();
    expect(v1_enc.ok).toBe(true);

    let v1_open = IndexFile.fromBytes(v1_enc.index_bytes, "test_v1.idx", HashKind.Sha1);
    expect(v1_open.ok).toBe(true);
    let v1_file = v1_open.file;
    defer v1_file.deinit();
    expect(v1_file.getVersion() == IndexVersion.V1).toBe(true);
    expect(v1_file.numObjects()).toBe(5);
    expect(v1_file.lookup(id_commit) != null).toBe(true);
});

test("gix-pack: MultiIndexFile (MIDX), Bundle write/open, MultiPackBundle, and PackStore FindExt", () => {
    const a_blob = "pack A blob content";
    const shared_blob = "shared blob present in both packs";
    const b_blob = "pack B unique blob content";
    const id_a = computeObjectId(HashKind.Sha1, ObjectKind.Blob, a_blob);
    const id_shared = computeObjectId(HashKind.Sha1, ObjectKind.Blob, shared_blob);
    const id_b = computeObjectId(HashKind.Sha1, ObjectKind.Blob, b_blob);

    let ba = PackBytesBuilder.init(PackVersion.V2, HashKind.Sha1);
    defer ba.deinit();
    * = ba.addObject(ObjectKind.Blob, a_blob) ?? unreachable;
    * = ba.addObject(ObjectKind.Blob, shared_blob) ?? unreachable;
    let pack_a = ba.build();
    defer pack_a.deinit();

    let bb = PackBytesBuilder.init(PackVersion.V2, HashKind.Sha1);
    defer bb.deinit();
    * = bb.addObject(ObjectKind.Blob, shared_blob) ?? unreachable;
    * = bb.addObject(ObjectKind.Blob, b_blob) ?? unreachable;
    let pack_b = bb.build();
    defer pack_b.deinit();

    let interrupt = InterruptFlag.new();
    let idx_a_res = writeIndexFromPackBytes(pack_a.pack_bytes, IndexVersion.V2, HashKind.Sha1, null, &interrupt);
    defer idx_a_res.deinit();
    let idx_b_res = writeIndexFromPackBytes(pack_b.pack_bytes, IndexVersion.V2, HashKind.Sha1, null, &interrupt);
    defer idx_b_res.deinit();
    expect(idx_a_res.ok && idx_b_res.ok).toBe(true);

    let idx_a = (IndexFile.fromBytes(idx_a_res.index_bytes, "pack-a.idx", HashKind.Sha1)).file;
    defer idx_a.deinit();
    let idx_b = (IndexFile.fromBytes(idx_b_res.index_bytes, "pack-b.idx", HashKind.Sha1)).file;
    defer idx_b.deinit();

    // Write MIDX combining pack-a.idx and pack-b.idx (deduplicates shared_blob -> 3 unique objects)
    const inputs: [2]MultiIndexInput = [
        MultiIndexInput{ name: "pack-b.idx", index: &idx_b },
        MultiIndexInput{ name: "pack-a.idx", index: &idx_a },
    ];
    let midx_w = writeMultiIndex(inputs[0..2], HashKind.Sha1);
    defer midx_w.deinit();
    expect(midx_w.ok).toBe(true);
    expect(midx_w.num_indices).toBe(2);
    expect(midx_w.num_objects).toBe(3);

    let midx_open = MultiIndexFile.fromBytes(midx_w.midx_bytes, "multi-pack-index");
    expect(midx_open.ok).toBe(true);
    let midx = midx_open.file;
    expect(midx.numObjects()).toBe(3);
    expect(midx.numIndices()).toBe(2);
    expect(std.mem.eql(u8, midx.indexNameAt(0) ?? "", "pack-a.idx")).toBe(true);
    expect(std.mem.eql(u8, midx.indexNameAt(1) ?? "", "pack-b.idx")).toBe(true);

    let progress = ProgressCounter.discard();
    const midx_ver = verifyMultiIndexIntegrity(&midx, &progress, &interrupt);
    expect(midx_ver.ok).toBe(true);

    // Attach DataFiles into MultiPackBundle and register inside PackStore
    let mp = MultiPackBundle.init(midx, 10);
    * = mp.addPack((DataFile.fromBytes(pack_a.pack_bytes, "pack-a.pack", HashKind.Sha1, 10)).file);
    * = mp.addPack((DataFile.fromBytes(pack_b.pack_bytes, "pack-b.pack", HashKind.Sha1, 11)).file);

    let store = PackStore.withCaches(HashKind.Sha1, 1024 * 1024, 1024 * 1024);
    defer store.deinit();
    * = store.addMultiPackBundle(mp);

    expect(store.contains(id_a)).toBe(true);
    expect(store.contains(id_shared)).toBe(true);
    expect(store.contains(id_b)).toBe(true);

    let buf = PackList<u8>.init();
    defer buf.deinit();
    const found_b = store.findBlob(id_b, &buf);
    expect(found_b.ok).toBe(true);
    expect(std.mem.eql(u8, buf.asSlice(), b_blob)).toBe(true);

    // WrongObjectKind when asking for commit on a blob
    const wrong = store.findCommit(id_a, &buf);
    expect(wrong.ok).toBe(false);
    expect(wrong.err.kind == PackErrorKind.WrongObjectKind).toBe(true);

    // Write bundle to disk, reopen via Bundle.at, and verify integrity
    const tmp_dir = "/tmp/test_gix_pack_bundle_dir";
    let bw = writeBundleToDirectory(
        pack_a.pack_bytes,
        tmp_dir,
        BundleWriteOptions.defaultOptions(HashKind.Sha1),
        null,
        &interrupt,
    );
    defer {
        if (bw.pack_path.len > 0 && fsExists(bw.pack_path)) fsRemove(bw.pack_path) catch {};
        if (bw.index_path.len > 0 && fsExists(bw.index_path)) fsRemove(bw.index_path) catch {};
        if (fsExists(tmp_dir)) fsRmdir(tmp_dir) catch {};
        bw.deinit();
    }
    expect(bw.ok).toBe(true);

    let reopened = bw.toBundle(HashKind.Sha1);
    expect(reopened.ok).toBe(true);
    let bundle = reopened.bundle;
    defer bundle.deinit();
    expect(bundle.numObjects()).toBe(2);
    const bfound = bundle.find(id_a, &buf);
    expect(bfound.found).toBe(true);
    expect(std.mem.eql(u8, buf.asSlice(), a_blob)).toBe(true);

    let vcache = DecodeCache.never();
    const bver = bundle.verifyIntegrity(&vcache, VerifyIntegrityOptions.defaultOptions(), &progress, &interrupt);
    expect(bver.ok).toBe(true);
    expect(bver.pack_traverse_outcome.totalObjects()).toBe(2);

    // Repack selected OIDs from PackStore
    const repack_ids: [2]ObjectId = [id_a, id_b];
    let repacked = store.buildPackFromOids(repack_ids[0..2], PackVersion.V2);
    defer repacked.deinit();
    expect(repacked.ok).toBe(true);
    expect(repacked.entries.len()).toBe(2);
});
