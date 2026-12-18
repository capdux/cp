// packages/derive-where/src/trait_spec.cp — Supported derive traits, metadata, and prerequisite validation
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/trait_.rs)

import { CpVec } from "cap:collections";

/// All 13 traits supported by `derive-where` (mirrors `Trait` enum in `src/trait_.rs`).
pub enum TraitKind {
    Clone,
    Copy,
    Debug,
    Default,
    Deserialize,
    Eq,
    Hash,
    Ord,
    PartialEq,
    PartialOrd,
    Serialize,
    Zeroize,
    ZeroizeOnDrop,
}

/// Skip groups controlling which traits ignore a skipped field (mirrors `SkipGroup`).
pub enum SkipGroup {
    /// Skips the field in `Debug` formatting.
    Debug,
    /// Skips the field in `PartialEq`, `Eq`, `PartialOrd`, `Ord`, and `Hash`.
    EqHashOrd,
    /// Skips the field in `Zeroize` / `ZeroizeOnDrop`.
    Zeroize,
}

/// Canonical string name of a `SkipGroup`.
pub fn skipGroupName(group: SkipGroup): string {
    match (group) {
        SkipGroup.Debug => return "Debug",
        SkipGroup.EqHashOrd => return "EqHashOrd",
        SkipGroup.Zeroize => return "Zeroize",
    }
}

/// Parses a `SkipGroup` name string (returns `null` if unknown).
pub fn parseSkipGroup(name: string): SkipGroup? {
    if (name == "Debug") {
        return SkipGroup.Debug;
    }
    if (name == "EqHashOrd") {
        return SkipGroup.EqHashOrd;
    }
    if (name == "Zeroize") {
        return SkipGroup.Zeroize;
    }
    return null;
}

/// Returns the canonical Rust trait name for a `TraitKind`.
pub fn traitKindName(kind: TraitKind): string {
    match (kind) {
        TraitKind.Clone => return "Clone",
        TraitKind.Copy => return "Copy",
        TraitKind.Debug => return "Debug",
        TraitKind.Default => return "Default",
        TraitKind.Deserialize => return "Deserialize",
        TraitKind.Eq => return "Eq",
        TraitKind.Hash => return "Hash",
        TraitKind.Ord => return "Ord",
        TraitKind.PartialEq => return "PartialEq",
        TraitKind.PartialOrd => return "PartialOrd",
        TraitKind.Serialize => return "Serialize",
        TraitKind.Zeroize => return "Zeroize",
        TraitKind.ZeroizeOnDrop => return "ZeroizeOnDrop",
    }
}

/// Parses a trait identifier string into a `TraitKind`, or `null` if unrecognized.
pub fn parseTraitKind(name: string): TraitKind? {
    if (name == "Clone") return TraitKind.Clone;
    if (name == "Copy") return TraitKind.Copy;
    if (name == "Debug") return TraitKind.Debug;
    if (name == "Default") return TraitKind.Default;
    if (name == "Deserialize") return TraitKind.Deserialize;
    if (name == "Eq") return TraitKind.Eq;
    if (name == "Hash") return TraitKind.Hash;
    if (name == "Ord") return TraitKind.Ord;
    if (name == "PartialEq") return TraitKind.PartialEq;
    if (name == "PartialOrd") return TraitKind.PartialOrd;
    if (name == "Serialize") return TraitKind.Serialize;
    if (name == "Zeroize") return TraitKind.Zeroize;
    if (name == "ZeroizeOnDrop") return TraitKind.ZeroizeOnDrop;
    return null;
}

/// Returns the fully qualified standard/crate path for a `TraitKind`.
pub fn traitQualifiedPath(kind: TraitKind, zeroize_crate: string, serde_crate: string): string {
    match (kind) {
        TraitKind.Clone => return "::core::clone::Clone",
        TraitKind.Copy => return "::core::marker::Copy",
        TraitKind.Debug => return "::core::fmt::Debug",
        TraitKind.Default => return "::core::default::Default",
        TraitKind.Eq => return "::core::cmp::Eq",
        TraitKind.Hash => return "::core::hash::Hash",
        TraitKind.Ord => return "::core::cmp::Ord",
        TraitKind.PartialEq => return "::core::cmp::PartialEq",
        TraitKind.PartialOrd => return "::core::cmp::PartialOrd",
        TraitKind.Zeroize => {
            if (zeroize_crate.len > 0) {
                return zeroize_crate;
            }
            return "::zeroize::Zeroize";
        },
        TraitKind.ZeroizeOnDrop => {
            if (zeroize_crate.len > 0) {
                return zeroize_crate;
            }
            return "::zeroize::ZeroizeOnDrop";
        },
        TraitKind.Serialize => {
            if (serde_crate.len > 0) {
                return serde_crate;
            }
            return "::serde::Serialize";
        },
        TraitKind.Deserialize => {
            if (serde_crate.len > 0) {
                return serde_crate;
            }
            return "::serde::Deserialize";
        },
    }
}

/// Returns the `SkipGroup` that affects a given `TraitKind`, or `null` if the trait does not support field skipping.
pub fn traitSkipGroup(kind: TraitKind): SkipGroup? {
    match (kind) {
        TraitKind.Debug => return SkipGroup.Debug,
        TraitKind.Eq => return SkipGroup.EqHashOrd,
        TraitKind.Hash => return SkipGroup.EqHashOrd,
        TraitKind.Ord => return SkipGroup.EqHashOrd,
        TraitKind.PartialEq => return SkipGroup.EqHashOrd,
        TraitKind.PartialOrd => return SkipGroup.EqHashOrd,
        TraitKind.Zeroize => return SkipGroup.Zeroize,
        TraitKind.ZeroizeOnDrop => return SkipGroup.Zeroize,
        _ => return null,
    }
}

