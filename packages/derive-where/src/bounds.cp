// packages/derive-where/src/bounds.cp — Generic parameter inference, bound deduplication, and Serde bound synthesis
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/attr/item.rs bound resolution & src/trait_/serde.rs)

import { CpVec } from "cap:collections";
import { DeriveInput, GenericParamKind, ItemKind, FieldsModel } from "./data.cp";
import { CustomBound, trimAscii, startsWith } from "./attr.cp";
import { TraitKind, DeriveTraitSpec } from "./trait_spec.cp";
import { CodeBuffer } from "./codegen_buf.cp";

/// Analysis result describing how a generic type parameter is used in an item's fields.
pub struct GenericUsage {
    pub param_name: string;
    pub used_in_fields: bool;
    pub only_in_phantom_data: bool;
    pub mention_count: usize;
}

/// Checks whether `needle` appears as a whole identifier token inside `haystack`.
pub fn containsIdent(haystack: string, needle: string): bool {
    if (needle.len == 0 || needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        let j: usize = 0;
        let ok = true;
        while (j < needle.len) {
            if (haystack[i + j] != needle[j]) {
                ok = false;
                break;
            }
            j += 1;
        }
        if (ok) {
            let left_ok = true;
            if (i > 0) {
                const lb = haystack[i - 1];
                if ((lb >= 65 && lb <= 90) || (lb >= 97 && lb <= 122) || (lb >= 48 && lb <= 57) || lb == 95) {
                    left_ok = false;
                }
            }
            let right_ok = true;
            if (i + needle.len < haystack.len) {
                const rb = haystack[i + needle.len];
                if ((rb >= 65 && rb <= 90) || (rb >= 97 && rb <= 122) || (rb >= 48 && rb <= 57) || rb == 95) {
                    right_ok = false;
                }
            }
            if (left_ok && right_ok) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

/// Returns true if a field type expression is a `PhantomData<...>` marker wrapper.
pub fn isPhantomDataType(ty: string): bool {
    const t = trimAscii(ty);
    if (startsWith(t, "PhantomData<") || startsWith(t, "core::marker::PhantomData<") || startsWith(t, "::core::marker::PhantomData<") || startsWith(t, "std::marker::PhantomData<")) {
        return true;
    }
    return false;
}

/// Scans `fields` to count mentions of `param_name` inside normal vs `PhantomData` fields.
fn scanFieldsForParam(fields: FieldsModel, param_name: string, total_out: *usize, non_phantom_out: *usize) {
    let i: usize = 0;
    while (i < fields.items.len) {
        if (f := fields.items.get(i)) {
            if (containsIdent(f.ty, param_name)) {
                total_out.* += 1;
                if (!isPhantomDataType(f.ty)) {
                    non_phantom_out.* += 1;
                }
            }
        }
        i += 1;
    }
}

/// Analyzes all type parameters of `input` to identify which are phantom-only vs actively used.
pub fn analyzeGenericUsage(input: DeriveInput): CpVec<GenericUsage> {
    let results = CpVec<GenericUsage>.new();
    let i: usize = 0;
    while (i < input.generics.len) {
        if (g := input.generics.get(i)) {
            if (g.kind == GenericParamKind.Type) {
                let total: usize = 0;
                let non_phantom: usize = 0;
                if (input.kind == ItemKind.Enum) {
                    let vi: usize = 0;
                    while (vi < input.variants.len) {
                        if (v := input.variants.get(vi)) {
                            scanFieldsForParam(v.fields, g.name, *total, *non_phantom);
                        }
                        vi += 1;
                    }
                } else {
                    scanFieldsForParam(input.fields, g.name, *total, *non_phantom);
                }
                results.push(GenericUsage {
                    param_name: g.name,
                    used_in_fields: total > 0,
                    only_in_phantom_data: total > 0 && non_phantom == 0,
                    mention_count: total,
                });
            }
        }
        i += 1;
    }
    return results;
}

/// Deduplicates a list of `CustomBound` predicates while preserving order.
pub struct BoundSet {
    pub bounds: CpVec<CustomBound>;

    pub static fn new(): BoundSet {
        return BoundSet {
            bounds: CpVec<CustomBound>.new(),
        };
    }

    pub fn deinit(*_) {
        _.bounds.deinit();
    }

    pub fn contains(target: string, explicit_bound: string): bool {
        let i: usize = 0;
        while (i < _.bounds.len) {
            if (b := _.bounds.get(i)) {
                if (b.target == target && b.explicit_bound == explicit_bound) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    /// Inserts a bound if not already present. Returns `true` if newly inserted.
    pub fn insert(*_, bound: CustomBound): bool {
        if (_.contains(bound.target, bound.explicit_bound)) {
            return false;
        }
        _.bounds.push(bound);
        return true;
    }

    pub fn len(): usize {
        return _.bounds.len;
    }

    pub fn isEmpty(): bool {
        return _.bounds.len == 0;
    }

    /// Renders a comma-separated Serde bound string suitable for `#[serde(bound = "...")]`.
    pub fn formatSerdeBoundAttr(spec: DeriveTraitSpec): CodeBuffer {
        let buf = CodeBuffer.new();
        const qpath = spec.qualifiedPath();
        let i: usize = 0;
        while (i < _.bounds.len) {
            if (b := _.bounds.get(i)) {
                if (i > 0) {
                    buf.pushStr(", ");
                }
                buf.pushStr(b.target);
                buf.pushStr(": ");
                if (b.hasExplicitBound()) {
                    buf.pushStr(b.explicit_bound);
                } else {
                    buf.pushStr(qpath);
                }
            }
            i += 1;
        }
        return buf;
    }
}

/// Infers minimal recommended bounds for `input` by excluding type parameters that appear
/// exclusively inside `PhantomData<T>` markers (the primary motivating use-case of `derive-where`).
pub fn inferMinimalBounds(input: DeriveInput): BoundSet {
    let set = BoundSet.new();
    let usage = analyzeGenericUsage(input);
    defer usage.deinit();

    let i: usize = 0;
    while (i < usage.len) {
        if (u := usage.get(i)) {
            if (u.used_in_fields && !u.only_in_phantom_data) {
                * = set.insert(CustomBound.forType(u.param_name));
            }
        }
        i += 1;
    }
    return set;
}

/// Checks whether a `DeriveInput` has at least one generic parameter that is phantom-only.
pub fn hasPhantomOnlyGenerics(input: DeriveInput): bool {
    let usage = analyzeGenericUsage(input);
    defer usage.deinit();
    let i: usize = 0;
    while (i < usage.len) {
        if (u := usage.get(i)) {
            if (u.only_in_phantom_data) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

/// Computes a concise diagnostic summary of inferred vs explicit bounds for an item.
pub struct BoundAudit {
    pub total_type_params: usize;
    pub active_type_params: usize;
    pub phantom_only_params: usize;
    pub unused_params: usize;
}

pub fn auditItemBounds(input: DeriveInput): BoundAudit {
    let usage = analyzeGenericUsage(input);
    defer usage.deinit();
    let total: usize = 0;
    let active: usize = 0;
    let phantom: usize = 0;
    let unused: usize = 0;

    let i: usize = 0;
    while (i < usage.len) {
        if (u := usage.get(i)) {
            total += 1;
            if (!u.used_in_fields) {
                unused += 1;
            } else if (u.only_in_phantom_data) {
                phantom += 1;
            } else {
                active += 1;
            }
        }
        i += 1;
    }
    return BoundAudit {
        total_type_params: total,
        active_type_params: active,
        phantom_only_params: phantom,
        unused_params: unused,
    };
}
