import { mkdir, writeFileSync, readFileSync, remove } from "cap:fs";
import {
    AdmZip,
    AdmZipError,
    ExtractOptions,
    ExtraFieldBuilder,
    findExtraField,
    parseExtendedTimestamp,
    parseInfoZipUnix,
    diffArchives,
    formatArchiveListing,
    checkPathSafety,
    isZipBuffer,
    EXTENDED_TIMESTAMP_EXTRA,
    INFOZIP_UNIX_NEW_EXTRA,
} from "../../packages/adm-zip/src/index.cp";
const std = @import("std");

fn testCreateReadRoundTrip(alloc: std.mem.Allocator): !void {
    let zip = try AdmZip.init(alloc);
    defer zip.deinit(alloc);

    try zip.addDirectory(alloc, "docs");
    try zip.addFile(alloc, "docs/hello.txt", "Hello ADM-ZIP from CP! Repeated text repeated text repeated text.", "greeting", 0o644);
    try zip.addFile(alloc, "README.md", "# AdmZip\nPure CP ZIP library.", "", 0o644);
    try zip.addZipComment(alloc, "Archive created by CP adm-zip");

    const buf = try zip.toBuffer(alloc);
    defer alloc.free(buf);
    try std.testing.expect(isZipBuffer(buf));

    // Re-open from buffer and verify everything
    let z2 = try AdmZip.initFromBuffer(alloc, buf);
    defer z2.deinit(alloc);

    try std.testing.expectEqual(@as(usize, 3), z2.getEntryCount());
    try std.testing.expectEqualStrings("Archive created by CP adm-zip", z2.getZipComment());
    try std.testing.expectEqualStrings("greeting", z2.getZipEntryComment("docs/hello.txt"));
    try std.testing.expect(z2.testArchive(alloc, null));

    const txt = try z2.readAsText(alloc, "docs/hello.txt", null);
    defer alloc.free(txt);
    try std.testing.expectEqualStrings("Hello ADM-ZIP from CP! Repeated text repeated text repeated text.", txt);

    // Update, rename, copy, delete
    try z2.updateFile(alloc, "README.md", "# Updated");
    try std.testing.expect(try z2.renameFile(alloc, "README.md", "INFO.md"));
    try std.testing.expect(try z2.copyEntry(alloc, "INFO.md", "COPY.md", null));
    try std.testing.expect(z2.deleteFile(alloc, "INFO.md"));
    try std.testing.expect(!z2.hasEntry("INFO.md"));
    try std.testing.expect(z2.hasEntry("COPY.md"));

    const listing = try formatArchiveListing(alloc, &z2.zip);
    defer alloc.free(listing);
    try std.testing.expect(std.mem.indexOf(u8, listing, "COPY.md") != null);

    // Diff original vs modified
    const diffs = try diffArchives(alloc, &zip.zip, &z2.zip);
    defer alloc.free(diffs);
    try std.testing.expect(diffs.len >= 3);
}

fn testZipCryptoAndExtract(alloc: std.mem.Allocator): !void {
    let zip = try AdmZip.init(alloc);
    defer zip.deinit(alloc);
    try zip.addEncryptedFile(alloc, "secret.txt", "top-secret-payload-12345", "hunter2", 987654321);
    const buf = try zip.toBuffer(alloc);
    defer alloc.free(buf);

    let z2 = try AdmZip.initFromBuffer(alloc, buf);
    defer z2.deinit(alloc);

    // Wrong password rejected
    const bad = z2.readAsText(alloc, "secret.txt", "wrongpass");
    try std.testing.expectError(AdmZipError.WrongPassword, bad);

    // Correct password succeeds
    const ok = try z2.readAsText(alloc, "secret.txt", "hunter2");
    defer alloc.free(ok);
    try std.testing.expectEqualStrings("top-secret-payload-12345", ok);

    // Zip-Slip path safety check
    try std.testing.expect(!checkPathSafety(alloc, "/tmp/extract_dir", "../../etc/passwd"));
    try std.testing.expect(checkPathSafety(alloc, "/tmp/extract_dir", "sub/ok.txt"));

    // Write & extract to filesystem
    const out_zip = "/tmp/test_adm_zip_out.zip";
    const out_dir = "/tmp/test_adm_zip_extract";
    try zip.writeZip(alloc, out_zip);
    defer remove(out_zip);

    let z3 = try AdmZip.initFromFile(alloc, out_zip);
    defer z3.deinit(alloc);
    const stats = try z3.extractAllTo(alloc, out_dir, true, "hunter2");
    try std.testing.expectEqual(@as(usize, 1), stats.files_extracted);
    const extracted = readFileSync("/tmp/test_adm_zip_extract/secret.txt");
    try std.testing.expectEqualStrings("top-secret-payload-12345", extracted);
    remove("/tmp/test_adm_zip_extract/secret.txt");
}

fn testExtraFields(alloc: std.mem.Allocator): !void {
    let b = ExtraFieldBuilder.init();
    defer b.deinit(alloc);
    try b.appendExtendedTimestamp(alloc, 1700000000, 1700000100, null);
    try b.appendInfoZipUnix(alloc, 1000, 1000);
    const raw = try b.toOwnedSlice(alloc);
    defer alloc.free(raw);

    const ts_raw = findExtraField(raw, EXTENDED_TIMESTAMP_EXTRA).?;
    const ts = parseExtendedTimestamp(ts_raw).?;
    try std.testing.expectEqual(@as(u32, 1700000000), ts.mtime.?);
    try std.testing.expectEqual(@as(u32, 1700000100), ts.atime.?);

    const ux_raw = findExtraField(raw, INFOZIP_UNIX_NEW_EXTRA).?;
    const ux = parseInfoZipUnix(ux_raw).?;
    try std.testing.expectEqual(@as(u32, 1000), ux.uid);
    try std.testing.expectEqual(@as(u32, 1000), ux.gid);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testCreateReadRoundTrip(alloc);
    try testZipCryptoAndExtract(alloc);
    try testExtraFields(alloc);
}
