// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Additive and multiplicative identity traits (`Zero`, `ConstZero`, `One`, `ConstOne`),
/// compile-time feature gates, and the `Wrapping<T>` arithmetic wrapper.
///
/// Mirrors `num-traits/src/identities.rs` (v0.2.19).

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag mirroring Cargo's `libm` feature (`#[cfg(feature = "libm")]`).
pub const FEATURE_LIBM: bool = false;

/// Compile-time feature flag mirroring Cargo's `i128` feature (`#[cfg(feature = "i128")]`).
pub const FEATURE_I128: bool = true;

/// Compile-time target pointer width gate mirroring `#[cfg(target_pointer_width = "64")]`.
pub const TARGET_POINTER_WIDTH_64: bool = true;

/// Compile-time endianness gate mirroring `#[cfg(target_endian = "big")]`.
pub const TARGET_ENDIAN_BIG: bool = false;

// ============================================================================
// Wrapping<T> Wrapper (mirrors `core::num::Wrapping<T>`)
// ============================================================================

/// Provides intentionally-wrapped arithmetic on `T` (mirrors `core::num::Wrapping<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Wrapping<T> {
    /// The wrapped inner value.
    pub value: T,

    /// Constructs a new `Wrapping<T>` containing `v`.
    pub static fn new(v: T): Wrapping<T> {
        return Wrapping<T>{ value: v };
    }

    /// Extracts the inner value.
    pub fn intoInner(): T {
        return _.value;
    }

    /// Returns `true` if the inner value equals zero.
    pub fn isZero(): bool {
        return _.value == (0 as T);
    }

    /// Sets the inner value to zero.
    pub fn setZero(*_) {
        _.value = 0 as T;
    }

    /// Returns `true` if the inner value equals one.
    pub fn isOne(): bool {
        return _.value == (1 as T);
    }

    /// Sets the inner value to one.
    pub fn setOne(*_) {
        _.value = 1 as T;
    }
}

// ============================================================================
// Zero & ConstZero Traits
// ============================================================================

/// Defines an additive identity element for `Self`.
///
/// # Laws
///
/// ```text
/// a + 0 = a       for all a in Self
/// 0 + a = a       for all a in Self
/// ```
pub trait Zero {
    /// Returns the additive identity element of `Self`, `0`.
    ///
    /// # Purity
    ///
    /// This function returns the same result at all times regardless of
    /// external mutable state.
    static fn zero(): Self;

    /// Returns `true` if `self` is equal to the additive identity.
    fn is_zero(): bool;
}

/// Defines an associated constant representing the additive identity element
/// for `Self`.
pub trait ConstZero {
    /// Returns the compile-time additive identity element of `Self`, `0`.
    static fn const_zero(): Self;
}

/// Ported from Rust `macro_rules! zero_impl!` (`num-traits/src/identities.rs`).
/// Generic comptime helper returning the additive identity for any numeric type `T`.
pub fn zeroImpl(comptime T: type): T {
    return 0 as T;
}

/// Ported from Rust `macro_rules! zero_impl!` (`num-traits/src/identities.rs`).
/// Generic comptime predicate checking whether `val` equals the additive identity of `T`.
pub fn isZeroImpl(comptime T: type, val: T): bool {
    return val == (0 as T);
}

