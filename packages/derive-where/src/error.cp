// packages/derive-where/src/error.cp — Diagnostic error types, spans, and error reporting
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/error.rs)

import { CpVec } from "cap:collections";

/// Source byte/line span attached to a `derive-where` diagnostic.
pub struct DiagSpan {
    pub start_line: usize;
    pub start_col: usize;
    pub end_line: usize;
    pub end_col: usize;
    pub label: string;

    pub static fn unknown(): DiagSpan {
        return DiagSpan {
            start_line: 0,
            start_col: 0,
            end_line: 0,
            end_col: 0,
            label: "",
        };
    }

    pub static fn at(line: usize, col: usize, label: string): DiagSpan {
        return DiagSpan {
            start_line: line,
            start_col: col,
            end_line: line,
            end_col: col + 1,
            label: label,
        };
    }

    pub static fn range(start_line: usize, start_col: usize, end_line: usize, end_col: usize, label: string): DiagSpan {
        return DiagSpan {
            start_line: start_line,
            start_col: start_col,
            end_line: end_line,
            end_col: end_col,
            label: label,
        };
    }

    pub fn isKnown(): bool {
        return _.start_line > 0;
    }
}

/// Complete catalog of compile-time diagnostic error kinds from upstream `derive-where/src/error.rs`.
pub enum DeriveErrorKind {
    /// Generic syntax or attribute parse error.
    ParseError,
    /// `#[derive_where(...)]` attribute is empty.
    EmptyAttribute,
    /// Duplicate attribute option specified.
    DuplicateOption,
    /// Unknown option inside `#[derive_where(...)]`.
    UnknownOption,
    /// Unknown trait name specified.
    UnknownTrait,
    /// Duplicate trait specified across `derive_where` attributes.
    DuplicateTrait,
    /// Duplicate generic bound specified for the same trait.
    DuplicateGeneric,
    /// `skip` attribute applied to an item instead of a field or variant.
    SkipOnItem,
    /// `skip_inner` applied to a struct/variant without fields or invalid position.
    InvalidSkipInner,
    /// `skip` group is invalid or unknown (expected `Debug`, `EqHashOrd`, `Zeroize`).
    InvalidSkipGroup,
    /// Duplicate skip group specified on the same field.
    DuplicateSkipGroup,
    /// `skip` specified when no corresponding trait is being derived.
    UnusedSkip,
    /// `default` attribute applied to a struct instead of an enum variant.
    DefaultOnStruct,
    /// `default` attribute applied to more than one enum variant.
    DuplicateDefaultVariant,
    /// `Default` derived on an enum without any `#[derive_where(default)]` variant.
    MissingDefaultVariant,
    /// `Default` derived on an empty (uninhabited) enum.
    DefaultEmptyEnum,
    /// `incomparable` attribute applied where neither `PartialEq` nor `PartialOrd` is derived.
    UnusedIncomparable,
    /// `incomparable` attribute conflicts with `Eq` or `Ord` derivation.
    IncomparableWithTotalOrder,
    /// `incomparable` attribute applied on a struct (only valid on enums or variants).
    IncomparableOnStruct,
    /// `crate = ...` path is invalid or empty.
    InvalidCratePath,
    /// `crate = ...` specified multiple times.
    DuplicateCratePath,
    /// `Zeroize(fqs)` specified when `Zeroize` is not derived.
    UnusedZeroizeFqs,
    /// `Zeroize(crate = ...)` specified with an empty or invalid path.
    InvalidZeroizeCrate,
    /// `ZeroizeOnDrop(no_drop)` specified when `ZeroizeOnDrop` is not derived.
    UnusedZeroizeNoDrop,
    /// `Copy` derived without `Clone`.
    CopyWithoutClone,
    /// `Eq` derived without `PartialEq`.
    EqWithoutPartialEq,
    /// `Ord` derived without `PartialOrd` or `Eq`.
    OrdWithoutPrerequisites,
    /// `Union` items only support a restricted subset of traits (`Clone`, `Copy`).
    UnsupportedUnionTrait,
    /// Custom bound predicate cannot be parsed.
    InvalidCustomBound,
    /// Non-generic item does not need `derive_where` (advisory / strict mode).
    NonGenericItem,
    /// Serde `Serialize` or `Deserialize` requires valid field metadata.
    SerdeBoundError,
    /// Internal invariant violation.
    InternalError,
}

