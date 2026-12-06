// Type definitions for CP

export class CookieAttributes {
    path: (&[]u8)?,
    domain: (&[]u8)?,
    expires_days: f64?,
    expires_utc: (&[]u8)?,
    secure: bool,
    same_site: (&[]u8)?,
    http_only: bool,
    extra_name: (&[]u8)?,
    extra_value: (&[]u8)?,
    fn defaultAttrs(): CookieAttributes;
    fn empty(): CookieAttributes;
    fn merge(base: CookieAttributes, override_attrs: CookieAttributes): CookieAttributes;
}

export class CookieConverter {
    read: ReadConverterFn,
    write: WriteConverterFn,
    fn defaultConverter(): CookieConverter;
}

export class CookieEntry {
    name: []u8,
    value: []u8,
}

export fn hexVal(ch: u8): u8?;
export fn isUnreservedUriComponent(ch: u8): bool;
export fn encodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn decodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn decodePercentSequences(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn defaultConverterRead(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;
export fn defaultConverterWrite(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;
export fn encodeCookieName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;
export fn formatUtcDate(allocator: std.mem.Allocator, unix_ms: i64): ![]u8;
export fn beforeSemicolon(val: &[]u8): &[]u8;
export class Cookies {
    allocator: std.mem.Allocator,
    converter: CookieConverter,
    attributes: CookieAttributes,
    entries: std.ArrayList(CookieEntry),
    fn init(allocator: std.mem.Allocator): Cookies;
    fn initWith(allocator: std.mem.Allocator, converter: CookieConverter, default_attributes: CookieAttributes): Cookies;
    fn deinit(_: auto);
    fn withAttributes(attrs: CookieAttributes): Cookies;
    fn withConverter(conv: CookieConverter): Cookies;
    fn serialize(name: &[]u8, value: &[]u8, attrs_opt: CookieAttributes?, now_ms: i64): ![]u8;
    fn setAt(_: auto, name: &[]u8, value: &[]u8, attrs_opt: CookieAttributes?, now_ms: i64): ![]u8;
    fn set(_: auto, name: &[]u8, value: &[]u8, attrs_opt: CookieAttributes?): ![]u8;
    fn remove(_: auto, name: &[]u8, attrs_opt: CookieAttributes?): ![]u8;
    fn toCookieHeader(): ![]u8;
    fn get(cookie_header: &[]u8, name: &[]u8): !([]u8)?;
    fn getFromJar(name: &[]u8): (&[]u8)?;
    fn getAll(cookie_header: &[]u8): ![]CookieEntry;
}

export fn freeCookieEntries(allocator: std.mem.Allocator, entries: []CookieEntry);
