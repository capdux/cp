// Source: crates.io/ipnet@2.12.2 (src/ipext.rs)
// Extensions to IP address types (`Ipv4Addr`, `Ipv6Addr`, `IpAddr`), arithmetic/bitwise traits
// (`IpAdd`, `IpSub`, `IpBitAnd`, `IpBitOr`, `IpStep`), and double-ended address range iterators.

// ============================================================================
// 1. Compile-Time Feature Flags (mirroring ipnet Cargo.toml features)
// ============================================================================

/// Enables standard library integration.
pub const FEATURE_STD: bool = true;
/// Enables `serde` human-readable and compact binary serialization.
pub const FEATURE_SERDE: bool = true;
/// Enables heapless stack-buffered string serialization.
pub const FEATURE_HEAPLESS: bool = true;
/// Enables `schemars` 0.8 JSON Schema generation.
pub const FEATURE_SCHEMARS08: bool = true;
/// Enables `schemars` 1.x JSON Schema generation.
pub const FEATURE_SCHEMARS1: bool = true;

/// Max u32 constant (`0xFFFF_FFFF`).
pub const U32_MAX: u32 = 4294967295;
/// Max u128 constant (`0xFFFF_FFFF_FFFF_FFFF_FFFF_FFFF_FFFF_FFFF`).
pub const U128_MAX: u128 = ((18446744073709551615 as u128) << 64) | (18446744073709551615 as u128);
/// Max usize sentinel for saturated range counts.
pub const USIZE_MAX_VAL: usize = 18446744073709551615;

// ============================================================================
// 2. Core IP Address Types (`Ipv4Addr`, `Ipv6Addr`, `IpAddr`)
// ============================================================================

/// An IPv4 address stored in host-order 32-bit integer representation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv4Addr {
    /// Raw 32-bit big-endian numeric value (`a << 24 | b << 16 | c << 8 | d`).
    pub bits: u32,

    /// Creates a new IPv4 address from four eight-bit octets.
    pub static fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        const v: u32 = ((a as u32) << 24) | ((b as u32) << 16) | ((c as u32) << 8) | (d as u32);
        return Ipv4Addr{ bits: v };
    }

    /// Creates an IPv4 address from a 32-bit integer.
    pub static fn fromBits(bits: u32): Ipv4Addr {
        return Ipv4Addr{ bits: bits };
    }

    /// Returns the unspecified IPv4 address `0.0.0.0`.
    pub static fn unspecified(): Ipv4Addr {
        return Ipv4Addr{ bits: 0 };
    }

    /// Returns the localhost IPv4 address `127.0.0.1`.
    pub static fn localhost(): Ipv4Addr {
        return Ipv4Addr.new(127, 0, 0, 1);
    }

    /// Returns the broadcast IPv4 address `255.255.255.255`.
    pub static fn broadcastAddr(): Ipv4Addr {
        return Ipv4Addr{ bits: U32_MAX };
    }

    /// Returns the raw 32-bit integer value.
    pub fn toBits(): u32 {
        return _.bits;
    }

    /// Returns the four octets of this IPv4 address.
    pub fn octets(): [4]u8 {
        return [
            ((_.bits >> 24) & 255) as u8,
            ((_.bits >> 16) & 255) as u8,
            ((_.bits >> 8) & 255) as u8,
            (_.bits & 255) as u8,
        ];
    }

    /// Compares two IPv4 addresses (-1 if `<`, 0 if `==`, 1 if `>`).
    pub fn cmp(other: Ipv4Addr): i8 {
        if (_.bits < other.bits) { return -1; }
        if (_.bits > other.bits) { return 1; }
        return 0;
    }
}

