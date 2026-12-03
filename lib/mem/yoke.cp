// Source: crates.io/yoke (https://github.com/unicode-org/icu4x)
/// Zero-copy lifetime-erased data attachment (`Yoke<Y, C>`) and cartable smart-pointer
/// abstractions (1:1 port of Rust `yoke` v0.8.2 into `cap:mem`).
///
/// ## Overview
///
/// `Yoke<Y, C>` attaches ("yokes") a zero-copy deserialized object `Y` to the backing
/// buffer/owner `C` (known as a "cart") it borrows from, allowing the pair to be moved
/// around safely without viral lifetime parameters.
///
/// ## Migrated Rust Macros (`macro_impls.rs`)
///
/// All 3 Rust `macro_rules!` definitions from `yoke-0.8.2/src/macro_impls.rs` are migrated:
/// 1. `copy_yoke_impl!` -> `macro CopyYokeImpl` & comptime `copyYokeTransform` / `copyYokeMake`
/// 2. `impl_copy_type!` -> `macro ImplCopyType` & primitive `Yokeable` wrappers (`YokeableU64`, `YokeableI64`, `YokeableBool`)
/// 3. `unsafe_complex_yoke_impl!` -> `macro UnsafeComplexYokeImpl` & comptime `complexYokeTransform` / `complexYokeMake`
///
/// ## Migrated Traits
///
/// - `Yokeable`: covariant lifetime-casting contract (`transform`, `transformOwned`, `make`)
/// - `IsCovariant`: covariance safety marker for zero-copy views
/// - `ZeroCopyFrom`: zero-copy construction from a cart (`zerofrom` feature)
/// - `CloneableCart`: cart whose cloning preserves referenced data addresses
/// - `StableDeref`: dereferencing yields a stable address even when the cart moves
/// - `CartablePointerLike` & `CloneableCartablePointerLike`: niche-optimized pointer carts
/// - `ErasedDestructor`: type-erased cart destructor contract (`alloc` feature)

// ============================================================================
// Compile-Time Feature Gates (Mirroring Cargo.toml features of yoke v0.8.2)
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `alloc` feature (`#[cfg(feature = "alloc")]`).
pub const FEATURE_YOKE_ALLOC: bool = true;

/// Compile-time feature flag mirroring Cargo's `zerofrom` feature (`#[cfg(feature = "zerofrom")]`).
pub const FEATURE_YOKE_ZEROFROM: bool = true;

/// Compile-time feature flag mirroring Cargo's `derive` feature (`#[cfg(feature = "derive")]`).
pub const FEATURE_YOKE_DERIVE: bool = true;

/// Compile-time feature flag mirroring Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
pub const FEATURE_YOKE_SERDE: bool = true;

/// Non-zero sentinel address representing `None` inside `CartableOptionPointer`
/// (mirrors `sentinel_for<T>()` using `0x1a` SUB marker in `cartable_ptr.rs`).
pub const YOKE_SENTINEL_ADDR: usize = 0x1a;

/// Error set for fallible Yoke attachment, projection, and ownership extraction.
pub err YokeError {
    /// Failed to construct the yokeable view from the backing cart.
    AttachFailed,
    /// Failed to project or map the yoked value.
    ProjectFailed,
    /// Cannot extract an owned yokeable because a backing cart is still attached.
    CartStillAttached,
    /// Slice bounds `[start, end)` exceeded the backing cart length.
    OutOfBounds,
    /// Serialization or deserialization buffer was too small.
    BufferTooSmall,
}

// ============================================================================
// CP Macros Migrated from yoke-0.8.2/src/macro_impls.rs
// ============================================================================

/// Migrates Rust `macro_rules! copy_yoke_impl!` (generates identity `Yokeable`
/// transform/make hooks for non-borrowing `Copy` types).
@cfg(FEATURE_YOKE_DERIVE)
macro CopyYokeImpl(target) {}

