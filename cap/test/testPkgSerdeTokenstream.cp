// Unit tests for packages/serde-tokenstream (crates.io/serde_tokenstream@0.3.0)
const std = @import("std");
import {
    ParsedPath,
    SerdeTokenStreamError,
    Span,
    SpannedError,
    TokenStreamWrapper,
    WrapperBridge,
    fromStr,
    fromTokenStreamSpanned,
    parsePathWrapper,
    parseSingleIdent,
    tokenize,
    validateSchema,
} from "../../packages/serde-tokenstream/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Tokenize + roundtrip
    let ts = try tokenize(allocator, "method = \"GET\", path = \"/v1/users\", count = -42, ratio = 3.5, enabled, tags = [\"a\", \"b\"]");
    defer ts.deinit(allocator);
    try std.testing.expect(!ts.isEmpty());

    // 2. Deserialize attribute map
    let map = try fromTokenStreamSpanned(allocator, &ts, Span.callSite());
    defer map.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 6), map.len());
    try std.testing.expectEqualStrings("GET", map.get("method").?.asStr().?);
    try std.testing.expectEqualStrings("/v1/users", map.get("path").?.asStr().?);
    try std.testing.expectEqual(@as(i64, -42), map.get("count").?.asInt().?);
    try std.testing.expectEqual(true, map.get("enabled").?.asBool().?);
    try std.testing.expectEqual(@as(usize, 2), map.get("tags").?.seqLen().?);

    // 3. Schema validation & duplicate key rejection
    const req: [2][]const u8 = .{ "method", "path" };
    const allow: [6][]const u8 = .{ "method", "path", "count", "ratio", "enabled", "tags" };
    try validateSchema(&map, &req, &allow);
    try std.testing.expectError(SerdeTokenStreamError.DuplicateKey, fromStr(allocator, "a = 1, a = 2"));

    // 4. Nested brace & paren groups, raw strings, hex ints
    let nested = try fromStr(allocator, "cfg { host = r#\"127.0.0.1\"#, port = 0x1F90 }, mode = Custom(1, 2)");
    defer nested.deinit(allocator);
    const cfg_val = nested.get("cfg").?;
    let cfg_copy = cfg_val.*;
    try std.testing.expectEqualStrings("127.0.0.1", cfg_copy.mapGet("host").?.asStr().?);
    try std.testing.expectEqual(@as(i64, 8080), cfg_copy.mapGet("port").?.asInt().?);

    // 5. TokenStreamWrapper, ParseWrapper(ParsedPath), parseSingleIdent, WrapperBridge
    let wrap = try TokenStreamWrapper.fromStr(allocator, "std::collections::HashMap");
    defer wrap.deinit(allocator);
    let pw = try parsePathWrapper(allocator, &wrap.inner);
    let parsed_path = pw.intoInner();
    defer parsed_path.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 3), parsed_path.segmentCount());
    const fmt_path = try parsed_path.format(allocator);
    defer allocator.free(fmt_path);
    try std.testing.expectEqualStrings("std::collections::HashMap", fmt_path);

    let id_ts = try tokenize(allocator, "my_handler");
    defer id_ts.deinit(allocator);
    let single_id = try parseSingleIdent(allocator, &id_ts);
    defer single_id.deinit(allocator);
    try std.testing.expectEqualStrings("my_handler", single_id.asStr());

    let bridge = WrapperBridge.init();
    defer bridge.deinit(allocator);
    try bridge.setParseError(allocator, "bad attr");
    const err_msg = bridge.takeParseError().?;
    defer allocator.free(err_msg);
    try std.testing.expectEqualStrings("bad attr", err_msg);

    // 6. SpannedError formatting & combining
    let serr = try SpannedError.syntax(allocator, Span.init(0, 5, 1, 1), "unexpected token");
    defer serr.deinit(allocator);
    try serr.combine(allocator, Span.init(6, 9, 1, 7), "secondary note");
    try std.testing.expectEqual(@as(usize, 2), serr.errorCount());
    const serr_text = try serr.format(allocator);
    defer allocator.free(serr_text);
    try std.testing.expect(std.mem.indexOf(u8, serr_text, "unexpected token") != null);

    std.debug.print("testPkgSerdeTokenstream: PASS\n", .{});
}
