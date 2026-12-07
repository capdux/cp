// Type definitions for CP

import { BSONDocument } from "./types.cp";
import { SerializeOptions, calculateObjectSize as calcSize, serialize as serDoc, serializeWithBufferAndIndex as serBuf } from "./serializer.cp";
import { DeserializeOptions, ParsedBSON, ParsedBSONStream, BSONElementSpan, deserialize as deserDoc, deserializeStream as deserStream, parseToElements as scanElements } from "./deserializer.cp";
import { EJSONOptions, EJSON } from "./extended_json.cp";
export class BSON {
    fn calculateObjectSize(doc: BSONDocument, options: SerializeOptions): !usize;
    fn serialize(alloc: std.mem.Allocator, doc: BSONDocument, options: SerializeOptions): ![]u8;
    fn serializeWithBufferAndIndex(doc: BSONDocument, buf: []u8, start_index: usize, options: SerializeOptions): !usize;
    fn deserialize(alloc: std.mem.Allocator, bytes: &[]u8, options: DeserializeOptions): !ParsedBSON;
    fn deserializeStream(alloc: std.mem.Allocator, bytes: &[]u8, start_index: usize, doc_count: usize, options: DeserializeOptions): !ParsedBSONStream;
    fn parseToElements(alloc: std.mem.Allocator, bytes: &[]u8, start_offset: usize): ![]BSONElementSpan;
    fn toExtendedJSON(alloc: std.mem.Allocator, doc: BSONDocument, options: EJSONOptions): ![]u8;
    fn fromExtendedJSON(alloc: std.mem.Allocator, json_str: &[]u8): !ParsedBSON;
}

