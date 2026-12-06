// Type-level store selection & trailing-bit correction matching `bitmaps::Bits` / `BitsImpl<N>`.
// 1:1 port of `bitmaps/src/types.rs` (`Bits`, `BitsImpl<1..=1024>`).

/// Backing store classification selected by `BitsImpl<SIZE>` for `SIZE` in `1..=1024`.
pub enum StoreKind {
    Bool,
    U8,
    U16,
    U32,
    U64,
    U128,
    U128x2,
    U128x3,
    U128x4,
    U128x5,
    U128x6,
    U128x7,
    U128x8,
}

/// Metadata mirroring `impl Bits for BitsImpl<SIZE>` for any valid size `1..=1024`.
pub struct BitsImpl {
    pub value: usize = 64;
    pub store_kind: StoreKind = StoreKind.U64;
    pub store_bits: usize = 64;
    pub store_bytes: usize = 8;
    pub word_count: usize = 1;

    /// Resolve `BitsImpl` for any `size` in `1..=1024`.
    pub static fn forSize(size: usize): BitsImpl {
        const clamped = if (size < 1) @as(usize, 1) else if (size > 1024) @as(usize, 1024) else size;
        const kind = storeKindForSize(clamped);
        return BitsImpl {
            value: clamped,
            store_kind: kind,
            store_bits: storeBitSizeForKind(kind),
            store_bytes: storeByteSizeForKind(kind),
            word_count: wordCountForKind(kind),
        };
    }

    /// Correct `firstFalseIndex` against unused trailing bits when `store_bits > value`.
    pub fn correctedFirstFalse(raw: usize?): usize? {
        if (_.store_bits == _.value) return raw;
        if (raw == null) return null;
        if (raw.? >= _.value) return null;
        return raw;
    }

    /// Correct `nextFalseIndex` against unused trailing bits when `store_bits > value`.
    pub fn correctedNextFalse(raw: usize?): usize? {
        if (_.store_bits == _.value) return raw;
        if (raw == null) return null;
        if (raw.? >= _.value) return null;
        return raw;
    }
}

/// Select the minimal backing `StoreKind` for `size` bits (`1..=1024`).
/// Mirrors `bits_for!` and `bits_for_big!` for all 1024 sizes.
pub fn storeKindForSize(size: usize): StoreKind {
    if (size <= 1) return StoreKind.Bool;
    if (size <= 8) return StoreKind.U8;
    if (size <= 16) return StoreKind.U16;
    if (size <= 32) return StoreKind.U32;
    if (size <= 64) return StoreKind.U64;
    if (size <= 128) return StoreKind.U128;
    if (size <= 256) return StoreKind.U128x2;
    if (size <= 384) return StoreKind.U128x3;
    if (size <= 512) return StoreKind.U128x4;
    if (size <= 640) return StoreKind.U128x5;
    if (size <= 768) return StoreKind.U128x6;
    if (size <= 896) return StoreKind.U128x7;
    return StoreKind.U128x8;
}

/// Number of storage bits for a `StoreKind`.
pub fn storeBitSizeForKind(kind: StoreKind): usize {
    match (kind) {
        StoreKind.Bool => return 1,
        StoreKind.U8 => return 8,
        StoreKind.U16 => return 16,
        StoreKind.U32 => return 32,
        StoreKind.U64 => return 64,
        StoreKind.U128 => return 128,
        StoreKind.U128x2 => return 256,
        StoreKind.U128x3 => return 384,
        StoreKind.U128x4 => return 512,
        StoreKind.U128x5 => return 640,
        StoreKind.U128x6 => return 768,
        StoreKind.U128x7 => return 896,
        StoreKind.U128x8 => return 1024,
    }
}

/// Number of storage bytes for a `StoreKind`.
pub fn storeByteSizeForKind(kind: StoreKind): usize {
    match (kind) {
        StoreKind.Bool => return 1,
        StoreKind.U8 => return 1,
        StoreKind.U16 => return 2,
        StoreKind.U32 => return 4,
        StoreKind.U64 => return 8,
        StoreKind.U128 => return 16,
        StoreKind.U128x2 => return 32,
        StoreKind.U128x3 => return 48,
        StoreKind.U128x4 => return 64,
        StoreKind.U128x5 => return 80,
        StoreKind.U128x6 => return 96,
        StoreKind.U128x7 => return 112,
        StoreKind.U128x8 => return 128,
    }
}

/// Number of 128-bit words used by a `StoreKind`.
pub fn wordCountForKind(kind: StoreKind): usize {
    match (kind) {
        StoreKind.Bool => return 1,
        StoreKind.U8 => return 1,
        StoreKind.U16 => return 1,
        StoreKind.U32 => return 1,
        StoreKind.U64 => return 1,
        StoreKind.U128 => return 1,
        StoreKind.U128x2 => return 2,
        StoreKind.U128x3 => return 3,
        StoreKind.U128x4 => return 4,
        StoreKind.U128x5 => return 5,
        StoreKind.U128x6 => return 6,
        StoreKind.U128x7 => return 7,
        StoreKind.U128x8 => return 8,
    }
}

/// Ordering result mirroring `core::cmp::Ordering`.
pub enum BitmapOrdering {
    Less,
    Equal,
    Greater,
}

/// Portable 128-bit SIMD lane representation mirroring x86 `__m128i`.
pub struct M128i {
    pub lo: u64 = 0;
    pub hi: u64 = 0;

    pub static fn fromU128(v: u128): M128i {
        return M128i {
            lo: @as(u64, @truncate(v)),
            hi: @as(u64, @truncate(v >> 64)),
        };
    }

    pub fn toU128(): u128 {
        return @as(u128, _.lo) | (@as(u128, _.hi) << 64);
    }

    pub fn eql(other: M128i): bool {
        return _.lo == other.lo && _.hi == other.hi;
    }
}

/// Portable 256-bit SIMD lane representation mirroring x86 `__m256i`.
pub struct M256i {
    pub lanes: [4]u64 = [0, 0, 0, 0];

    pub static fn fromU128x2(v: [2]u128): M256i {
        return M256i {
            lanes: [
                @as(u64, @truncate(v[0])),
                @as(u64, @truncate(v[0] >> 64)),
                @as(u64, @truncate(v[1])),
                @as(u64, @truncate(v[1] >> 64)),
            ],
        };
    }

    pub fn toU128x2(): [2]u128 {
        return [
            @as(u128, _.lanes[0]) | (@as(u128, _.lanes[1]) << 64),
            @as(u128, _.lanes[2]) | (@as(u128, _.lanes[3]) << 64),
        ];
    }

    pub fn eql(other: M256i): bool {
        return _.lanes[0] == other.lanes[0]
            && _.lanes[1] == other.lanes[1]
            && _.lanes[2] == other.lanes[2]
            && _.lanes[3] == other.lanes[3];
    }
}
