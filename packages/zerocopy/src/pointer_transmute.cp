// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Pointer transmutation traits, compatibility proofs, and SizeEq checks.
// Mirrors `zerocopy/src/pointer/transmute.rs`.

import { DstLayout } from "./layout.cp";
import {
    AliasingKind,
    AlignmentKind,
    ValidityKind,
    InvariantSet,
    isSubValidity,
} from "./pointer_invariant.cp";
import { Ptr } from "./pointer_ptr.cp";
import { ValidityError, SizeError, ConvertError } from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Trait witnessing that a pointer to `Src` with validity `SV` can be fallibly
/// transmuted into a pointer to `Dst` with validity `DV` (`TryTransmuteFromPtr`).
///
/// Mirrors `zerocopy::pointer::TryTransmuteFromPtr`.
pub trait TryTransmuteFromPtr {
    /// Validates whether the referent bit pattern at `ptr` is bit-valid for the destination type.
    fn isBitValid(ptr: Ptr): bool;

    /// Returns `true` if transmutation can fail at runtime due to bit-validity constraints.
    fn isFallible(): bool;
}

/// Trait witnessing that transmuting a pointer preserves soundness under aliasing `A`
/// and mutation rules (`MutationCompatible`).
///
/// Mirrors `zerocopy::pointer::MutationCompatible`.
pub trait MutationCompatible {
    /// Returns `true` if mutation through the transmuted pointer cannot violate source invariants.
    fn isMutationCompatible(): bool;
}

/// Trait witnessing that a shared reference to `Self` may safely coexist with
/// shared references to other types (`SharedCompatible`, e.g. `Immutable` types).
///
/// Mirrors `zerocopy::pointer::SharedCompatible`.
pub trait SharedCompatible {
    /// Returns `true` if shared aliasing is sound across transmutation.
    fn isSharedCompatible(): bool;
}

/// Trait witnessing that a pointer to `Src` with validity `SV` can be infallibly
/// transmuted into a pointer to `Dst` with validity `DV` (`TransmuteFromPtr`).
///
/// Mirrors `zerocopy::pointer::TransmuteFromPtr`.
pub trait TransmuteFromPtr {
    /// Returns `true` (infallible compile-time guarantee).
    fn isInfallibleTransmutePtr(): bool;
}

/// Trait witnessing that values of `Src` (with validity `SV`) can be infallibly
/// transmuted to values of `Dst` (with validity `DV`) (`TransmuteFrom`).
///
/// Mirrors `zerocopy::pointer::TransmuteFrom`.
pub trait TransmuteFrom {
    /// Returns `true` if every valid `SV` bit pattern of `Src` is a valid `DV` bit pattern of `Dst`.
    fn canTransmuteFrom(): bool;
}

/// Trait witnessing that `Self` and `Src` have the exact same size (`SizeEq`).
///
/// Mirrors `zerocopy::pointer::SizeEq`.
pub trait SizeEq {
    /// Returns the common byte size of `Self` and `Src`.
    fn equalSizeBytes(): usize;
}

/// Macro implementing `SharedCompatible` for an `Immutable` or transparent type
/// (migrated from Rust `unsafe_impl_shared_compatible!`).
pub macro unsafe_impl_shared_compatible(target) {
    pub fn is_shared_compatible_witness(): bool {
        return true;
    }
}

/// Transmutation direction / strictness mode.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TransmuteMode {
    /// Infallible value-to-value transmutation (`transmute!`).
    InfallibleValue,
    /// Infallible shared reference transmutation (`transmute_ref!`).
    InfallibleRef,
    /// Infallible mutable reference transmutation (`transmute_mut!`).
    InfallibleMut,
    /// Fallible value-to-value transmutation (`try_transmute!`).
    FallibleValue,
    /// Fallible shared reference transmutation (`try_transmute_ref!`).
    FallibleRef,
    /// Fallible mutable reference transmutation (`try_transmute_mut!`).
    FallibleMut,
}

/// Static/runtime proof that two `DstLayout`s have identical size (`SizeEq` witness).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeEqProof {
    pub src_size: usize,
    pub dst_size: usize,
    pub is_equal: bool,

    /// Verifies that two sized `DstLayout`s have identical byte sizes.
    pub static fn verify(src: DstLayout, dst: DstLayout): SizeEqProof {
        if (!src.isSized() || !dst.isSized()) {
            return SizeEqProof { src_size: 0, dst_size: 0, is_equal: false };
        }
        const s = src.size_info.sized_size;
        const d = dst.size_info.sized_size;
        return SizeEqProof { src_size: s, dst_size: d, is_equal: s == d };
    }

    /// Verifies that two explicit byte sizes are equal.
    pub static fn fromSizes(src_size: usize, dst_size: usize): SizeEqProof {
        return SizeEqProof {
            src_size: src_size,
            dst_size: dst_size,
            is_equal: src_size == dst_size,
        };
    }

    /// Returns a `SizeError` if `is_equal == false`, else `null`.
    pub fn checkOrError(dst_name: string): SizeError? {
        if (_.is_equal) { return null; }
        return SizeError.forDst(_.src_size, _.dst_size, 0, true, dst_name);
    }
}

