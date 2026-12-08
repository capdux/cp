const std = @import("std");
import {
    SerovalConstant, ObjectFlag, WellKnownSymbol, ErrorKind,
    TypedArrayTag, TemporalKind, SpecialReference,
    getCrossReferenceHeader, escapeJsString, getIdentifier,
    isValidIdentifier, isValidPropertyKey,
    getCatalogEntry, getProdMessage, ErrorStep, ERR_DEPTH_LIMIT,
    ValuePool, ReferenceMap, PluginRegistry, PluginInfo, valuesEqual,
    ValidatorArena, FieldSchema,
    ParserOptions, parseSync,
    serialize, crossSerialize, toJSON,
    DeserializerOptions, fromParsedTree, fromJSON, fromCrossJSON,
    BinaryEncoderOptions, binarySerialize,
    BinaryDecoderOptions, binaryDeserialize,
    LiveStreamController, Serializer,
    StreamSerializer, ChunkKind,
    BinaryStreamEncoder, BinaryStreamDecoder, BinaryFrameKind,
    emitFunctionString, emitSpecialReferenceHelper,
    ErrorPathTracker, inspectTree, prettyPrintAst,
} from "../../packages/seroval/src/index.cp";

fn testPrimitivesCyclesAndSerialize(alloc: std.mem.Allocator): !void {
    let pool = ValuePool{};
    defer pool.deinit(alloc);

    const root = try pool.addObject(alloc, false, ObjectFlag.Frozen);
    const num_id = try pool.addNumber(alloc, 42.5);
    const str_id = try pool.addString(alloc, "hello </script> world");
    const bi_id = try pool.addBigInt(alloc, "900719925474099312345");
    const dt_id = try pool.addDate(alloc, "2026-12-08T00:00:00.000Z");
    const re_id = try pool.addRegExp(alloc, "foo+bar", "gi");
    const sym_id = try pool.addWKSymbol(alloc, WellKnownSymbol.Iterator);
    const tmp_id = try pool.addTemporal(alloc, TemporalKind.PlainDate, "2026-12-08");
    const ab_data: [4]u8 = [ 1, 2, 3, 4 ];
    const ab_id = try pool.addArrayBuffer(alloc, &ab_data);
    const ta_id = try pool.addTypedArray(alloc, TypedArrayTag.Uint8Array, ab_id, 0, 4);

    const set_id = try pool.addSet(alloc);
    try pool.setAdd(alloc, set_id, num_id);
    try pool.setAdd(alloc, set_id, str_id);

    const map_id = try pool.addMap(alloc);
    try pool.mapSet(alloc, map_id, str_id, bi_id);

    const err_id = try pool.addError(alloc, ErrorKind.TypeError, "TypeError", "invalid input");

    try pool.objectSet(alloc, root, "n", num_id);
    try pool.objectSet(alloc, root, "s", str_id);
    try pool.objectSet(alloc, root, "bi", bi_id);
    try pool.objectSet(alloc, root, "dt", dt_id);
    try pool.objectSet(alloc, root, "re", re_id);
    try pool.objectSet(alloc, root, "sym", sym_id);
    try pool.objectSet(alloc, root, "tmp", tmp_id);
    try pool.objectSet(alloc, root, "ta", ta_id);
    try pool.objectSet(alloc, root, "set", set_id);
    try pool.objectSet(alloc, root, "map", map_id);
    try pool.objectSet(alloc, root, "err", err_id);
    // Cyclic self-reference!
    try pool.objectSet(alloc, root, "self", root);

    // JS serialization with XSS escape, cycle IIFE, and Object.freeze
    const js = try serialize(alloc, &pool, root, ParserOptions{});
    defer alloc.free(js);
    try std.testing.expect(std.mem.indexOf(u8, js, "\\x3C/script>") != null);
    try std.testing.expect(std.mem.indexOf(u8, js, "900719925474099312345n") != null);
    try std.testing.expect(std.mem.indexOf(u8, js, "new Date(\"2026-12-08T00:00:00.000Z\")") != null);
    try std.testing.expect(std.mem.indexOf(u8, js, "/foo+bar/gi") != null);
    try std.testing.expect(std.mem.indexOf(u8, js, "Object.freeze") != null);
    try std.testing.expect(std.mem.indexOf(u8, js, "new TypeError(\"invalid input\")") != null);

    // toJSON -> fromJSON round-trip (including cycle!)
    const json_str = try toJSON(alloc, &pool, root, ParserOptions{});
    defer alloc.free(json_str);
    let out_pool = ValuePool{};
    defer out_pool.deinit(alloc);
    const out_root = try fromJSON(alloc, json_str, &out_pool, DeserializerOptions{});
    try std.testing.expect(valuesEqual(&pool, root, &out_pool, out_root));

    // Binary serialize -> deserialize round-trip (including cycle!)
    const bin_bytes = try binarySerialize(alloc, &pool, root, BinaryEncoderOptions{});
    defer alloc.free(bin_bytes);
    let bin_pool = ValuePool{};
    defer bin_pool.deinit(alloc);
    const bin_root = try binaryDeserialize(alloc, bin_bytes, &bin_pool, BinaryDecoderOptions{});
    try std.testing.expect(valuesEqual(&pool, root, &bin_pool, bin_root));

    // AST inspector + pretty printer
    let tree = try parseSync(alloc, &pool, root, ParserOptions{});
    defer tree.deinit(alloc);
    const stats = inspectTree(&tree);
    try std.testing.expect(stats.total_nodes >= 12);
    try std.testing.expect(stats.marked_ref_count >= 1);
    const dump = try prettyPrintAst(alloc, &tree);
    defer alloc.free(dump);
    try std.testing.expect(std.mem.indexOf(u8, dump, "Object(#0") != null);
}