/// An IPv6 address stored in 128-bit integer representation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv6Addr {
    /// Raw 128-bit numeric value of the IPv6 address.
    pub bits: u128,

    /// Creates a new IPv6 address from eight 16-bit segments.
    pub static fn new(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr {
        const v: u128 =
            ((a as u128) << 112) |
            ((b as u128) << 96) |
            ((c as u128) << 80) |
            ((d as u128) << 64) |
            ((e as u128) << 48) |
            ((f as u128) << 32) |
            ((g as u128) << 16) |
            (h as u128);
        return Ipv6Addr{ bits: v };
    }

    /// Creates an IPv6 address from a 128-bit integer.
    pub static fn fromBits(bits: u128): Ipv6Addr {
        return Ipv6Addr{ bits: bits };
    }

    /// Creates an IPv6 address from 16 big-endian octets.
    pub static fn fromOctets(o: [16]u8): Ipv6Addr {
        let v: u128 = 0;
        let i: usize = 0;
        while (i < 16) {
            v = (v << 8) | (o[i] as u128);
            i += 1;
        }
        return Ipv6Addr{ bits: v };
    }

    /// Returns the unspecified IPv6 address `::`.
    pub static fn unspecified(): Ipv6Addr {
        return Ipv6Addr{ bits: 0 };
    }

    /// Returns the localhost IPv6 address `::1`.
    pub static fn localhost(): Ipv6Addr {
        return Ipv6Addr{ bits: 1 };
    }

    /// Returns the raw 128-bit integer value.
    pub fn toBits(): u128 {
        return _.bits;
    }

    /// Returns the eight 16-bit segments of this IPv6 address.
    pub fn segments(): [8]u16 {
        return [
            ((_.bits >> 112) & 65535) as u16,
            ((_.bits >> 96) & 65535) as u16,
            ((_.bits >> 80) & 65535) as u16,
            ((_.bits >> 64) & 65535) as u16,
            ((_.bits >> 48) & 65535) as u16,
            ((_.bits >> 32) & 65535) as u16,
            ((_.bits >> 16) & 65535) as u16,
            (_.bits & 65535) as u16,
        ];
    }

    /// Returns the sixteen big-endian octets of this IPv6 address.
    pub fn octets(): [16]u8 {
        let out: [16]u8 = undefined;
        let i: usize = 0;
        while (i < 16) {
            const shift: u7 = ((15 - i) * 8) as u7;
            out[i] = ((_.bits >> shift) & 255) as u8;
            i += 1;
        }
        return out;
    }

    /// Compares two IPv6 addresses (-1 if `<`, 0 if `==`, 1 if `>`).
    pub fn cmp(other: Ipv6Addr): i8 {
        if (_.bits < other.bits) { return -1; }
        if (_.bits > other.bits) { return 1; }
        return 0;
    }
}

/// Discriminant for `IpAddr`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IpAddrKind {
    /// IPv4 address variant.
    V4,
    /// IPv6 address variant.
    V6,
}

/// An IP address, either IPv4 or IPv6 (mirrors `core::net::IpAddr`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IpAddr {
    /// Address family tag.
    pub kind: IpAddrKind,
    /// IPv4 address value when `kind == IpAddrKind.V4`.
    pub v4: Ipv4Addr,
    /// IPv6 address value when `kind == IpAddrKind.V6`.
    pub v6: Ipv6Addr,

    /// Constructs an `IpAddr` wrapping an `Ipv4Addr`.
    pub static fn fromV4(addr: Ipv4Addr): IpAddr {
        return IpAddr{ kind: IpAddrKind.V4, v4: addr, v6: Ipv6Addr.unspecified() };
    }

    /// Constructs an `IpAddr` wrapping an `Ipv6Addr`.
    pub static fn fromV6(addr: Ipv6Addr): IpAddr {
        return IpAddr{ kind: IpAddrKind.V6, v4: Ipv4Addr.unspecified(), v6: addr };
    }

    /// Returns `true` if this is an IPv4 address.
    pub fn isIpv4(): bool {
        return _.kind == IpAddrKind.V4;
    }

    /// Returns `true` if this is an IPv6 address.
    pub fn isIpv6(): bool {
        return _.kind == IpAddrKind.V6;
    }
}

// ============================================================================
// 3. Saturating Arithmetic Helpers
// ============================================================================

/// Saturating addition for `u32`.
pub fn saturatingAddU32(a: u32, b: u32): u32 {
    if (U32_MAX - a < b) {
        return U32_MAX;
    }
    return a + b;
}

/// Saturating subtraction for `u32`.
pub fn saturatingSubU32(a: u32, b: u32): u32 {
    if (a < b) {
        return 0;
    }
    return a - b;
}

/// Saturating addition for `u128`.
pub fn saturatingAddU128(a: u128, b: u128): u128 {
    if (U128_MAX - a < b) {
        return U128_MAX;
    }
    return a + b;
}

