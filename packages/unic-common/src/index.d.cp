// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export class UnicodeVersion {
    major: u16,
    minor: u16,
    micro: u16,
    fn init(major: u16, minor: u16, micro: u16): UnicodeVersion;
    fn default(): UnicodeVersion;
    fn fromU8Tuple(major: u8, minor: u8, micro: u8): UnicodeVersion;
    fn eql(other: UnicodeVersion): bool;
    fn cmp(other: UnicodeVersion): Ordering;
    fn lt(other: UnicodeVersion): bool;
    fn le(other: UnicodeVersion): bool;
    fn gt(other: UnicodeVersion): bool;
    fn ge(other: UnicodeVersion): bool;
    fn hash(): u64;
    fn fmtBuf(buf: []u8): !&[]u8;
    fn fmtAlloc(alloc: std.mem.Allocator): ![]u8;
}

