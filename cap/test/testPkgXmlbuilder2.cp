import {
    create,
    fragment,
    convert,
    createCB,
    XMLBuilder,
    BuilderOptions,
    WriterOptions,
    CBWriterOptions,
    SerializeFormat,
    NamespaceAwareXmlWriter,
    diffDocuments,
    selectByPath,
    prettyFormatXml,
    minifyXml,
    summarizeXmlStream,
    mergeXmlFragments,
    splitXmlByTag,
    extractTagTextsStreaming,
    validateWellFormed,
} from "../../packages/xmlbuilder2/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Fluent XML builder with declaration, attributes, text, comment, CDATA, and pretty print
    let b = try create(alloc, BuilderOptions{});
    defer b.deinit();
    * = try b.dec("1.0", "UTF-8", null);
    * = try b.ele("root");
    * = try b.att("id", "1");
    * = try b.ele("item");
    * = try b.att("name", "a & b");
    * = try b.txt("Hello <CP>");
    * = b.up();
    * = try b.com("note");
    * = try b.ele("raw");
    * = try b.dat("x < y");
    * = b.up();

    try validateWellFormed(&b.dom);
    const xml_out = try b.end(WriterOptions{ .pretty_print = false });
    defer alloc.free(xml_out);
    try std.testing.expectEqualStrings(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><root id=\"1\"><item name=\"a &amp; b\">Hello &lt;CP&gt;</item><!--note--><raw><![CDATA[x < y]]></raw></root>",
        xml_out,
    );

    // 2. Convert XML -> JSON -> XML round-trip
    const json_out = try convert(
        alloc,
        "<catalog><book id=\"1\"><title>CP</title></book><book id=\"2\"><title>Zig</title></book></catalog>",
        BuilderOptions{},
        WriterOptions{ .format = SerializeFormat.Json },
    );
    defer alloc.free(json_out);
    try std.testing.expect(std.mem.indexOf(u8, json_out, "\"@id\":\"1\"") != null);
    try std.testing.expect(std.mem.indexOf(u8, json_out, "\"title\":\"Zig\"") != null);

    const xml_from_json = try convert(
        alloc,
        json_out,
        BuilderOptions{},
        WriterOptions{ .format = SerializeFormat.Xml, .headless = true },
    );
    defer alloc.free(xml_from_json);
    try std.testing.expectEqualStrings(
        "<catalog><book id=\"1\"><title>CP</title></book><book id=\"2\"><title>Zig</title></book></catalog>",
        xml_from_json,
    );

    // 3. Convert XML -> YAML
    const yaml_out = try b.toYaml(WriterOptions{});
    defer alloc.free(yaml_out);
    try std.testing.expect(std.mem.indexOf(u8, yaml_out, "root:") != null);

    // 4. Streaming callback builder (createCB)
    let cb = createCB(alloc, CBWriterOptions{});
    defer cb.deinit();
    * = try cb.ele("feed");
    * = try cb.att("v", "2");
    * = try cb.ele("entry");
    * = try cb.txt("first");
    * = try cb.up();
    try cb.end();
    try std.testing.expectEqualStrings("<feed v=\"2\"><entry>first</entry></feed>", cb.output());

    // 5. Fragment & importDoc & NamespaceAwareXmlWriter
    let frag = try fragment(alloc, BuilderOptions{});
    defer frag.deinit();
    * = try frag.eleNS("http://example.com/ns", "ns:node");
    * = try frag.txt("val");
    const ns_xml = try NamespaceAwareXmlWriter.serialize(alloc, &frag.dom, WriterOptions{ .headless = true });
    defer alloc.free(ns_xml);
    try std.testing.expectEqualStrings("<ns:node xmlns:ns=\"http://example.com/ns\">val</ns:node>", ns_xml);

    // 6. Diff, path query, pretty/minify, streaming scanner, merge & split
    let b1 = try XMLBuilder.createFromXml(alloc, "<cfg><port>8080</port></cfg>", BuilderOptions{});
    defer b1.deinit();
    let b2 = try XMLBuilder.createFromXml(alloc, "<cfg><port>9090</port></cfg>", BuilderOptions{});
    defer b2.deinit();
    let diff = try diffDocuments(alloc, &b1.dom, &b2.dom);
    defer diff.deinit();
    try std.testing.expectEqual(@as(usize, 1), diff.count());

    const ports = try selectByPath(alloc, &b1.dom, "cfg/port");
    defer alloc.free(ports);
    try std.testing.expectEqual(@as(usize, 1), ports.len);

    const pretty = try prettyFormatXml(alloc, "<a><b>1</b></a>", "  ", true);
    defer alloc.free(pretty);
    const mini = try minifyXml(alloc, pretty, true);
    defer alloc.free(mini);
    try std.testing.expectEqualStrings("<a><b>1</b></a>", mini);

    const summary = try summarizeXmlStream(alloc, "<r><a k=\"1\">hi</a><a k=\"2\">yo</a></r>");
    try std.testing.expectEqual(@as(usize, 3), summary.element_count);
    try std.testing.expectEqual(@as(usize, 2), summary.attribute_count);

    const frags: [2][]const u8 = ["<x>1</x>", "<x>2</x>"];
    const merged = try mergeXmlFragments(alloc, "all", &frags, WriterOptions{ .headless = true });
    defer alloc.free(merged);
    try std.testing.expectEqualStrings("<all><x>1</x><x>2</x></all>", merged);

    const splits = try splitXmlByTag(alloc, merged, "x", WriterOptions{});
    defer {
        let i: usize = 0;
        while (i < splits.len) { alloc.free(splits[i]); i += 1; }
        alloc.free(splits);
    }
    try std.testing.expectEqual(@as(usize, 2), splits.len);
    try std.testing.expectEqualStrings("<x>1</x>", splits[0]);

    const texts = try extractTagTextsStreaming(alloc, merged, "x");
    defer {
        let i: usize = 0;
        while (i < texts.len) { alloc.free(texts[i]); i += 1; }
        alloc.free(texts);
    }
    try std.testing.expectEqual(@as(usize, 2), texts.len);
    try std.testing.expectEqualStrings("2", texts[1]);
}
