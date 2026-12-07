// Type definitions for CP

export fn Pin(comptime P: type): type;
export fn AliasableMut(comptime T: type): type;
export fn UniqueBox(comptime T: type): type;
export fn AliasableBox(comptime T: type): type;
export fn UniqueVec(comptime T: type): type;
export fn AliasableVec(comptime T: type): type;
export class UniqueString {
    bytes: UniqueVec(u8),
    fn from(alloc: std.mem.Allocator, s: &[]u8): !UniqueString;
    fn fromUtf8Unchecked(vec: UniqueVec(u8)): UniqueString;
    fn intoBytes(): UniqueVec(u8);
    fn asStr(): &[]u8;
    fn asMutStr(_: auto): []u8;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto);
}

export class AliasableString {
    inner: AliasableVec(u8),
    fn intoBytes(): AliasableVec(u8);
    fn fromUnique(s: UniqueString): AliasableString;
    fn intoUnique(s: AliasableString): UniqueString;
    fn intoUniquePin(pin: Pin(AliasableString)): Pin(UniqueString);
    fn fromUniquePin(pin: Pin(UniqueString)): Pin(AliasableString);
    fn from(s: UniqueString): AliasableString;
    fn deref(): &[]u8;
    fn derefMut(_: auto): []u8;
    fn asRef(): &[]u8;
    fn asMut(_: auto): []u8;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn addr(): usize;
    fn fmtAlloc(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto);
}

export fn isStableDeref(comptime T: type): bool;
export fn isAliasableDeref(comptime T: type): bool;
