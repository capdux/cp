// Comprehensive tests for gix-odb (crates.io/gix-odb@0.88.0)
const std = @import("std");
import { writeFileSync } from "cap:fs";
import {
    HashKind,
    ObjectId,
    Prefix,
    ObjectKind,
    OdbList,
    OdbErrorKind,
    CompressionLevel,
    Header,
    PackedHeaderOutcome,
    Location,
    RefreshMode,
    Slots,
    InitOptions,
    PackId,
    Replacement,
    sortReplacements,
    resolveReplacement,
    freeBytes,
    mkdirRecursive,
    removeTree,
    parseAlternates,
    quoteAnsiC,
    unquoteAnsiC,
    resolveAlternates,
    hashPath,
    LooseStore,
    LoosePrefixStatus,
    MemoryStore,
    Proxy,
    Sink,
    sink,
    ObjectCache,
    PackCache,
    Cache,
    IndexEntry,
    IndexFile,
    PackSlot,
    PrefixCandidate,
    DisambiguationStatus,
    applyGitDelta,
    Store,
    at,
    atOpts,
} from "gix-odb";

fn writeFileBytes(path: []const u8, data: []const u8) {
    writeFileSync(path, data);
}

fn main(): !void {
    const tmp_root = "/tmp/test_gix_odb_suite";
    removeTree(tmp_root);
    mkdirRecursive(tmp_root);
    defer removeTree(tmp_root);

    // =========================================================================
    // 1. Core types: PackId, Header, Location, Slots, Replacement
    // =========================================================================
    const pid_single = PackId.single(42);
    const enc_single = pid_single.toIntrinsicPackId();
    const dec_single = PackId.fromIntrinsicPackId(enc_single);
    if (!dec_single.eql(pid_single)) return error.PackIdSingleRoundtripFailed;

    const pid_multi = PackId.multi(17, 9);
    const enc_multi = pid_multi.toIntrinsicPackId();
    const dec_multi = PackId.fromIntrinsicPackId(enc_multi);
    if (!dec_multi.eql(pid_multi)) return error.PackIdMultiRoundtripFailed;

    const h_loose = Header.fromLoose(ObjectKind.Blob, 128);
    if (!h_loose.isLoose() || h_loose.kind() != ObjectKind.Blob || h_loose.size() != 128 || h_loose.numDeltas() != null) {
        return error.LooseHeaderPropsFailed;
    }
    const h_packed = Header.fromPacked(PackedHeaderOutcome.new(ObjectKind.Commit, 512, 3, 4096, 200));
    if (!h_packed.isPacked() || h_packed.kind() != ObjectKind.Commit || h_packed.size() != 512) {
        return error.PackedHeaderPropsFailed;
    }
    if (nd := h_packed.numDeltas()) {
        if (nd != 3) return error.PackedHeaderDeltasFailed;
    } else {
        return error.PackedHeaderDeltasMissing;
    }

    const loc = Location.new(enc_single, 100, 64);
    if (loc.endOffset() != 164) return error.LocationEndOffsetFailed;

    const slots_given = Slots.given(12);
    if (slots_given.computeSlotCount(50) != 12) return error.SlotsGivenFailed;
    const slots_dyn = Slots.asNeeded(1.2, 16);
    if (slots_dyn.computeSlotCount(5) != 16) return error.SlotsMinFailed;
    if (slots_dyn.computeSlotCount(100) != 120) return error.SlotsScaledFailed;

    // =========================================================================
    // 2. Alternates parsing, ANSI-C quoting, and recursive cycle detection
    // =========================================================================
    const raw_alt = "# comment line\n\n../rel/objects\n/abs/repo/.git/objects\n\"/quoted/path\\twith\\nnewline/\\101\"\n";
    let parsed_alt = parseAlternates(raw_alt);
    defer parsed_alt.deinit();
    if (!parsed_alt.ok || parsed_alt.paths.len != 3) return error.AlternatesParseCountFailed;
    if (!std.mem.eql(u8, parsed_alt.paths.ptr[0], "../rel/objects")) return error.AlternatesParseEntry0Failed;
    if (!std.mem.eql(u8, parsed_alt.paths.ptr[1], "/abs/repo/.git/objects")) return error.AlternatesParseEntry1Failed;
    if (!std.mem.eql(u8, parsed_alt.paths.ptr[2], "/quoted/path\twith\nnewline/A")) return error.AlternatesParseQuotedFailed;

    // Quote / unquote roundtrip
    let quoted = quoteAnsiC("/dir/with\ttab\"quote");
    defer quoted.deinit();
    let unquoted = unquoteAnsiC(quoted.asSlice());
    defer unquoted.deinit();
    if (!unquoted.ok || !std.mem.eql(u8, unquoted.bytes.asSlice(), "/dir/with\ttab\"quote")) {
        return error.QuoteRoundtripFailed;
    }

    // Recursive alternates resolution: A -> B -> C (chain)
    const alt_a = "/tmp/test_gix_odb_suite/alt_a";
    const alt_b = "/tmp/test_gix_odb_suite/alt_b";
    const alt_c = "/tmp/test_gix_odb_suite/alt_c";
    mkdirRecursive("/tmp/test_gix_odb_suite/alt_a/info");
    mkdirRecursive("/tmp/test_gix_odb_suite/alt_b/info");
    mkdirRecursive("/tmp/test_gix_odb_suite/alt_c/info");
    writeFileBytes("/tmp/test_gix_odb_suite/alt_a/info/alternates", "/tmp/test_gix_odb_suite/alt_b\n");
    writeFileBytes("/tmp/test_gix_odb_suite/alt_b/info/alternates", "/tmp/test_gix_odb_suite/alt_c\n");

    let res_chain = resolveAlternates(alt_a, tmp_root);
    defer res_chain.deinit();
    if (!res_chain.ok || res_chain.paths.len != 2) return error.AlternatesChainResolveFailed;

    // Cycle detection: C -> A creates cycle A -> B -> C -> A
    writeFileBytes("/tmp/test_gix_odb_suite/alt_c/info/alternates", "/tmp/test_gix_odb_suite/alt_a\n");
    let res_cycle = resolveAlternates(alt_a, tmp_root);
    defer res_cycle.deinit();
    if (res_cycle.ok || res_cycle.err.kind != OdbErrorKind.AlternateCycle || res_cycle.cycle.len() < 2) {
        return error.AlternatesCycleNotDetected;
    }

    // =========================================================================
    // 3. Loose object store: write, find, header, contains, iter, prefix, verify
    // =========================================================================
    const loose_dir = "/tmp/test_gix_odb_suite/loose_objects";
    mkdirRecursive(loose_dir);
    let loose = LooseStore.at(loose_dir, HashKind.Sha1);
    defer loose.deinit();

    const w_empty = loose.writeBuf(ObjectKind.Blob, "");
    if (!w_empty.ok) return error.LooseWriteEmptyFailed;
    let hex_buf: [64]u8 = @splat(0);
    if (!std.mem.eql(u8, w_empty.id.hexToBuf(hex_buf[0..64]), "e69de29bb2d1d6434b8b29ae775ad8c2e48c5391")) {
        return error.LooseEmptyBlobOidMismatch;
    }

    const w_hello = loose.writeBuf(ObjectKind.Blob, "hello");
    if (!w_hello.ok) return error.LooseWriteHelloFailed;
    if (!std.mem.eql(u8, w_hello.id.hexToBuf(hex_buf[0..64]), "b6fc4c620b67d95f953a5c1c1230aaab5db5a1b0")) {
        return error.LooseHelloBlobOidMismatch;
    }

    if (!loose.contains(w_hello.id)) return error.LooseContainsFailed;
    const hpath = hashPath(w_hello.id, loose_dir);
    defer freeBytes(hpath);
    if (hpath.len < 42) return error.HashPathTooShort;

    const hdr_res = loose.tryHeader(w_hello.id);
    if (!hdr_res.ok || !hdr_res.found || hdr_res.header.kind() != ObjectKind.Blob || hdr_res.header.size() != 5) {
        return error.LooseTryHeaderFailed;
    }

    let read_buf = OdbList<u8>.new();
    defer read_buf.deinit();
    const find_res = loose.tryFind(w_hello.id, &read_buf);
    if (!find_res.ok || !find_res.found || !std.mem.eql(u8, find_res.data.data, "hello")) {
        return error.LooseTryFindFailed;
    }

    let lit = loose.iter();
    defer lit.deinit();
    if (lit.count() != 2) return error.LooseIterCountFailed;

    const pfx_res = Prefix.new(w_hello.id, 7);
    if (!pfx_res.ok) return error.PrefixNewFailed;
    const lp = loose.lookupPrefix(pfx_res.value, null);
    if (lp.status != LoosePrefixStatus.Unique || !lp.id.eql(w_hello.id)) {
        return error.LooseLookupPrefixFailed;
    }

    const verify_loose = loose.verifyIntegrity();
    if (!verify_loose.ok || verify_loose.stats.num_objects != 2) {
        return error.LooseVerifyFailed;
    }

    // =========================================================================
    // 4. MemoryStore & Proxy overlay
    // =========================================================================
    let mem_store = MemoryStore.new(HashKind.Sha1);
    defer mem_store.deinit();
    const mw = mem_store.writeBuf(ObjectKind.Blob, "in-memory-blob");
    if (!mw.ok || !mem_store.contains(mw.id)) return error.MemoryWriteFailed;
    const mf = mem_store.find(mw.id, &read_buf);
    if (!mf.ok || !mf.found || !std.mem.eql(u8, mf.data.data, "in-memory-blob")) return error.MemoryFindFailed;
    const mh = mem_store.tryHeader(mw.id);
    if (!mh.ok || !mh.found || mh.header.size() != 14) return error.MemoryHeaderFailed;
    let snap = mem_store.takeSnapshot();
    defer snap.deinit();
    if (snap.len() != 1) return error.MemorySnapshotFailed;

    let proxy = Proxy.new(loose.clone(), HashKind.Sha1);
    defer proxy.deinit();
    // Proxy reads backing loose object
    if (!proxy.contains(w_hello.id)) return error.ProxyReadBackingFailed;
    // Proxy writes go to memory, not backing disk
    const pw = proxy.writeBuf(ObjectKind.Blob, "overlay-only");
    if (!pw.ok || !proxy.contains(pw.id) || loose.contains(pw.id)) return error.ProxyOverlayIsolationFailed;
    if (proxy.numObjectsInMemory() != 1) return error.ProxyMemoryCountFailed;
    // Persist overlay to backing disk
    const persist_err = proxy.persistMemoryToInner();
    if (persist_err.isErr() || !loose.contains(pw.id)) return error.ProxyPersistFailed;

    // =========================================================================
    // 5. Sink hashing (SHA-1 & SHA-256, uncompressed & compressed)
    // =========================================================================
    let s1 = sink(HashKind.Sha1);
    const sw1 = s1.writeBuf(ObjectKind.Blob, "hello");
    if (!sw1.ok || !sw1.id.eql(w_hello.id)) return error.SinkSha1Mismatch;

    let s1_comp = sink(HashKind.Sha1).compress(CompressionLevel.Fast);
    const sw2 = s1_comp.writeBuf(ObjectKind.Blob, "hello");
    if (!sw2.ok || !sw2.id.eql(w_hello.id) || s1_comp.getStats().compressed_bytes_discarded == 0) {
        return error.SinkCompressedFailed;
    }

    const chunks: [2][]const u8 = ["hel", "lo"];
    const sw_chunks = s1.writeChunks(ObjectKind.Blob, chunks[0..2]);
    if (!sw_chunks.ok || !sw_chunks.id.eql(w_hello.id)) return error.SinkChunksMismatch;

    let s256 = sink(HashKind.Sha256);
    const sw256 = s256.writeBuf(ObjectKind.Blob, "");
    if (!sw256.ok || sw256.id.kind() != HashKind.Sha256) return error.SinkSha256Failed;

    // =========================================================================
    // 6. ObjectCache, PackCache, and Cache wrapper
    // =========================================================================
    let obj_cache = ObjectCache.new(32, 2);
    defer obj_cache.deinit();
    obj_cache.put(w_empty.id, ObjectKind.Blob, "aaaa");
    obj_cache.put(w_hello.id, ObjectKind.Blob, "bbbb");
    if (obj_cache.get(w_empty.id, &read_buf) == null) return error.ObjectCacheHitFailed;
    // Inserting a 3rd entry evicts LRU (`w_hello.id` since `w_empty.id` was just touched)
    obj_cache.put(pw.id, ObjectKind.Blob, "cccc");
    if (obj_cache.stats().evictions != 1 || obj_cache.contains(w_hello.id)) {
        return error.ObjectCacheLruEvictionFailed;
    }

    let pk_cache = PackCache.new(64, 4);
    defer pk_cache.deinit();
    pk_cache.put(1, 100, ObjectKind.Tree, 10, "tree-bytes");
    const pk_hit = pk_cache.get(1, 100, &read_buf);
    if (!pk_hit.hit || pk_hit.kind != ObjectKind.Tree || !std.mem.eql(u8, read_buf.asSlice(), "tree-bytes")) {
        return error.PackCacheHitFailed;
    }
    if (pk_cache.removePack(1) != 1 || pk_cache.len() != 0) return error.PackCacheRemoveFailed;

    let cached_store = Cache.fromLoose(loose.clone());
    defer cached_store.deinit();
    cached_store.setObjectCache(1024, 16);
    const cf1 = cached_store.tryFind(w_hello.id, &read_buf);
    const cf2 = cached_store.tryFind(w_hello.id, &read_buf);
    if (!cf1.ok || !cf2.ok || cached_store.objectCacheStats().hits != 1) {
        return error.CacheWrapperHitFailed;
    }

    // =========================================================================
    // 7. Pack Index (.idx v2) encode/decode, prefix lookup, and Git delta apply
    // =========================================================================
    const id_a = ObjectId.fromHex("1111111111111111111111111111111111111111").value;
    const id_b = ObjectId.fromHex("1111112222222222222222222222222222222222").value;
    const id_c = ObjectId.fromHex("abcdef0123456789abcdef0123456789abcdef01").value;
    const idx_entries: [3]IndexEntry = [
        IndexEntry.new(id_c, 300, 0x33333333),
        IndexEntry.new(id_a, 100, 0x11111111),
        IndexEntry.new(id_b, 200, 0x22222222),
    ];
    let built_idx = IndexFile.fromEntries("test.idx", HashKind.Sha1, idx_entries[0..3]);
    defer built_idx.deinit();
    let encoded_idx = built_idx.encodeV2();
    defer encoded_idx.deinit();

    const parsed_idx_opt = IndexFile.fromBytes("test.idx", encoded_idx.asSlice(), HashKind.Sha1);
    let parsed_idx = parsed_idx_opt ?? return error.IndexV2ParseFailed;
    defer parsed_idx.deinit();
    if (parsed_idx.numObjects() != 3) return error.IndexV2CountFailed;
    if (parsed_idx.lookup(id_b) == null) return error.IndexV2LookupFailed;

    // Ambiguous prefix "111111" matches id_a & id_b
    const amb_pfx = Prefix.fromHex("111111").value;
    const amb_res = parsed_idx.lookupPrefix(amb_pfx, null);
    if (!amb_res.isAmbiguous()) return error.IndexPrefixAmbiguityFailed;

    // Unique prefix "1111111" matches only id_a
    const uniq_pfx = Prefix.fromHex("1111111").value;
    const uniq_res = parsed_idx.lookupPrefix(uniq_pfx, null);
    if (!uniq_res.isUnique() || !uniq_res.id.eql(id_a)) return error.IndexPrefixUniqueFailed;

    // Git delta apply: base "hello world" (11 bytes) -> target "hello CP!" (9 bytes)
    // Delta: base_size=11, target_size=9, copy(off=0, len=6 -> "hello "), insert(3 -> "CP!")
    const delta_bytes: [9]u8 = [11, 9, 0x90, 6, 3, 'C', 'P', '!', 0];
    let delta_out = OdbList<u8>.new();
    defer delta_out.deinit();
    const derr = applyGitDelta("hello world", delta_bytes[0..8], &delta_out);
    if (derr.isErr() || !std.mem.eql(u8, delta_out.asSlice(), "hello CP!")) {
        return error.GitDeltaApplyFailed;
    }

    // =========================================================================
    // 8. Dynamic Store + Handle: replacements, refreshMode, disambiguate, metrics, structure, verify
    // =========================================================================
    const dyn_dir = "/tmp/test_gix_odb_suite/dyn_objects";
    mkdirRecursive(dyn_dir);
    let dyn_init = at(dyn_dir, HashKind.Sha1);
    if (!dyn_init.ok) return error.DynStoreInitFailed;
    let dyn_store = dyn_init.store;
    defer dyn_store.deinit();

    let handle = dyn_store.toHandle();
    defer handle.deinit();
    handle.setObjectCache(4096, 64);

    const dw1 = handle.writeBuf(ObjectKind.Blob, "dynamic-one");
    const dw2 = handle.writeBuf(ObjectKind.Blob, "dynamic-two");
    if (!dw1.ok || !dw2.ok) return error.DynHandleWriteFailed;
    if (!handle.contains(dw1.id) || !handle.existsWithoutRefresh(dw2.id)) return error.DynHandleContainsFailed;

    const df1 = handle.find(dw1.id, &read_buf);
    if (!df1.ok || !df1.found || !std.mem.eql(u8, df1.data.data, "dynamic-one")) return error.DynHandleFindFailed;
    const dh1 = handle.tryHeader(dw1.id);
    if (!dh1.ok || !dh1.found || dh1.header.size() != 11) return error.DynHandleHeaderFailed;

    // Disambiguate prefix starting at 4 hex chars
    const cand = PrefixCandidate.new(dw1.id, 4) ?? return error.PrefixCandidateFailed;
    const disamb = handle.disambiguatePrefix(cand);
    if (!disamb.isUnique() || !disamb.id.eql(dw1.id)) return error.DynDisambiguateFailed;

    // RefreshMode toggle
    handle.refreshNever();
    if (handle.refreshMode() != RefreshMode.Never) return error.DynRefreshModeFailed;

    // Metrics, structure, and full integrity verification
    const m = handle.metrics();
    if (m.num_handles != 1 || m.loose_dbs != 1) return error.DynMetricsFailed;

    let st_res = handle.structure();
    defer st_res.deinit();
    if (!st_res.ok || st_res.records.len < 1) return error.DynStructureFailed;

    let ver_res = handle.verifyIntegrity();
    defer ver_res.deinit();
    if (!ver_res.ok || ver_res.totalLooseObjects() != 2) return error.DynVerifyFailed;

    // Replacement OID test via atOpts
    const rep_list: [1]Replacement = [Replacement.new(dw1.id, dw2.id)];
    let rep_init = atOpts(dyn_dir, HashKind.Sha1, rep_list[0..1], InitOptions.defaultOptions());
    if (!rep_init.ok) return error.DynReplacementInitFailed;
    let rep_store = rep_init.store;
    defer rep_store.deinit();
    let rep_handle = rep_store.toHandle();
    defer rep_handle.deinit();
    const rep_find = rep_handle.find(dw1.id, &read_buf);
    if (!rep_find.ok || !rep_find.found || !std.mem.eql(u8, rep_find.data.data, "dynamic-two")) {
        return error.DynReplacementLookupFailed;
    }
}
