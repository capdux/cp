// Tests for yaml-ast-parser (npm/yaml-ast-parser@0.0.43)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    parse, parseAll, stringify, stringifyAll,
    inferScalarType, parseBool, parseInt, parseFloat,
    parseIsoTimestamp, decodeYamlBinary, encodeYamlBinary,
    nodeAtOffset, lookupByPath, cloneAst, equalAst, checkOffsets, mergeKeys,
    SchemaRegistry, parseRegExp, formatTimestamp, astToJson,
} from "yaml-ast-parser";

test("yaml-ast-parser: block mapping, sequence, source offsets, scalar inference", () => {
    const alloc = std.testing.allocator;
    const src =
        "name: \"antigravity\"\n" ++
        "version: 42\n" ++
        "ratio: 3.14\n" ++
        "enabled: true\n" ++
        "empty: ~\n" ++
        "tags:\n" ++
        "  - yaml\n" ++
        "  - ast\n";

    const root_opt = try parse(alloc, src);
    expect(root_opt != null).toBe(true);
    let root = root_opt.?;
    defer root.destroy();

    expect(root.kind == .MAP).toBe(true);
    expect(checkOffsets(root, src.len)).toBe(true);

    const name_node = root.getValueByKey("name").?;
    expect(name_node.value).toBe("antigravity");
    expect(name_node.double_quoted).toBe(true);
    expect(inferScalarType(name_node) == .yaml_string).toBe(true);

    const ver_node = root.getValueByKey("version").?;
    expect(inferScalarType(ver_node) == .yaml_int).toBe(true);
    expect(try parseInt(ver_node.value)).toBe(42);

    const ratio_node = root.getValueByKey("ratio").?;
    expect(inferScalarType(ratio_node) == .yaml_float).toBe(true);
    expect(try parseFloat(ratio_node.value)).toBe(3.14);

    const enabled_node = root.getValueByKey("enabled").?;
    expect(inferScalarType(enabled_node) == .yaml_bool).toBe(true);
    expect(try parseBool(enabled_node.value)).toBe(true);

    const empty_node = root.getValueByKey("empty").?;
    expect(inferScalarType(empty_node) == .yaml_null).toBe(true);

    const tags_node = root.getValueByKey("tags").?;
    expect(tags_node.kind == .SEQ).toBe(true);
    expect(tags_node.items.items.len).toBe(2);
    expect(tags_node.items.items[0].value).toBe("yaml");
    expect(tags_node.items.items[1].value).toBe("ast");

    // Source offset lookup
    const at_ver = nodeAtOffset(root, ver_node.start_position).?;
    expect(at_ver.value).toBe("42");

    // Clone & structural equality
    let cloned = try cloneAst(alloc, root);
    defer cloned.destroy();
    expect(equalAst(root, cloned)).toBe(true);

    // Dump roundtrip & JSON export
    const dumped = try stringify(alloc, root);
    defer alloc.free(dumped);
    expect(std.mem.indexOf(u8, dumped, "version: 42") != null).toBe(true);

    const js = try astToJson(alloc, root);
    defer alloc.free(js);
    expect(std.mem.indexOf(u8, js, "\"version\":42") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"enabled\":true") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"empty\":null") != null).toBe(true);
});

test("yaml-ast-parser: anchors, aliases, merge keys, flow collections, block scalars, multi-doc", () => {
    const alloc = std.testing.allocator;
    const src =
        "defaults: &def\n" ++
        "  host: localhost\n" ++
        "  port: 8080\n" ++
        "service:\n" ++
        "  <<: *def\n" ++
        "  port: 9090\n" ++
        "flow_arr: [1, 2, 3]\n" ++
        "flow_obj: {a: alpha, b: beta}\n" ++
        "note: |\n" ++
        "  line one\n" ++
        "  line two\n";

    let root = (try parse(alloc, src)).?;
    defer root.destroy();

    const svc = root.getValueByKey("service").?;
    let merged = try mergeKeys(alloc, svc);
    defer merged.destroy();
    expect(merged.getScalarByKey("host").?).toBe("localhost");
    expect(merged.getScalarByKey("port").?).toBe("9090");

    const p: [2][]const u8 = ["flow_obj", "b"];
    const b_node = lookupByPath(root, &p).?;
    expect(b_node.value).toBe("beta");

    const note_node = root.getValueByKey("note").?;
    expect(note_node.value).toBe("line one\nline two\n");

    // Multi-document stream
    const multi = "---\nfirst: 1\n---\nsecond: 2\n";
    const docs = try parseAll(alloc, multi);
    defer {
        for (d of docs) d.destroy();
        alloc.free(docs);
    }
    expect(docs.len).toBe(2);
    expect(docs[0].getScalarByKey("first").?).toBe("1");
    expect(docs[1].getScalarByKey("second").?).toBe("2");

    const dumped_all = try stringifyAll(alloc, docs);
    defer alloc.free(dumped_all);
    expect(std.mem.indexOf(u8, dumped_all, "---") != null).toBe(true);
});

test("yaml-ast-parser: schemas, timestamps, binary base64, and JS regexp", () => {
    const alloc = std.testing.allocator;
    const ts = try parseIsoTimestamp("2026-12-07T21:22:00Z");
    expect(ts.year).toBe(2026);
    expect(ts.month).toBe(12);
    expect(ts.day).toBe(7);
    const iso = try formatTimestamp(alloc, ts);
    defer alloc.free(iso);
    expect(iso).toBe("2026-12-07T21:22:00Z");

    const enc = try encodeYamlBinary(alloc, "hello yaml");
    defer alloc.free(enc);
    const decoded = try decodeYamlBinary(alloc, enc);
    defer alloc.free(decoded);
    expect(decoded).toBe("hello yaml");

    const re = try parseRegExp("/foo\\d+/gi");
    expect(re.pattern).toBe("foo\\d+");
    expect(re.has_g).toBe(true);
    expect(re.has_i).toBe(true);

    const schema = SchemaRegistry.defaultSafe();
    expect(schema.resolveImplicitScalar("0x1A") == .tag_int).toBe(true);
    expect(schema.resolveImplicitScalar("2026-12-07") == .tag_timestamp).toBe(true);
});