impl Zero for usize {
    pub static fn zero(): usize { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for usize {
    pub static fn const_zero(): usize { return 0; }
}

impl Zero for u8 {
    pub static fn zero(): u8 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for u8 {
    pub static fn const_zero(): u8 { return 0; }
}

impl Zero for u16 {
    pub static fn zero(): u16 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for u16 {
    pub static fn const_zero(): u16 { return 0; }
}

impl Zero for u32 {
    pub static fn zero(): u32 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for u32 {
    pub static fn const_zero(): u32 { return 0; }
}

impl Zero for u64 {
    pub static fn zero(): u64 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for u64 {
    pub static fn const_zero(): u64 { return 0; }
}

@cfg(FEATURE_I128)
impl Zero for u128 {
    pub static fn zero(): u128 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
@cfg(FEATURE_I128)
impl ConstZero for u128 {
    pub static fn const_zero(): u128 { return 0; }
}

impl Zero for isize {
    pub static fn zero(): isize { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for isize {
    pub static fn const_zero(): isize { return 0; }
}

impl Zero for i8 {
    pub static fn zero(): i8 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for i8 {
    pub static fn const_zero(): i8 { return 0; }
}

impl Zero for i16 {
    pub static fn zero(): i16 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for i16 {
    pub static fn const_zero(): i16 { return 0; }
}

impl Zero for i32 {
    pub static fn zero(): i32 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for i32 {
    pub static fn const_zero(): i32 { return 0; }
}

impl Zero for i64 {
    pub static fn zero(): i64 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
impl ConstZero for i64 {
    pub static fn const_zero(): i64 { return 0; }
}

@cfg(FEATURE_I128)
impl Zero for i128 {
    pub static fn zero(): i128 { return 0; }
    pub fn is_zero(): bool { return _ == 0; }
}
@cfg(FEATURE_I128)
impl ConstZero for i128 {
    pub static fn const_zero(): i128 { return 0; }
}

impl Zero for f32 {
    pub static fn zero(): f32 { return 0.0; }
    pub fn is_zero(): bool { return _ == 0.0; }
}
impl ConstZero for f32 {
    pub static fn const_zero(): f32 { return 0.0; }
}

impl Zero for f64 {
    pub static fn zero(): f64 { return 0.0; }
    pub fn is_zero(): bool { return _ == 0.0; }
}
impl ConstZero for f64 {
    pub static fn const_zero(): f64 { return 0.0; }
}

// ============================================================================
// One & ConstOne Traits
// ============================================================================

/// Defines a multiplicative identity element for `Self`.
///
/// # Laws
///
/// ```text
/// a * 1 = a       for all a in Self
/// 1 * a = a       for all a in Self
/// ```
pub trait One {
    /// Returns the multiplicative identity element of `Self`, `1`.
    ///
    /// # Purity
    ///
    /// This function returns the same result at all times regardless of
    /// external mutable state.
    static fn one(): Self;

    /// Returns `true` if `self` is equal to the multiplicative identity.
    fn is_one(): bool;
}

/// Defines an associated constant representing the multiplicative identity
/// element for `Self`.
pub trait ConstOne {
    /// Returns the compile-time multiplicative identity element of `Self`, `1`.
    static fn const_one(): Self;
}

/// Ported from Rust `macro_rules! one_impl!` (`num-traits/src/identities.rs`).
/// Generic comptime helper returning the multiplicative identity for any numeric type `T`.
pub fn oneImpl(comptime T: type): T {
    return 1 as T;
}

/// Ported from Rust `macro_rules! one_impl!` (`num-traits/src/identities.rs`).
/// Generic comptime predicate checking whether `val` equals the multiplicative identity of `T`.
pub fn isOneImpl(comptime T: type, val: T): bool {
    return val == (1 as T);
}

impl One for usize {
    pub static fn one(): usize { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for usize {
    pub static fn const_one(): usize { return 1; }
}

impl One for u8 {
    pub static fn one(): u8 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for u8 {
    pub static fn const_one(): u8 { return 1; }
}

impl One for u16 {
    pub static fn one(): u16 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for u16 {
    pub static fn const_one(): u16 { return 1; }
}

impl One for u32 {
    pub static fn one(): u32 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for u32 {
    pub static fn const_one(): u32 { return 1; }
}

impl One for u64 {
    pub static fn one(): u64 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for u64 {
    pub static fn const_one(): u64 { return 1; }
}

@cfg(FEATURE_I128)
impl One for u128 {
    pub static fn one(): u128 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
@cfg(FEATURE_I128)
impl ConstOne for u128 {
    pub static fn const_one(): u128 { return 1; }
}

impl One for isize {
    pub static fn one(): isize { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for isize {
    pub static fn const_one(): isize { return 1; }
}

impl One for i8 {
    pub static fn one(): i8 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for i8 {
    pub static fn const_one(): i8 { return 1; }
}

impl One for i16 {
    pub static fn one(): i16 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for i16 {
    pub static fn const_one(): i16 { return 1; }
}

impl One for i32 {
    pub static fn one(): i32 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for i32 {
    pub static fn const_one(): i32 { return 1; }
}

impl One for i64 {
    pub static fn one(): i64 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
impl ConstOne for i64 {
    pub static fn const_one(): i64 { return 1; }
}

@cfg(FEATURE_I128)
impl One for i128 {
    pub static fn one(): i128 { return 1; }
    pub fn is_one(): bool { return _ == 1; }
}
@cfg(FEATURE_I128)
impl ConstOne for i128 {
    pub static fn const_one(): i128 { return 1; }
}

impl One for f32 {
    pub static fn one(): f32 { return 1.0; }
    pub fn is_one(): bool { return _ == 1.0; }
}
impl ConstOne for f32 {
    pub static fn const_one(): f32 { return 1.0; }
}

impl One for f64 {
    pub static fn one(): f64 { return 1.0; }
    pub fn is_one(): bool { return _ == 1.0; }
}
impl ConstOne for f64 {
    pub static fn const_one(): f64 { return 1.0; }
}

// ============================================================================
// Free Helper Functions
// ============================================================================

/// Returns the additive identity, `0`, for type `T`.
pub fn zero(comptime T: type): T {
    return 0 as T;
}

/// Returns the multiplicative identity, `1`, for type `T`.
pub fn one(comptime T: type): T {
    return 1 as T;
}

/// Returns `Wrapping<T>` initialized to the additive identity `0`.
pub fn wrappingZero(comptime T: type): Wrapping<T> {
    return Wrapping<T>.new(0 as T);
}

/// Returns `Wrapping<T>` initialized to the multiplicative identity `1`.
pub fn wrappingOne(comptime T: type): Wrapping<T> {
    return Wrapping<T>.new(1 as T);
}

/// Ported from Rust `macro_rules! test_wrapping_identities!` (`num-traits/src/identities.rs`).
/// Verifies that `Wrapping<T>` preserves zero and one identities for primitive type `T`.
pub fn verifyWrappingIdentities(comptime T: type): bool {
    let z: Wrapping<T> = wrappingZero(T);
    let o: Wrapping<T> = wrappingOne(T);
    return z.isZero() && !o.isZero() && o.isOne() && !z.isOne();
}
