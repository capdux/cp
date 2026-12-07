// Type definitions for CP

export class HeaderEntry {
    key: &[]u8,
    value: &[]u8,
}

export class Caseless {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(HeaderEntry),
    fn init(allocator: std.mem.Allocator): Caseless;
    fn fromEntries(allocator: std.mem.Allocator, initial: &[]HeaderEntry): !Caseless;
    fn deinit(_: auto);
    fn findIndex(name: &[]u8): usize?;
    fn has(name: &[]u8): (&[]u8)?;
    fn get(name: &[]u8): (&[]u8)?;
    fn set(_: auto, name: &[]u8, value: &[]u8, clobber: bool): !(&[]u8)?;
    fn setDefault(_: auto, name: &[]u8, value: &[]u8): !(&[]u8)?;
    fn setAll(_: auto, batch: &[]HeaderEntry, clobber: bool): !usize;
    fn swap(_: auto, name: &[]u8): bool ! CaselessError;
    fn del(_: auto, name: &[]u8): bool;
    fn count(): usize;
    fn entries(): &[]HeaderEntry;
}

export fn caseless(allocator: std.mem.Allocator): Caseless;
export class Httpified {
    inner: Caseless,
    fn init(allocator: std.mem.Allocator, initial_headers: &[]HeaderEntry): !Httpified;
    fn deinit(_: auto);
    fn setHeader(_: auto, key: &[]u8, value: (&[]u8)?, clobber: bool): !(&[]u8)?;
    fn hasHeader(key: &[]u8): (&[]u8)?;
    fn getHeader(key: &[]u8): (&[]u8)?;
    fn removeHeader(_: auto, key: &[]u8): bool;
    fn headers(): &[]HeaderEntry;
}

export fn httpify(allocator: std.mem.Allocator, initial_headers: &[]HeaderEntry): !Httpified;