/// Saturating subtraction for `u128`.
pub fn saturatingSubU128(a: u128, b: u128): u128 {
    if (a < b) {
        return 0;
    }
    return a - b;
}

// ============================================================================
// 4. All 5 Extension Traits from `ipext.rs`
//    (`IpAdd`, `IpSub`, `IpBitAnd`, `IpBitOr`, `IpStep`)
// ============================================================================

/// Provides a `saturatingAdd()` method for `Ipv4Addr` and `Ipv6Addr` (mirrors `ipnet::IpAdd`).
pub trait IpAdd<Rhs, Out> {
    /// Adds `rhs` to `self`, saturating at the maximum address instead of overflowing.
    fn saturatingAdd(rhs: Rhs): Out;
}

/// Provides a `saturatingSub()` method for `Ipv4Addr` and `Ipv6Addr` (mirrors `ipnet::IpSub`).
pub trait IpSub<Rhs, Out> {
    /// Subtracts `rhs` from `self`, saturating at zero instead of underflowing.
    fn saturatingSub(rhs: Rhs): Out;
}

/// Provides a `bitand()` method for `Ipv4Addr` and `Ipv6Addr` (mirrors `ipnet::IpBitAnd`).
pub trait IpBitAnd<Rhs> {
    /// Performs bitwise AND with `rhs`.
    fn bitand(rhs: Rhs): Self;
}

/// Provides a `bitor()` method for `Ipv4Addr` and `Ipv6Addr` (mirrors `ipnet::IpBitOr`).
pub trait IpBitOr<Rhs> {
    /// Performs bitwise OR with `rhs`.
    fn bitor(rhs: Rhs): Self;
}

/// Barebones Step trait used by `IpAddrRange`, `Ipv4AddrRange`, `Ipv6AddrRange`,
/// and `Subnets` iterators (mirrors `ipnet::IpStep`).
pub trait IpStep {
    /// Replaces `self` with address `1` (`0.0.0.1` or `::1`), returning the previous value.
    fn replaceOne(*_): Self;
    /// Replaces `self` with address `0` (`0.0.0.0` or `::`), returning the previous value.
    fn replaceZero(*_): Self;
    /// Returns `self` incremented by 1 (saturating).
    fn addOne(): Self;
    /// Returns `self` decremented by 1 (saturating).
    fn subOne(): Self;
}

// ============================================================================
// 5. Migrated Macro Impls (`ip_add_impl!`, `ip_sub_impl!`, `ip_bitops_impl!`)
// ============================================================================

/// Migrated from `ip_add_impl!(Ipv4Addr, u32, Ipv4Addr, u32)`.
impl IpAdd<u32, Ipv4Addr> for Ipv4Addr {
    pub fn saturatingAdd(rhs: u32): Ipv4Addr {
        return Ipv4Addr{ bits: saturatingAddU32(_.bits, rhs) };
    }
}

/// Migrated from `ip_add_impl!(Ipv6Addr, u128, Ipv6Addr, u128)`.
impl IpAdd<u128, Ipv6Addr> for Ipv6Addr {
    pub fn saturatingAdd(rhs: u128): Ipv6Addr {
        return Ipv6Addr{ bits: saturatingAddU128(_.bits, rhs) };
    }
}

/// Migrated from `ip_sub_impl!(Ipv4Addr, Ipv4Addr, u32, u32)`.
impl IpSub<Ipv4Addr, u32> for Ipv4Addr {
    pub fn saturatingSub(rhs: Ipv4Addr): u32 {
        return saturatingSubU32(_.bits, rhs.bits);
    }
}

/// Migrated from `ip_sub_impl!(Ipv4Addr, u32, Ipv4Addr, u32)`.
impl IpSub<u32, Ipv4Addr> for Ipv4Addr {
    pub fn saturatingSub(rhs: u32): Ipv4Addr {
        return Ipv4Addr{ bits: saturatingSubU32(_.bits, rhs) };
    }
}

/// Migrated from `ip_sub_impl!(Ipv6Addr, Ipv6Addr, u128, u128)`.
impl IpSub<Ipv6Addr, u128> for Ipv6Addr {
    pub fn saturatingSub(rhs: Ipv6Addr): u128 {
        return saturatingSubU128(_.bits, rhs.bits);
    }
}

