// Type definitions for CP

export fn b64Index(ch: u8): u8;
export fn isAsciiWhitespace(ch: u8): bool;
export fn isStdB64Char(ch: u8): bool;
export fn isUrlB64Char(ch: u8): bool;
export fn mkUriSafe(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
export fn tidyB64(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn unURI(allocator: std.mem.Allocator, a: &[]u8): ![]u8;
export fn btoaPolyfill(allocator: std.mem.Allocator, bin: &[]u8): []u8 ! Base64Error;
export fn btoa(allocator: std.mem.Allocator, bin: &[]u8): []u8 ! Base64Error;
export fn fromUint8Array(allocator: std.mem.Allocator, u8a: &[]u8, urlsafe: bool): []u8 ! Base64Error;
export fn utob(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
export fn btou(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
export fn encode(allocator: std.mem.Allocator, src: &[]u8, urlsafe: bool): []u8 ! Base64Error;
export fn toBase64(allocator: std.mem.Allocator, src: &[]u8, urlsafe: bool): []u8 ! Base64Error;
export fn encodeURI(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
export fn encodeURL(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
export fn atobPolyfill(allocator: std.mem.Allocator, asc: &[]u8): []u8 ! Base64Error;
export fn atob(allocator: std.mem.Allocator, asc: &[]u8): []u8 ! Base64Error;
export fn toUint8Array(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
export fn decode(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
export fn fromBase64(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
export fn isValid(src: &[]u8): bool;
export class Base64 {
    fn encode(allocator: std.mem.Allocator, src: &[]u8, urlsafe: bool): []u8 ! Base64Error;
    fn encodeURI(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
    fn encodeURL(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
    fn decode(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
    fn toBase64(allocator: std.mem.Allocator, src: &[]u8, urlsafe: bool): []u8 ! Base64Error;
    fn fromBase64(allocator: std.mem.Allocator, src: &[]u8): []u8 ! Base64Error;
    fn isValid(src: &[]u8): bool;
}

