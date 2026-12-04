// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Pointer invariant traits, marker types, and invariant lattice rules.
// Mirrors `zerocopy/src/pointer/invariant.rs` and `zerocopy/src/pointer/mod.rs`.

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Sealed supertrait preventing external crates from implementing internal pointer invariants.
///
/// Mirrors `zerocopy::pointer::invariant::Sealed`.
pub trait Sealed {
    /// Returns a unique sealed marker tag.
    fn sealedTag(): u32;
}

/// Trait implemented by invariant bundles `(Aliasing, Alignment, Validity)` carried by `Ptr`.
///
/// Mirrors `zerocopy::pointer::invariant::Invariants`.
pub trait Invariants {
    /// Returns the aliasing level of this invariant set.
    fn aliasingKind(): AliasingKind;

    /// Returns the alignment guarantee of this invariant set.
    fn alignmentKind(): AlignmentKind;

    /// Returns the bit-validity guarantee of this invariant set.
    fn validityKind(): ValidityKind;
}

/// Trait implemented by aliasing invariants (`Exclusive`, `Shared`).
///
/// Mirrors `zerocopy::pointer::invariant::Aliasing`.
pub trait Aliasing {
    /// Returns the `AliasingKind` discriminant.
    fn kind(): AliasingKind;

    /// Returns `true` if this aliasing invariant permits exclusive mutable access.
    fn isExclusive(): bool;
}

/// Trait implemented by alignment invariants (`Aligned`, `Unaligned`).
///
/// Mirrors `zerocopy::pointer::invariant::Alignment`.
pub trait Alignment {
    /// Returns the `AlignmentKind` discriminant.
    fn kind(): AlignmentKind;

    /// Returns `true` if the pointer is guaranteed to be aligned for its referent.
    fn isAligned(): bool;
}

/// Trait implemented by bit-validity invariants (`Uninit`, `AsInitialized`, `Initialized`, `Valid`).
///
/// Mirrors `zerocopy::pointer::invariant::Validity`.
pub trait Validity {
    /// Returns the `ValidityKind` discriminant.
    fn kind(): ValidityKind;

    /// Returns the lattice rank (0 = Uninit, 1 = AsInitialized, 2 = Initialized, 3 = Valid).
    fn validityRank(): u8;
}

/// Trait implemented by aliasing invariants that correspond to Rust references (`Shared`, `Exclusive`).
///
/// Mirrors `zerocopy::pointer::invariant::Reference`.
pub trait Reference {
    /// Returns `true` if this reference aliasing invariant is valid for `&` or `&mut`.
    fn isReferenceAliasing(): bool;
}

/// Trait witnessing that a pointer with source validity `SV` can be cast to destination
/// validity `DV`.
///
/// Mirrors `zerocopy::pointer::invariant::CastableFrom`.
pub trait CastableFrom {
    /// Returns `true` if the validity transition is sound.
    fn isCastable(): bool;
}

/// Trait witnessing that a pointer with aliasing `A` can be read under reason `R`
/// (`BecauseExclusive` or `BecauseImmutable`).
///
/// Mirrors `zerocopy::pointer::invariant::Read`.
pub trait Read {
    /// Returns `true` if reading through the pointer is sound.
    fn canRead(): bool;
}

/// Runtime/comptime enum representing the `Aliasing` lattice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AliasingKind {
    /// No aliasing guarantee beyond pointer validity (`Any`).
    Any,
    /// Shared read-only aliasing (`Shared`, like `&T`).
    Shared,
    /// Exclusive unique aliasing (`Exclusive`, like `&mut T`).
    Exclusive,
}

/// Runtime/comptime enum representing the `Alignment` lattice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignmentKind {
    /// No alignment guarantee (`Unaligned` / `Any`).
    Unaligned,
    /// Guaranteed aligned to `align_of::<T>()` (`Aligned`).
    Aligned,
}

/// Runtime/comptime enum representing the `Validity` lattice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ValidityKind {
    /// Memory may be completely uninitialized (`Uninit`).
    Uninit,
    /// Bytes corresponding to initialized positions of the type are initialized (`AsInitialized`).
    AsInitialized,
    /// Every byte in the referent's footprint is initialized (`Initialized`).
    Initialized,
    /// Every byte forms a bit-valid instance of `T` (`Valid`).
    Valid,
}

/// Exclusive aliasing invariant marker (`zerocopy::pointer::invariant::Exclusive`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Exclusive {
    pub _marker: u8,

    /// Constructs the `Exclusive` invariant marker.
    pub static fn new(): Exclusive { return Exclusive { _marker: 0 }; }
}