impl SizeEq for SizeEqProof {
    fn equalSizeBytes(): usize {
        return _.dst_size;
    }
}

/// Complete descriptor of a pointer or value transmutation compatibility check.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TransmuteDescriptor {
    pub src_layout: DstLayout,
    pub dst_layout: DstLayout,
    pub src_invariants: InvariantSet,
    pub dst_invariants: InvariantSet,
    pub src_is_immutable: bool,
    pub dst_is_immutable: bool,
    pub dst_allows_any_bits: bool,
    pub mode: TransmuteMode,

    /// Constructs a descriptor for an infallible value transmutation.
    pub static fn valueInfallible(src: DstLayout, dst: DstLayout): TransmuteDescriptor {
        return TransmuteDescriptor {
            src_layout: src,
            dst_layout: dst,
            src_invariants: InvariantSet.exclusiveRef(),
            dst_invariants: InvariantSet.exclusiveRef(),
            src_is_immutable: true,
            dst_is_immutable: true,
            dst_allows_any_bits: true,
            mode: TransmuteMode.InfallibleValue,
        };
    }

    /// Constructs a descriptor for an infallible shared reference transmutation (`transmute_ref!`).
    pub static fn refInfallible(
        src: DstLayout,
        dst: DstLayout,
        src_immutable: bool,
        dst_immutable: bool,
    ): TransmuteDescriptor {
        return TransmuteDescriptor {
            src_layout: src,
            dst_layout: dst,
            src_invariants: InvariantSet.sharedRef(),
            dst_invariants: InvariantSet.sharedRef(),
            src_is_immutable: src_immutable,
            dst_is_immutable: dst_immutable,
            dst_allows_any_bits: true,
            mode: TransmuteMode.InfallibleRef,
        };
    }

    /// Constructs a descriptor for an infallible mutable reference transmutation (`transmute_mut!`).
    pub static fn mutInfallible(src: DstLayout, dst: DstLayout): TransmuteDescriptor {
        return TransmuteDescriptor {
            src_layout: src,
            dst_layout: dst,
            src_invariants: InvariantSet.exclusiveRef(),
            dst_invariants: InvariantSet.exclusiveRef(),
            src_is_immutable: false,
            dst_is_immutable: false,
            dst_allows_any_bits: true,
            mode: TransmuteMode.InfallibleMut,
        };
    }

    /// Constructs a descriptor for a fallible value transmutation (`try_transmute!`).
    pub static fn valueFallible(src: DstLayout, dst: DstLayout): TransmuteDescriptor {
        return TransmuteDescriptor {
            src_layout: src,
            dst_layout: dst,
            src_invariants: InvariantSet.exclusiveRef(),
            dst_invariants: InvariantSet.exclusiveRef(),
            src_is_immutable: true,
            dst_is_immutable: true,
            dst_allows_any_bits: false,
            mode: TransmuteMode.FallibleValue,
        };
    }

    /// Checks whether source and destination sizes match (`SizeEq`).
    pub fn checkSizeEq(): bool {
        return SizeEqProof.verify(_.src_layout, _.dst_layout).is_equal;
    }

    /// Checks whether source alignment implies destination alignment.
    pub fn checkAlignmentCompatible(): bool {
        const sa = _.src_layout.alignBytes();
        const da = _.dst_layout.alignBytes();
        if (da <= 1) { return true; }
        return (sa % da) == 0;
    }

    /// Checks whether shared aliasing is sound (`SharedCompatible`).
    pub fn checkSharedCompatible(): bool {
        if (_.dst_invariants.aliasing == AliasingKind.Shared) {
            return _.src_is_immutable && _.dst_is_immutable;
        }
        return true;
    }

    /// Checks whether mutation through the destination pointer is sound (`MutationCompatible`).
    pub fn checkMutationCompatible(): bool {
        if (_.dst_invariants.aliasing == AliasingKind.Exclusive) {
            return _.src_invariants.aliasing == AliasingKind.Exclusive && _.dst_allows_any_bits;
        }
        return _.checkSharedCompatible();
    }

    /// Checks whether all static preconditions for this transmutation are satisfied.
    pub fn isSound(): bool {
        if (!_.checkSizeEq()) { return false; }
        if (_.dst_invariants.alignment == AlignmentKind.Aligned && !_.checkAlignmentCompatible()) {
            return false;
        }
        if (!_.checkMutationCompatible()) { return false; }
        if (!isSubValidity(_.src_invariants.validity, _.dst_invariants.validity) && !_.dst_allows_any_bits) {
            return false;
        }
        return true;
    }
}

impl TransmuteFrom for TransmuteDescriptor {
    fn canTransmuteFrom(): bool {
        return _.isSound();
    }
}

impl TransmuteFromPtr for TransmuteDescriptor {
    fn isInfallibleTransmutePtr(): bool {
        return _.isSound() && _.dst_allows_any_bits;
    }
}