fn testStreamsValidatorsCrossAndHelpers(alloc: std.mem.Allocator): !void {
    let pool = ValuePool{};
    defer pool.deinit(alloc);

    const v1 = try pool.addNumber(alloc, 100.0);
    const v2 = try pool.addString(alloc, "chunk2");
    const obj = try pool.addObject(alloc, false, ObjectFlag.None);
    try pool.objectSet(alloc, obj, "count", v1);
    try pool.objectSet(alloc, obj, "label", v2);

    // Validators
    let va = ValidatorArena{};
    defer va.deinit(alloc);
    const s_num = try va.number(alloc);
    const s_str = try va.string(alloc);
    const fields: [2]FieldSchema = [
        FieldSchema{ key: "count", schema_id: s_num },
        FieldSchema{ key: "label", schema_id: s_str },
    ];
    const s_obj = try va.object(alloc, &fields);
    try std.testing.expect(va.validate(s_obj, &pool, obj));
    try std.testing.expect(!va.validate(s_str, &pool, obj));

    // StreamSerializer + cross-context header
    let ss = StreamSerializer.init(alloc, ParserOptions{}, "app1");
    defer ss.deinit();
    try ss.emitHeader();
    try ss.emitInitial(&pool, obj);
    try ss.emitStreamNext(0, &pool, v2);
    try ss.emitDone();
    const script = try ss.joinScript(";");
    defer alloc.free(script);
    try std.testing.expect(std.mem.indexOf(u8, script, "self.$R[\"app1\"]") != null);
    try std.testing.expect(std.mem.indexOf(u8, script, ".next(\"chunk2\")") != null);

    // BinaryStreamEncoder -> BinaryStreamDecoder
    let bse = BinaryStreamEncoder.init(alloc, &pool, BinaryEncoderOptions{});
    defer bse.deinit();
    try bse.writeValueFrame(obj);
    try bse.writeStreamNextFrame(0, v2);
    const stream_bytes = try bse.finish();
    defer alloc.free(stream_bytes);

    let dec_pool = ValuePool{};
    defer dec_pool.deinit(alloc);
    let bsd = BinaryStreamDecoder.init(alloc, &dec_pool, BinaryDecoderOptions{});
    defer bsd.deinit();
    const frames = try bsd.decodeAllFrames(stream_bytes);
    defer alloc.free(frames);
    try std.testing.expectEqual(@as(usize, 2), frames.len);
    try std.testing.expectEqual(BinaryFrameKind.Value, frames[0].kind);
    try std.testing.expectEqual(BinaryFrameKind.StreamNext, frames[1].kind);
    try std.testing.expect(valuesEqual(&pool, obj, &dec_pool, frames[0].value_id));

    // LiveStreamController
    let lsc = LiveStreamController{};
    defer lsc.deinit(alloc);
    try lsc.next(alloc, v1);
    try lsc.finish(alloc, v2);
    try std.testing.expect(lsc.isClosed());
    const evs = try lsc.consumeEvents();
    try std.testing.expectEqual(@as(usize, 2), evs.len);

    // Identifiers, error catalog, path tracker, runtime helpers
    const id0 = try getIdentifier(alloc, 0);
    defer alloc.free(id0);
    try std.testing.expectEqualStrings("a", id0);
    try std.testing.expect(!isValidPropertyKey("__proto__"));
    try std.testing.expect(isValidPropertyKey("normalKey"));
    try std.testing.expect(getCatalogEntry(ERR_DEPTH_LIMIT) != null);
    const pmsg = try getProdMessage(alloc, ERR_DEPTH_LIMIT, ErrorStep.Parse);
    defer alloc.free(pmsg);
    try std.testing.expect(std.mem.indexOf(u8, pmsg, "SRV010") != null);

    let pt = ErrorPathTracker{};
    defer pt.deinit(alloc);
    try pt.pushProperty(alloc, "users");
    try pt.pushIndex(alloc, 3);
    try pt.pushProperty(alloc, "full-name");
    const pstr = try pt.formatPath(alloc);
    defer alloc.free(pstr);
    try std.testing.expectEqualStrings("$.users[3][\"full-name\"]", pstr);

    const params: [2][]const u8 = [ "a", "b" ];
    const fn_str = try emitFunctionString(alloc, &params, "return a+b", 0);
    defer alloc.free(fn_str);
    try std.testing.expectEqualStrings("(a,b)=>{return a+b}", fn_str);
    try std.testing.expect(emitSpecialReferenceHelper(SpecialReference.PromiseConstructor, 0).len > 0);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testPrimitivesCyclesAndSerialize(alloc);
    try testStreamsValidatorsCrossAndHelpers(alloc);
}
