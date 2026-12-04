// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Core low-level alignment, padding, NonZero, PhantomData, and address utilities.
// Mirrors `zerocopy/src/util/mod.rs`.

import { AlignmentError } from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Maximum unsigned value representable in `usize` on 64-bit targets.
pub const USIZE_MAX: usize = 0xFFFFFFFFFFFFFFFF;

/// Maximum signed value representable in `isize` on 64-bit targets (`isize::MAX`).
pub const ISIZE_MAX: usize = 0x7FFFFFFFFFFFFFFF;

/// Pointer width in bits on the current target.
pub const POINTER_WIDTH_BITS: usize = @sizeOf(usize) * 8;

/// A `PhantomData`-like zero-sized marker that is always `Send + Sync`.
///
/// Mirrors `zerocopy::util::SendSyncPhantomData<T>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SendSyncPhantomData {
    pub _phantom: u8,

    /// Constructs a new `SendSyncPhantomData` marker.
    pub static fn new(): SendSyncPhantomData {
        return SendSyncPhantomData { _phantom: 0 };
    }
}

/// Zero-sized marker carrying a type-level phantom tag without storing a value.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PhantomData {
    pub _marker: u8,

    /// Constructs a new `PhantomData` marker.
    pub static fn new(): PhantomData {
        return PhantomData { _marker: 0 };
    }
}

/// Wrapper inhibiting automatic drop semantics (mirrors `core::mem::ManuallyDrop<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ManuallyDrop<T> {
    pub value: T,

    /// Wraps `value` in `ManuallyDrop`.
    pub static fn new(value: T): ManuallyDrop<T> {
        return ManuallyDrop<T> { value: value };
    }

    /// Consumes the wrapper and returns the inner value.
    pub fn intoInner(): T {
        return _.value;
    }

    /// Returns a copy of the inner value.
    pub fn get(): T {
        return _.value;
    }

    /// Replaces the inner value in place.
    pub fn set(*_, value: T) {
        _.value = value;
    }
}

/// Non-zero `usize` wrapper (mirrors `core::num::NonZeroUsize`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroUsize {
    pub value: usize,

    /// Minimum representable non-zero value (`1`).
    pub static fn min(): NonZeroUsize {
        return NonZeroUsize { value: 1 };
    }

    /// Maximum representable non-zero value (`USIZE_MAX`).
    pub static fn max(): NonZeroUsize {
        return NonZeroUsize { value: USIZE_MAX };
    }

    /// Constructs a `NonZeroUsize` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: usize): NonZeroUsize? {
        if (n == 0) { return null; }
        return NonZeroUsize { value: n };
    }

    /// Constructs a `NonZeroUsize` assuming `n != 0` (clamps `0` to `1` defensively).
    pub static fn newUnchecked(n: usize): NonZeroUsize {
        if (n == 0) { return NonZeroUsize { value: 1 }; }
        return NonZeroUsize { value: n };
    }

    /// Returns the underlying non-zero `usize`.
    pub fn get(): usize {
        return _.value;
    }

    /// Returns `true` if `value` is a power of two.
    pub fn isPowerOfTwo(): bool {
        return _.value != 0 && (_.value & (_.value - 1)) == 0;
    }

    /// Returns the maximum of two `NonZeroUsize` values.
    pub fn maxWith(other: NonZeroUsize): NonZeroUsize {
        if (_.value >= other.value) { return _; }
        return other;
    }

    /// Returns the minimum of two `NonZeroUsize` values.
    pub fn minWith(other: NonZeroUsize): NonZeroUsize {
        if (_.value <= other.value) { return _; }
        return other;
    }

    /// Checked multiplication returning `null` on overflow.
    pub fn checkedMul(other: NonZeroUsize): NonZeroUsize? {
        if (_.value > USIZE_MAX / other.value) { return null; }
        return NonZeroUsize { value: _.value * other.value };
    }

    /// Checked addition with an unsigned integer returning `null` on overflow.
    pub fn checkedAdd(rhs: usize): NonZeroUsize? {
        if (rhs > USIZE_MAX - _.value) { return null; }
        return NonZeroUsize { value: _.value + rhs };
    }
}