/// Returns true if the trait supports union items (`Clone` and `Copy` only).
pub fn traitSupportsUnion(kind: TraitKind): bool {
    return kind == TraitKind.Clone || kind == TraitKind.Copy;
}

/// Returns true if the trait requires an `impl` where-bound on generic parameters by default.
pub fn traitNeedsBounds(kind: TraitKind): bool {
    match (kind) {
        TraitKind.ZeroizeOnDrop => return false,
        _ => return true,
    }
}

/// Returns true if the trait is a total-order/total-equality trait incompatible with `incomparable`.
pub fn traitIsTotalOrder(kind: TraitKind): bool {
    return kind == TraitKind.Eq || kind == TraitKind.Ord;
}

/// Returns true if the trait supports `incomparable` variants (`PartialEq` / `PartialOrd`).
pub fn traitSupportsIncomparable(kind: TraitKind): bool {
    return kind == TraitKind.PartialEq || kind == TraitKind.PartialOrd;
}

/// Returns a bitmask bit (`u32`) uniquely identifying each `TraitKind` for fast set operations.
pub fn traitBit(kind: TraitKind): u32 {
    match (kind) {
        TraitKind.Clone => return 1 << 0,
        TraitKind.Copy => return 1 << 1,
        TraitKind.Debug => return 1 << 2,
        TraitKind.Default => return 1 << 3,
        TraitKind.Deserialize => return 1 << 4,
        TraitKind.Eq => return 1 << 5,
        TraitKind.Hash => return 1 << 6,
        TraitKind.Ord => return 1 << 7,
        TraitKind.PartialEq => return 1 << 8,
        TraitKind.PartialOrd => return 1 << 9,
        TraitKind.Serialize => return 1 << 10,
        TraitKind.Zeroize => return 1 << 11,
        TraitKind.ZeroizeOnDrop => return 1 << 12,
    }
}

/// Configuration options for a single derived trait (mirrors `DeriveTrait` in `src/trait_.rs`).
pub struct DeriveTraitSpec {
    pub kind: TraitKind;
    /// Optional custom crate path for `Zeroize(crate = ...)` or `Serialize(crate = ...)`.
    pub custom_crate: string;
    /// For `ZeroizeOnDrop(no_drop)`: emit only the marker trait without generating `impl Drop`.
    pub zeroize_no_drop: bool;
    /// Custom extra bound string for this trait if overridden (e.g., `T: MyTrait`).
    pub custom_bound: string;

    pub static fn simple(kind: TraitKind): DeriveTraitSpec {
        return DeriveTraitSpec {
            kind: kind,
            custom_crate: "",
            zeroize_no_drop: false,
            custom_bound: "",
        };
    }

    pub static fn zeroizeWithCrate(crate_path: string): DeriveTraitSpec {
        return DeriveTraitSpec {
            kind: TraitKind.Zeroize,
            custom_crate: crate_path,
            zeroize_no_drop: false,
            custom_bound: "",
        };
    }

    pub static fn zeroizeOnDrop(no_drop: bool, crate_path: string): DeriveTraitSpec {
        return DeriveTraitSpec {
            kind: TraitKind.ZeroizeOnDrop,
            custom_crate: crate_path,
            zeroize_no_drop: no_drop,
            custom_bound: "",
        };
    }

    pub fn name(): string {
        return traitKindName(_.kind);
    }

    pub fn qualifiedPath(): string {
        if (_.kind == TraitKind.Zeroize || _.kind == TraitKind.ZeroizeOnDrop) {
            return traitQualifiedPath(_.kind, _.custom_crate, "");
        }
        if (_.kind == TraitKind.Serialize || _.kind == TraitKind.Deserialize) {
            return traitQualifiedPath(_.kind, "", _.custom_crate);
        }
        return traitQualifiedPath(_.kind, "", "");
    }
}

/// Compact bitset tracking which traits are requested across all `#[derive_where(...)]` clauses.
pub struct TraitBitSet {
    pub bits: u32;

    pub static fn empty(): TraitBitSet {
        return TraitBitSet { bits: 0 };
    }

    pub fn insert(*_, kind: TraitKind): bool {
        const b = traitBit(kind);
        const already = (_.bits & b) != 0;
        _.bits = _.bits | b;
        return !already;
    }

    pub fn contains(kind: TraitKind): bool {
        return (_.bits & traitBit(kind)) != 0;
    }

    pub fn remove(*_, kind: TraitKind) {
        _.bits = _.bits & ~traitBit(kind);
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn count(): usize {
        let n: usize = 0;
        let v = _.bits;
        while (v != 0) {
            n += (v & 1) as usize;
            v = v >> 1;
        }
        return n;
    }

    pub fn hasAnyEqHashOrd(): bool {
        return _.contains(TraitKind.Eq)
            || _.contains(TraitKind.PartialEq)
            || _.contains(TraitKind.Ord)
            || _.contains(TraitKind.PartialOrd)
            || _.contains(TraitKind.Hash);
    }

    pub fn hasAnyZeroize(): bool {
        return _.contains(TraitKind.Zeroize) || _.contains(TraitKind.ZeroizeOnDrop);
    }

    pub fn hasAnySerde(): bool {
        return _.contains(TraitKind.Serialize) || _.contains(TraitKind.Deserialize);
    }

    pub fn hasAnySkipTarget(group: SkipGroup): bool {
        match (group) {
            SkipGroup.Debug => return _.contains(TraitKind.Debug),
            SkipGroup.EqHashOrd => return _.hasAnyEqHashOrd(),
            SkipGroup.Zeroize => return _.hasAnyZeroize(),
        }
    }
}
