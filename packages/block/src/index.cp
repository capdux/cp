// Source: crates.io/block@0.1.6 (http://github.com/SSheldon/rust-block, MIT) | Upstream LOC: 338 -> CP LOC: 295 (87.3%)
// Apple C Blocks ABI runtime: BlockDescriptor, BlockLiteral, ConcreteBlock, and ref-counted RcBlock.

const std = @import("std");

pub const BLOCK_HAS_COPY_DISPOSE: i32 = 1 << 25;
pub const BLOCK_HAS_CTOR: i32 = 1 << 26;
pub const BLOCK_IS_GLOBAL: i32 = 1 << 28;
pub const BLOCK_HAS_STRET: i32 = 1 << 29;
pub const BLOCK_HAS_SIGNATURE: i32 = 1 << 30;
pub const BLOCK_NEEDS_FREE: i32 = 1 << 24;
pub const BLOCK_REFCOUNT_MASK: i32 = 0x0000_fffe;

pub const BlockError = error{
    NullBlock,
    OutOfMemory,
};

/// C ABI block descriptor (`struct Block_descriptor_1`).
pub const BlockDescriptor = extern struct {
    pub reserved: usize = 0,
    pub size: usize = 0,
    pub copy_helper: (*const fn (*anyopaque, *const anyopaque) callconv(.c) void)? = null,
    pub dispose_helper: (*const fn (*anyopaque) callconv(.c) void)? = null,
    pub signature: ([*:0]const u8)? = null,

    pub static fn init(size: usize): BlockDescriptor {
        return BlockDescriptor{
            .reserved = 0,
            .size = size,
            .copy_helper = null,
            .dispose_helper = null,
            .signature = null,
        };
    }

    pub static fn withHelpers(
        size: usize,
        copy_fn: (*const fn (*anyopaque, *const anyopaque) callconv(.c) void)?,
        dispose_fn: (*const fn (*anyopaque) callconv(.c) void)?,
    ): BlockDescriptor {
        return BlockDescriptor{
            .reserved = 0,
            .size = size,
            .copy_helper = copy_fn,
            .dispose_helper = dispose_fn,
            .signature = null,
        };
    }
};

/// C ABI block header (`struct Block_literal_1`).
pub const BlockHeader = extern struct {
    pub isa: (*const anyopaque)? = null,
    pub flags: i32 = 0,
    pub reserved: i32 = 0,
    pub invoke: (*const anyopaque)? = null,
    pub descriptor: *const BlockDescriptor,

    pub fn isGlobal(): bool {
        return (_.flags & BLOCK_IS_GLOBAL) != 0;
    }

    pub fn hasCopyDispose(): bool {
        return (_.flags & BLOCK_HAS_COPY_DISPOSE) != 0;
    }

    pub fn hasSignature(): bool {
        return (_.flags & BLOCK_HAS_SIGNATURE) != 0;
    }

    pub fn refCount(): u32 {
        return @intCast((_.flags & BLOCK_REFCOUNT_MASK) >> 1);
    }
};

/// Global class marker simulating `_NSConcreteStackBlock` / `_NSConcreteGlobalBlock` / `_NSConcreteMallocBlock`.
pub const NSConcreteStackBlockTag: u64 = 0x424C_4B53_5441_434B;
pub const NSConcreteGlobalBlockTag: u64 = 0x424C_4B47_4C4F_424C;
pub const NSConcreteMallocBlockTag: u64 = 0x424C_4B4D_414C_4C4F;

pub fn stackBlockIsa(): *const anyopaque {
    return unsafe { @ptrCast(&NSConcreteStackBlockTag) };
}

pub fn globalBlockIsa(): *const anyopaque {
    return unsafe { @ptrCast(&NSConcreteGlobalBlockTag) };
}

pub fn mallocBlockIsa(): *const anyopaque {
    return unsafe { @ptrCast(&NSConcreteMallocBlockTag) };
}

/// Typed Objective-C / C Block wrapping a captured context `Ctx`, argument tuple `Args`, and return type `Ret`.
pub fn ConcreteBlock(comptime Ctx: type, comptime Arg: type, comptime Ret: type): type {
    return struct {
        const Self = @This();
        pub const InvokeFn = *const fn (*const Ctx, Arg) Ret;

        pub header: BlockHeader,
        pub invoke_fn: *const fn (*const Ctx, Arg) Ret,
        pub ctx: Ctx,

        const default_desc: BlockDescriptor = BlockDescriptor.init(@sizeOf(Self));

        pub static fn init(ctx: Ctx, invoke_fn: InvokeFn): Self {
            return Self{
                .header = BlockHeader{
                    .isa = stackBlockIsa(),
                    .flags = 0,
                    .reserved = 0,
                    .invoke = unsafe { @ptrCast(invoke_fn) },
                    .descriptor = &default_desc,
                },
                .invoke_fn = invoke_fn,
                .ctx = ctx,
            };
        }

        pub static fn initGlobal(ctx: Ctx, invoke_fn: InvokeFn): Self {
            return Self{
                .header = BlockHeader{
                    .isa = globalBlockIsa(),
                    .flags = BLOCK_IS_GLOBAL,
                    .reserved = 0,
                    .invoke = unsafe { @ptrCast(invoke_fn) },
                    .descriptor = &default_desc,
                },
                .invoke_fn = invoke_fn,
                .ctx = ctx,
            };
        }

        pub fn call(arg: Arg): Ret {
            return _.invoke_fn(&_.ctx, arg);
        }

        pub fn isGlobal(): bool {
            return _.header.isGlobal();
        }

        pub fn copy(allocator: std.mem.Allocator): !RcBlock(Ctx, Arg, Ret) {
            return RcBlock(Ctx, Arg, Ret).fromConcrete(allocator, _);
        }
    };
}

