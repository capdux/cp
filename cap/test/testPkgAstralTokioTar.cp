// cap/test/testPkgAstralTokioTar.cp — Comprehensive tests for `astral-tokio-tar`
const std = @import("std");
import { expect } from "cap:test";
import {
    EntryType,
    HeaderMode,
    Header,
    OldHeader,
    UstarHeader,
    GnuHeader,
    paxExtensions,
    appendPaxRecord,
    PaxOverrides,
    Builder,
    Archive,
    ArchiveBuilder,
    VirtualFs,
    sanitizeArchivePath,
    validateLinkTarget,
    SparseMap,
    parsePaxSparseMap,
    detectSparseExtents,
    packSparseData,
    encodePaxSparseV1,
    decodePaxSparseV1,
    EntryIo,
    ChunkedReader,
    XattrList,
    percentDecode,
    preflightUnpack,
    inspectArchive,
    extractEntryBytes,
    concatenateArchives,
    filterArchiveByPrefix,
    ArchiveIndex,
    PermissionBits,
    stripPathComponents,
    matchGlob,
    isWindowsReservedName,
    diffArchives,
    archivesContentEqual,
} from "astral-tokio-tar";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. EntryType roundtrip and predicates
    {
        expect(EntryType.fromByte('0').isFile());
        expect(EntryType.fromByte(0).isFile());
        expect(EntryType.fromByte('5').isDir());
        expect(EntryType.fromByte('2').isSymlink());
        expect(EntryType.fromByte('1').isHardLink());
        expect(EntryType.fromByte('x').isPaxLocalExtensions());
        expect(EntryType.fromByte('g').isPaxGlobalExtensions());
        expect(EntryType.fromByte('L').isGnuLongname());
        expect(EntryType.fromByte('K').isGnuLonglink());
        expect(EntryType.fromByte('S').isGnuSparse());
        expect(EntryType.dir().asByte() == '5');
    }

    // 2. PAX extensions with embedded newlines in values
    {
        let pax_buf = std.ArrayListUnmanaged(u8).empty;
        defer pax_buf.deinit(alloc);
        appendPaxRecord(alloc, &pax_buf, "path", "very/long/dir/file.txt")?;
        appendPaxRecord(alloc, &pax_buf, "SCHILY.xattr.user.comment", "line one\nline two")?;
        appendPaxRecord(alloc, &pax_buf, "size", "123456")?;

        let it = paxExtensions(pax_buf.items);
        const e1 = (it.next()?).?;
        expect(std.mem.eql(u8, e1.key()?, "path"));
        expect(std.mem.eql(u8, e1.value()?, "very/long/dir/file.txt"));

        const e2 = (it.next()?).?;
        expect(std.mem.eql(u8, e2.key()?, "SCHILY.xattr.user.comment"));
        expect(std.mem.eql(u8, e2.value()?, "line one\nline two"));

        const e3 = (it.next()?).?;
        expect(std.mem.eql(u8, e3.key()?, "size"));
        expect(std.mem.eql(u8, e3.value()?, "123456"));
        expect((it.next()?) == null);

        // Xattr extraction from PAX
        let xattrs = XattrList.parseFromPax(alloc, pax_buf.items)?;
        defer xattrs.deinit();
        expect(xattrs.len() == 1);
        expect(std.mem.eql(u8, xattrs.get("user.comment").?, "line one\nline two"));
    }

    // 3. Builder -> Archive roundtrip with files, dirs, symlinks, PAX long paths, GNU LongName
    {
        let b = Builder.new(alloc);
        defer b.deinit();
        b.setMode(.Deterministic);

        b.appendDir("src")?;
        b.appendFile("src/hello.txt", "Hello, astral-tokio-tar!")?;
        b.appendSymlink("src/link.txt", "hello.txt")?;

        // Long path (> 100 bytes) triggers automatic PAX path extension
        const long_path = "a_very_deep_directory_hierarchy_for_testing_pax_and_ustar_splitting_with_more_than_one_hundred_and_twenty_characters_total/payload.bin";
        b.appendFile(long_path, "DEEP_PAYLOAD")?;

        const tar_bytes = b.intoBytes()?;
        defer alloc.free(tar_bytes);
        expect(tar_bytes.len >= 1024 and (tar_bytes.len % 512) == 0);

        // Inspect summary
        const summary = inspectArchive(alloc, tar_bytes)?;
        expect(summary.total_entries == 4);
        expect(summary.regular_files == 2);
        expect(summary.directories == 1);
        expect(summary.symlinks == 1);

        // Extract specific entry
        const extracted = extractEntryBytes(alloc, tar_bytes, long_path)?;
        defer alloc.free(extracted);
        expect(std.mem.eql(u8, extracted, "DEEP_PAYLOAD"));

        // Unpack into VirtualFs
        let ab = ArchiveBuilder.new(alloc, tar_bytes);
        * = ab.setPreserveMtime(true);
        let arch = ab.build();
        let vfs = VirtualFs.init(alloc);
        defer vfs.deinit();
        const count = arch.unpackIntoVirtualFs(&vfs)?;
        expect(count == 4);
        const fnode = vfs.find("src/hello.txt").?;
        expect(std.mem.eql(u8, fnode.data, "Hello, astral-tokio-tar!"));

        // Random-access ArchiveIndex
        let idx = ArchiveIndex.build(alloc, tar_bytes)?;
        defer idx.deinit();
        expect(idx.len() == 4);
        const ie = idx.find("src/hello.txt").?;
        const zero_copy = idx.readPayloadSlice(tar_bytes, ie)?;
        expect(std.mem.eql(u8, zero_copy, "Hello, astral-tokio-tar!"));

        // Filter & diff
        const filtered = filterArchiveByPrefix(alloc, tar_bytes, "src/")?;
        defer alloc.free(filtered);
        const fsum = inspectArchive(alloc, filtered)?;
        expect(fsum.total_entries == 2);

        expect(archivesContentEqual(alloc, tar_bytes, tar_bytes)?);
        let diff = diffArchives(alloc, tar_bytes, filtered, false)?;
        defer diff.deinit();
        expect(!diff.isEqual() and diff.countByKind(.Removed) == 2);
    }

    // 4. Security hardening: path traversal & external symlink rejection
    {
        const trav_rejected = blk: {
            * = sanitizeArchivePath(alloc, "foo/../../etc/passwd") catch (e) {
                break :blk e == error.PathTraversal;
            };
            break :blk false;
        };
        expect(trav_rejected);

        const abs_rejected = blk: {
            * = sanitizeArchivePath(alloc, "/etc/passwd") catch (e) {
                break :blk e == error.AbsolutePathRejected;
            };
            break :blk false;
        };
        expect(abs_rejected);

        const sym_rejected = blk: {
            validateLinkTarget("a/link", "../../outside", false) catch (e) {
                break :blk e == error.ExternalSymlinkRejected;
            };
            break :blk false;
        };
        expect(sym_rejected);

        // Safe relative symlink inside root succeeds
        validateLinkTarget("a/b/link", "../c/file.txt", false)?;
    }

    // 5. Sparse file detection, PAX 1.0 encode/decode, and streaming EntryIo
    {
        let raw: [2048]u8 = @splat(0);
        @memcpy(raw[0..5], "START");
        @memcpy(raw[1536..1539], "END");

        let smap = detectSparseExtents(alloc, &raw, 512)?;
        defer smap.deinit();
        expect(smap.extents.items.len == 2);

        const packed_bytes = packSparseData(alloc, &raw, &smap)?;
        defer alloc.free(packed_bytes);
        expect(packed_bytes.len == 8);

        const v1 = encodePaxSparseV1(alloc, &smap, packed_bytes)?;
        defer alloc.free(v1);
        let decoded = decodePaxSparseV1(alloc, v1, 2048)?;
        defer decoded.map.deinit();

        let eio = EntryIo.fromSparseMap(alloc, &decoded.map, v1[decoded.data_offset..])?;
        defer eio.deinit();
        const expanded = eio.readAll(alloc)?;
        defer alloc.free(expanded);
        expect(expanded.len == 2048);
        expect(std.mem.eql(u8, expanded, &raw));
    }

    // 6. Permissions, glob matching, strip-components, Windows reserved names
    {
        const perm = PermissionBits.fromMode(0o755);
        const ls = perm.formatLsMode(.Directory);
        expect(std.mem.eql(u8, &ls, "drwxr-xr-x"));

        expect(std.mem.eql(u8, stripPathComponents("a/b/c.txt", 1).?, "b/c.txt"));
        expect(stripPathComponents("a/b", 2) == null);
        expect(matchGlob("src/*.cp", "src/index.cp"));
        expect(!matchGlob("src/*.rs", "src/index.cp"));
        expect(isWindowsReservedName("CON"));
        expect(isWindowsReservedName("nul.txt"));
        expect(!isWindowsReservedName("config.toml"));
    }
}
