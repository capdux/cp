const std = @import("std");
import {
    Decrypt,
    crc32Bytes,
    DosDateTime,
    parseDateTime,
    encodeDateTime,
    EntrySizeVars,
    parseExtraField,
    PullStream,
    isSafeExtractPath,
    OpenOptions,
    openBuffer,
    ParseOptions,
    parse,
    parseOne,
    ZipEntrySpec,
    buildZipBuffer,
    EntryType,
} from "../../packages/unzipper/src/index.cp";

fn testDateTimeAndHelpers(): !void {
    const dt = DosDateTime{ year: 2026, month: 12, day: 8, hours: 14, minutes: 30, seconds: 22 };
    const enc = encodeDateTime(dt);
    const decoded = parseDateTime(enc.date, enc.time);
    try std.testing.expectEqual(@as(u16, 2026), decoded.year);
    try std.testing.expectEqual(@as(u8, 12), decoded.month);
    try std.testing.expectEqual(@as(u8, 8), decoded.day);
    try std.testing.expectEqual(@as(u8, 14), decoded.hours);
    try std.testing.expectEqual(@as(u8, 30), decoded.minutes);
    try std.testing.expectEqual(@as(u8, 22), decoded.seconds);

    try std.testing.expectEqual(@as(u32, 0xCBF43926), crc32Bytes("123456789"));
    try std.testing.expect(isSafeExtractPath("dir/file.txt"));
    try std.testing.expect(!isSafeExtractPath("../evil.txt"));

    let ps = PullStream.init("hello::world");
    const before = ps.pullUntil("::", true).?;
    try std.testing.expectEqualStrings("hello", before);
    const rest = ps.pull(5).?;
    try std.testing.expectEqualStrings("world", rest);
    try std.testing.expect(ps.isEof());

    // ZIP64 extra field
    const z64_extra: [20]u8 = [
        0x01, 0x00, 16, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
    ];
    let vars = EntrySizeVars{
        uncompressed_size: 0xFFFFFFFF,
        compressed_size: 0xFFFFFFFF,
        offset_to_local_file_header: 0,
    };
    const extra = parseExtraField(&z64_extra, &vars);
    try std.testing.expect(extra.found);
    try std.testing.expectEqual(@as(u64, 0x100000000), vars.uncompressed_size);
    try std.testing.expectEqual(@as(u64, 0x200000000), vars.compressed_size);
}

fn testZipOpenParseDecrypt(alloc: std.mem.Allocator): !void {
    const specs: [4]ZipEntrySpec = [
        ZipEntrySpec{ path: "hello.txt", content: "Hello from CP unzipper!", compress: false },
        ZipEntrySpec{ path: "dir/", content: "", compress: false },
        ZipEntrySpec{
            path: "dir/deflated.txt",
            content: "Repeat repeat repeat repeat repeat deflate test data 1234567890!",
            compress: true,
        },
        ZipEntrySpec{
            path: "secret.txt",
            content: "Top secret ZipCrypto payload!",
            compress: false,
            password: "my-secret-password",
        },
    ];
    const zip_bytes = try buildZipBuffer(alloc, &specs);
    defer alloc.free(zip_bytes);

    let dir = try openBuffer(alloc, zip_bytes, OpenOptions{});
    defer dir.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 4), dir.files.items.len);
    try std.testing.expectEqual(EntryType.Directory, dir.files.items[1].entry_type);

    const f0 = try dir.files.items[0].buffer(alloc, zip_bytes, null, true);
    defer alloc.free(f0);
    try std.testing.expectEqualStrings("Hello from CP unzipper!", f0);

    const f2 = try dir.files.items[2].buffer(alloc, zip_bytes, null, true);
    defer alloc.free(f2);
    try std.testing.expectEqualStrings("Repeat repeat repeat repeat repeat deflate test data 1234567890!", f2);

    const f3 = try dir.files.items[3].buffer(alloc, zip_bytes, "my-secret-password", true);
    defer alloc.free(f3);
    try std.testing.expectEqualStrings("Top secret ZipCrypto payload!", f3);

    // parseOne
    const one = try parseOne(alloc, zip_bytes, "dir/deflated.txt", ParseOptions{});
    defer alloc.free(one);
    try std.testing.expectEqualStrings("Repeat repeat repeat repeat repeat deflate test data 1234567890!", one);

    // Sequential streaming parse (with password for encrypted entry)
    let parsed = try parse(alloc, zip_bytes, ParseOptions{ password: "my-secret-password" });
    defer parsed.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 4), parsed.entries.items.len);
    try std.testing.expectEqualStrings("Top secret ZipCrypto payload!", parsed.entries.items[3].content);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testDateTimeAndHelpers();
    try testZipOpenParseDecrypt(alloc);
}