/// Returns the canonical upstream-aligned diagnostic message for a `DeriveErrorKind`.
pub fn errorKindMessage(kind: DeriveErrorKind): string {
    match (kind) {
        DeriveErrorKind.ParseError => return "failed to parse derive_where attribute",
        DeriveErrorKind.EmptyAttribute => return "empty `derive_where` attribute is not allowed",
        DeriveErrorKind.DuplicateOption => return "duplicate option in `derive_where` attribute",
        DeriveErrorKind.UnknownOption => return "unknown option in `derive_where` attribute",
        DeriveErrorKind.UnknownTrait => return "unknown trait in `derive_where` attribute",
        DeriveErrorKind.DuplicateTrait => return "trait specified multiple times in `derive_where`",
        DeriveErrorKind.DuplicateGeneric => return "duplicate generic bound in `derive_where`",
        DeriveErrorKind.SkipOnItem => return "`skip` is only allowed on fields; use `skip_inner` on structs or variants",
        DeriveErrorKind.InvalidSkipInner => return "`skip_inner` is not valid on this item or variant",
        DeriveErrorKind.InvalidSkipGroup => return "unknown skip group; expected `Debug`, `EqHashOrd`, or `Zeroize`",
        DeriveErrorKind.DuplicateSkipGroup => return "duplicate skip group specified on field",
        DeriveErrorKind.UnusedSkip => return "`skip` attribute has no effect because no matching trait is derived",
        DeriveErrorKind.DefaultOnStruct => return "`default` attribute is only allowed on enum variants",
        DeriveErrorKind.DuplicateDefaultVariant => return "only one enum variant may be marked `#[derive_where(default)]`",
        DeriveErrorKind.MissingDefaultVariant => return "deriving `Default` on an enum requires one variant marked `#[derive_where(default)]`",
        DeriveErrorKind.DefaultEmptyEnum => return "cannot derive `Default` on an uninhabited enum with no variants",
        DeriveErrorKind.UnusedIncomparable => return "`incomparable` requires deriving `PartialEq` or `PartialOrd`",
        DeriveErrorKind.IncomparableWithTotalOrder => return "`incomparable` cannot be combined with `Eq` or `Ord`",
        DeriveErrorKind.IncomparableOnStruct => return "`incomparable` is only supported on enums and enum variants",
        DeriveErrorKind.InvalidCratePath => return "invalid `crate = ...` path in `derive_where`",
        DeriveErrorKind.DuplicateCratePath => return "`crate = ...` may only be specified once",
        DeriveErrorKind.UnusedZeroizeFqs => return "`Zeroize(fqs)` requires deriving `Zeroize`",
        DeriveErrorKind.InvalidZeroizeCrate => return "invalid `Zeroize(crate = ...)` path",
        DeriveErrorKind.UnusedZeroizeNoDrop => return "`ZeroizeOnDrop(no_drop)` requires deriving `ZeroizeOnDrop`",
        DeriveErrorKind.CopyWithoutClone => return "deriving `Copy` also requires `Clone`",
        DeriveErrorKind.EqWithoutPartialEq => return "deriving `Eq` also requires `PartialEq`",
        DeriveErrorKind.OrdWithoutPrerequisites => return "deriving `Ord` also requires `Eq` and `PartialOrd`",
        DeriveErrorKind.UnsupportedUnionTrait => return "unions only support deriving `Clone` and `Copy`",
        DeriveErrorKind.InvalidCustomBound => return "invalid custom trait bound syntax",
        DeriveErrorKind.NonGenericItem => return "`derive_where` used on item without generic parameters",
        DeriveErrorKind.SerdeBoundError => return "invalid serde bound specification",
        DeriveErrorKind.InternalError => return "internal derive-where compiler error",
    }
}