/// Non-zero `u8` wrapper (mirrors `core::num::NonZeroU8`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroU8 {
    pub value: u8,

    /// Constructs a `NonZeroU8` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: u8): NonZeroU8? {
        if (n == 0) { return null; }
        return NonZeroU8 { value: n };
    }

    /// Returns the underlying `u8`.
    pub fn get(): u8 { return _.value; }
}

/// Non-zero `u16` wrapper (mirrors `core::num::NonZeroU16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroU16 {
    pub value: u16,

    /// Constructs a `NonZeroU16` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: u16): NonZeroU16? {
        if (n == 0) { return null; }
        return NonZeroU16 { value: n };
    }

    /// Returns the underlying `u16`.
    pub fn get(): u16 { return _.value; }
}

/// Non-zero `u32` wrapper (mirrors `core::num::NonZeroU32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroU32 {
    pub value: u32,

    /// Constructs a `NonZeroU32` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: u32): NonZeroU32? {
        if (n == 0) { return null; }
        return NonZeroU32 { value: n };
    }

    /// Returns the underlying `u32`.
    pub fn get(): u32 { return _.value; }
}

/// Non-zero `u64` wrapper (mirrors `core::num::NonZeroU64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroU64 {
    pub value: u64,

    /// Constructs a `NonZeroU64` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: u64): NonZeroU64? {
        if (n == 0) { return null; }
        return NonZeroU64 { value: n };
    }

    /// Returns the underlying `u64`.
    pub fn get(): u64 { return _.value; }
}

/// Non-zero `u128` wrapper (mirrors `core::num::NonZeroU128`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroU128 {
    pub value: u128,

    /// Constructs a `NonZeroU128` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: u128): NonZeroU128? {
        if (n == 0) { return null; }
        return NonZeroU128 { value: n };
    }

    /// Returns the underlying `u128`.
    pub fn get(): u128 { return _.value; }
}

/// Non-zero `i8` wrapper (mirrors `core::num::NonZeroI8`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroI8 {
    pub value: i8,

    /// Constructs a `NonZeroI8` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: i8): NonZeroI8? {
        if (n == 0) { return null; }
        return NonZeroI8 { value: n };
    }

    /// Returns the underlying `i8`.
    pub fn get(): i8 { return _.value; }
}

/// Non-zero `i16` wrapper (mirrors `core::num::NonZeroI16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroI16 {
    pub value: i16,

    /// Constructs a `NonZeroI16` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: i16): NonZeroI16? {
        if (n == 0) { return null; }
        return NonZeroI16 { value: n };
    }

    /// Returns the underlying `i16`.
    pub fn get(): i16 { return _.value; }
}

/// Non-zero `i32` wrapper (mirrors `core::num::NonZeroI32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroI32 {
    pub value: i32,

    /// Constructs a `NonZeroI32` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: i32): NonZeroI32? {
        if (n == 0) { return null; }
        return NonZeroI32 { value: n };
    }

    /// Returns the underlying `i32`.
    pub fn get(): i32 { return _.value; }
}

/// Non-zero `i64` wrapper (mirrors `core::num::NonZeroI64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroI64 {
    pub value: i64,

    /// Constructs a `NonZeroI64` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: i64): NonZeroI64? {
        if (n == 0) { return null; }
        return NonZeroI64 { value: n };
    }

    /// Returns the underlying `i64`.
    pub fn get(): i64 { return _.value; }
}

/// Non-zero `i128` wrapper (mirrors `core::num::NonZeroI128`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroI128 {
    pub value: i128,

    /// Constructs a `NonZeroI128` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: i128): NonZeroI128? {
        if (n == 0) { return null; }
        return NonZeroI128 { value: n };
    }

    /// Returns the underlying `i128`.
    pub fn get(): i128 { return _.value; }
}

/// Non-zero `isize` wrapper (mirrors `core::num::NonZeroIsize`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonZeroIsize {
    pub value: isize,

    /// Constructs a `NonZeroIsize` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: isize): NonZeroIsize? {
        if (n == 0) { return null; }
        return NonZeroIsize { value: n };
    }

    /// Returns the underlying `isize`.
    pub fn get(): isize { return _.value; }
}

