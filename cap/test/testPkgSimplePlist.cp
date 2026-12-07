// Tests for simple-plist (npm/simple-plist@1.3.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { exists, remove } from "cap:fs";
import {
    PlistValue,
    DictEntry,
    PlistFormat,
    detectFormat,
    parse,
    stringify,
    createBinary,
    readFileSync,
    writeFileSync,
    writeBinaryFileSync,
} from "simple-plist";

test("simple-plist: detectFormat, parse XML, stringify round-trip", () => {
    const alloc = std.testing.allocator;
    const sample =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" ++
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n" ++
        "<plist version=\"1.0\">\n" ++
        "<dict>\n" ++
        "  <key>name</key>\n" ++
        "  <string>CP &amp; Zig</string>\n" ++
        "  <key>count</key>\n" ++
        "  <integer>42</integer>\n" ++
        "  <key>enabled</key>\n" ++
        "  <true/>\n" ++
        "  <key>tags</key>\n" ++
        "  <array><string>alpha</string><string>beta</string></array>\n" ++
        "</dict>\n" ++
        "</plist>\n";

    expect(detectFormat(sample).?).toBe(PlistFormat.Xml);
    let parsed = try parse(alloc, sample);
    defer parsed.deinit(alloc);

    const name_val = parsed.dictGet("name").?;
    expect(std.mem.eql(u8, name_val.String, "CP & Zig")).toBe(true);
    expect(parsed.dictGet("count").?.Int).toBe(42);
    expect(parsed.dictGet("enabled").?.Bool).toBe(true);
    expect(parsed.dictGet("tags").?.Array.len).toBe(2);

    const xml_out = try stringify(alloc, parsed);
    defer alloc.free(xml_out);
    expect(std.mem.indexOf(u8, xml_out, "CP &amp; Zig") != null).toBe(true);
});

test("simple-plist: createBinary, parse binary, writeFileSync, writeBinaryFileSync, readFileSync", () => {
    const alloc = std.testing.allocator;
    const xml_path = "/tmp/cp_test_simple_plist.plist";
    const bin_path = "/tmp/cp_test_simple_plist.bplist";
    defer {
        if (exists(xml_path)) remove(xml_path);
        if (exists(bin_path)) remove(bin_path);
    }

    const sample =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\">" ++
        "<dict><key>app</key><string>capsurf</string><key>port</key><integer>8080</integer><key>tls</key><false/></dict></plist>";
    let doc = try parse(alloc, sample);
    defer doc.deinit(alloc);

    // XML file write + read
    try writeFileSync(alloc, xml_path, doc);
    let from_xml = try readFileSync(alloc, xml_path);
    defer from_xml.deinit(alloc);
    expect(std.mem.eql(u8, from_xml.dictGet("app").?.String, "capsurf")).toBe(true);
    expect(from_xml.dictGet("port").?.Int).toBe(8080);

    // Binary bplist00 encode + file write + read via bplist-parser
    const bin = try createBinary(alloc, doc);
    defer alloc.free(bin);
    expect(detectFormat(bin).?).toBe(PlistFormat.Binary);

    try writeBinaryFileSync(alloc, bin_path, doc);
    let from_bin = try readFileSync(alloc, bin_path);
    defer from_bin.deinit(alloc);
    expect(std.mem.eql(u8, from_bin.dictGet("app").?.String, "capsurf")).toBe(true);
    expect(from_bin.dictGet("port").?.Int).toBe(8080);
    expect(from_bin.dictGet("tls").?.Bool).toBe(false);
});
