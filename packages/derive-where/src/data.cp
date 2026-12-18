// packages/derive-where/src/data.cp — AST item/variant/field models and semantic input validation
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/data.rs, src/data/field.rs, src/data/fields.rs, src/item.rs, src/input.rs)

import { CpVec } from "cap:collections";
import {
    TraitKind,
    SkipGroup,
    TraitBitSet,
    DeriveTraitSpec,
    traitSupportsUnion,
    traitIsTotalOrder,
    traitSupportsIncomparable,
} from "./trait_spec.cp";
import {
    FieldAttr,
    VariantAttr,
    ItemAttr,
    SkipAttr,
    CustomBound,
    DeriveWhereClause,
} from "./attr.cp";
import { DeriveErrorKind, ErrorBag } from "./error.cp";

/// Field layout style of a struct or enum variant (mirrors `syn::Fields`).
pub enum FieldsStyle {
    /// Named fields: `struct Foo { a: T, b: U }`.
    Named,
    /// Tuple fields: `struct Foo(T, U)`.
    Unnamed,
    /// Unit struct or unit variant: `struct Foo;`.
    Unit,
}

/// Top-level item kind (mirrors `Item` in `src/item.rs`).
pub enum ItemKind {
    Struct,
    Enum,
    Union,
}

/// Generic parameter kind (type, lifetime, or const).
pub enum GenericParamKind {
    Type,
    Lifetime,
    Const,
}

/// Generic parameter declaration on the target item (e.g., `T`, `'a`, `const N: usize`).
pub struct GenericParam {
    pub kind: GenericParamKind;
    pub name: string;
    /// Optional declaration constraint (e.g., `usize` for `const N: usize`, or `Clone` for `T: Clone`).
    pub constraint: string;

    pub static fn typeParam(name: string): GenericParam {
        return GenericParam {
            kind: GenericParamKind.Type,
            name: name,
            constraint: "",
        };
    }

    pub static fn lifetimeParam(name: string): GenericParam {
        return GenericParam {
            kind: GenericParamKind.Lifetime,
            name: name,
            constraint: "",
        };
    }

    pub static fn constParam(name: string, ty: string): GenericParam {
        return GenericParam {
            kind: GenericParamKind.Const,
            name: name,
            constraint: ty,
        };
    }
}

/// Single field in a struct, union, or enum variant (mirrors `src/data/field.rs`).
pub struct FieldModel {
    /// Zero-based field index.
    pub index: usize;
    /// Field name (empty for tuple fields).
    pub name: string;
    /// Field type expression string (e.g., `"T"`, `"Vec<U>"`, `"PhantomData<T>"`).
    pub ty: string;
    /// Parsed `#[derive_where(...)]` attributes on this field.
    pub attr: FieldAttr;
    /// Effective skip mask combining item/variant `skip_inner` and field-level `skip`.
    pub effective_skip: SkipAttr;

    pub static fn named(index: usize, name: string, ty: string): FieldModel {
        return FieldModel {
            index: index,
            name: name,
            ty: ty,
            attr: FieldAttr.empty(),
            effective_skip: SkipAttr.none(),
        };
    }

    pub static fn unnamed(index: usize, ty: string): FieldModel {
        return FieldModel {
            index: index,
            name: "",
            ty: ty,
            attr: FieldAttr.empty(),
            effective_skip: SkipAttr.none(),
        };
    }

    pub fn isNamed(): bool {
        return _.name.len > 0;
    }

    /// Returns true if this field is skipped for the specified `TraitKind`.
    pub fn isSkipped(kind: TraitKind): bool {
        return _.effective_skip.skipsTrait(kind) || _.attr.skipsTrait(kind);
    }

    /// Returns true if `Zeroize(fqs)` is active on this field.
    pub fn useZeroizeFqs(): bool {
        return _.attr.useZeroizeFqs();
    }
}

/// Collection of fields belonging to a struct, union, or enum variant (mirrors `src/data/fields.rs`).
pub struct FieldsModel {
    pub style: FieldsStyle;
    pub items: CpVec<FieldModel>;

    pub static fn unit(): FieldsModel {
        return FieldsModel {
            style: FieldsStyle.Unit,
            items: CpVec<FieldModel>.new(),
        };
    }

    pub static fn named(): FieldsModel {
        return FieldsModel {
            style: FieldsStyle.Named,
            items: CpVec<FieldModel>.new(),
        };
    }