/// Trait for pointer-like values whose memory address can be inspected as a `usize`.
///
/// Mirrors `zerocopy::util::AsAddress`.
pub trait AsAddress {
    /// Returns the memory address as a `usize`.
    fn addr(): usize;
}

/// Concrete address wrapper implementing `AsAddress`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Address {
    pub raw: usize,

    /// Constructs an `Address` from a raw integer address.
    pub static fn fromUsize(raw_addr: usize): Address {
        return Address { raw: raw_addr };
    }

    /// Extracts the address of a const byte slice's data pointer.
    pub static fn fromByteSlice(buf: []const u8): Address {
        unsafe {
            return Address { raw: @intFromPtr(buf.ptr) };
        }
    }

    /// Extracts the address of a mutable byte slice's data pointer.
    pub static fn fromMutByteSlice(buf: []u8): Address {
        unsafe {
            return Address { raw: @intFromPtr(buf.ptr) };
        }
    }

    /// Returns `true` if the address is aligned to `align_val` (power of two).
    pub fn isAlignedTo(align_val: usize): bool {
        if (align_val <= 1) { return true; }
        if ((align_val & (align_val - 1)) == 0) {
            return (_.raw & (align_val - 1)) == 0;
        }
        return (_.raw % align_val) == 0;
    }

    /// Returns the address offset by `delta` bytes (wrapping).
    pub fn offset(delta: usize): Address {
        return Address { raw: _.raw +% delta };
    }
}

impl AsAddress for Address {
    fn addr(): usize {
        return _.raw;
    }
}

impl AsAddress for usize {
    fn addr(): usize {
        return _;
    }
}

/// Returns `true` if `n` is a non-zero power of two.
pub fn isPowerOfTwo(n: usize): bool {
    return n != 0 && (n & (n - 1)) == 0;
}

/// Returns `true` if `addr` is aligned to `align_val`.
///
/// If `align_val <= 1`, always returns `true`.
pub fn isAlignedTo(addr: usize, align_val: usize): bool {
    if (align_val <= 1) { return true; }
    if (isPowerOfTwo(align_val)) {
        return (addr & (align_val - 1)) == 0;
    }
    return (addr % align_val) == 0;
}

/// Validates that `addr` is aligned to `required_align`, returning `null` on
/// success or `AlignmentError` on failure.
///
/// Mirrors `zerocopy::util::validate_aligned_to`.
pub fn validateAlignedTo(addr: usize, src_len: usize, required_align: usize): AlignmentError? {
    if (isAlignedTo(addr, required_align)) {
        return null;
    }
    return AlignmentError.new(addr, src_len, required_align);
}

/// Validates that a byte slice's data pointer is aligned to `required_align`.
pub fn validateSliceAlignedTo(buf: []const u8, required_align: usize): AlignmentError? {
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        return validateAlignedTo(addr, buf.len, required_align);
    }
}

/// Returns the number of padding bytes needed after `len` bytes to reach a
/// multiple of `align_val` (which must be a power of two).
///
/// Mirrors `zerocopy::util::padding_needed_for`.
pub fn paddingNeededFor(len: usize, align_val: NonZeroUsize): usize {
    const a = align_val.get();
    if (a <= 1) { return 0; }
    if (isPowerOfTwo(a)) {
        const mask = a - 1;
        const rem = len & mask;
        if (rem == 0) { return 0; }
        return a - rem;
    }
    const rem = len % a;
    if (rem == 0) { return 0; }
    return a - rem;
}

/// Rounds `len` down to the greatest multiple of `align_val` that is `<= len`.
///
/// Mirrors `zerocopy::util::round_down_to_next_multiple_of_alignment`.
pub fn roundDownToNextMultipleOfAlignment(len: usize, align_val: NonZeroUsize): usize {
    const a = align_val.get();
    if (a <= 1) { return len; }
    if (isPowerOfTwo(a)) {
        return len & (USIZE_MAX - (a - 1));
    }
    return len - (len % a);
}

/// Rounds `len` up to the smallest multiple of `align_val` that is `>= len`.
/// Returns `null` if rounding up would overflow `usize`.
pub fn roundUpToNextMultipleOfAlignment(len: usize, align_val: NonZeroUsize): usize? {
    const pad = paddingNeededFor(len, align_val);
    if (pad > USIZE_MAX - len) { return null; }
    return len + pad;
}