impl Sealed for Exclusive {
    fn sealedTag(): u32 { return 101; }
}
impl Aliasing for Exclusive {
    fn kind(): AliasingKind { return AliasingKind.Exclusive; }
    fn isExclusive(): bool { return true; }
}
impl Reference for Exclusive {
    fn isReferenceAliasing(): bool { return true; }
}

/// Shared aliasing invariant marker (`zerocopy::pointer::invariant::Shared`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Shared {
    pub _marker: u8,

    /// Constructs the `Shared` invariant marker.
    pub static fn new(): Shared { return Shared { _marker: 0 }; }
}

impl Sealed for Shared {
    fn sealedTag(): u32 { return 102; }
}
impl Aliasing for Shared {
    fn kind(): AliasingKind { return AliasingKind.Shared; }
    fn isExclusive(): bool { return false; }
}
impl Reference for Shared {
    fn isReferenceAliasing(): bool { return true; }
}

/// Aligned invariant marker (`zerocopy::pointer::invariant::Aligned`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Aligned {
    pub _marker: u8,

    /// Constructs the `Aligned` invariant marker.
    pub static fn new(): Aligned { return Aligned { _marker: 0 }; }
}

impl Sealed for Aligned {
    fn sealedTag(): u32 { return 201; }
}
impl Alignment for Aligned {
    fn kind(): AlignmentKind { return AlignmentKind.Aligned; }
    fn isAligned(): bool { return true; }
}

/// Unaligned invariant marker (`zerocopy::pointer::invariant::Unaligned`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignedInvariant {
    pub _marker: u8,

    /// Constructs the `UnalignedInvariant` marker.
    pub static fn new(): UnalignedInvariant { return UnalignedInvariant { _marker: 0 }; }
}

impl Sealed for UnalignedInvariant {
    fn sealedTag(): u32 { return 202; }
}
impl Alignment for UnalignedInvariant {
    fn kind(): AlignmentKind { return AlignmentKind.Unaligned; }
    fn isAligned(): bool { return false; }
}

/// Uninitialized validity invariant marker (`zerocopy::pointer::invariant::Uninit`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Uninit {
    pub _marker: u8,

    /// Constructs the `Uninit` validity marker.
    pub static fn new(): Uninit { return Uninit { _marker: 0 }; }
}

impl Sealed for Uninit {
    fn sealedTag(): u32 { return 301; }
}
impl Validity for Uninit {
    fn kind(): ValidityKind { return ValidityKind.Uninit; }
    fn validityRank(): u8 { return 0; }
}

/// AsInitialized validity invariant marker (`zerocopy::pointer::invariant::AsInitialized`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AsInitialized {
    pub _marker: u8,

    /// Constructs the `AsInitialized` validity marker.
    pub static fn new(): AsInitialized { return AsInitialized { _marker: 0 }; }
}

impl Sealed for AsInitialized {
    fn sealedTag(): u32 { return 302; }
}
impl Validity for AsInitialized {
    fn kind(): ValidityKind { return ValidityKind.AsInitialized; }
    fn validityRank(): u8 { return 1; }
}

/// Initialized validity invariant marker (`zerocopy::pointer::invariant::Initialized`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Initialized {
    pub _marker: u8,

    /// Constructs the `Initialized` validity marker.
    pub static fn new(): Initialized { return Initialized { _marker: 0 }; }
}

impl Sealed for Initialized {
    fn sealedTag(): u32 { return 303; }
}
impl Validity for Initialized {
    fn kind(): ValidityKind { return ValidityKind.Initialized; }
    fn validityRank(): u8 { return 2; }
}

/// Bit-valid invariant marker (`zerocopy::pointer::invariant::Valid`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Valid {
    pub _marker: u8,

    /// Constructs the `Valid` validity marker.
    pub static fn new(): Valid { return Valid { _marker: 0 }; }
}

impl Sealed for Valid {
    fn sealedTag(): u32 { return 304; }
}
impl Validity for Valid {
    fn kind(): ValidityKind { return ValidityKind.Valid; }
    fn validityRank(): u8 { return 3; }
}

/// Proof marker that a read or mutation is sound because aliasing is `Exclusive`
/// (`zerocopy::pointer::invariant::BecauseExclusive`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BecauseExclusive {
    pub _marker: u8,

    /// Constructs the `BecauseExclusive` proof marker.
    pub static fn new(): BecauseExclusive { return BecauseExclusive { _marker: 0 }; }
}

impl Read for BecauseExclusive {
    fn canRead(): bool { return true; }
}