    pub static fn unnamed(): FieldsModel {
        return FieldsModel {
            style: FieldsStyle.Unnamed,
            items: CpVec<FieldModel>.new(),
        };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn addNamed(*_, name: string, ty: string, attr: FieldAttr) {
        const idx = _.items.len;
        let f = FieldModel.named(idx, name, ty);
        f.attr = attr;
        f.effective_skip = attr.skip;
        _.items.push(f);
    }

    pub fn addUnnamed(*_, ty: string, attr: FieldAttr) {
        const idx = _.items.len;
        let f = FieldModel.unnamed(idx, ty);
        f.attr = attr;
        f.effective_skip = attr.skip;
        _.items.push(f);
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    /// Counts how many fields are NOT skipped for `kind`.
    pub fn activeFieldCount(kind: TraitKind): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.items.len) {
            if (f := _.items.get(i)) {
                if (!f.isSkipped(kind)) {
                    count += 1;
                }
            }
            i += 1;
        }
        return count;
    }

    /// Propagates an enclosing `skip_inner` attribute onto all fields.
    pub fn applySkipInner(*_, skip_inner: SkipAttr) {
        if (skip_inner.isEmpty()) {
            return;
        }
        let i: usize = 0;
        while (i < _.items.len) {
            if (f := _.items.getMut(i)) {
                f.effective_skip.merge(skip_inner);
            }
            i += 1;
        }
    }
}

/// Single variant in an `enum` item (mirrors `Data` variant entry in `src/data.rs`).
pub struct VariantModel {
    pub index: usize;
    pub name: string;
    pub fields: FieldsModel;
    pub attr: VariantAttr;
    /// Optional explicit discriminant expression (e.g., `"0"`, `"10"`).
    pub discriminant: string;

    pub static fn new(index: usize, name: string, fields: FieldsModel, attr: VariantAttr): VariantModel {
        return VariantModel {
            index: index,
            name: name,
            fields: fields,
            attr: attr,
            discriminant: "",
        };
    }

    pub fn deinit(*_) {
        _.fields.deinit();
    }

    pub fn isDefault(): bool {
        return _.attr.isDefault();
    }

    pub fn isIncomparable(): bool {
        return _.attr.isIncomparable();
    }

    pub fn isUnit(): bool {
        return _.fields.style == FieldsStyle.Unit || _.fields.isEmpty();
    }

    pub fn hasExplicitDiscriminant(): bool {
        return _.discriminant.len > 0;
    }
}

/// Complete input AST passed to the `derive-where` expansion engine (mirrors `Input` in `src/input.rs`).
pub struct DeriveInput {
    pub name: string;
    pub kind: ItemKind;
    pub generics: CpVec<GenericParam>;
    pub existing_where: CpVec<string>;
    pub item_attr: ItemAttr;
    /// Fields when `kind` is `Struct` or `Union`.
    pub fields: FieldsModel;
    /// Variants when `kind` is `Enum`.
    pub variants: CpVec<VariantModel>;
    /// Optional `#[repr(...)]` attribute (e.g., `"u8"`, `"C"`), used for enum discriminant handling.
    pub repr: string;

    pub static fn newStruct(name: string, style: FieldsStyle): DeriveInput {
        return DeriveInput {
            name: name,
            kind: ItemKind.Struct,
            generics: CpVec<GenericParam>.new(),
            existing_where: CpVec<string>.new(),
            item_attr: ItemAttr.new(),
            fields: FieldsModel { style: style, items: CpVec<FieldModel>.new() },
            variants: CpVec<VariantModel>.new(),
            repr: "",
        };
    }

    pub static fn newEnum(name: string): DeriveInput {
        return DeriveInput {
            name: name,
            kind: ItemKind.Enum,
            generics: CpVec<GenericParam>.new(),
            existing_where: CpVec<string>.new(),
            item_attr: ItemAttr.new(),
            fields: FieldsModel.unit(),
            variants: CpVec<VariantModel>.new(),
            repr: "",
        };
    }

    pub static fn newUnion(name: string): DeriveInput {
        return DeriveInput {
            name: name,
            kind: ItemKind.Union,
            generics: CpVec<GenericParam>.new(),
            existing_where: CpVec<string>.new(),
            item_attr: ItemAttr.new(),
            fields: FieldsModel.named(),
            variants: CpVec<VariantModel>.new(),
            repr: "",
        };
    }