/// Migrated from `ip_sub_impl!(Ipv6Addr, u128, Ipv6Addr, u128)`.
impl IpSub<u128, Ipv6Addr> for Ipv6Addr {
    pub fn saturatingSub(rhs: u128): Ipv6Addr {
        return Ipv6Addr{ bits: saturatingSubU128(_.bits, rhs) };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv4Addr, Ipv4Addr, u32))`.
impl IpBitAnd<Ipv4Addr> for Ipv4Addr {
    pub fn bitand(rhs: Ipv4Addr): Ipv4Addr {
        return Ipv4Addr{ bits: _.bits & rhs.bits };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv4Addr, Ipv4Addr, u32))`.
impl IpBitOr<Ipv4Addr> for Ipv4Addr {
    pub fn bitor(rhs: Ipv4Addr): Ipv4Addr {
        return Ipv4Addr{ bits: _.bits | rhs.bits };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv4Addr, u32, u32))`.
impl IpBitAnd<u32> for Ipv4Addr {
    pub fn bitand(rhs: u32): Ipv4Addr {
        return Ipv4Addr{ bits: _.bits & rhs };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv4Addr, u32, u32))`.
impl IpBitOr<u32> for Ipv4Addr {
    pub fn bitor(rhs: u32): Ipv4Addr {
        return Ipv4Addr{ bits: _.bits | rhs };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv6Addr, Ipv6Addr, u128))`.
impl IpBitAnd<Ipv6Addr> for Ipv6Addr {
    pub fn bitand(rhs: Ipv6Addr): Ipv6Addr {
        return Ipv6Addr{ bits: _.bits & rhs.bits };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv6Addr, Ipv6Addr, u128))`.