/// Proof marker that a read is sound because the referent is `Immutable`
/// (`zerocopy::pointer::invariant::BecauseImmutable`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BecauseImmutable {
    pub _marker: u8,

    /// Constructs the `BecauseImmutable` proof marker.
    pub static fn new(): BecauseImmutable { return BecauseImmutable { _marker: 0 }; }
}

impl Read for BecauseImmutable {
    fn canRead(): bool { return true; }
}

/// Proof marker that two invariants are equal (`BecauseInvariantsEq`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BecauseInvariantsEq {
    pub _marker: u8,

    /// Constructs the `BecauseInvariantsEq` proof marker.
    pub static fn new(): BecauseInvariantsEq { return BecauseInvariantsEq { _marker: 0 }; }
}

impl CastableFrom for BecauseInvariantsEq {
    fn isCastable(): bool { return true; }
}

/// Proof marker that a validity invariant is at least as strong as another (`AtLeast`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtLeast {
    pub src_validity: ValidityKind,
    pub dst_validity: ValidityKind,

    /// Constructs an `AtLeast` validity ordering witness.
    pub static fn new(src_v: ValidityKind, dst_v: ValidityKind): AtLeast {
        return AtLeast { src_validity: src_v, dst_validity: dst_v };
    }
}

impl CastableFrom for AtLeast {
    fn isCastable(): bool {
        return validityRankOf(_.src_validity) >= validityRankOf(_.dst_validity);
    }
}

/// Returns the numeric lattice rank of a `ValidityKind`.
pub fn validityRankOf(v: ValidityKind): u8 {
    return switch (v) {
        ValidityKind.Uninit => 0,
        ValidityKind.AsInitialized => 1,
        ValidityKind.Initialized => 2,
        ValidityKind.Valid => 3,
    };
}

/// Returns the numeric lattice rank of an `AliasingKind`.
pub fn aliasingRankOf(a: AliasingKind): u8 {
    return switch (a) {
        AliasingKind.Any => 0,
        AliasingKind.Shared => 1,
        AliasingKind.Exclusive => 2,
    };
}

/// Returns the numeric lattice rank of an `AlignmentKind`.
pub fn alignmentRankOf(a: AlignmentKind): u8 {
    return switch (a) {
        AlignmentKind.Unaligned => 0,
        AlignmentKind.Aligned => 1,
    };
}

/// Returns `true` if `src` aliasing can be weakened to `dst` aliasing.
pub fn isSubAliasing(src: AliasingKind, dst: AliasingKind): bool {
    return aliasingRankOf(src) >= aliasingRankOf(dst);
}

/// Returns `true` if `src` alignment can be weakened to `dst` alignment.
pub fn isSubAlignment(src: AlignmentKind, dst: AlignmentKind): bool {
    return alignmentRankOf(src) >= alignmentRankOf(dst);
}

/// Returns `true` if `src` validity can be weakened to `dst` validity.
pub fn isSubValidity(src: ValidityKind, dst: ValidityKind): bool {
    return validityRankOf(src) >= validityRankOf(dst);
}

