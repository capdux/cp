import {
    GoogleIgnoreListConsumer,
    SourceMetadataMapConsumer,
    ChromeHeapSnapshotProcessor,
    NameSource,
    SymbolicationOptions,
    AttributionLocation,
    parseSingleMapFileName,
    createContext,
    SymbolicateMode,
    parseCliArgs,
} from "../../packages/metro-symbolicate/src/index.cp";
import {
    Generator,
    GeneratorFlags,
    ToMapOptions,
    MixedSourceMap,
    FunctionMap,
    B64Builder,
} from "../../packages/metro-source-map/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // Build a FunctionMap in Metro SourceMetadataMapConsumer format: (colDelta, nameDelta, lineDelta)
    // Entry 0: line 1, col 0 -> "<global>" (name 0)
    // Entry 1: line 2, col 0 -> "handleClick" (name 1)
    let fb = B64Builder.init(allocator);
    defer fb.deinit();
    try fb.startSegment(0); // colDelta=0
    try fb.append(0);       // nameDelta=0 -> "<global>"
    try fb.append(0);       // lineDelta=0 -> line 1
    try fb.markLines(1);
    try fb.startSegment(0); // colDelta=0
    try fb.append(1);       // nameDelta=+1 -> "handleClick"
    try fb.append(1);       // lineDelta=+1 -> line 2
    const fn_names: [2][]const u8 = .{ "<global>", "handleClick" };
    const fmap = FunctionMap{ names: &fn_names, mappings: fb.asSlice() };

    let gen = Generator.init(allocator);
    defer gen.deinit();
    try gen.startFile("src/App.js", "const a = 1;\nfunction handleClick() { throw new Error(); }\n", fmap, GeneratorFlags{ add_to_ignore_list: false });
    try gen.addNamedSourceMapping(1, 0, 1, 0, "a");
    try gen.addNamedSourceMapping(1, 15, 2, 10, "err");
    gen.endFile();

    try gen.startFile("node_modules/react/index.js", "// vendor\n", null, GeneratorFlags{ add_to_ignore_list: true });
    try gen.addSourceMapping(2, 0, 1, 0);
    gen.endFile();

    const basic_map = try gen.toMap(allocator, "bundle.js", ToMapOptions{});
    const mixed = MixedSourceMap.fromBasic(basic_map);

    // 1. GoogleIgnoreListConsumer
    let ig = GoogleIgnoreListConsumer.init(allocator, mixed);
    defer ig.deinit();
    try std.testing.expect(!(try ig.isIgnored("src/App.js")));
    try std.testing.expect(try ig.isIgnored("node_modules/react/index.js"));
    try std.testing.expectEqual(@as(usize, 1), try ig.ignoredCount());
    const ig_arr = try ig.toArray(allocator, basic_map.sources);
    defer allocator.free(ig_arr);
    try std.testing.expectEqual(@as(usize, 1), ig_arr.len);
    try std.testing.expectEqual(@as(usize, 1), ig_arr[0]);

    // 2. SourceMetadataMapConsumer
    let smc = SourceMetadataMapConsumer.init(allocator, mixed);
    defer smc.deinit();
    const fn0 = try smc.functionNameFor("src/App.js", 1, 2);
    try std.testing.expectEqualStrings("<global>", fn0.?);
    const fn1 = try smc.functionNameFor("src/App.js", 2, 12);
    try std.testing.expectEqualStrings("handleClick", fn1.?);

    // 3. SymbolicationContext: stack trace, profiler map, attribution, Chrome trace
    let sym_ctx = try createContext(allocator, mixed, SymbolicationOptions{});
    defer sym_ctx.deinit();

    const det = try sym_ctx.getOriginalPositionDetailsFor(1, 15, null);
    try std.testing.expectEqualStrings("src/App.js", det.source.?);
    try std.testing.expectEqual(@as(i32, 2), det.line.?);
    try std.testing.expectEqualStrings("handleClick", det.function_name.?);
    try std.testing.expect(!det.is_ignored);

    const sym_trace = try sym_ctx.symbolicate(allocator, "foo@bundle.js:1:15\nbar@bundle.js:2:0");
    defer allocator.free(sym_trace);
    try std.testing.expect(std.mem.indexOf(u8, sym_trace, "src/App.js:2:handleClick") != null);
    try std.testing.expect(std.mem.indexOf(u8, sym_trace, "node_modules/react/index.js:1:null") != null);

    const prof = try sym_ctx.symbolicateProfilerMapContent(allocator, "0x1000 foo 15\n0x2000 native 0\n");
    defer allocator.free(prof);
    try std.testing.expect(std.mem.indexOf(u8, prof, "0x1000 handleClick::src/App.js:2:10") != null);
    try std.testing.expect(std.mem.indexOf(u8, prof, "0x2000 0x2000") != null);

    const attr = try sym_ctx.symbolicateAttribution(AttributionLocation{
        line: 1,
        virtual_offset: 12,
        bytecode_size: 10,
    });
    try std.testing.expectEqualStrings("src/App.js", attr.file.?);

    const trace_out = try sym_ctx.symbolicateChromeTraceJson(
        allocator,
        "{\"stackFrames\":{\"1\":{\"name\":\"anon\",\"line\":1,\"column\":15}}}",
    );
    defer allocator.free(trace_out);
    try std.testing.expect(std.mem.indexOf(u8, trace_out, "handleClick(src/App.js:2:10)") != null);

    // 4. ChromeHeapSnapshotProcessor symbolication
    const init_strings: [3][]const u8 = .{ "", "anon", "bundle.js" };
    let tfi_buf: [6]i64 = .{ 1, 1, 2, 10, 1, 15 };
    let empty_arr: [1]i64 = .{0};
    const empty_buf: []i64 = empty_arr[0..0];
    let snap = try ChromeHeapSnapshotProcessor.init(allocator, &init_strings, &tfi_buf, empty_buf, empty_buf, empty_buf);
    defer snap.deinit();
    const updated = try sym_ctx.symbolicateHeapSnapshot(&snap);
    try std.testing.expectEqual(@as(usize, 1), updated);
    let it = try snap.traceFunctionInfos();
    const rec = (try it.next()).?;
    try std.testing.expectEqualStrings("src/App.js", try rec.getString("script_name"));
    try std.testing.expectEqualStrings("handleClick", try rec.getString("name"));
    try std.testing.expectEqual(@as(i64, 2), try rec.getNumber("line"));

    // 5. parseSingleMapFileName & parseCliArgs
    const m1 = parseSingleMapFileName("/ram/2-45.js");
    try std.testing.expectEqual(@as(u32, 2), m1.segment_id);
    try std.testing.expectEqual(@as(u32, 45), m1.local_id.?);

    const cli_argv: [5][]const u8 = .{ "--no-function-names", "--input-line-start", "0", "app.map", "12" };
    const parsed_cli = try parseCliArgs(&cli_argv);
    try std.testing.expectEqual(NameSource.IdentifierNames, parsed_cli.options.name_source);
    try std.testing.expectEqual(@as(i32, 0), parsed_cli.options.input_line_start);
    try std.testing.expectEqual(SymbolicateMode.SinglePosition, parsed_cli.mode);
    try std.testing.expectEqual(@as(i32, 12), parsed_cli.line.?);
}
