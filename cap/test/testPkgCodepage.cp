import {
    VERSION,
    hascp,
    resolveCodepageName,
    decode,
    encode,
    decodeByName,
    encodeByName,
    EncodeOptions,
} from "../../packages/codepage/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    try std.testing.expectEqualStrings("1.15.0", VERSION);

    // 1. hascp & alias resolution across SBCS, UTF, and DBCS
    try std.testing.expect(hascp(437));
    try std.testing.expect(hascp(1252));
    try std.testing.expect(hascp(28591));
    try std.testing.expect(hascp(20866));
    try std.testing.expect(hascp(10000));
    try std.testing.expect(hascp(37));
    try std.testing.expect(hascp(65001));
    try std.testing.expect(hascp(1200));
    try std.testing.expect(hascp(932));
    try std.testing.expect(hascp(936));
    try std.testing.expect(!hascp(999999));

    try std.testing.expectEqual(@as(u32, 1252), resolveCodepageName("Windows-1252").?);
    try std.testing.expectEqual(@as(u32, 65001), resolveCodepageName("UTF-8").?);
    try std.testing.expectEqual(@as(u32, 28591), resolveCodepageName("latin1").?);
    try std.testing.expectEqual(@as(u32, 437), resolveCodepageName("437").?);

    // 2. Windows-1252 roundtrip (€ = 0x80, é = 0xE9)
    const cp1252_bytes: [5]u8 = [ 0x80, ' ', 'c', 'a', 'f' ];
    const decoded_1252 = try decode(alloc, 1252, &cp1252_bytes);
    try std.testing.expectEqualStrings("€ caf", decoded_1252);
    const re_1252 = try encode(alloc, 1252, "€ caf", EncodeOptions{});
    try std.testing.expectEqualSlices(u8, &cp1252_bytes, re_1252);

    // 3. DOS CP437 box drawing & accented chars (0x82 = é, 0x9C = £)
    const cp437_bytes: [2]u8 = [ 0x82, 0x9C ];
    const decoded_437 = try decode(alloc, 437, &cp437_bytes);
    try std.testing.expectEqualStrings("é£", decoded_437);
    const re_437 = try encode(alloc, 437, "é£", EncodeOptions{});
    try std.testing.expectEqualSlices(u8, &cp437_bytes, re_437);

    // 4. EBCDIC CP37 ("AB" = 0xC1, 0xC2)
    const ebcdic_bytes: [2]u8 = [ 0xC1, 0xC2 ];
    const decoded_37 = try decode(alloc, 37, &ebcdic_bytes);
    try std.testing.expectEqualStrings("AB", decoded_37);
    const re_37 = try encode(alloc, 37, "AB", EncodeOptions{});
    try std.testing.expectEqualSlices(u8, &ebcdic_bytes, re_37);

    // 5. UTF-16LE / UTF-16BE / UTF-32LE / UTF-7 / UTF-8
    const u16le = try encode(alloc, 1200, "Hi€😀", EncodeOptions{});
    const back_u16le = try decode(alloc, 1200, u16le);
    try std.testing.expectEqualStrings("Hi€😀", back_u16le);

    const u16be = try encodeByName(alloc, "utf-16be", "CP", EncodeOptions{});
    try std.testing.expectEqual(@as(usize, 4), u16be.len);
    try std.testing.expectEqual(@as(u8, 0x00), u16be[0]);
    try std.testing.expectEqual(@as(u8, 'C'), u16be[1]);
    try std.testing.expectEqualStrings("CP", try decodeByName(alloc, "utf-16be", u16be));

    const u32le = try encode(alloc, 12000, "A😀", EncodeOptions{});
    try std.testing.expectEqualStrings("A😀", try decode(alloc, 12000, u32le));

    const utf7_bytes = try encode(alloc, 65000, "A+B€", EncodeOptions{});
    try std.testing.expectEqualStrings("A+B€", try decode(alloc, 65000, utf7_bytes));

    // 6. DBCS CJK roundtrips: Shift-JIS (932), GBK (936), EUC-KR (949), Big5 (950)
    const gbk_bytes = try encode(alloc, 936, "你好世界", EncodeOptions{});
    try std.testing.expectEqual(@as(usize, 8), gbk_bytes.len);
    try std.testing.expectEqualStrings("你好世界", try decode(alloc, 936, gbk_bytes));

    const sjis_bytes = try encode(alloc, 932, "日本語", EncodeOptions{});
    try std.testing.expectEqual(@as(usize, 6), sjis_bytes.len);
    try std.testing.expectEqualStrings("日本語", try decode(alloc, 932, sjis_bytes));

    const kr_bytes = try encode(alloc, 949, "한글", EncodeOptions{});
    try std.testing.expectEqualStrings("한글", try decode(alloc, 949, kr_bytes));

    const big5_bytes = try encode(alloc, 950, "中文", EncodeOptions{});
    try std.testing.expectEqualStrings("中文", try decode(alloc, 950, big5_bytes));
}