/// Combined triple of pointer invariants `(Aliasing, Alignment, Validity)` carried
/// by every `Ptr` instance.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvariantSet {
    pub aliasing: AliasingKind,
    pub alignment: AlignmentKind,
    pub validity: ValidityKind,

    /// Invariants of a Rust shared reference `&T`: `(Shared, Aligned, Valid)`.
    pub static fn sharedRef(): InvariantSet {
        return InvariantSet {
            aliasing: AliasingKind.Shared,
            alignment: AlignmentKind.Aligned,
            validity: ValidityKind.Valid,
        };
    }

    /// Invariants of a Rust mutable reference `&mut T`: `(Exclusive, Aligned, Valid)`.
    pub static fn exclusiveRef(): InvariantSet {
        return InvariantSet {
            aliasing: AliasingKind.Exclusive,
            alignment: AlignmentKind.Aligned,
            validity: ValidityKind.Valid,
        };
    }

    /// Invariants of a shared unaligned initialized byte buffer: `(Shared, Unaligned, Initialized)`.
    pub static fn sharedBytes(): InvariantSet {
        return InvariantSet {
            aliasing: AliasingKind.Shared,
            alignment: AlignmentKind.Unaligned,
            validity: ValidityKind.Initialized,
        };
    }

    /// Invariants of an exclusive unaligned initialized byte buffer: `(Exclusive, Unaligned, Initialized)`.
    pub static fn exclusiveBytes(): InvariantSet {
        return InvariantSet {
            aliasing: AliasingKind.Exclusive,
            alignment: AlignmentKind.Unaligned,
            validity: ValidityKind.Initialized,
        };
    }

    /// Invariants of an exclusive uninitialized buffer: `(Exclusive, Unaligned, Uninit)`.
    pub static fn exclusiveUninit(): InvariantSet {
        return InvariantSet {
            aliasing: AliasingKind.Exclusive,
            alignment: AlignmentKind.Unaligned,
            validity: ValidityKind.Uninit,
        };
    }

    /// Returns `true` if this invariant set implies `target` (component-wise weakening).
    pub fn implies(target: InvariantSet): bool {
        return isSubAliasing(_.aliasing, target.aliasing)
            && isSubAlignment(_.alignment, target.alignment)
            && isSubValidity(_.validity, target.validity);
    }

    /// Returns a copy with `alignment` weakened to `Unaligned`.
    pub fn forgetAligned(): InvariantSet {
        return InvariantSet {
            aliasing: _.aliasing,
            alignment: AlignmentKind.Unaligned,
            validity: _.validity,
        };
    }

    /// Returns a copy with `aliasing` weakened to `Shared`.
    pub fn forgetExclusive(): InvariantSet {
        return InvariantSet {
            aliasing: AliasingKind.Shared,
            alignment: _.alignment,
            validity: _.validity,
        };
    }

    /// Returns a copy with `alignment` strengthened to `Aligned`.
    pub fn assumeAligned(): InvariantSet {
        return InvariantSet {
            aliasing: _.aliasing,
            alignment: AlignmentKind.Aligned,
            validity: _.validity,
        };
    }

    /// Returns a copy with `validity` updated to `new_validity`.
    pub fn withValidity(new_validity: ValidityKind): InvariantSet {
        return InvariantSet {
            aliasing: _.aliasing,
            alignment: _.alignment,
            validity: new_validity,
        };
    }

    /// Returns `true` if reading the referent is permitted (given `is_immutable`).
    pub fn canRead(is_immutable: bool): bool {
        if (_.aliasing == AliasingKind.Exclusive) { return true; }
        if (_.aliasing == AliasingKind.Shared && is_immutable) { return true; }
        return false;
    }

    /// Returns `true` if writing to the referent is permitted.
    pub fn canWrite(): bool {
        return _.aliasing == AliasingKind.Exclusive;
    }
}

impl Invariants for InvariantSet {
    fn aliasingKind(): AliasingKind { return _.aliasing; }
    fn alignmentKind(): AlignmentKind { return _.alignment; }
    fn validityKind(): ValidityKind { return _.validity; }
}

/// Feature-gated helper verifying pointer invariants module configuration.
@cfg(FEATURE_STD)
pub fn pointerInvariantsStdEnabled(): bool {
    return true;
}

/// Feature-gated helper verifying allocator-backed pointer invariants.
@cfg(FEATURE_ALLOC)
pub fn pointerInvariantsAllocEnabled(): bool {
    return true;
}

// ============================================================================
// Invariant Lattice Operations, Meet/Join, and Transition Validators
// ============================================================================

/// Result of checking an invariant transition from `src` to `dst`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvariantTransition {
    pub src: InvariantSet,
    pub dst: InvariantSet,
    pub aliasing_ok: bool,
    pub alignment_ok: bool,
    pub validity_ok: bool,
    pub allowed: bool,

    /// Evaluates whether weakening `src` to `dst` is sound without runtime checks.
    pub static fn evaluate(src: InvariantSet, dst: InvariantSet): InvariantTransition {
        const al_ok = isSubAliasing(src.aliasing, dst.aliasing);
        const ag_ok = isSubAlignment(src.alignment, dst.alignment);
        const vl_ok = isSubValidity(src.validity, dst.validity);
        return InvariantTransition {
            src: src,
            dst: dst,
            aliasing_ok: al_ok,
            alignment_ok: ag_ok,
            validity_ok: vl_ok,
            allowed: al_ok && ag_ok && vl_ok,
        };
    }

    /// Returns a diagnostic string explaining the first failing axis, or `"ok"`.
    pub fn reason(): string {
        if (_.allowed) { return "ok"; }
        if (!_.aliasing_ok) { return "cannot strengthen aliasing invariant"; }
        if (!_.alignment_ok) { return "cannot assume alignment without runtime proof"; }
        return "cannot strengthen validity without bit-validity proof";
    }
}

/// Computes the lattice meet (weakest common guarantee) of two `AliasingKind`s.
pub fn meetAliasing(a: AliasingKind, b: AliasingKind): AliasingKind {
    const ra = aliasingRankOf(a);
    const rb = aliasingRankOf(b);
    return if (ra <= rb) a else b;
}