/// Returns the short error code string (e.g., `"DW001"`) for a `DeriveErrorKind`.
pub fn errorKindCode(kind: DeriveErrorKind): string {
    match (kind) {
        DeriveErrorKind.ParseError => return "DW001",
        DeriveErrorKind.EmptyAttribute => return "DW002",
        DeriveErrorKind.DuplicateOption => return "DW003",
        DeriveErrorKind.UnknownOption => return "DW004",
        DeriveErrorKind.UnknownTrait => return "DW005",
        DeriveErrorKind.DuplicateTrait => return "DW006",
        DeriveErrorKind.DuplicateGeneric => return "DW007",
        DeriveErrorKind.SkipOnItem => return "DW008",
        DeriveErrorKind.InvalidSkipInner => return "DW009",
        DeriveErrorKind.InvalidSkipGroup => return "DW010",
        DeriveErrorKind.DuplicateSkipGroup => return "DW011",
        DeriveErrorKind.UnusedSkip => return "DW012",
        DeriveErrorKind.DefaultOnStruct => return "DW013",
        DeriveErrorKind.DuplicateDefaultVariant => return "DW014",
        DeriveErrorKind.MissingDefaultVariant => return "DW015",
        DeriveErrorKind.DefaultEmptyEnum => return "DW016",
        DeriveErrorKind.UnusedIncomparable => return "DW017",
        DeriveErrorKind.IncomparableWithTotalOrder => return "DW018",
        DeriveErrorKind.IncomparableOnStruct => return "DW019",
        DeriveErrorKind.InvalidCratePath => return "DW020",
        DeriveErrorKind.DuplicateCratePath => return "DW021",
        DeriveErrorKind.UnusedZeroizeFqs => return "DW022",
        DeriveErrorKind.InvalidZeroizeCrate => return "DW023",
        DeriveErrorKind.UnusedZeroizeNoDrop => return "DW024",
        DeriveErrorKind.CopyWithoutClone => return "DW025",
        DeriveErrorKind.EqWithoutPartialEq => return "DW026",
        DeriveErrorKind.OrdWithoutPrerequisites => return "DW027",
        DeriveErrorKind.UnsupportedUnionTrait => return "DW028",
        DeriveErrorKind.InvalidCustomBound => return "DW029",
        DeriveErrorKind.NonGenericItem => return "DW030",
        DeriveErrorKind.SerdeBoundError => return "DW031",
        DeriveErrorKind.InternalError => return "DW099",
    }
}

/// Structured diagnostic error record produced during attribute parsing, validation, or codegen.
pub struct DeriveError {
    pub kind: DeriveErrorKind;
    pub message: string;
    pub detail: string;
    pub span: DiagSpan;

    pub static fn new(kind: DeriveErrorKind): DeriveError {
        return DeriveError {
            kind: kind,
            message: errorKindMessage(kind),
            detail: "",
            span: DiagSpan.unknown(),
        };
    }

    pub static fn withDetail(kind: DeriveErrorKind, detail: string): DeriveError {
        return DeriveError {
            kind: kind,
            message: errorKindMessage(kind),
            detail: detail,
            span: DiagSpan.unknown(),
        };
    }

    pub static fn atSpan(kind: DeriveErrorKind, detail: string, span: DiagSpan): DeriveError {
        return DeriveError {
            kind: kind,
            message: errorKindMessage(kind),
            detail: detail,
            span: span,
        };
    }

    pub fn code(): string {
        return errorKindCode(_.kind);
    }

    pub fn hasDetail(): bool {
        return _.detail.len > 0;
    }
}

/// Accumulates multiple diagnostics during a `derive-where` expansion pass.
pub struct ErrorBag {
    pub errors: CpVec<DeriveError>;

    pub static fn new(): ErrorBag {
        return ErrorBag {
            errors: CpVec<DeriveError>.new(),
        };
    }

    pub fn deinit(*_) {
        _.errors.deinit();
    }

    pub fn push(*_, err: DeriveError) {
        _.errors.push(err);
    }

    pub fn pushKind(*_, kind: DeriveErrorKind, detail: string) {
        _.errors.push(DeriveError.withDetail(kind, detail));
    }

    pub fn isEmpty(): bool {
        return _.errors.len == 0;
    }

    pub fn len(): usize {
        return _.errors.len;
    }

    pub fn first(): DeriveError? {
        if (_.errors.len == 0) {
            return null;
        }
        return _.errors.get(0);
    }

    pub fn hasKind(kind: DeriveErrorKind): bool {
        let i: usize = 0;
        while (i < _.errors.len) {
            if (e := _.errors.get(i)) {
                if (e.kind == kind) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    pub fn clear(*_) {
        _.errors.clear();
    }
}
