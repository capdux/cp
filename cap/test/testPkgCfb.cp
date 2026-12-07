// Comprehensive test suite for cfb (crates.io/cfb@0.17.0 — Microsoft Compound File Binary / OLE2).
const std = @import("std");
import {
    HEADER_LEN,
    MINI_STREAM_CUTOFF,
    Version,
    Validation,
    SeekFrom,
    Ordering,
    Uuid16,
    Timestamp,
    UNIX_EPOCH_TIMESTAMP,
    Header,
    compareNames,
    canonicalizePath,
    validateNameSlice,
    CompoundFile,
    create,
    createWithVersion,
    open,
    openStrict,
} from "cfb";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // --------------------------------------------------------------------- //
    // 1. Header V3 & V4 round-trip + Strict vs Permissive validation
    // --------------------------------------------------------------------- //
    {
        const h3 = Header.initDefault(.V3);
        const h3_bytes = try h3.toBytes(alloc);
        defer alloc.free(h3_bytes);
        if (h3_bytes.len != HEADER_LEN) return error.HeaderLenFailed;
        if (!Header.hasValidMagic(h3_bytes)) return error.HeaderMagicFailed;

        const h3_back = try Header.readFrom(h3_bytes, .Strict);
        if (!h3.eql(h3_back)) return error.HeaderV3RoundTripFailed;

        // V3 with non-zero num_dir_sectors: rejected in Strict, normalized to 0 in Permissive.
        let mut_h3 = try alloc.dupe(u8, h3_bytes);
        defer alloc.free(mut_h3);
        mut_h3[40] = 37;
        let strict_failed = false;
        const strict_chk = Header.readFrom(mut_h3, .Strict) catch blk: {
            strict_failed = true;
            break :blk h3;
        };
        * = strict_chk;
        if (!strict_failed) return error.HeaderStrictShouldFail;
        const perm_h3 = try Header.readFrom(mut_h3, .Permissive);
        if (perm_h3.num_dir_sectors != 0) return error.HeaderPermissiveNormalizeFailed;

        const h4 = Header.initDefault(.V4);
        const h4_bytes = try h4.toBytes(alloc);
        defer alloc.free(h4_bytes);
        const h4_back = try Header.readFrom(h4_bytes, .Strict);
        if (!h4.eql(h4_back)) return error.HeaderV4RoundTripFailed;
    }

    // --------------------------------------------------------------------- //
    // 2. Timestamp (Windows FILETIME <-> Unix epoch) & Uuid16 CLSID codec
    // --------------------------------------------------------------------- //
    {
        const epoch = Timestamp.fromUnixSecs(0);
        if (epoch.value() != UNIX_EPOCH_TIMESTAMP) return error.TimestampEpochFailed;
        if (epoch.toUnixSecs() != 0) return error.TimestampEpochBackFailed;

        // 2017-03-18 18:46:36 UTC
        const t2017 = Timestamp.fromUnixSecs(1489862796);
        if (t2017.value() != 131343363960000000) return error.Timestamp2017Failed;
        if (t2017.toUnixSecs() != 1489862796) return error.Timestamp2017BackFailed;

        // 1969-07-20 20:17:00 UTC (before Unix epoch)
        const t1969 = Timestamp.fromUnixSecs(-14182980);
        if (t1969.value() != 116302906200000000) return error.Timestamp1969Failed;
        if (t1969.toUnixSecs() != -14182980) return error.Timestamp1969BackFailed;

        const clsid = try Uuid16.parse("F29F85E0-4FF9-1068-AB91-08002B27B3D9");
        let clsid_buf: [16]u8 = [0; 16];
        try clsid.writeClsid(&clsid_buf, 0);
        // Check mixed-endian first 4 bytes (d1 = 0xF29F85E0 -> LE: E0 85 9F F2)
        if (clsid_buf[0] != 0xe0 || clsid_buf[1] != 0x85 || clsid_buf[2] != 0x9f || clsid_buf[3] != 0xf2) {
            return error.ClsidEndianFailed;
        }
        const clsid_back = try Uuid16.readClsid(&clsid_buf, 0);
        if (!clsid.eql(clsid_back)) return error.ClsidRoundTripFailed;
    }

    // --------------------------------------------------------------------- //
    // 3. Path normalization & MS-CFB shortlex case-insensitive name ordering
    // --------------------------------------------------------------------- //
    {
        if (compareNames("foobar", "FOOBAR") != .Equal) return error.CompareCaseFailed;
        if (compareNames("foo", "barfoo") != .Less) return error.CompareShortlexFailed;
        if (compareNames("Foo", "bar") != .Greater) return error.CompareAlphaFailed;

        const canon = try canonicalizePath(alloc, "foo/bar/../baz/");
        defer alloc.free(canon);
        if (!std.mem.eql(u8, canon, "/foo/baz")) return error.CanonicalizePathFailed;

        try validateNameSlice("Valid_Stream_Name_31_Chars_1234");
        let bad_name_failed = false;
        validateNameSlice("bad/name") catch {
            bad_name_failed = true;
        };
        if (!bad_name_failed) return error.BadNameShouldFail;
    }

    // --------------------------------------------------------------------- //
    // 4. V4 CompoundFile: storages, mini-stream, regular stream, promotion,
    //    seeking, truncation, metadata, walk, removal, and strict round-trip
    // --------------------------------------------------------------------- //
    {
        let comp = try create(alloc);
        defer comp.deinit();
        if (comp.version() != .V4) return error.DefaultVersionShouldBeV4;

        // Nested storages
        try comp.createStorage("/alpha");
        try comp.createStorageAll("/beta/gamma/delta");
        if (!comp.exists("/alpha")) return error.StorageMissing;
        if (!comp.isStorage("/beta/gamma/delta")) return error.NestedStorageMissing;
        if (comp.isStream("/alpha")) return error.StorageReportedAsStream;

        // Metadata: CLSID, state bits, timestamps
        const storage_clsid = try Uuid16.parse("00020820-0000-0000-C000-000000000046");
        try comp.setStorageClsid("/alpha", storage_clsid);
        try comp.setStorageStateBits("/alpha", 0xdeadbeef);
        const custom_ts = Timestamp.fromUnixSecs(1700000000);
        try comp.setCreatedTime("/alpha", custom_ts);
        try comp.setTimestamp("/alpha", custom_ts);

        {
            let alpha_entry = try comp.entry(alloc, "/alpha");
            defer alpha_entry.deinit(alloc);
            if (!alpha_entry.clsid().eql(storage_clsid)) return error.ClsidMismatch;
            if (alpha_entry.stateBits() != 0xdeadbeef) return error.StateBitsMismatch;
            if (!alpha_entry.created().eql(custom_ts)) return error.CreatedTimeMismatch;
            if (!alpha_entry.modified().eql(custom_ts)) return error.ModifiedTimeMismatch;
        }

        // Write a mini-stream (< 4096 bytes)
        const mini_payload = "Hello, Compound File Binary mini-stream!";
        {
            let s = try comp.createNewStream("/alpha/hello");
            defer s.deinit();
            try s.writeAll(mini_payload);
            try s.flush();
            if (s.len() != mini_payload.len) return error.MiniStreamLenFailed;
        }
        if (!comp.isStream("/alpha/hello")) return error.MiniStreamNotStream;

        // Write a regular stream (> 4096 bytes, e.g., 10,000 bytes)
        const large_len: usize = 10000;
        let large_payload = try alloc.alloc(u8, large_len);
        defer alloc.free(large_payload);
        let i: usize = 0;
        while (i < large_len) : (i += 1) {
            large_payload[i] = ((i * 31 + 7) & 0xff) as u8;
        }
        {
            let s = try comp.createStream("/beta/large.bin");
            defer s.deinit();
            try s.writeAll(large_payload);
            try s.flush();
            if (s.len() != large_len) return error.LargeStreamLenFailed;
        }

        // Mini-stream -> Regular stream automatic promotion when crossing 4096B cutoff
        {
            let s = try comp.createStream("/beta/gamma/promoted");
            defer s.deinit();
            let part1: [2000]u8 = [0xAA; 2000];
            try s.writeAll(&part1);
            try s.flush();
            // Now append 3000 more bytes (total 5000 >= 4096 -> triggers mini-to-regular promotion)
            let part2: [3000]u8 = [0xBB; 3000];
            try s.writeAll(&part2);
            try s.flush();
            if (s.len() != 5000) return error.PromotedLenFailed;
        }

        // Stream seeking, partial overwrite, and truncation (regular -> mini demotion)
        {
            let s = try comp.openStream("/beta/gamma/promoted");
            defer s.deinit();
            const pos1 = try s.seek(SeekFrom{ .Start = 1995 });
            if (pos1 != 1995) return error.SeekStartFailed;
            let probe: [10]u8 = [0; 10];
            try s.readExact(&probe);
            let k: usize = 0;
            while (k < 5) : (k += 1) {
                if (probe[k] != 0xAA) return error.PromotedPrefixCorrupt;
            }
            k = 5;
            while (k < 10) : (k += 1) {
                if (probe[k] != 0xBB) return error.PromotedSuffixCorrupt;
            }

            // Seek from end and overwrite last 4 bytes
            * = try s.seek(SeekFrom{ .End = -4 });
            const tag: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];
            try s.writeAll(&tag);
            try s.flush();

            // Verify overwrite via seek Current
            * = try s.seek(SeekFrom{ .Current = -4 });
            let check_tag: [4]u8 = [0; 4];
            try s.readExact(&check_tag);
            if (!std.mem.eql(u8, &check_tag, &tag)) return error.OverwriteFailed;

            // Truncate down to 100 bytes (demotes back to mini-stream!)
            try s.setLen(100);
            if (s.len() != 100) return error.TruncateLenFailed;
            * = try s.seek(SeekFrom{ .Start = 0 });
            let truncated = try s.readAll(alloc);
            defer alloc.free(truncated);
            if (truncated.len != 100) return error.TruncateReadLenFailed;
            k = 0;
            while (k < 100) : (k += 1) {
                if (truncated[k] != 0xAA) return error.TruncateContentCorrupt;
            }
        }

        // Walk directory tree and verify root + nested entries exist
        {
            let it = try comp.walk(alloc);
            defer it.deinit();
            let count: usize = 0;
            let saw_root = false;
            let saw_hello = false;
            let saw_large = false;
            while (e := it.next()) {
                count += 1;
                if (e.isRoot()) saw_root = true;
                if (std.mem.eql(u8, e.path(), "/alpha/hello")) saw_hello = true;
                if (std.mem.eql(u8, e.path(), "/beta/large.bin")) saw_large = true;
            }
            if (!saw_root || !saw_hello || !saw_large || count < 7) {
                return error.WalkMissingEntries;
            }
        }

        // Serialize -> re-open with openStrict and verify all data & metadata survived!
        const serialized = try comp.toBytes(alloc);
        defer alloc.free(serialized);

        {
            let reopened = try openStrict(alloc, serialized);
            defer reopened.deinit();
            if (reopened.version() != .V4) return error.ReopenVersionFailed;

            // Case-insensitive lookup test ("/ALPHA/HELLO")
            const read_mini = try reopened.readStreamBytes(alloc, "/ALPHA/HELLO");
            defer alloc.free(read_mini);
            if (!std.mem.eql(u8, read_mini, mini_payload)) return error.ReopenMiniMismatch;

            const read_large = try reopened.readStreamBytes(alloc, "/beta/large.bin");
            defer alloc.free(read_large);
            if (!std.mem.eql(u8, read_large, large_payload)) return error.ReopenLargeMismatch;

            let a_entry = try reopened.entry(alloc, "/alpha");
            defer a_entry.deinit(alloc);
            if (!a_entry.clsid().eql(storage_clsid)) return error.ReopenClsidMismatch;
            if (a_entry.stateBits() != 0xdeadbeef) return error.ReopenStateBitsMismatch;
        }

        // Remove stream and removeStorageAll + copyTo compaction
        try comp.removeStream("/alpha/hello");
        if (comp.exists("/alpha/hello")) return error.RemoveStreamFailed;
        try comp.removeStorage("/alpha");
        if (comp.exists("/alpha")) return error.RemoveStorageFailed;
        try comp.removeStorageAll("/beta/gamma");
        if (comp.exists("/beta/gamma")) return error.RemoveStorageAllFailed;

        let compacted = try comp.copyTo(alloc);
        defer compacted.deinit();
        const compacted_large = try compacted.readStreamBytes(alloc, "/beta/large.bin");
        defer alloc.free(compacted_large);
        if (!std.mem.eql(u8, compacted_large, large_payload)) return error.CompactedLargeMismatch;
    }

    // --------------------------------------------------------------------- //
    // 5. V3 CompoundFile (512-byte sectors) full round-trip + intoInner
    // --------------------------------------------------------------------- //
    {
        let v3 = try createWithVersion(alloc, .V3);
        try v3.createStorage("/docs");
        try v3.writeStreamBytes("/docs/readme.txt", "CFB Version 3 with 512-byte sectors");

        // Write a 6000-byte regular stream in V3 (spans 12 512-byte sectors)
        let v3_big = try alloc.alloc(u8, 6000);
        defer alloc.free(v3_big);
        let i: usize = 0;
        while (i < 6000) : (i += 1) {
            v3_big[i] = ((i ^ 0x5A) & 0xff) as u8;
        }
        try v3.writeStreamBytes("/docs/data.bin", v3_big);

        const raw_v3 = try v3.intoInner();
        defer alloc.free(raw_v3);

        let reopened_v3 = try openStrict(alloc, raw_v3);
        defer reopened_v3.deinit();
        if (reopened_v3.version() != .V3) return error.ReopenV3VersionFailed;

        const txt = try reopened_v3.readStreamBytes(alloc, "/docs/readme.txt");
        defer alloc.free(txt);
        if (!std.mem.eql(u8, txt, "CFB Version 3 with 512-byte sectors")) return error.ReopenV3MiniMismatch;

        const big_back = try reopened_v3.readStreamBytes(alloc, "/docs/data.bin");
        defer alloc.free(big_back);
        if (!std.mem.eql(u8, big_back, v3_big)) return error.ReopenV3BigMismatch;

        // Verify open() (Permissive) also succeeds
        let perm_v3 = try open(alloc, raw_v3);
        defer perm_v3.deinit();
        if (!perm_v3.isStream("/docs/readme.txt")) return error.PermissiveV3OpenFailed;
    }

    // Suppress unused import warning on MINI_STREAM_CUTOFF / Ordering
    if (MINI_STREAM_CUTOFF != 4096) return error.CutoffConstFailed;
    if (!Ordering.Less.isLess()) return error.OrderingConstFailed;
    if (!Validation.Strict.isStrict()) return error.ValidationConstFailed;
}