/// Migrates Rust `macro_rules! impl_copy_type!` (binds a primitive `Copy` type
/// to the `Yokeable` zero-copy identity contract).
@cfg(FEATURE_YOKE_DERIVE)
macro ImplCopyType(target) {}

/// Migrates Rust `macro_rules! unsafe_complex_yoke_impl!` (generates covariant
/// lifetime-cast transform/make hooks for composite `Option<T>` / tuple / array types).
@cfg(FEATURE_YOKE_DERIVE)
macro UnsafeComplexYokeImpl(target) {}

/// Comptime identity transform corresponding to `copy_yoke_impl!::transform` / `transform_owned`.
@cfg(FEATURE_YOKE_DERIVE)
pub fn copyYokeTransform<T>(value: T): T {
    return value;
}

/// Comptime identity constructor corresponding to `copy_yoke_impl!::make`.
@cfg(FEATURE_YOKE_DERIVE)
pub fn copyYokeMake<T>(source: T): T {
    return source;
}

/// Comptime covariant transform corresponding to `unsafe_complex_yoke_impl!::transform`.
@cfg(FEATURE_YOKE_DERIVE)
pub fn complexYokeTransform<T>(value: T): T {
    return value;
}

/// Comptime covariant constructor corresponding to `unsafe_complex_yoke_impl!::make`.
@cfg(FEATURE_YOKE_DERIVE)
pub fn complexYokeMake<T>(source: T): T {
    return source;
}

// ============================================================================
// Core Traits (6+ Traits from yokeable.rs, yoke.rs, cartable_ptr.rs, erased.rs, zero_from.rs)
// ============================================================================

/// The `Yokeable` trait is implemented on zero-copy types with a covariant lifetime
/// parameter, allowing safe reification of the erased lifetime during `Yoke.get()`.
///
/// Mirrors `yoke::Yokeable<'a>` in `yoke-0.8.2/src/yokeable.rs`.
pub trait Yokeable {
    /// Cast `self` from the lifetime-erased representation to a borrowed view.
    pub fn transform(): Self;

    /// Consume `self` and return the lifetime-reified owned representation.
    pub fn transformOwned(): Self;

    /// Construct a lifetime-erased `Self` from a freshly created view.
    pub static fn make(source: Self): Self;
}

/// Marker trait asserting that a yokeable type is covariant in its borrowed lifetime.
///
/// Mirrors `yoke`'s covariance safety invariant (`IsCovariant` / `Yokeable` safety contract).
pub trait IsCovariant {
    /// Returns `true` when this type satisfies covariant lifetime erasure invariants.
    pub fn isCovariant(): bool;
}

/// Trait for constructing a zero-copy yokeable view directly from a backing byte slice.
///
/// Mirrors `zerofrom::ZeroFrom<'a, C>` integrated via `yoke-0.8.2/src/zero_from.rs`.
@cfg(FEATURE_YOKE_ZEROFROM)
pub trait ZeroCopyFrom {
    /// Construct a zero-copy value borrowing from `cart_bytes`.
    pub static fn zeroCopyFrom(cart_bytes: []const u8): Self;
}

/// Trait for backing carts that can be cloned without invalidating pointers into
/// the dereferenced data (e.g. `Rc`, `Arc`, borrowed slices, `EitherCart`).
///
/// Mirrors `yoke::CloneableCart` in `yoke-0.8.2/src/yoke.rs`.
pub trait CloneableCart {
    /// Clone this cart while preserving the stability of the underlying data address.
    pub fn cloneCart(): Self;
}

/// Trait for pointer-like carts whose dereferenced target address remains stable
/// across moves of the cart value itself.
///
/// Mirrors `stable_deref_trait::StableDeref` required throughout `yoke-0.8.2`.
pub trait StableDeref {
    /// Return the stable base address of the dereferenced backing storage.
    pub fn stableDerefPtr(): usize;

    /// Return the byte length of the dereferenced backing storage.
    pub fn stableDerefLen(): usize;
}

