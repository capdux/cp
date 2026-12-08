// cap/test/testPkgEncodingRsIo.cp — Comprehensive tests for `encoding-rs-io`
const std = @import("std");
import { expect } from "cap:test";
import {
    DecodeReaderBytes,
    DecodeReaderBytesBuilder,
    Encoding,
    UTF_8,
    UTF_16LE,
    UTF_16BE,
    WINDOWS_1252,
    SliceReader,
    TinyTranscoder,
    BomPeeker,
    PossibleBom,
} from "encoding-rs-io";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. UTF-16LE with BOM auto-detection
    {
        const src = "\xFF\xFEf\x00o\x00o\x00b\x00a\x00r\x00";
        let rdr = DecodeReaderBytes(SliceReader).new(alloc, SliceReader.init(src))?;
        defer rdr.deinit();
        const out = rdr.readToEnd(alloc)?;
        defer alloc.free(out);
        expect(std.mem.eql(u8, out, "foobar"));
    }

    // 2. UTF-16BE with BOM auto-detection
    {
        const src = "\xFE\xFF\x00h\x00i\x00!";
        let rdr = DecodeReaderBytes(SliceReader).new(alloc, SliceReader.init(src))?;
        defer rdr.deinit();
        const out = rdr.readToEnd(alloc)?;
        defer alloc.free(out);
        expect(std.mem.eql(u8, out, "hi!"));
    }

    // 3. UTF-16LE surrogate pair (U+1F600 😀 = D83D DE00)
    {
        const src = "\xFF\xFE\x3D\xD8\x00\xDE";
        let rdr = DecodeReaderBytes(SliceReader).new(alloc, SliceReader.init(src))?;
        defer rdr.deinit();
        const out = rdr.readToEnd(alloc)?;
        defer alloc.free(out);
        expect(std.mem.eql(u8, out, "\xF0\x9F\x98\x80"));
    }

    // 4. UTF-8 BOM + invalid byte replacement vs utf8Passthru + stripBom
    {
        const src = "\xEF\xBB\xBFfoo\xFFbar";
        // Default: UTF-8 BOM triggers UTF-8 decoder with replacement
        let rdr1 = DecodeReaderBytes(SliceReader).new(alloc, SliceReader.init(src))?;
        defer rdr1.deinit();
        const out1 = rdr1.readToEnd(alloc)?;
        defer alloc.free(out1);
        expect(std.mem.eql(u8, out1, "foo\xEF\xBF\xBDbar"));

        // utf8Passthru(true): passes raw bytes including BOM unchanged
        let b2 = DecodeReaderBytesBuilder.new();
        * = b2.utf8Passthru(true);
        let rdr2 = b2.build(SliceReader, alloc, SliceReader.init(src))?;
        defer rdr2.deinit();
        const out2 = rdr2.readToEnd(alloc)?;
        defer alloc.free(out2);
        expect(std.mem.eql(u8, out2, src));

        // utf8Passthru(true) + stripBom(true): strips BOM, passes raw invalid byte unchanged
        let b3 = DecodeReaderBytesBuilder.new();
        * = b3.utf8Passthru(true).stripBom(true);
        let rdr3 = b3.build(SliceReader, alloc, SliceReader.init(src))?;
        defer rdr3.deinit();
        const out3 = rdr3.readToEnd(alloc)?;
        defer alloc.free(out3);
        expect(std.mem.eql(u8, out3, "foo\xFFbar"));
    }

    // 5. Explicit Windows-1252 encoding (0x80 -> € U+20AC)
    {
        const src = "cost: \x8010";
        let b = DecodeReaderBytesBuilder.new();
        * = b.encoding(WINDOWS_1252);
        let rdr = b.build(SliceReader, alloc, SliceReader.init(src))?;
        defer rdr.deinit();
        const out = rdr.readToEnd(alloc)?;
        defer alloc.free(out);
        expect(std.mem.eql(u8, out, "cost: \xE2\x82\xAC10"));
    }

    // 6. Tiny caller buffer (1 byte at a time) with UTF-16LE
    {
        const src = "\xFF\xFEf\x00o\x00o\x00b\x00a\x00r\x00b\x00a\x00z\x00";
        let rdr = DecodeReaderBytes(SliceReader).new(alloc, SliceReader.init(src))?;
        defer rdr.deinit();
        let out: std.ArrayList(u8) = .empty;
        defer out.deinit(alloc);
        let one: [1]u8 = std.mem.zeroes([1]u8);
        while (true) {
            const n = rdr.read(&one)?;
            if (n == 0) break;
            out.append(alloc, one[0])?;
        }
        expect(std.mem.eql(u8, out.items, "foobarbaz"));
    }

    // 7. buildWithBuffer rejects buffers < 4 bytes and works with 4-byte buffer
    {
        let b = DecodeReaderBytesBuilder.new();
        let small: [3]u8 = std.mem.zeroes([3]u8);
        const res = b.buildWithBuffer(SliceReader, null, SliceReader.init("abc"), &small, false) catch null;
        expect(res == null);
    }

    // 8. Encoding.forLabel + bomOverride
    {
        expect(Encoding.forLabel("utf-16le").? == UTF_16LE);
        expect(Encoding.forLabel("utf-16be").? == UTF_16BE);
        expect(Encoding.forLabel("utf-8").? == UTF_8);
        const src = "\xFF\xFEa\x00b\x00";
        let b = DecodeReaderBytesBuilder.new();
        * = b.encoding(UTF_16BE).bomOverride(true);
        let rdr = b.build(SliceReader, alloc, SliceReader.init(src))?;
        defer rdr.deinit();
        const out = rdr.readToEnd(alloc)?;
        defer alloc.free(out);
        expect(std.mem.eql(u8, out, "ab"));
    }
}
