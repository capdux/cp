// Type definitions for CP

export enum PointerKindTag {
    Rc,
    Arc,
    ArcT
}

export class ErasedPtr {
    addr_val: usize,
    fn nullPtr(): ErasedPtr;
    fn fromAddr(a: usize): ErasedPtr;
    fn addr(): usize;
    fn isNull(): bool;
    fn eq(other: ErasedPtr): bool;
    fn isAlignedTo(alignment: usize): bool;
    fn cmp(other: ErasedPtr): i8;
    fn replace(_: auto, next: ErasedPtr): ErasedPtr;
    fn take(_: auto): ErasedPtr;
    fn formatHex(out: []u8): &[]u8;
}

export class RcInner {
    strong: usize,
    weak: usize,
    value: T,
    fn create(alloc: std.mem.Allocator, val: T): !&mut RcInner<T>;
    fn incStrong(_: auto);
    fn decStrong(_: auto): usize;
    fn incWeak(_: auto);
    fn decWeak(_: auto): usize;
    fn strongCount(): usize;
    fn weakCount(): usize;
    fn isUnique(): bool;
}

export class RcBox {
    inner: &mut RcInner<T>,
    alloc: std.mem.Allocator,
    fn new(alloc: std.mem.Allocator, val: T): !RcBox<T>;
    fn fromErased(alloc: std.mem.Allocator, raw: ErasedPtr): RcBox<T>;
    fn intoErased(): ErasedPtr;
    fn asPtr(): &T;
    fn asMutPtr(): &mut T;
    fn deref(): T;
    fn strongCount(): usize;
    fn weakCount(): usize;
    fn isUnique(): bool;
    fn clone(): RcBox<T>;
    fn getMut(_: auto): (&mut T)?;
    fn makeMut(_: auto): !&mut T;
    fn tryUnwrap(_: auto): T?;
    fn deinit(_: auto);
}

export class RcK {
    ptr: ErasedPtr,
    fn kindTag(): PointerKindTag;
    fn debugName(): &[]u8;
    fn fromRaw(raw: ErasedPtr): RcK;
    fn rawPtr(): ErasedPtr;
    fn isNull(): bool;
}

export class RcKindOps {
    fn allocNew(alloc: std.mem.Allocator, val: T): !ErasedPtr;
    fn cloneRaw(alloc: std.mem.Allocator, raw: ErasedPtr): ErasedPtr;
    fn asPtrRaw(alloc: std.mem.Allocator, raw: ErasedPtr): &T;
    fn derefRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T;
    fn strongCountRaw(alloc: std.mem.Allocator, raw: ErasedPtr): usize;
    fn getMutRaw(alloc: std.mem.Allocator, raw: ErasedPtr): (&mut T)?;
    fn makeMutRaw(alloc: std.mem.Allocator, raw: &mut ErasedPtr): !&mut T;
    fn tryUnwrapRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T?;
    fn dropRaw(alloc: std.mem.Allocator, raw: ErasedPtr);
}

export class ArcInner {
    strong: std.atomic.Value(usize),
    weak: std.atomic.Value(usize),
    value: T,
    fn create(alloc: std.mem.Allocator, val: T): !&mut ArcInner<T>;
    fn incStrong(_: auto);
    fn decStrong(_: auto): usize;
    fn incWeak(_: auto);
    fn decWeak(_: auto): usize;
    fn strongCount(): usize;
    fn weakCount(): usize;
    fn isUnique(): bool;
}

export class ArcBox {
    inner: &mut ArcInner<T>,
    alloc: std.mem.Allocator,
    fn new(alloc: std.mem.Allocator, val: T): !ArcBox<T>;
    fn fromErased(alloc: std.mem.Allocator, raw: ErasedPtr): ArcBox<T>;
    fn intoErased(): ErasedPtr;
    fn asPtr(): &T;
    fn asMutPtr(): &mut T;
    fn deref(): T;
    fn strongCount(): usize;
    fn weakCount(): usize;
    fn isUnique(): bool;
    fn clone(): ArcBox<T>;
    fn getMut(_: auto): (&mut T)?;
    fn makeMut(_: auto): !&mut T;
    fn tryUnwrap(_: auto): T?;
    fn deinit(_: auto);
}

export class ArcK {
    ptr: ErasedPtr,
    fn kindTag(): PointerKindTag;
    fn debugName(): &[]u8;
    fn fromRaw(raw: ErasedPtr): ArcK;
    fn rawPtr(): ErasedPtr;
    fn isNull(): bool;
}