impl TryTransmuteFromPtr for TransmuteDescriptor {
    fn isBitValid(ptr: Ptr): bool {
        if (!ptr.isInitialized()) { return false; }
        if (_.dst_allows_any_bits) { return true; }
        return ptr.byteLen() == _.dst_layout.minSize();
    }

    fn isFallible(): bool {
        return !_.dst_allows_any_bits;
    }
}

impl MutationCompatible for TransmuteDescriptor {
    fn isMutationCompatible(): bool {
        return _.checkMutationCompatible();
    }
}

impl SharedCompatible for TransmuteDescriptor {
    fn isSharedCompatible(): bool {
        return _.checkSharedCompatible();
    }
}

/// Concrete `SharedCompatible` witness for primitive immutable scalar types.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrimitiveSharedWitness {
    pub type_size: usize,

    pub static fn new(type_size: usize): PrimitiveSharedWitness {
        return PrimitiveSharedWitness { type_size: type_size };
    }
}

impl SharedCompatible for PrimitiveSharedWitness {
    fn isSharedCompatible(): bool { return true; }
}

impl MutationCompatible for PrimitiveSharedWitness {
    fn isMutationCompatible(): bool { return true; }
}

impl TransmuteFrom for PrimitiveSharedWitness {
    fn canTransmuteFrom(): bool { return true; }
}

impl TransmuteFromPtr for PrimitiveSharedWitness {
    fn isInfallibleTransmutePtr(): bool { return true; }
}

/// Feature-gated helper indicating whether allocator-backed transmutes are enabled.
@cfg(FEATURE_ALLOC)
pub fn pointerTransmuteAllocEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating whether standard library transmute diagnostics are enabled.
@cfg(FEATURE_STD)
pub fn pointerTransmuteStdEnabled(): bool {
    return true;
}

// ============================================================================
// Extended Transmutation Rule Evaluators & Compatibility Matrix
// ============================================================================

/// Result of a detailed transmutation soundness audit.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TransmuteAuditReport {
    pub size_ok: bool,
    pub align_ok: bool,
    pub aliasing_ok: bool,
    pub validity_ok: bool,
    pub overall_sound: bool,
    pub src_size: usize,
    pub dst_size: usize,
    pub src_align: usize,
    pub dst_align: usize,

    /// Evaluates a `TransmuteDescriptor` and returns a structured audit report.
    pub static fn evaluate(desc: TransmuteDescriptor): TransmuteAuditReport {
        const sz_ok = desc.checkSizeEq();
        const al_ok = desc.dst_invariants.alignment == AlignmentKind.Unaligned || desc.checkAlignmentCompatible();
        const ali_ok = desc.checkMutationCompatible();
        const val_ok = isSubValidity(desc.src_invariants.validity, desc.dst_invariants.validity) || desc.dst_allows_any_bits;
        return TransmuteAuditReport {
            size_ok: sz_ok,
            align_ok: al_ok,
            aliasing_ok: ali_ok,
            validity_ok: val_ok,
            overall_sound: sz_ok && al_ok && ali_ok && val_ok,
            src_size: desc.src_layout.minSize(),
            dst_size: desc.dst_layout.minSize(),
            src_align: desc.src_layout.alignBytes(),
            dst_align: desc.dst_layout.alignBytes(),
        };
    }

    /// Returns a human-readable diagnostic summary of the first failing invariant.
    pub fn firstFailureReason(): string {
        if (_.overall_sound) { return "ok"; }
        if (!_.size_ok) { return "size mismatch: source and destination types do not satisfy SizeEq"; }
        if (!_.align_ok) { return "alignment mismatch: source alignment does not imply destination alignment"; }
        if (!_.aliasing_ok) { return "aliasing violation: mutation or shared compatibility requirement not met"; }
        return "validity violation: source validity does not imply destination validity";
    }
}

/// Evaluates whether a `Ptr` can be transmuted to `dst_layout` under `mode`,
/// returning a new `Ptr` with updated layout and invariants or `null` if unsound.
pub fn transmutePtrChecked(
    ptr: Ptr,
    dst_layout: DstLayout,
    dst_immutable: bool,
    dst_allows_any_bits: bool,
    mode: TransmuteMode,
): Ptr? {
    const desc = TransmuteDescriptor {
        src_layout: ptr.inner.layout,
        dst_layout: dst_layout,
        src_invariants: ptr.invariants,
        dst_invariants: ptr.invariants,
        src_is_immutable: true,
        dst_is_immutable: dst_immutable,
        dst_allows_any_bits: dst_allows_any_bits,
        mode: mode,
    };
    const report = TransmuteAuditReport.evaluate(desc);
    if (!report.overall_sound) { return null; }
    let next_inner = ptr.inner;
    next_inner.layout = dst_layout;
    return Ptr { inner: next_inner, invariants: ptr.invariants };
}

/// Validates transitive transmutation chain `A -> B -> C` (`impl_transitive_transmute_from!`).
pub fn validateTransitiveTransmute(ab: TransmuteDescriptor, bc: TransmuteDescriptor): bool {
    if (!ab.isSound() || !bc.isSound()) { return false; }
    return SizeEqProof.verify(ab.dst_layout, bc.src_layout).is_equal;
}