/// Returns the maximum of two `NonZeroUsize` values.
///
/// Mirrors `zerocopy::util::max`.
pub fn maxNonZero(a: NonZeroUsize, b: NonZeroUsize): NonZeroUsize {
    if (a.get() >= b.get()) { return a; }
    return b;
}

/// Returns the minimum of two `NonZeroUsize` values.
///
/// Mirrors `zerocopy::util::min`.
pub fn minNonZero(a: NonZeroUsize, b: NonZeroUsize): NonZeroUsize {
    if (a.get() <= b.get()) { return a; }
    return b;
}

/// Returns the greatest common divisor of two positive integers.
pub fn gcdUsize(a_in: usize, b_in: usize): usize {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        const t = a % b;
        a = b;
        b = t;
    }
    return a;
}

/// Returns the least common multiple of two positive integers, or `null` on overflow.
pub fn lcmUsize(a: usize, b: usize): usize? {
    if (a == 0 || b == 0) { return 0; }
    const g = gcdUsize(a, b);
    const q = a / g;
    if (q > USIZE_MAX / b) { return null; }
    return q * b;
}

/// Returns a well-aligned dangling address for an alignment requirement `align_val`.
pub fn danglingAlignedAddr(align_val: usize): usize {
    if (align_val <= 1) { return 1; }
    return align_val;
}

/// Returns the number of trailing zero bits in `n` (64 if `n == 0`).
pub fn trailingZerosUsize(n: usize): u32 {
    if (n == 0) { return 64; }
    let x = n;
    let count: u32 = 0;
    while ((x & 1) == 0) {
        x = x >> 1;
        count = count + 1;
    }
    return count;
}

/// Returns the base-2 logarithm of a power-of-two alignment `align_val`.
pub fn alignLog2(align_val: NonZeroUsize): u32 {
    return trailingZerosUsize(align_val.get());
}

/// Returns the next power of two `>= n`, or `null` on overflow.
pub fn checkedNextPowerOfTwo(n: usize): usize? {
    if (n <= 1) { return 1; }
    if (n > (1 as usize << 63)) { return null; }
    let v = n - 1;
    v = v | (v >> 1);
    v = v | (v >> 2);
    v = v | (v >> 4);
    v = v | (v >> 8);
    v = v | (v >> 16);
    v = v | (v >> 32);
    return v + 1;
}

/// Checked addition of two `usize` values returning `null` on overflow.
pub fn checkedAddUsize(a: usize, b: usize): usize? {
    if (b > USIZE_MAX - a) { return null; }
    return a + b;
}

/// Checked subtraction of two `usize` values returning `null` on underflow.
pub fn checkedSubUsize(a: usize, b: usize): usize? {
    if (b > a) { return null; }
    return a - b;
}

/// Checked multiplication of two `usize` values returning `null` on overflow.
pub fn checkedMulUsize(a: usize, b: usize): usize? {
    if (a == 0 || b == 0) { return 0; }
    if (a > USIZE_MAX / b) { return null; }
    return a * b;
}

/// Copies `src.len` bytes from `src` into `dst[0..src.len]`.
/// Returns `false` if `dst.len < src.len`.
pub fn copyBytes(dst: []u8, src: []const u8): bool {
    if (dst.len < src.len) { return false; }
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        dst[i] = src[i];
    }
    return true;
}

/// Zero-fills every byte of `dst`.
pub fn zeroBytes(dst: []u8) {
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = 0;
    }
}

/// Compares two byte slices for exact byte-for-byte equality.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) { return false; }
    }
    return true;
}

/// Returns `true` if every byte in `buf` is zero.
pub fn isAllZeros(buf: []const u8): bool {
    let i: usize = 0;
    while (i < buf.len) : (i += 1) {
        if (buf[i] != 0) { return false; }
    }
    return true;
}

/// Feature-gated helper verifying standard library alignment utilities are available.
@cfg(FEATURE_STD)
pub fn stdUtilAvailable(): bool {
    return true;
}

/// Feature-gated helper verifying allocator utilities are available.
@cfg(FEATURE_ALLOC)
pub fn allocUtilAvailable(): bool {
    return true;
}