export class ArcKindOps {
    fn allocNew(alloc: std.mem.Allocator, val: T): !ErasedPtr;
    fn cloneRaw(alloc: std.mem.Allocator, raw: ErasedPtr): ErasedPtr;
    fn asPtrRaw(alloc: std.mem.Allocator, raw: ErasedPtr): &T;
    fn derefRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T;
    fn strongCountRaw(alloc: std.mem.Allocator, raw: ErasedPtr): usize;
    fn getMutRaw(alloc: std.mem.Allocator, raw: ErasedPtr): (&mut T)?;
    fn makeMutRaw(alloc: std.mem.Allocator, raw: &mut ErasedPtr): !&mut T;
    fn tryUnwrapRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T?;
    fn dropRaw(alloc: std.mem.Allocator, raw: ErasedPtr);
}

export class ArcTInner {
    count: std.atomic.Value(usize),
    value: T,
    fn create(alloc: std.mem.Allocator, val: T): !&mut ArcTInner<T>;
    fn incCount(_: auto);
    fn decCount(_: auto): usize;
    fn strongCount(): usize;
    fn isUnique(): bool;
}

export class ArcTBox {
    inner: &mut ArcTInner<T>,
    alloc: std.mem.Allocator,
    fn new(alloc: std.mem.Allocator, val: T): !ArcTBox<T>;
    fn fromErased(alloc: std.mem.Allocator, raw: ErasedPtr): ArcTBox<T>;
    fn intoErased(): ErasedPtr;
    fn asPtr(): &T;
    fn asMutPtr(): &mut T;
    fn deref(): T;
    fn strongCount(): usize;
    fn isUnique(): bool;
    fn clone(): ArcTBox<T>;
    fn getMut(_: auto): (&mut T)?;
    fn makeMut(_: auto): !&mut T;
    fn tryUnwrap(_: auto): T?;
    fn deinit(_: auto);
}

export class ArcTK {
    ptr: ErasedPtr,
    fn kindTag(): PointerKindTag;
    fn debugName(): &[]u8;
    fn fromRaw(raw: ErasedPtr): ArcTK;
    fn rawPtr(): ErasedPtr;
    fn isNull(): bool;
}

export class ArcTKindOps {
    fn allocNew(alloc: std.mem.Allocator, val: T): !ErasedPtr;
    fn cloneRaw(alloc: std.mem.Allocator, raw: ErasedPtr): ErasedPtr;
    fn asPtrRaw(alloc: std.mem.Allocator, raw: ErasedPtr): &T;
    fn derefRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T;
    fn strongCountRaw(alloc: std.mem.Allocator, raw: ErasedPtr): usize;
    fn getMutRaw(alloc: std.mem.Allocator, raw: ErasedPtr): (&mut T)?;
    fn makeMutRaw(alloc: std.mem.Allocator, raw: &mut ErasedPtr): !&mut T;
    fn tryUnwrapRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T?;
    fn dropRaw(alloc: std.mem.Allocator, raw: ErasedPtr);
}

export class TryUnwrapResult {
    ok: bool,
    value: T,
    err_ptr: SharedPointer<T, P>,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class SharedPointer {
    raw: ErasedPtr,
    alloc: std.mem.Allocator,
    fn new(alloc: std.mem.Allocator, val: T): !SharedPointer<T, P>;
    fn fromBox(alloc: std.mem.Allocator, boxed: &mut T): !SharedPointer<T, P>;
    fn default(alloc: std.mem.Allocator): !SharedPointer<T, P>;
    fn kindTag(): PointerKindTag;
    fn isThreadSafe(): bool;
    fn asPtr(): &T;
    fn deref(): T;
    fn borrow(): &T;
    fn asRef(): &T;
    fn strongCount(): usize;
    fn isUnique(): bool;
    fn clone(): SharedPointer<T, P>;
    fn getMut(_: auto): (&mut T)?;
    fn makeMut(_: auto): !&mut T;
    fn tryUnwrap(_: auto): TryUnwrapResult<T, P>;
    fn ptrEq(other: SharedPointer<T, P>): bool;
    fn eq(other: SharedPointer<T, P>): bool;
    fn ne(other: SharedPointer<T, P>): bool;
    fn formatPointer(out: []u8): &[]u8;
    fn deinit(_: auto);
}

export class CrossKind {
    fn ptrEq(a: SharedPointer<T, P>, b: SharedPointer<T, PO>): bool;
    fn eq(a: SharedPointer<T, P>, b: SharedPointer<T, PO>): bool;
}

