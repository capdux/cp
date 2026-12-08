import {
    GREATEST_LOWER_BOUND,
    GeneratedPosition,
    GeneratorFlags,
    ToMapOptions,
    MixedSourceMap,
    RawMappingTuple,
    ModuleSourceInput,
    normalizeSourcePath,
    B64Builder,
    decodeVlqAt,
    Generator,
    BundleBuilder,
    LineIndexedMappings,
    Consumer,
    composeSourceMaps,
    fromRawMappings,
    fromRawMappingsIndexed,
    decodeVlqMap,
    generateFunctionMap,
    serializeBasicSourceMapJson,
    parseBasicSourceMapJson,
} from "../../packages/metro-source-map/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. B64Builder & VLQ round-trip
    let b64 = B64Builder.init(allocator);
    defer b64.deinit();
    try b64.startSegment(0);
    try b64.append(0);
    try b64.append(0);
    try b64.append(0);
    try b64.markLines(1);
    try b64.startSegment(4);
    try b64.append(0);
    try b64.append(1);
    try b64.append(-2);
    const enc = b64.asSlice();
    try std.testing.expectEqualStrings("AAAA;IACF", enc);
    const d0 = try decodeVlqAt("IACF", 0);
    try std.testing.expectEqual(@as(i32, 4), d0.value);

    // 2. normalizeSourcePath
    const norm = try normalizeSourcePath(allocator, "../src/./app.js", "/proj/dist");
    defer allocator.free(norm);
    try std.testing.expectEqualStrings("/proj/src/app.js", norm);

    // 3. Generator -> MappingsConsumer + LineIndexedMappings round-trip
    let gen = Generator.init(allocator);
    defer gen.deinit();
    try gen.startFile("src/app.js", "function foo() {\n  return 42;\n}\n", null, GeneratorFlags{ add_to_ignore_list: false });
    try gen.addNamedSourceMapping(1, 0, 1, 0, "foo");
    try gen.addSourceMapping(2, 2, 2, 2);
    gen.endFile();

    const map1 = try gen.toMap(allocator, "bundle.js", ToMapOptions{});
    try std.testing.expectEqual(@as(usize, 1), map1.sources.len);
    try std.testing.expectEqualStrings("src/app.js", map1.sources[0]);
    try std.testing.expectEqual(@as(usize, 1), map1.names.len);
    try std.testing.expectEqualStrings("foo", map1.names[0]);

    let cons = try Consumer.init(allocator, MixedSourceMap.fromBasic(map1));
    defer cons.deinit();
    const pos1 = try cons.originalPositionFor(GeneratedPosition{ line: 1, column: 0, bias: GREATEST_LOWER_BOUND });
    try std.testing.expectEqualStrings("src/app.js", pos1.source.?);
    try std.testing.expectEqualStrings("foo", pos1.name.?);
    try std.testing.expectEqual(@as(i32, 1), pos1.line.?);
    try std.testing.expectEqual(@as(i32, 0), pos1.column.?);

    const pos2 = try cons.originalPositionFor(GeneratedPosition{ line: 2, column: 5 });
    try std.testing.expectEqual(@as(i32, 2), pos2.line.?);
    try std.testing.expectEqual(@as(i32, 2), pos2.column.?);

    const sc = try cons.sourceContentFor("src/app.js");
    try std.testing.expect(sc != null);
    try std.testing.expect(std.mem.indexOf(u8, sc.?, "return 42") != null);

    let lim = try LineIndexedMappings.init(allocator, map1.mappings);
    defer lim.deinit();
    const lpos = (try lim.originalPositionFor(2, 3)).?;
    try std.testing.expectEqual(@as(i32, 2), lpos.line1_based);
    try std.testing.expectEqual(@as(i32, 2), lpos.column0_based);

    // 4. BundleBuilder + SectionsConsumer
    let bb = BundleBuilder.init(allocator, "out.bundle.js");
    defer bb.deinit();
    try bb.append("// header\n", null);
    try bb.append("function foo() {\n  return 42;\n}\n", map1);
    const idx_map = try bb.getMap(allocator);
    try std.testing.expect(idx_map.sections.len >= 1);

    let sec_cons = try Consumer.init(allocator, MixedSourceMap.fromIndexed(idx_map));
    defer sec_cons.deinit();
    const spos = try sec_cons.originalPositionFor(GeneratedPosition{ line: 2, column: 0 });
    try std.testing.expectEqualStrings("src/app.js", spos.source.?);
    try std.testing.expectEqual(@as(i32, 1), spos.line.?);

    // 5. composeSourceMaps (2-stage: orig -> mid -> final)
    let gen2 = Generator.init(allocator);
    defer gen2.deinit();
    try gen2.startFile("bundle.js", null, null, GeneratorFlags{});
    try gen2.addSourceMapping(1, 0, 1, 0);
    try gen2.addSourceMapping(1, 10, 2, 2);
    gen2.endFile();
    const map2 = try gen2.toMap(allocator, "bundle.min.js", ToMapOptions{ exclude_source: true });

    const chain: [2]MixedSourceMap = .{
        MixedSourceMap.fromBasic(map1),
        MixedSourceMap.fromBasic(map2),
    };
    const composed = try composeSourceMaps(allocator, &chain);
    let comp_cons = try Consumer.init(allocator, MixedSourceMap.fromBasic(composed));
    defer comp_cons.deinit();
    const cpos = try comp_cons.originalPositionFor(GeneratedPosition{ line: 1, column: 10 });
    try std.testing.expectEqualStrings("src/app.js", cpos.source.?);
    try std.testing.expectEqual(@as(i32, 2), cpos.line.?);
    try std.testing.expectEqual(@as(i32, 2), cpos.column.?);

    // 6. fromRawMappings, fromRawMappingsIndexed, decodeVlqMap, generateFunctionMap, JSON round-trip
    const rmaps: [2]RawMappingTuple = .{
        RawMappingTuple.named(1, 0, 1, 0, "bar"),
        RawMappingTuple.source(2, 0, 2, 0),
    };
    const mods: [1]ModuleSourceInput = .{
        ModuleSourceInput{ path: "bar.js", code: "function bar() {\nreturn 1;\n}", map: &rmaps },
    };
    let raw_gen = try fromRawMappings(allocator, &mods, 0);
    defer raw_gen.deinit();
    const raw_map = try raw_gen.toMap(allocator, "raw.js", ToMapOptions{});
    const decoded = try decodeVlqMap(allocator, raw_map);
    defer allocator.free(decoded);
    try std.testing.expectEqual(@as(usize, 2), decoded.len);
    try std.testing.expectEqualStrings("bar", decoded[0].name.?);

    const raw_idx = try fromRawMappingsIndexed(allocator, &mods, 0, "raw_idx.js", ToMapOptions{});
    try std.testing.expectEqual(@as(usize, 1), raw_idx.sections.len);

    const fmap = try generateFunctionMap(allocator, "function alpha() {}\nfunction beta() {}\n");
    try std.testing.expect(fmap.names.len >= 3);
    try std.testing.expectEqualStrings("<global>", fmap.names[0]);
    try std.testing.expectEqualStrings("alpha", fmap.names[1]);
    try std.testing.expectEqualStrings("beta", fmap.names[2]);

    const json_str = try serializeBasicSourceMapJson(allocator, map1);
    defer allocator.free(json_str);
    const parsed_map = try parseBasicSourceMapJson(allocator, json_str);
    try std.testing.expectEqualStrings("bundle.js", parsed_map.file.?);
    try std.testing.expectEqualStrings(map1.mappings, parsed_map.mappings);
}