    pub fn deinit(*_) {
        _.generics.deinit();
        _.existing_where.deinit();
        _.item_attr.deinit();
        _.fields.deinit();
        while (_.variants.len > 0) {
            const last = _.variants.len - 1;
            if (v := _.variants.getMut(last)) {
                v.deinit();
            }
            * = _.variants.pop();
        }
        _.variants.deinit();
    }

    pub fn addTypeParam(*_, name: string) {
        _.generics.push(GenericParam.typeParam(name));
    }

    pub fn addLifetimeParam(*_, name: string) {
        _.generics.push(GenericParam.lifetimeParam(name));
    }

    pub fn addConstParam(*_, name: string, ty: string) {
        _.generics.push(GenericParam.constParam(name, ty));
    }

    pub fn addWherePredicate(*_, pred: string) {
        _.existing_where.push(pred);
    }

    pub fn addField(*_, name: string, ty: string, attr: FieldAttr) {
        if (_.fields.style == FieldsStyle.Named) {
            _.fields.addNamed(name, ty, attr);
        } else {
            _.fields.addUnnamed(ty, attr);
        }
    }

    pub fn addVariant(*_, name: string, fields: FieldsModel, attr: VariantAttr) {
        const idx = _.variants.len;
        _.variants.push(VariantModel.new(idx, name, fields, attr));
    }

    pub fn hasGenerics(): bool {
        return _.generics.len > 0;
    }

    pub fn isEnum(): bool {
        return _.kind == ItemKind.Enum;
    }

    pub fn isStruct(): bool {
        return _.kind == ItemKind.Struct;
    }

    pub fn isUnion(): bool {
        return _.kind == ItemKind.Union;
    }

    /// Returns true if all enum variants are unit variants (C-like enum).
    pub fn isUnitOnlyEnum(): bool {
        if (_.kind != ItemKind.Enum) {
            return false;
        }
        let i: usize = 0;
        while (i < _.variants.len) {
            if (v := _.variants.get(i)) {
                if (!v.isUnit()) {
                    return false;
                }
            }
            i += 1;
        }
        return true;
    }