/// Reference-counted heap-allocated block (`RcBlock` / `_Block_copy` / `_Block_release`).
pub fn RcBlock(comptime Ctx: type, comptime Arg: type, comptime Ret: type): type {
    return struct {
        const Self = @This();
        const Inner = struct {
            pub block: ConcreteBlock(Ctx, Arg, Ret),
            pub refs: std.atomic.Value(usize),
            pub allocator: std.mem.Allocator,
        };

        pub inner: *Inner,

        pub static fn fromConcrete(allocator: std.mem.Allocator, block: ConcreteBlock(Ctx, Arg, Ret)): !Self {
            let box = try unsafe { allocator.create(Inner) };
            box.block = block;
            box.block.header.isa = mallocBlockIsa();
            box.block.header.flags |= BLOCK_NEEDS_FREE | 2;
            box.refs = std.atomic.Value(usize).init(1);
            box.allocator = allocator;
            return Self{ .inner = box };
        }

        pub fn clone(): Self {
            * = _.inner.refs.fetchAdd(1, .acq_rel);
            return Self{ .inner = _.inner };
        }

        pub fn release(*_) {
            const prev = _.inner.refs.fetchSub(1, .acq_rel);
            if (prev == 1) {
                const alloc = _.inner.allocator;
                unsafe { alloc.destroy(_.inner); }
            }
        }

        pub fn refCount(): usize {
            return _.inner.refs.load(.acquire);
        }

        pub fn call(arg: Arg): Ret {
            return _.inner.block.call(arg);
        }

        pub fn headerPtr(): *const BlockHeader {
            return &_.inner.block.header;
        }
    };
}

/// Zero-argument convenience block type (`ConcreteBlock(Ctx, void, Ret)`).
pub fn ZeroArgBlock(comptime Ctx: type, comptime Ret: type): type {
    return struct {
        const Self = @This();
        pub header: BlockHeader,
        pub invoke_fn: *const fn (*const Ctx) Ret,
        pub ctx: Ctx,

        const default_desc: BlockDescriptor = BlockDescriptor.init(@sizeOf(Self));

        pub static fn init(ctx: Ctx, invoke_fn: *const fn (*const Ctx) Ret): Self {
            return Self{
                .header = BlockHeader{
                    .isa = stackBlockIsa(),
                    .flags = 0,
                    .reserved = 0,
                    .invoke = unsafe { @ptrCast(invoke_fn) },
                    .descriptor = &default_desc,
                },
                .invoke_fn = invoke_fn,
                .ctx = ctx,
            };
        }

        pub fn call(): Ret {
            return _.invoke_fn(&_.ctx);
        }
    };
}

/// Two-argument convenience block type.
pub fn TwoArgBlock(comptime Ctx: type, comptime A: type, comptime B: type, comptime Ret: type): type {
    return struct {
        const Self = @This();
        pub header: BlockHeader,
        pub invoke_fn: *const fn (*const Ctx, A, B) Ret,
        pub ctx: Ctx,

        const default_desc: BlockDescriptor = BlockDescriptor.init(@sizeOf(Self));

        pub static fn init(ctx: Ctx, invoke_fn: *const fn (*const Ctx, A, B) Ret): Self {
            return Self{
                .header = BlockHeader{
                    .isa = stackBlockIsa(),
                    .flags = 0,
                    .reserved = 0,
                    .invoke = unsafe { @ptrCast(invoke_fn) },
                    .descriptor = &default_desc,
                },
                .invoke_fn = invoke_fn,
                .ctx = ctx,
            };
        }

        pub fn call(a: A, b: B): Ret {
            return _.invoke_fn(&_.ctx, a, b);
        }
    };
}

/// Three-argument convenience block type.
pub fn ThreeArgBlock(comptime Ctx: type, comptime A: type, comptime B: type, comptime C: type, comptime Ret: type): type {
    return struct {
        const Self = @This();
        pub header: BlockHeader,
        pub invoke_fn: *const fn (*const Ctx, A, B, C) Ret,
        pub ctx: Ctx,

        const default_desc: BlockDescriptor = BlockDescriptor.init(@sizeOf(Self));

        pub static fn init(ctx: Ctx, invoke_fn: *const fn (*const Ctx, A, B, C) Ret): Self {
            return Self{
                .header = BlockHeader{
                    .isa = stackBlockIsa(),
                    .flags = 0,
                    .reserved = 0,
                    .invoke = unsafe { @ptrCast(invoke_fn) },
                    .descriptor = &default_desc,
                },
                .invoke_fn = invoke_fn,
                .ctx = ctx,
            };
        }

        pub fn call(a: A, b: B, c: C): Ret {
            return _.invoke_fn(&_.ctx, a, b, c);
        }
    };
}

/// Helper to check whether a raw `BlockHeader` represents a heap-allocated block.
pub fn isMallocBlock(hdr: *const BlockHeader): bool {
    return (hdr.flags & BLOCK_NEEDS_FREE) != 0;
}

/// Helper to check whether a raw `BlockHeader` represents a stack-allocated block.
pub fn isStackBlock(hdr: *const BlockHeader): bool {
    return !hdr.isGlobal() and !isMallocBlock(hdr);
}
