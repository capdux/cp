// Type definitions for CP

export fn setMaxObjectSize(value: usize);
export fn setMaxObjectCount(value: usize);
export fn setMaxExpandedObjectCount(value: usize);
export class ParserConfig {
    max_object_size: usize,
    max_object_count: usize,
    max_expanded_object_count: usize,
    fn init(): ParserConfig;
}

export class UID {
    id: u64,
    fn init(id: u64): UID;
}

export class Trailer {
    offset_size: u8,
    object_ref_size: u8,
    num_objects: u64,
    top_object: u64,
    offset_table_offset: u64,
}

export class DictEntry {
    key: []u8,
    value: PlistValue,
}

export union PlistValue {
    Null: void,
    Bool: bool,
    Int: i128,
    Real: f64,
    Date: f64,
    Data: []u8,
    String: []u8,
    Uid: UID,
    Array: []PlistValue,
    Dict: []DictEntry,
    fn dictGet(key: &[]u8): PlistValue?;
    fn deinit(allocator: std.mem.Allocator);
}

export fn readUInt(bytes: &[]u8): u64;
export fn readBigUInt(bytes: &[]u8): u128;
export fn readInteger(bytes: &[]u8): i128;
export fn readUInt64BE(buffer: &[]u8, start: usize): u64;
export fn readFloat32BE(bytes: &[]u8): f64;
export fn readFloat64BE(bytes: &[]u8): f64;
export fn swapBytes(buf: []u8);
export fn utf16BeToUtf8(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn parseTrailer(buffer: &[]u8, config: ParserConfig): !Trailer;
export class ParseContext {
    allocator: std.mem.Allocator,
    buffer: &[]u8,
    config: ParserConfig,
    offset_table: []usize,
    offset_table_offset: usize,
    object_ref_size: usize,
    expanded_object_count: usize,
    objects_being_parsed: []bool,
    fn readObjectBytes(start: usize, length: usize): !&[]u8;
    fn readLengthAndOffset(offset: usize, obj_info: u8): !struct { length: u64, data_offset: usize };
    fn parseObject(_: auto, table_offset: usize): !PlistValue;
    fn parseObjectAt(_: auto, table_offset: usize): !PlistValue;
}

export fn plistValueToKeyString(allocator: std.mem.Allocator, key_obj: &mut PlistValue): ![]u8;
export fn parseBufferWithConfig(allocator: std.mem.Allocator, buffer: &[]u8, config: ParserConfig): !PlistValue;
export fn parseBuffer(allocator: std.mem.Allocator, buffer: &[]u8): !PlistValue;
export fn parseBufferList(allocator: std.mem.Allocator, buffer: &[]u8): ![]PlistValue;
export fn parseFileSync(allocator: std.mem.Allocator, file_path: &[]u8): !PlistValue;