    /// Returns true if any variant (or the enum itself) is marked `incomparable`.
    pub fn hasAnyIncomparable(): bool {
        if (_.item_attr.incomparable.incomparable) {
            return true;
        }
        let i: usize = 0;
        while (i < _.variants.len) {
            if (v := _.variants.get(i)) {
                if (v.isIncomparable()) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    /// Returns the index of the single variant marked `#[derive_where(default)]`, if any.
    pub fn defaultVariantIndex(): usize? {
        let i: usize = 0;
        while (i < _.variants.len) {
            if (v := _.variants.get(i)) {
                if (v.isDefault()) {
                    return i;
                }
            }
            i += 1;
        }
        return null;
    }
}

/// Summary of validated traits and resolved attributes ready for code generation.
pub struct ValidationSummary {
    pub derived_traits: TraitBitSet;
    pub default_variant_idx: usize?;
    pub has_incomparable: bool;
    pub any_zeroize_fqs: bool;
    pub valid: bool;
}

/// Validates a `DeriveInput` against all upstream `derive-where` semantic rules,
/// propagating `skip_inner` and populating `errors`.
pub fn validateInput(input: *DeriveInput, errors: *ErrorBag): ValidationSummary {
    let traits = TraitBitSet.empty();

    // 1. Collect all traits across clauses & detect duplicates / union restrictions
    let ci: usize = 0;
    while (ci < input.item_attr.clauses.len) {
        if (clause := input.item_attr.clauses.get(ci)) {
            let ti: usize = 0;
            while (ti < clause.traits.len) {
                if (spec := clause.traits.get(ti)) {
                    if (!traits.insert(spec.kind)) {
                        errors.pushKind(DeriveErrorKind.DuplicateTrait, spec.name());
                    }
                    if (input.kind == ItemKind.Union && !traitSupportsUnion(spec.kind)) {
                        errors.pushKind(DeriveErrorKind.UnsupportedUnionTrait, spec.name());
                    }
                }
                ti += 1;
            }
        }
        ci += 1;
    }

    if (traits.isEmpty()) {
        errors.pushKind(DeriveErrorKind.EmptyAttribute, input.name);
    }

    // 2. Prerequisite trait checks (Copy->Clone, Eq->PartialEq, Ord->Eq+PartialOrd)
    if (traits.contains(TraitKind.Copy) && !traits.contains(TraitKind.Clone)) {
        errors.pushKind(DeriveErrorKind.CopyWithoutClone, input.name);
    }
    if (traits.contains(TraitKind.Eq) && !traits.contains(TraitKind.PartialEq)) {
        errors.pushKind(DeriveErrorKind.EqWithoutPartialEq, input.name);
    }
    if (traits.contains(TraitKind.Ord) && (!traits.contains(TraitKind.Eq) || !traits.contains(TraitKind.PartialOrd))) {
        errors.pushKind(DeriveErrorKind.OrdWithoutPrerequisites, input.name);
    }

    // 3. Propagate item-level skip_inner to struct fields / enum variants
    if (!input.item_attr.skip_inner.isEmpty()) {
        if (input.kind == ItemKind.Struct) {
            input.fields.applySkipInner(input.item_attr.skip_inner);
        } else if (input.kind == ItemKind.Enum) {
            let vi: usize = 0;
            while (vi < input.variants.len) {
                if (v := input.variants.getMut(vi)) {
                    v.fields.applySkipInner(input.item_attr.skip_inner);
                }
                vi += 1;
            }
        } else {
            errors.pushKind(DeriveErrorKind.InvalidSkipInner, input.name);
        }
    }

    // 4. Propagate variant-level skip_inner and validate default / incomparable
    let default_idx: usize? = null;
    let default_count: usize = 0;
    let any_incomp = input.item_attr.incomparable.incomparable;
    let any_fqs = input.item_attr.zeroize_fqs.enabled;

    if (input.kind == ItemKind.Struct && input.item_attr.incomparable.incomparable) {
        errors.pushKind(DeriveErrorKind.IncomparableOnStruct, input.name);
    }

    if (input.kind == ItemKind.Enum) {
        let vi: usize = 0;
        while (vi < input.variants.len) {
            if (v := input.variants.getMut(vi)) {
                if (!v.attr.skip_inner.isEmpty()) {
                    v.fields.applySkipInner(v.attr.skip_inner);
                }
                if (v.isDefault()) {
                    default_count += 1;
                    default_idx = vi;
                }
                if (v.isIncomparable()) {
                    any_incomp = true;
                }
                // Check field-level zeroize_fqs
                let fi: usize = 0;
                while (fi < v.fields.items.len) {
                    if (f := v.fields.items.get(fi)) {
                        if (f.useZeroizeFqs()) {
                            any_fqs = true;
                        }
                    }
                    fi += 1;
                }
            }
            vi += 1;
        }
    } else {
        let fi: usize = 0;
        while (fi < input.fields.items.len) {
            if (f := input.fields.items.get(fi)) {
                if (f.useZeroizeFqs()) {
                    any_fqs = true;
                }
            }
            fi += 1;
        }
    }

    // 5. Default validation for enums
    if (traits.contains(TraitKind.Default) && input.kind == ItemKind.Enum) {
        if (input.variants.len == 0) {
            errors.pushKind(DeriveErrorKind.DefaultEmptyEnum, input.name);
        } else if (default_count == 0) {
            errors.pushKind(DeriveErrorKind.MissingDefaultVariant, input.name);
        } else if (default_count > 1) {
            errors.pushKind(DeriveErrorKind.DuplicateDefaultVariant, input.name);
        }
    } else if (default_count > 1) {
        errors.pushKind(DeriveErrorKind.DuplicateDefaultVariant, input.name);
    }

    // 6. Incomparable validation
    if (any_incomp) {
        if (!traits.contains(TraitKind.PartialEq) && !traits.contains(TraitKind.PartialOrd)) {
            errors.pushKind(DeriveErrorKind.UnusedIncomparable, input.name);
        }
        if (traits.contains(TraitKind.Eq) || traits.contains(TraitKind.Ord)) {
            errors.pushKind(DeriveErrorKind.IncomparableWithTotalOrder, input.name);
        }
    }

    // 7. Zeroize(fqs) validation
    if (any_fqs && !traits.hasAnyZeroize()) {
        errors.pushKind(DeriveErrorKind.UnusedZeroizeFqs, input.name);
    }

    return ValidationSummary {
        derived_traits: traits,
        default_variant_idx: default_idx,
        has_incomparable: any_incomp,
        any_zeroize_fqs: any_fqs,
        valid: errors.isEmpty(),
    };
}
