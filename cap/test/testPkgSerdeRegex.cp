// cap/test/testPkgSerdeRegex.cp — Comprehensive tests for `serde-regex`
const std = @import("std");
import { expect, expect_eq } from "cap:test";
import {
    Serde,
    Regex,
    BytesRegex,
    RegexSet,
    BytesRegexSet,
    serialize,
    deserialize,
    serializeRegex,
    deserializeRegex,
    serializeOptionRegex,
    deserializeOptionRegex,
    serializeRegexSet,
    deserializeRegexSet,
    serializeRegexVec,
    deserializeRegexVec,
    serializeRegexMap,
    deserializeRegexMap,
    serializeBytesRegex,
    deserializeBytesRegex,
    serializeBytesRegexSet,
    deserializeBytesRegexSet,
    serializeBytesRegexVec,
    deserializeBytesRegexVec,
    serializeBytesRegexMap,
    deserializeBytesRegexMap,
} from "serde-regex";

fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // 1. Single Regex roundtrip with quotes & backslashes (upstream SAMPLE test)
    {
        const sample = "[a-z\"\\]]+\\d{1,10}\"";
        const sample_json = "\"[a-z\\\"\\\\]]+\\\\d{1,10}\\\"\"";
        let re = deserialize(Regex, alloc, sample_json)?;
        expect(std.mem.eql(u8, re.asStr(), sample));
        expect(re.isMatch("abc123\""));
        const out_json = serialize(alloc, re)?;
        expect(std.mem.eql(u8, out_json, sample_json));

        // Serde wrapper
        let wrapped = Serde(Regex).from(re);
        expect(std.mem.eql(u8, wrapped.deref().asStr(), sample));
        const unwrapped = wrapped.intoInner();
        expect(std.mem.eql(u8, unwrapped.asStr(), sample));
    }

    // 2. Option<Regex> (Some & None)
    {
        const opt_some = deserializeOptionRegex(alloc, "\"^[0-9]+$\"")?;
        expect(opt_some != null);
        expect(std.mem.eql(u8, opt_some.?.asStr(), "^[0-9]+$"));
        const s_some = serializeOptionRegex(alloc, opt_some)?;
        expect(std.mem.eql(u8, s_some, "\"^[0-9]+$\""));

        const opt_none = deserializeOptionRegex(alloc, "null")?;
        expect(opt_none == null);
        const s_none = serializeOptionRegex(alloc, opt_none)?;
        expect(std.mem.eql(u8, s_none, "null"));
    }

    // 3. RegexSet roundtrip
    {
        let set = deserializeRegexSet(alloc, "[\"foo\", \"bar[0-9]+\"]")?;
        expect(set.isMatch("hello bar42"));
        expect(!set.isMatch("baz"));
        const json_out = serializeRegexSet(alloc, &set)?;
        expect(std.mem.eql(u8, json_out, "[\"foo\",\"bar[0-9]+\"]"));
    }

    // 4. Vec<Regex> roundtrip
    {
        const vec = deserializeRegexVec(alloc, "[\"^a+\", \"b+$\"]")?;
        expect_eq(vec.items.len, 2);
        expect(std.mem.eql(u8, vec.items[0].asStr(), "^a+"));
        expect(std.mem.eql(u8, vec.items[1].asStr(), "b+$"));
        const json_out = serializeRegexVec(alloc, vec.items)?;
        expect(std.mem.eql(u8, json_out, "[\"^a+\",\"b+$\"]"));
    }

    // 5. HashMap<String, Regex> roundtrip
    {
        const map = deserializeRegexMap(alloc, "{\"num\": \"\\\\d+\"}")?;
        const re = map.get("num");
        expect(re != null);
        expect(std.mem.eql(u8, re.?.asStr(), "\\d+"));
        const json_out = serializeRegexMap(alloc, &map)?;
        expect(std.mem.eql(u8, json_out, "{\"num\":\"\\\\d+\"}"));
    }

    // 6. BytesRegex, BytesRegexSet, Vec<BytesRegex>, HashMap<String, BytesRegex>
    {
        let bre = deserializeBytesRegex(alloc, "\"[a-f0-9]+\"")?;
        expect(bre.isMatch("deadbeef"));
        const b_json = serializeBytesRegex(alloc, bre)?;
        expect(std.mem.eql(u8, b_json, "\"[a-f0-9]+\""));

        let bset = deserializeBytesRegexSet(alloc, "[\"alpha\", \"beta\"]")?;
        expect(bset.isMatch("beta123"));
        const bset_json = serializeBytesRegexSet(alloc, &bset)?;
        expect(std.mem.eql(u8, bset_json, "[\"alpha\",\"beta\"]"));

        const bvec = deserializeBytesRegexVec(alloc, "[\"x+\", \"y+\"]")?;
        expect_eq(bvec.items.len, 2);
        const bvec_json = serializeBytesRegexVec(alloc, bvec.items)?;
        expect(std.mem.eql(u8, bvec_json, "[\"x+\",\"y+\"]"));

        const bmap = deserializeBytesRegexMap(alloc, "{\"k\": \"v+\"}")?;
        expect(bmap.get("k") != null);
        const bmap_json = serializeBytesRegexMap(alloc, &bmap)?;
        expect(std.mem.eql(u8, bmap_json, "{\"k\":\"v+\"}"));
    }

    // 7. Invalid regex error handling
    {
        const bad = deserializeRegex(alloc, "\"[unclosed\"");
        expect(bad == error.InvalidRegex);
    }
}