/// Computes the lattice join (strongest guarantee) of two `AliasingKind`s.
pub fn joinAliasing(a: AliasingKind, b: AliasingKind): AliasingKind {
    const ra = aliasingRankOf(a);
    const rb = aliasingRankOf(b);
    return if (ra >= rb) a else b;
}

/// Computes the lattice meet (weakest common guarantee) of two `AlignmentKind`s.
pub fn meetAlignment(a: AlignmentKind, b: AlignmentKind): AlignmentKind {
    if (a == AlignmentKind.Aligned && b == AlignmentKind.Aligned) {
        return AlignmentKind.Aligned;
    }
    return AlignmentKind.Unaligned;
}

/// Computes the lattice join (strongest guarantee) of two `AlignmentKind`s.
pub fn joinAlignment(a: AlignmentKind, b: AlignmentKind): AlignmentKind {
    if (a == AlignmentKind.Aligned || b == AlignmentKind.Aligned) {
        return AlignmentKind.Aligned;
    }
    return AlignmentKind.Unaligned;
}

/// Computes the lattice meet (weakest common guarantee) of two `ValidityKind`s.
pub fn meetValidity(a: ValidityKind, b: ValidityKind): ValidityKind {
    const ra = validityRankOf(a);
    const rb = validityRankOf(b);
    return if (ra <= rb) a else b;
}

/// Computes the lattice join (strongest guarantee) of two `ValidityKind`s.
pub fn joinValidity(a: ValidityKind, b: ValidityKind): ValidityKind {
    const ra = validityRankOf(a);
    const rb = validityRankOf(b);
    return if (ra >= rb) a else b;
}

/// Computes the component-wise meet (greatest lower bound) of two `InvariantSet`s.
pub fn meetInvariants(a: InvariantSet, b: InvariantSet): InvariantSet {
    return InvariantSet {
        aliasing: meetAliasing(a.aliasing, b.aliasing),
        alignment: meetAlignment(a.alignment, b.alignment),
        validity: meetValidity(a.validity, b.validity),
    };
}

/// Computes the component-wise join (least upper bound) of two `InvariantSet`s.
pub fn joinInvariants(a: InvariantSet, b: InvariantSet): InvariantSet {
    return InvariantSet {
        aliasing: joinAliasing(a.aliasing, b.aliasing),
        alignment: joinAlignment(a.alignment, b.alignment),
        validity: joinValidity(a.validity, b.validity),
    };
}

/// Returns `true` if `inv` satisfies all requirements for `&T` (`Shared`, `Aligned`, `Valid`).
pub fn isValidSharedRefInvariants(inv: InvariantSet): bool {
    return inv.implies(InvariantSet.sharedRef());
}

/// Returns `true` if `inv` satisfies all requirements for `&mut T` (`Exclusive`, `Aligned`, `Valid`).
pub fn isValidExclusiveRefInvariants(inv: InvariantSet): bool {
    return inv.implies(InvariantSet.exclusiveRef());
}

/// Returns `true` if `inv` permits reading raw bytes (`Initialized` or `Valid`).
pub fn isReadableBytesInvariants(inv: InvariantSet, is_immutable: bool): bool {
    return inv.canRead(is_immutable) && isSubValidity(inv.validity, ValidityKind.Initialized);
}

/// Returns `true` if `inv` permits writing arbitrary initialized bytes (`Exclusive` + `Initialized`).
pub fn isWritableBytesInvariants(inv: InvariantSet): bool {
    return inv.canWrite() && isSubValidity(inv.validity, ValidityKind.Initialized);
}

/// Returns a short label for an `AliasingKind`.
pub fn aliasingLabel(a: AliasingKind): string {
    return switch (a) {
        AliasingKind.Any => "Any",
        AliasingKind.Shared => "Shared",
        AliasingKind.Exclusive => "Exclusive",
    };
}

/// Returns a short label for an `AlignmentKind`.
pub fn alignmentLabel(a: AlignmentKind): string {
    return switch (a) {
        AlignmentKind.Unaligned => "Unaligned",
        AlignmentKind.Aligned => "Aligned",
    };
}

/// Returns a short label for a `ValidityKind`.
pub fn validityLabel(v: ValidityKind): string {
    return switch (v) {
        ValidityKind.Uninit => "Uninit",
        ValidityKind.AsInitialized => "AsInitialized",
        ValidityKind.Initialized => "Initialized",
        ValidityKind.Valid => "Valid",
    };
}