// ============================================================================
// Extended Alignment, Memory Comparison, and Arithmetic Utilities
// ============================================================================

/// Returns `true` if `n` is a multiple of `factor` (returns `n == 0` when `factor == 0`).
pub fn isMultipleOf(n: usize, factor: usize): bool {
    if (factor == 0) { return n == 0; }
    return (n % factor) == 0;
}

/// Computes `ceil(n / d)`, returning `null` if `d == 0`.
pub fn checkedDivCeil(n: usize, d: usize): usize? {
    if (d == 0) { return null; }
    const q = n / d;
    const r = n % d;
    if (r == 0) { return q; }
    return checkedAddUsize(q, 1);
}

/// Computes the byte offset from `addr` to the next address aligned to `align_bytes`.
pub fn alignOffsetBytes(addr: usize, align_bytes: usize): usize {
    if (align_bytes <= 1) { return 0; }
    const rem = addr % align_bytes;
    if (rem == 0) { return 0; }
    return align_bytes - rem;
}

/// Lexicographically compares two byte slices (`-1` if `a < b`, `0` if equal, `1` if `a > b`).
pub fn compareBytes(a: []const u8, b: []const u8): i8 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) { return -1; }
        if (a[i] > b[i]) { return 1; }
    }
    if (a.len < b.len) { return -1; }
    if (a.len > b.len) { return 1; }
    return 0;
}

/// Fills every byte in `dst` with `value`.
pub fn fillBytes(dst: []u8, value: u8) {
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = value;
    }
}

/// Reverses the bytes in `buf` in place.
pub fn reverseBytesInPlace(buf: []u8) {
    if (buf.len <= 1) { return; }
    let lo: usize = 0;
    let hi: usize = buf.len - 1;
    while (lo < hi) {
        const tmp = buf[lo];
        buf[lo] = buf[hi];
        buf[hi] = tmp;
        lo = lo + 1;
        hi = hi - 1;
    }
}

/// Counts occurrences of byte `target` in `buf`.
pub fn countByteOccurrences(buf: []const u8, target: u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < buf.len) : (i += 1) {
        if (buf[i] == target) { count = count + 1; }
    }
    return count;
}

/// Finds the first occurrence of sub-slice `pattern` in `haystack`, or returns `null`.
pub fn findBytePattern(haystack: []const u8, pattern: []const u8): usize? {
    if (pattern.len == 0) { return 0; }
    if (pattern.len > haystack.len) { return null; }
    const limit = haystack.len - pattern.len + 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (bytesEqual(haystack[i..(i + pattern.len)], pattern)) {
            return i;
        }
    }
    return null;
}

/// Returns `true` if `a` and `b` represent non-overlapping memory address ranges.
pub fn rangesDisjoint(a_addr: usize, a_len: usize, b_addr: usize, b_len: usize): bool {
    if (a_len == 0 || b_len == 0) { return true; }
    const a_end = a_addr +% a_len;
    const b_end = b_addr +% b_len;
    return a_end <= b_addr || b_end <= a_addr;
}

/// Returns `true` if the byte slice `inner` is completely contained within `outer`'s address range.
pub fn sliceWithinRange(outer: []const u8, inner: []const u8): bool {
    unsafe {
        const o_start = @intFromPtr(outer.ptr);
        const o_end = o_start +% outer.len;
        const i_start = @intFromPtr(inner.ptr);
        const i_end = i_start +% inner.len;
        return i_start >= o_start && i_end <= o_end;
    }
}

/// Saturating addition for `usize`.
pub fn saturatingAddUsize(a: usize, b: usize): usize {
    if (b > USIZE_MAX - a) { return USIZE_MAX; }
    return a + b;
}

/// Saturating subtraction for `usize`.
pub fn saturatingSubUsize(a: usize, b: usize): usize {
    if (b > a) { return 0; }
    return a - b;
}

/// Saturating multiplication for `usize`.
pub fn saturatingMulUsize(a: usize, b: usize): usize {
    if (a == 0 || b == 0) { return 0; }
    if (a > USIZE_MAX / b) { return USIZE_MAX; }
    return a * b;
}