impl IpBitOr<Ipv6Addr> for Ipv6Addr {
    pub fn bitor(rhs: Ipv6Addr): Ipv6Addr {
        return Ipv6Addr{ bits: _.bits | rhs.bits };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv6Addr, u128, u128))`.
impl IpBitAnd<u128> for Ipv6Addr {
    pub fn bitand(rhs: u128): Ipv6Addr {
        return Ipv6Addr{ bits: _.bits & rhs };
    }
}

/// Migrated from `ip_bitops_impl!((Ipv6Addr, u128, u128))`.
impl IpBitOr<u128> for Ipv6Addr {
    pub fn bitor(rhs: u128): Ipv6Addr {
        return Ipv6Addr{ bits: _.bits | rhs };
    }
}

impl IpStep for Ipv4Addr {
    pub fn replaceOne(*_): Ipv4Addr {
        const prev = Ipv4Addr{ bits: _.bits };
        _.bits = 1;
        return prev;
    }

    pub fn replaceZero(*_): Ipv4Addr {
        const prev = Ipv4Addr{ bits: _.bits };
        _.bits = 0;
        return prev;
    }

    pub fn addOne(): Ipv4Addr {
        return Ipv4Addr{ bits: saturatingAddU32(_.bits, 1) };
    }

    pub fn subOne(): Ipv4Addr {
        return Ipv4Addr{ bits: saturatingSubU32(_.bits, 1) };
    }
}

impl IpStep for Ipv6Addr {
    pub fn replaceOne(*_): Ipv6Addr {
        const prev = Ipv6Addr{ bits: _.bits };
        _.bits = 1;
        return prev;
    }

    pub fn replaceZero(*_): Ipv6Addr {
        const prev = Ipv6Addr{ bits: _.bits };
        _.bits = 0;
        return prev;
    }

    pub fn addOne(): Ipv6Addr {
        return Ipv6Addr{ bits: saturatingAddU128(_.bits, 1) };
    }

    pub fn subOne(): Ipv6Addr {
        return Ipv6Addr{ bits: saturatingSubU128(_.bits, 1) };
    }
}

// ============================================================================
// 6. Double-Ended Range Iterators (`Ipv4AddrRange`, `Ipv6AddrRange`, `IpAddrRange`)
// ============================================================================

/// Size hint returned by IP address range iterators (`lower`, optional `upper`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeSizeHint {
    /// Guaranteed lower bound on remaining elements.
    pub lower: usize,
    /// Optional exact upper bound on remaining elements.
    pub upper: usize?,
}

/// An `Iterator` and `DoubleEndedIterator` over an inclusive range of IPv4 addresses.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv4AddrRange {
    /// Inclusive lower bound of the remaining range.
    pub start: Ipv4Addr,
    /// Inclusive upper bound of the remaining range.
    pub end: Ipv4Addr,

    /// Creates a new inclusive IPv4 address range `[start, end]`.
    pub static fn new(start: Ipv4Addr, end: Ipv4Addr): Ipv4AddrRange {
        return Ipv4AddrRange{ start: start, end: end };
    }

    /// Creates a new inclusive IPv4 address range from raw `u32` addresses.
    pub static fn fromBits(start: u32, end: u32): Ipv4AddrRange {
        return Ipv4AddrRange{
            start: Ipv4Addr{ bits: start },
            end: Ipv4Addr{ bits: end },
        };
    }

    /// Counts the number of IPv4 addresses in this range without overflowing.
    pub fn countU64(): u64 {
        if (_.start.bits < _.end.bits) {
            const diff: u32 = saturatingSubU32(_.end.bits, _.start.bits);
            return (diff as u64) + 1;
        }
        if (_.start.bits == _.end.bits) {
            return 1;
        }
        return 0;
    }

    /// Returns the next IPv4 address from the front, or `null` when exhausted.
    pub fn next(*_): Ipv4Addr? {
        if (_.start.bits < _.end.bits) {
            const cur = _.start;
            _.start = Ipv4Addr{ bits: saturatingAddU32(_.start.bits, 1) };
            return cur;
        }
        if (_.start.bits == _.end.bits) {
            const cur = _.start;
            _.start = Ipv4Addr{ bits: 1 };
            _.end = Ipv4Addr{ bits: 0 };
            return cur;
        }
        return null;
    }

    /// Returns the next IPv4 address from the back, or `null` when exhausted.
    pub fn nextBack(*_): Ipv4Addr? {
        if (_.start.bits < _.end.bits) {
            const cur = _.end;
            _.end = Ipv4Addr{ bits: saturatingSubU32(_.end.bits, 1) };
            return cur;
        }
        if (_.start.bits == _.end.bits) {
            const cur = _.end;
            _.start = Ipv4Addr{ bits: 1 };
            _.end = Ipv4Addr{ bits: 0 };
            return cur;
        }
        return null;
    }

    /// Returns the `n`-th element from the front, advancing the iterator past it.
    pub fn nth(*_, n: usize): Ipv4Addr? {
        const n64: u64 = n as u64;
        if (n64 >= _.countU64()) {
            _.start = Ipv4Addr{ bits: 1 };
            _.end = Ipv4Addr{ bits: 0 };
            return null;
        }
        const target = saturatingAddU32(_.start.bits, n as u32);
        if (target == _.end.bits) {
            _.start = Ipv4Addr{ bits: 1 };
            _.end = Ipv4Addr{ bits: 0 };
        } else {
            _.start = Ipv4Addr{ bits: saturatingAddU32(target, 1) };
        }
        return Ipv4Addr{ bits: target };
    }

    /// Returns the `n`-th element from the back, shrinking the iterator past it.
    pub fn nthBack(*_, n: usize): Ipv4Addr? {
        const n64: u64 = n as u64;
        if (n64 >= _.countU64()) {
            _.start = Ipv4Addr{ bits: 1 };
            _.end = Ipv4Addr{ bits: 0 };
            return null;
        }
        const target = saturatingSubU32(_.end.bits, n as u32);
        if (target == _.start.bits) {
            _.start = Ipv4Addr{ bits: 1 };
            _.end = Ipv4Addr{ bits: 0 };
        } else {
            _.end = Ipv4Addr{ bits: saturatingSubU32(target, 1) };
        }
        return Ipv4Addr{ bits: target };
    }

    /// Returns the last element in the range without iterating, or `null` if empty.
    pub fn last(): Ipv4Addr? {
        if (_.start.bits <= _.end.bits) {
            return _.end;
        }
        return null;
    }

    /// Returns the minimum element in the range, or `null` if empty.
    pub fn minAddr(): Ipv4Addr? {
        if (_.start.bits <= _.end.bits) {
            return _.start;
        }
        return null;
    }

    /// Returns the maximum element in the range, or `null` if empty.
    pub fn maxAddr(): Ipv4Addr? {
        return _.last();
    }

    /// Returns the size hint for the remaining elements in the range.
    pub fn sizeHint(): RangeSizeHint {
        const c = _.countU64();
        return RangeSizeHint{ lower: c as usize, upper: c as usize };
    }
}

/// An `Iterator` and `DoubleEndedIterator` over an inclusive range of IPv6 addresses.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ipv6AddrRange {
    /// Inclusive lower bound of the remaining range.
    pub start: Ipv6Addr,
    /// Inclusive upper bound of the remaining range.
    pub end: Ipv6Addr,

    /// Creates a new inclusive IPv6 address range `[start, end]`.
    pub static fn new(start: Ipv6Addr, end: Ipv6Addr): Ipv6AddrRange {
        return Ipv6AddrRange{ start: start, end: end };
    }

    /// Creates a new inclusive IPv6 address range from raw `u128` addresses.
    pub static fn fromBits(start: u128, end: u128): Ipv6AddrRange {
        return Ipv6AddrRange{
            start: Ipv6Addr{ bits: start },
            end: Ipv6Addr{ bits: end },
        };
    }

    /// Returns `true` if `countU128()` will not overflow `u128`.
    pub fn canCountU128(): bool {
        return _.start.bits != 0 || _.end.bits != U128_MAX;
    }

    /// Counts the number of IPv6 addresses in this range (saturates at `U128_MAX` if full `::..=ffff:...`).
    pub fn countU128(): u128 {
        if (_.start.bits < _.end.bits) {
            if (!_.canCountU128()) {
                return U128_MAX;
            }
            return saturatingSubU128(_.end.bits, _.start.bits) + 1;
        }
        if (_.start.bits == _.end.bits) {
            return 1;
        }
        return 0;
    }

    /// Returns the next IPv6 address from the front, or `null` when exhausted.
    pub fn next(*_): Ipv6Addr? {
        if (_.start.bits < _.end.bits) {
            const cur = _.start;
            _.start = Ipv6Addr{ bits: saturatingAddU128(_.start.bits, 1) };
            return cur;
        }
        if (_.start.bits == _.end.bits) {
            const cur = _.start;
            _.start = Ipv6Addr{ bits: 1 };
            _.end = Ipv6Addr{ bits: 0 };
            return cur;
        }
        return null;
    }

    /// Returns the next IPv6 address from the back, or `null` when exhausted.
    pub fn nextBack(*_): Ipv6Addr? {
        if (_.start.bits < _.end.bits) {
            const cur = _.end;
            _.end = Ipv6Addr{ bits: saturatingSubU128(_.end.bits, 1) };
            return cur;
        }
        if (_.start.bits == _.end.bits) {
            const cur = _.end;
            _.start = Ipv6Addr{ bits: 1 };
            _.end = Ipv6Addr{ bits: 0 };
            return cur;
        }
        return null;
    }

    /// Returns the `n`-th element from the front, advancing the iterator past it.
    pub fn nth(*_, n: usize): Ipv6Addr? {
        const n128: u128 = n as u128;
        if (_.canCountU128() && n128 >= _.countU128()) {
            _.start = Ipv6Addr{ bits: 1 };
            _.end = Ipv6Addr{ bits: 0 };
            return null;
        }
        const target = saturatingAddU128(_.start.bits, n128);
        if (target == _.end.bits) {
            _.start = Ipv6Addr{ bits: 1 };
            _.end = Ipv6Addr{ bits: 0 };
        } else {
            _.start = Ipv6Addr{ bits: saturatingAddU128(target, 1) };
        }
        return Ipv6Addr{ bits: target };
    }

    /// Returns the `n`-th element from the back, shrinking the iterator past it.
    pub fn nthBack(*_, n: usize): Ipv6Addr? {
        const n128: u128 = n as u128;
        if (_.canCountU128() && n128 >= _.countU128()) {
            _.start = Ipv6Addr{ bits: 1 };
            _.end = Ipv6Addr{ bits: 0 };
            return null;
        }
        const target = saturatingSubU128(_.end.bits, n128);
        if (target == _.start.bits) {
            _.start = Ipv6Addr{ bits: 1 };
            _.end = Ipv6Addr{ bits: 0 };
        } else {
            _.end = Ipv6Addr{ bits: saturatingSubU128(target, 1) };
        }
        return Ipv6Addr{ bits: target };
    }

    /// Returns the last element in the range, or `null` if empty.
    pub fn last(): Ipv6Addr? {
        if (_.start.bits <= _.end.bits) {
            return _.end;
        }
        return null;
    }

    /// Returns the minimum element in the range, or `null` if empty.
    pub fn minAddr(): Ipv6Addr? {
        if (_.start.bits <= _.end.bits) {
            return _.start;
        }
        return null;
    }

    /// Returns the maximum element in the range, or `null` if empty.
    pub fn maxAddr(): Ipv6Addr? {
        return _.last();
    }

    /// Returns the size hint for the remaining elements in the range.
    pub fn sizeHint(): RangeSizeHint {
        if (!_.canCountU128()) {
            return RangeSizeHint{ lower: USIZE_MAX_VAL, upper: null };
        }
        const c = _.countU128();
        const max_u: u128 = USIZE_MAX_VAL as u128;
        if (c > max_u) {
            return RangeSizeHint{ lower: USIZE_MAX_VAL, upper: null };
        }
        return RangeSizeHint{ lower: c as usize, upper: c as usize };
    }
}

/// An `Iterator` and `DoubleEndedIterator` over a range of IP addresses, either IPv4 or IPv6.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IpAddrRange {
    /// Address family tag.
    pub kind: IpAddrKind,
    /// IPv4 range when `kind == IpAddrKind.V4`.
    pub v4: Ipv4AddrRange,
    /// IPv6 range when `kind == IpAddrKind.V6`.
    pub v6: Ipv6AddrRange,

    /// Constructs an `IpAddrRange` from an `Ipv4AddrRange`.
    pub static fn fromV4(range: Ipv4AddrRange): IpAddrRange {
        return IpAddrRange{
            kind: IpAddrKind.V4,
            v4: range,
            v6: Ipv6AddrRange.fromBits(1, 0),
        };
    }

    /// Constructs an `IpAddrRange` from an `Ipv6AddrRange`.
    pub static fn fromV6(range: Ipv6AddrRange): IpAddrRange {
        return IpAddrRange{
            kind: IpAddrKind.V6,
            v4: Ipv4AddrRange.fromBits(1, 0),
            v6: range,
        };
    }

    /// Returns the next IP address from the front, or `null` when exhausted.
    pub fn next(*_): IpAddr? {
        if (_.kind == IpAddrKind.V4) {
            const nxt = _.v4.next();
            if (nxt == null) { return null; }
            return IpAddr.fromV4(nxt ?? unreachable);
        }
        const nxt = _.v6.next();
        if (nxt == null) { return null; }
        return IpAddr.fromV6(nxt ?? unreachable);
    }

    /// Returns the next IP address from the back, or `null` when exhausted.
    pub fn nextBack(*_): IpAddr? {
        if (_.kind == IpAddrKind.V4) {
            const nxt = _.v4.nextBack();
            if (nxt == null) { return null; }
            return IpAddr.fromV4(nxt ?? unreachable);
        }
        const nxt = _.v6.nextBack();
        if (nxt == null) { return null; }
        return IpAddr.fromV6(nxt ?? unreachable);
    }

    /// Returns the last IP address in the range, or `null` if empty.
    pub fn last(): IpAddr? {
        if (_.kind == IpAddrKind.V4) {
            const v = _.v4.last();
            if (v == null) { return null; }
            return IpAddr.fromV4(v ?? unreachable);
        }
        const v = _.v6.last();
        if (v == null) { return null; }
        return IpAddr.fromV6(v ?? unreachable);
    }

    /// Returns the `n`-th IP address from the front.
    pub fn nth(*_, n: usize): IpAddr? {
        if (_.kind == IpAddrKind.V4) {
            const v = _.v4.nth(n);
            if (v == null) { return null; }
            return IpAddr.fromV4(v ?? unreachable);
        }
        const v = _.v6.nth(n);
        if (v == null) { return null; }
        return IpAddr.fromV6(v ?? unreachable);
    }

    /// Returns the size hint for the remaining elements.
    pub fn sizeHint(): RangeSizeHint {
        if (_.kind == IpAddrKind.V4) {
            return _.v4.sizeHint();
        }
        return _.v6.sizeHint();
    }
}
