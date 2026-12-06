// Type definitions for CP

export fn decodeFloat80(sign_exp: u16, significand: u64): f64;
export fn encodeFloat80(value: f64): struct { sign_exp: u16, significand: u64 };
export class IgnoreType {
    len: usize,
    fn init(len: usize): IgnoreType;
    fn get(array: &[]u8, off: usize);
}

export class Uint8ArrayType {
    len: usize,
    fn init(len: usize): Uint8ArrayType;
    fn get(array: &[]u8, offset: usize): &[]u8;
    fn put(array: []u8, offset: usize, value: &[]u8): !usize;
}

export enum StringEncoding {
    utf8,
    ascii,
    latin1,
    windows1252,
    utf16le,
    utf16be
}

export fn parseEncoding(label: &[]u8): StringEncoding;
export class StringType {
    len: usize,
    encoding: StringEncoding,
    fn init(len: usize, encoding: StringEncoding): StringType;
    fn initLabel(len: usize, encoding_label: &[]u8): StringType;
    fn getSlice(data: &[]u8, offset: usize): &[]u8;
    fn get(allocator: std.mem.Allocator, data: &[]u8, offset: usize): ![]u8;
    fn put(array: []u8, offset: usize, value: &[]u8): !usize;
}

export class AnsiStringType {
    inner: StringType,
    len: usize,
    fn init(len: usize): AnsiStringType;
    fn get(allocator: std.mem.Allocator, data: &[]u8, offset: usize): ![]u8;
    fn put(array: []u8, offset: usize, value: &[]u8): !usize;
}

