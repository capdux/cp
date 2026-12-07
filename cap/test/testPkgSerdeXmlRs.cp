// Tests for serde-xml-rs (crates.io/serde-xml-rs@0.8.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SerdeXml,
    SerdeXmlError,
    ErrorKind,
    ErrorDetail,
    EmitterConfig,
    EventReader,
    EventWriter,
    WriteAttribute,
    XmlValue,
    XmlElementValue,
    XmlField,
    from_str,
    from_str_value,
    from_str_value_with_config,
    to_string,
    to_string_with_config,
    to_string_value,
    parse_xml_bool,
} from "serde-xml-rs";

struct Book {
    id: u32,
    title: []u8,
    pages: i32,
    available: bool,
    subtitle: ([]u8)? = null,
}

test("serde-xml-rs: EventReader and EventWriter streaming round-trip with entities & CDATA", () => {
    const alloc = std.testing.allocator;

    // Write XML with attributes, escaped text, CDATA, comment, and empty element
    let writer = EventWriter.new();
    defer writer.deinit(alloc);

    const attrs: [2]WriteAttribute = [
        WriteAttribute.init("lang", "en"),
        WriteAttribute.init("note", "a & \"b\""),
    ];
    try writer.startElementWithAttributes(alloc, "doc", &attrs);
    try writer.startElement(alloc, "title");
    try writer.characters(alloc, "AT&T <Rocks>");
    try writer.endElement(alloc);
    try writer.startElement(alloc, "raw");
    try writer.cdata(alloc, "1 < 2 & 3");
    try writer.endElement(alloc);
    try writer.emptyElement(alloc, "br", &.{});
    try writer.endElement(alloc);

    const xml_bytes = try writer.intoOwnedSlice(alloc);
    defer alloc.free(xml_bytes);
    expect(std.mem.indexOf(u8, xml_bytes, "AT&amp;T &lt;Rocks&gt;") != null).toBe(true);
    expect(std.mem.indexOf(u8, xml_bytes, "<br />") != null).toBe(true);

    // Read events back via EventReader
    let reader = EventReader.new(xml_bytes);
    defer reader.deinit(alloc);

    let root = try reader.startElement(alloc);
    defer root.deinit(alloc);
    expect(std.mem.eql(u8, root.name, "doc")).toBe(true);
    expect(std.mem.eql(u8, root.getAttr("lang").?, "en")).toBe(true);
    expect(std.mem.eql(u8, root.getAttr("note").?, "a & \"b\"")).toBe(true);

    let title_el = try reader.startElement(alloc);
    defer title_el.deinit(alloc);
    expect(std.mem.eql(u8, title_el.name, "title")).toBe(true);
    const title_txt = try reader.chars(alloc);
    defer alloc.free(title_txt);
    expect(std.mem.eql(u8, title_txt, "AT&T <Rocks>")).toBe(true);
    try reader.endElement(alloc);

    let raw_el = try reader.startElement(alloc);
    defer raw_el.deinit(alloc);
    const raw_txt = try reader.chars(alloc);
    defer alloc.free(raw_txt);
    expect(std.mem.eql(u8, raw_txt, "1 < 2 & 3")).toBe(true);
    try reader.endElement(alloc);

    let br_el = try reader.startElement(alloc);
    defer br_el.deinit(alloc);
    expect(std.mem.eql(u8, br_el.name, "br")).toBe(true);
    try reader.endElement(alloc);
    try reader.endElement(alloc);

    const eof_ev = try reader.next(alloc);
    expect(eof_ev == .Eof).toBe(true);

    expect(try parse_xml_bool("true")).toBe(true);
    expect(try parse_xml_bool("1")).toBe(true);
    expect(try parse_xml_bool("false")).toBe(false);
    expect(try parse_xml_bool("0")).toBe(false);
});

test("serde-xml-rs: typed from_str and to_string over CP structs with attributes and optionals", () => {
    const alloc = std.testing.allocator;
    const xml_in =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>" ++
        "<!-- catalog entry -->" ++
        "<Book id=\"7\"><title>Rust &amp; CP</title><pages>420</pages><available>true</available></Book>";

    const book = try from_str(Book, alloc, xml_in);
    defer {
        alloc.free(book.title);
        if (sub := book.subtitle) alloc.free(sub);
    }

    expect(book.id).toBe(7);
    expect(std.mem.eql(u8, book.title, "Rust & CP")).toBe(true);
    expect(book.pages).toBe(420);
    expect(book.available).toBe(true);
    expect(book.subtitle == null).toBe(true);

    let cfg = SerdeXml.new();
    defer cfg.deinit(alloc);
    try cfg.setDefaultNamespace(alloc, "https://example.com/books");
    cfg.setEmitter(EmitterConfig.new().withDocumentDeclaration(false));

    const xml_out = try to_string_with_config(Book, alloc, cfg, "Book", book);
    defer alloc.free(xml_out);
    expect(std.mem.indexOf(u8, xml_out, "xmlns=\"https://example.com/books\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, xml_out, "<title>Rust &amp; CP</title>") != null).toBe(true);
    expect(std.mem.indexOf(u8, xml_out, "<pages>420</pages>") != null).toBe(true);
    expect(std.mem.indexOf(u8, xml_out, "<available>true</available>") != null).toBe(true);
});

test("serde-xml-rs: dynamic XmlValue deserialization, overlapping sequences, and error diagnostics", () => {
    const alloc = std.testing.allocator;
    const xml_overlap =
        "<foo><bar>1</bar><bar>2</bar><baz>Hello</baz><bar>3</bar></foo>";

    let cfg = SerdeXml.new();
    defer cfg.deinit(alloc);
    cfg.setOverlappingSequences(true);

    let val = try from_str_value_with_config(alloc, cfg, xml_overlap);
    defer val.deinit(alloc);

    const elem = val.asElement().?;
    expect(std.mem.eql(u8, elem.name, "foo")).toBe(true);
    const bar_seq = elem.getField("bar").?.asSeq().?;
    expect(bar_seq.len).toBe(3);
    expect(std.mem.eql(u8, bar_seq[2].asElement().?.text.?, "3")).toBe(true);
    expect(std.mem.eql(u8, elem.getField("baz").?.asElement().?.text.?, "Hello")).toBe(true);

    // Serialize XmlValue back to XML
    const roundtrip = try to_string_value(alloc, "foo", val);
    defer alloc.free(roundtrip);
    expect(std.mem.indexOf(u8, roundtrip, "<baz>Hello</baz>") != null).toBe(true);
    expect(std.mem.indexOf(u8, roundtrip, "<bar>3</bar>") != null).toBe(true);

    // Verify ErrorDetail formatting
    const detail = ErrorDetail.attributesAfterElements("foo", "id");
    const msg = try detail.format(alloc);
    defer alloc.free(msg);
    expect(std.mem.indexOf(u8, msg, "attribute 'id'") != null).toBe(true);
    expect(detail.kind == ErrorKind.AttributesMustComeBeforeElements).toBe(true);

    // Verify mismatched tag returns MismatchedTag error
    const bad = from_str_value(alloc, "<a><b></a>");
    expect(bad == error.MismatchedTag).toBe(true);
});
