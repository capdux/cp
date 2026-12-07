// Source: npm/bson@7.3.4 (https://github.com/mongodb/js-bson, Apache-2.0) | Upstream LOC: 8615 -> CP LOC: 6919 (80.3%)
//
// Pure-CP MongoDB BSON 1.1 parser, serializer, on-demand scanner, and Extended JSON v2 (EJSON) library.
const std = @import("std");

export * from "./constants.cp";
export * from "./error.cp";
export * from "./byte_utils.cp";
export * from "./number_utils.cp";
export * from "./utf8_codec.cp";
export * from "./objectid.cp";
export * from "./long.cp";
export * from "./long_math.cp";
export * from "./decimal128.cp";
export * from "./decimal128_math.cp";
export * from "./binary.cp";
export * from "./vector.cp";
export * from "./types.cp";
export * from "./serializer.cp";
export * from "./deserializer.cp";
export * from "./on_demand.cp";
export * from "./bson_path.cp";
export * from "./bson_query.cp";
export * from "./bson_update.cp";
export * from "./bson_schema.cp";
export * from "./bson_index.cp";
export * from "./bson_agg.cp";
export * from "./streaming.cp";
export * from "./extended_json.cp";
export * from "./extended_json_dom.cp";

import { BSONDocument } from "./types.cp";
import { SerializeOptions, calculateObjectSize as calcSize, serialize as serDoc, serializeWithBufferAndIndex as serBuf } from "./serializer.cp";
import { DeserializeOptions, ParsedBSON, ParsedBSONStream, BSONElementSpan, deserialize as deserDoc, deserializeStream as deserStream, parseToElements as scanElements } from "./deserializer.cp";
import { EJSONOptions, EJSON } from "./extended_json.cp";

/// Top-level BSON namespace mirroring `import { BSON } from "bson"`.
pub struct BSON {
    pub static fn calculateObjectSize(doc: BSONDocument, options: SerializeOptions): !usize {
        return try calcSize(doc, options);
    }

    pub static fn serialize(alloc: std.mem.Allocator, doc: BSONDocument, options: SerializeOptions): ![]u8 {
        return try serDoc(alloc, doc, options);
    }

    pub static fn serializeWithBufferAndIndex(
        doc: BSONDocument,
        buf: []u8,
        start_index: usize,
        options: SerializeOptions,
    ): !usize {
        return try serBuf(doc, buf, start_index, options);
    }

    pub static fn deserialize(alloc: std.mem.Allocator, bytes: []const u8, options: DeserializeOptions): !ParsedBSON {
        return try deserDoc(alloc, bytes, options);
    }

    pub static fn deserializeStream(
        alloc: std.mem.Allocator,
        bytes: []const u8,
        start_index: usize,
        doc_count: usize,
        options: DeserializeOptions,
    ): !ParsedBSONStream {
        return try deserStream(alloc, bytes, start_index, doc_count, options);
    }

    pub static fn parseToElements(alloc: std.mem.Allocator, bytes: []const u8, start_offset: usize): ![]BSONElementSpan {
        return try scanElements(alloc, bytes, start_offset);
    }

    pub static fn toExtendedJSON(alloc: std.mem.Allocator, doc: BSONDocument, options: EJSONOptions): ![]u8 {
        return try EJSON.stringify(alloc, doc, options);
    }

    pub static fn fromExtendedJSON(alloc: std.mem.Allocator, json_str: []const u8): !ParsedBSON {
        return try EJSON.parse(alloc, json_str);
    }
}