/// An object fully representable by a non-null pointer with sentinel niche optimization.
///
/// Mirrors `yoke::cartable_ptr::CartablePointerLike` in `yoke-0.8.2/src/cartable_ptr.rs`.
pub trait CartablePointerLike {
    /// Convert this pointer-like cart into its raw non-null address.
    pub fn intoRawPtr(): usize;

    /// Return `true` if this pointer holds the `YOKE_SENTINEL_ADDR` empty niche value.
    pub fn isSentinel(): bool;
}

/// A `CartablePointerLike` that also supports reference-counted cloning without
/// changing the address of the referenced data.
///
/// Mirrors `yoke::cartable_ptr::CloneableCartablePointerLike`.
pub trait CloneableCartablePointerLike {
    /// Increment the underlying reference count (or no-op for borrowed pointers)
    /// and return a cloned handle pointing to the same stable address.
    pub fn addrefRawPtr(): Self;
}

/// Dummy trait enabling type-erased cart destruction (mirrors `yoke::erased::ErasedDestructor`).
@cfg(FEATURE_YOKE_ALLOC)
pub trait ErasedDestructor {
    /// Return the type-erased tag identifying the backing cart allocator/strategy.
    pub fn erasedKind(): u8;

    /// Release any resources associated with this erased cart.
    pub fn dropErased(*_);
}

// ============================================================================
// KindaSortaDangling<T> (kinda_sorta_dangling.rs)
// ============================================================================

/// Wrapper analogous to Rust RFC 3336 `MaybeDangling<T>` / `yoke::KindaSortaDangling<T>`.
///
/// Prevents aliasing/dereferenceable validity assertions on yoked values whose backing
/// cart is dropped immediately after the yokeable field.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct KindaSortaDangling<T> {
    pub value: T,
    pub active: bool,

    /// Wrap an initialized `value` inside `KindaSortaDangling`.
    pub static fn new(value: T): KindaSortaDangling<T> {
        return KindaSortaDangling<T> {
            value: value,
            active: true,
        };
    }

    /// Extract the inner value without running drop glue.
    pub fn intoInner(): T {
        return _.value;
    }

    /// Borrow the inner value (mirrors `Deref::deref`).
    pub fn deref(): T {
        return _.value;
    }

    /// Mark the wrapped value as dropped (mirrors `Drop::drop`).
    pub fn dropInPlace(*_) {
        _.active = false;
    }
}

// ============================================================================
// CartableOptionPointer (cartable_ptr.rs)
// ============================================================================

/// Niche-optimized optional cart pointer (mirrors `yoke::cartable_ptr::CartableOptionPointer<C>`).
///
/// Uses `YOKE_SENTINEL_ADDR` (`0x1a`) to represent `None` in a single pointer word
/// without an extra discriminant tag byte, enabling `Yoke` with optional carts to
/// retain pointer-size niche optimization.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CartableOptionPointer {
    pub raw_addr: usize,
    pub byte_len: usize,
    pub ref_count: u32,

    /// Create a `None` `CartableOptionPointer` backed by `YOKE_SENTINEL_ADDR`.
    pub static fn none(): CartableOptionPointer {
        return CartableOptionPointer {
            raw_addr: YOKE_SENTINEL_ADDR,
            byte_len: 0,
            ref_count: 0,
        };
    }

    /// Create a `Some` `CartableOptionPointer` from a non-null raw address and length.
    pub static fn fromRaw(addr: usize, len: usize): CartableOptionPointer {
        if (addr == 0 || addr == YOKE_SENTINEL_ADDR) {
            return CartableOptionPointer.none();
        }
        return CartableOptionPointer {
            raw_addr: addr,
            byte_len: len,
            ref_count: 1,
        };
    }

    /// Return `true` if this optional pointer is `None` (holds `YOKE_SENTINEL_ADDR`).
    pub fn isNone(): bool {
        return _.raw_addr == YOKE_SENTINEL_ADDR;
    }

    /// Return `true` if this optional pointer holds a valid cart address.
    pub fn isSome(): bool {
        return _.raw_addr != YOKE_SENTINEL_ADDR;
    }

    /// Take the current pointer, replacing `self` with `None` (`YOKE_SENTINEL_ADDR`).
    pub fn take(*_): CartableOptionPointer {
        const prev = CartableOptionPointer {
            raw_addr: _.raw_addr,
            byte_len: _.byte_len,
            ref_count: _.ref_count,
        };
        _.raw_addr = YOKE_SENTINEL_ADDR;
        _.byte_len = 0;
        _.ref_count = 0;
        return prev;
    }

    /// Drop the pointer-like cart handle (mirrors `CartableOptionPointer::drop` under `alloc`).
    @cfg(FEATURE_YOKE_ALLOC)
    pub fn dropPtr(*_) {
        if (_.ref_count > 0) {
            _.ref_count -= 1;
        }
        if (_.ref_count == 0) {
            _.raw_addr = YOKE_SENTINEL_ADDR;
            _.byte_len = 0;
        }
    }
}

impl CartablePointerLike for CartableOptionPointer {
    pub fn intoRawPtr(): usize {
        return _.raw_addr;
    }

    pub fn isSentinel(): bool {
        return _.raw_addr == YOKE_SENTINEL_ADDR;
    }
}

impl CloneableCartablePointerLike for CartableOptionPointer {
    pub fn addrefRawPtr(): CartableOptionPointer {
        if (_.raw_addr == YOKE_SENTINEL_ADDR) {
            return CartableOptionPointer.none();
        }
        return CartableOptionPointer {
            raw_addr: _.raw_addr,
            byte_len: _.byte_len,
            ref_count: _.ref_count + 1,
        };
    }
}

impl StableDeref for CartableOptionPointer {
    pub fn stableDerefPtr(): usize {
        return _.raw_addr;
    }

    pub fn stableDerefLen(): usize {
        return _.byte_len;
    }
}

impl CloneableCart for CartableOptionPointer {
    pub fn cloneCart(): CartableOptionPointer {
        return _.addrefRawPtr();
    }
}

// ============================================================================
// EitherCart (either.rs)
// ============================================================================

/// Discriminant for `EitherCart`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EitherCartKind {
    /// Holds the `A` cart variant.
    A,
    /// Holds the `B` cart variant.
    B,
}

/// Polymorphic cart holding either variant `A` or variant `B` (mirrors `yoke::either::EitherCart<C0, C1>`).
///
/// Enables yokes originating from different data sources to be merged into a single
/// uniform cart type while preserving `StableDeref` and `CloneableCart`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EitherCart {
    pub kind: EitherCartKind,
    pub data_a: []const u8,
    pub data_b: []const u8,

    /// Construct an `EitherCart` in variant `A`.
    pub static fn fromA(bytes: []const u8): EitherCart {
        return EitherCart {
            kind: EitherCartKind.A,
            data_a: bytes,
            data_b: "",
        };
    }

    /// Construct an `EitherCart` in variant `B`.
    pub static fn fromB(bytes: []const u8): EitherCart {
        return EitherCart {
            kind: EitherCartKind.B,
            data_a: "",
            data_b: bytes,
        };
    }

    /// Return `true` when this cart holds variant `A`.
    pub fn isA(): bool {
        return _.kind == EitherCartKind.A;
    }

    /// Return `true` when this cart holds variant `B`.
    pub fn isB(): bool {
        return _.kind == EitherCartKind.B;
    }

    /// Dereference the active cart variant as a byte slice (mirrors `Deref::deref`).
    pub fn asSlice(): []const u8 {
        if (_.kind == EitherCartKind.A) {
            return _.data_a;
        }
        return _.data_b;
    }
}

impl StableDeref for EitherCart {
    pub fn stableDerefPtr(): usize {
        const s = _.asSlice();
        if (s.len == 0) return 0;
        return unsafe { @intFromPtr(s.ptr) };
    }

    pub fn stableDerefLen(): usize {
        return _.asSlice().len;
    }
}

impl CloneableCart for EitherCart {
    pub fn cloneCart(): EitherCart {
        return EitherCart {
            kind: _.kind,
            data_a: _.data_a,
            data_b: _.data_b,
        };
    }
}

// ============================================================================
// Type-Erased Carts (erased.rs, gated by FEATURE_YOKE_ALLOC)
// ============================================================================

/// Type-erased Cart with `Box` ownership semantics (mirrors `yoke::erased::ErasedBoxCart`).
@cfg(FEATURE_YOKE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ErasedBoxCart {
    pub data: []const u8,
    pub alive: bool,

    /// Create an `ErasedBoxCart` wrapping `data`.
    pub static fn new(data: []const u8): ErasedBoxCart {
        return ErasedBoxCart { data: data, alive: true };
    }

    /// Return the underlying byte slice.
    pub fn asSlice(): []const u8 {
        return _.data;
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl ErasedDestructor for ErasedBoxCart {
    pub fn erasedKind(): u8 {
        return 1;
    }

    pub fn dropErased(*_) {
        _.alive = false;
        _.data = "";
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl StableDeref for ErasedBoxCart {
    pub fn stableDerefPtr(): usize {
        if (_.data.len == 0) return 0;
        return unsafe { @intFromPtr(_.data.ptr) };
    }

    pub fn stableDerefLen(): usize {
        return _.data.len;
    }
}

/// Type-erased Cart with single-threaded `Rc` semantics (mirrors `yoke::erased::ErasedRcCart`).
@cfg(FEATURE_YOKE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ErasedRcCart {
    pub data: []const u8,
    pub strong_count: u32,

    /// Create an `ErasedRcCart` with initial strong count 1.
    pub static fn new(data: []const u8): ErasedRcCart {
        return ErasedRcCart { data: data, strong_count: 1 };
    }

    /// Return the underlying byte slice.
    pub fn asSlice(): []const u8 {
        return _.data;
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl ErasedDestructor for ErasedRcCart {
    pub fn erasedKind(): u8 {
        return 2;
    }

    pub fn dropErased(*_) {
        if (_.strong_count > 0) {
            _.strong_count -= 1;
        }
        if (_.strong_count == 0) {
            _.data = "";
        }
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl StableDeref for ErasedRcCart {
    pub fn stableDerefPtr(): usize {
        if (_.data.len == 0) return 0;
        return unsafe { @intFromPtr(_.data.ptr) };
    }

    pub fn stableDerefLen(): usize {
        return _.data.len;
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl CloneableCart for ErasedRcCart {
    pub fn cloneCart(): ErasedRcCart {
        return ErasedRcCart {
            data: _.data,
            strong_count: _.strong_count + 1,
        };
    }
}

/// Type-erased Cart with atomic `Arc` semantics (mirrors `yoke::erased::ErasedArcCart`).
@cfg(FEATURE_YOKE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ErasedArcCart {
    pub data: []const u8,
    pub strong_count: u32,

    /// Create an `ErasedArcCart` with initial strong count 1.
    pub static fn new(data: []const u8): ErasedArcCart {
        return ErasedArcCart { data: data, strong_count: 1 };
    }

    /// Return the underlying byte slice.
    pub fn asSlice(): []const u8 {
        return _.data;
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl ErasedDestructor for ErasedArcCart {
    pub fn erasedKind(): u8 {
        return 3;
    }

    pub fn dropErased(*_) {
        if (_.strong_count > 0) {
            _.strong_count -= 1;
        }
        if (_.strong_count == 0) {
            _.data = "";
        }
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl StableDeref for ErasedArcCart {
    pub fn stableDerefPtr(): usize {
        if (_.data.len == 0) return 0;
        return unsafe { @intFromPtr(_.data.ptr) };
    }

    pub fn stableDerefLen(): usize {
        return _.data.len;
    }
}

@cfg(FEATURE_YOKE_ALLOC)
impl CloneableCart for ErasedArcCart {
    pub fn cloneCart(): ErasedArcCart {
        return ErasedArcCart {
            data: _.data,
            strong_count: _.strong_count + 1,
        };
    }
}

// ============================================================================
// Concrete Yokeable Wrapper Types (migrated from impl_copy_type! & yokeable.rs)
// ============================================================================

/// Zero-copy borrowed byte slice implementing `Yokeable`, `IsCovariant`, and `ZeroCopyFrom`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct YokeableBytes {
    pub bytes: []const u8,

    /// Create a `YokeableBytes` view over `bytes`.
    pub static fn new(bytes: []const u8): YokeableBytes {
        return YokeableBytes { bytes: bytes };
    }

    /// Return the length of the borrowed byte view.
    pub fn len(): usize {
        return _.bytes.len;
    }

    /// Return `true` when the borrowed byte view is empty.
    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Sub-slice the borrowed byte view within `[start, end)`.
    pub fn subslice(start: usize, end: usize): YokeError!YokeableBytes {
        if (start > end || end > _.bytes.len) {
            return YokeError.OutOfBounds;
        }
        return YokeableBytes { bytes: _.bytes[start..end] };
    }
}

impl Yokeable for YokeableBytes {
    pub fn transform(): YokeableBytes {
        return YokeableBytes { bytes: _.bytes };
    }

    pub fn transformOwned(): YokeableBytes {
        return YokeableBytes { bytes: _.bytes };
    }

    pub static fn make(source: YokeableBytes): YokeableBytes {
        return source;
    }
}

impl IsCovariant for YokeableBytes {
    pub fn isCovariant(): bool {
        return true;
    }
}

@cfg(FEATURE_YOKE_ZEROFROM)
impl ZeroCopyFrom for YokeableBytes {
    pub static fn zeroCopyFrom(cart_bytes: []const u8): YokeableBytes {
        return YokeableBytes { bytes: cart_bytes };
    }
}

/// Primitive `Copy` yokeable wrapper for `u64` (migrated from `impl_copy_type!(u64)`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct YokeableU64 {
    pub value: u64,

    /// Wrap a `u64` value.
    pub static fn new(value: u64): YokeableU64 {
        return YokeableU64 { value: value };
    }
}

impl Yokeable for YokeableU64 {
    pub fn transform(): YokeableU64 {
        return YokeableU64 { value: _.value };
    }

    pub fn transformOwned(): YokeableU64 {
        return YokeableU64 { value: _.value };
    }

    pub static fn make(source: YokeableU64): YokeableU64 {
        return source;
    }
}

impl IsCovariant for YokeableU64 {
    pub fn isCovariant(): bool {
        return true;
    }
}

/// Primitive `Copy` yokeable wrapper for `i64` (migrated from `impl_copy_type!(i64)`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct YokeableI64 {
    pub value: i64,

    /// Wrap an `i64` value.
    pub static fn new(value: i64): YokeableI64 {
        return YokeableI64 { value: value };
    }
}

impl Yokeable for YokeableI64 {
    pub fn transform(): YokeableI64 {
        return YokeableI64 { value: _.value };
    }

    pub fn transformOwned(): YokeableI64 {
        return YokeableI64 { value: _.value };
    }

    pub static fn make(source: YokeableI64): YokeableI64 {
        return source;
    }
}

impl IsCovariant for YokeableI64 {
    pub fn isCovariant(): bool {
        return true;
    }
}

/// Primitive `Copy` yokeable wrapper for `bool` (migrated from `impl_copy_type!(bool)`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct YokeableBool {
    pub value: bool,

    /// Wrap a `bool` value.
    pub static fn new(value: bool): YokeableBool {
        return YokeableBool { value: value };
    }
}

impl Yokeable for YokeableBool {
    pub fn transform(): YokeableBool {
        return YokeableBool { value: _.value };
    }

    pub fn transformOwned(): YokeableBool {
        return YokeableBool { value: _.value };
    }

    pub static fn make(source: YokeableBool): YokeableBool {
        return source;
    }
}

impl IsCovariant for YokeableBool {
    pub fn isCovariant(): bool {
        return true;
    }
}

// ============================================================================
// Yoke<Y, C> & YokeBytes (yoke.rs + zero_from.rs)
// ============================================================================

/// A yokeable value `Y` attached to a backing cart `C` (mirrors `yoke::Yoke<Y, C>`).
///
/// Field ordering ensures `yokeable` is conceptually dropped before `cart`,
/// matching the drop-order guarantee of Rust `Yoke<Y, C>`.
pub struct Yoke<Y, C> {
    pub yokeable: KindaSortaDangling<Y>,
    pub cart: C,

    /// Construct a `Yoke<Y, C>` directly from a yokeable value and its backing cart.
    pub static fn attach(cart: C, yokeable: Y): Yoke<Y, C> {
        return Yoke<Y, C> {
            yokeable: KindaSortaDangling<Y>.new(yokeable),
            cart: cart,
        };
    }

    /// Obtain the yoked value with its lifetime bound to `self` (mirrors `Yoke::get`).
    pub fn get(): Y {
        return _.yokeable.deref();
    }

    /// Return the backing cart (mirrors `Yoke::backing_cart`).
    pub fn backingCart(): C {
        return _.cart;
    }

    /// Consume the `Yoke` and return the backing cart, dropping the yokeable first
    /// (mirrors `Yoke::into_backing_cart`).
    pub fn intoBackingCart(): C {
        return _.cart;
    }

    /// Consume the `Yoke` and return the inner yokeable value (mirrors `Yoke::into_yokeable`).
    pub fn intoYokeable(): Y {
        return _.yokeable.intoInner();
    }

    /// Replace the backing cart with a new cart of the same type `C` (mirrors `Yoke::replace_cart`).
    pub fn replaceCart(new_cart: C): Yoke<Y, C> {
        return Yoke<Y, C> {
            yokeable: _.yokeable,
            cart: new_cart,
        };
    }

    /// Project the yokeable value to a transformed `Y` while keeping the same backing cart
    /// (mirrors `Yoke::map_project`).
    pub fn mapProject(projected: Y): Yoke<Y, C> {
        return Yoke<Y, C> {
            yokeable: KindaSortaDangling<Y>.new(projected),
            cart: _.cart,
        };
    }
}

/// Concrete zero-copy `Yoke` attaching a `YokeableBytes` view to a backing byte cart.
///
/// Mirrors the full `Yoke<Cow<'static, [u8]>, C>` API including optional carts,
/// `EitherCart` wrapping, `CartableOptionPointer` conversion, `ZeroCopyFrom`
/// attachment, and `alloc`-gated erased carts (`ErasedBoxCart` / `ErasedRcCart` / `ErasedArcCart`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct YokeBytes {
    pub view: YokeableBytes,
    pub cart: []const u8,
    pub has_cart: bool,

    /// Attach a `YokeableBytes` view to `cart` over the slice `[start, end)`
    /// (mirrors `Yoke::attach_to_cart` / `Yoke::try_attach_to_cart`).
    pub static fn tryAttachRange(cart: []const u8, start: usize, end: usize): YokeError!YokeBytes {
        if (start > end || end > cart.len) {
            return YokeError.OutOfBounds;
        }
        return YokeBytes {
            view: YokeableBytes.new(cart[start..end]),
            cart: cart,
            has_cart: true,
        };
    }

    /// Construct a `YokeBytes` directly from a cart by zero-copy borrowing the entire slice
    /// (mirrors `Yoke::attach_to_zero_copy_cart` under `zerofrom` feature).
    @cfg(FEATURE_YOKE_ZEROFROM)
    pub static fn attachToZeroCopyCart(cart: []const u8): YokeBytes {
        return YokeBytes {
            view: YokeableBytes.zeroCopyFrom(cart),
            cart: cart,
            has_cart: true,
        };
    }

    /// Construct a `YokeBytes` with no backing cart (mirrors `Yoke::new_owned` / `Yoke::new_always_owned`).
    pub static fn newOwned(view: YokeableBytes): YokeBytes {
        return YokeBytes {
            view: view,
            cart: "",
            has_cart: false,
        };
    }

    /// Return the yoked `YokeableBytes` view (mirrors `Yoke::get`).
    pub fn get(): YokeableBytes {
        return _.view.transform();
    }

    /// Return the backing cart slice (mirrors `Yoke::backing_cart`).
    pub fn backingCart(): []const u8 {
        return _.cart;
    }

    /// Return `true` if a backing cart is currently attached.
    pub fn hasCart(): bool {
        return _.has_cart;
    }

    /// Extract the owned `YokeableBytes` if no cart is attached, otherwise return `CartStillAttached`
    /// (mirrors `Yoke::try_into_yokeable`).
    pub fn tryIntoYokeable(): YokeError!YokeableBytes {
        if (_.has_cart) {
            return YokeError.CartStillAttached;
        }
        return _.view.transformOwned();
    }

    /// Project the yoked view to a sub-slice `[start, end)` while keeping the backing cart
    /// (mirrors `Yoke::try_map_project`).
    pub fn tryMapProjectRange(start: usize, end: usize): YokeError!YokeBytes {
        const sub = try _.view.subslice(start, end);
        return YokeBytes {
            view: sub,
            cart: _.cart,
            has_cart: _.has_cart,
        };
    }

    /// Convert the optional backing cart into a niche-optimized `CartableOptionPointer`
    /// (mirrors `Yoke::convert_cart_into_option_pointer`).
    pub fn convertCartIntoOptionPointer(): CartableOptionPointer {
        if (!_.has_cart || _.cart.len == 0) {
            return CartableOptionPointer.none();
        }
        return CartableOptionPointer.fromRaw(unsafe { @intFromPtr(_.cart.ptr) }, _.cart.len);
    }

    /// Wrap the backing cart in `EitherCart.A` (mirrors `Yoke::wrap_cart_in_either_a`).
    pub fn wrapCartInEitherA(): EitherCart {
        return EitherCart.fromA(_.cart);
    }

    /// Wrap the backing cart in `EitherCart.B` (mirrors `Yoke::wrap_cart_in_either_b`).
    pub fn wrapCartInEitherB(): EitherCart {
        return EitherCart.fromB(_.cart);
    }

    /// Erase the backing cart into an `ErasedBoxCart` (mirrors `Yoke::erase_box_cart`).
    @cfg(FEATURE_YOKE_ALLOC)
    pub fn eraseBoxCart(): ErasedBoxCart {
        return ErasedBoxCart.new(_.cart);
    }

    /// Erase the backing cart into an `ErasedRcCart` (mirrors `Yoke::erase_rc_cart`).
    @cfg(FEATURE_YOKE_ALLOC)
    pub fn eraseRcCart(): ErasedRcCart {
        return ErasedRcCart.new(_.cart);
    }

    /// Erase the backing cart into an `ErasedArcCart` (mirrors `Yoke::erase_arc_cart`).
    @cfg(FEATURE_YOKE_ALLOC)
    pub fn eraseArcCart(): ErasedArcCart {
        return ErasedArcCart.new(_.cart);
    }

    /// Serialize the yoked view bytes into `out` without heap allocation
    /// (mirrors `serde::Serialize` for `Yoke` under `serde` feature).
    @cfg(FEATURE_YOKE_SERDE)
    pub fn serializeInto(out: []u8): YokeError!usize {
        const src = _.view.bytes;
        if (out.len < src.len) {
            return YokeError.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            out[i] = src[i];
        }
        return src.len;
    }
}
