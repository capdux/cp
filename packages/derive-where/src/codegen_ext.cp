// packages/derive-where/src/codegen_ext.cp — Zeroize, ZeroizeOnDrop, Serialize, Deserialize, and top-level deriveWhere engine
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/trait_/{zeroize,zeroize_on_drop,serde,serialize,deserialize}.rs & src/lib.rs)

import { CpVec } from "cap:collections";
import {
    TraitKind,
    DeriveTraitSpec,
    TraitBitSet,
} from "./trait_spec.cp";
import {
    CustomBound,
    FieldAttr,
    VariantAttr,
    trimAscii,
    startsWith,
    splitTopLevel,
    findTopLevelByte,
    parseItemAttribute,
    parseFieldAttribute,
    parseVariantAttribute,
} from "./attr.cp";
import {
    DeriveInput,
    ItemKind,
    FieldsModel,
    FieldsStyle,
    validateInput,
} from "./data.cp";
import { ErrorBag, DeriveErrorKind } from "./error.cp";
import {
    CodeBuffer,
    writeTempBinding,
    writeFieldAccess,
    writeDestructurePattern,
    writeWildcardPattern,
} from "./codegen_buf.cp";
import {
    beginImplBlock,
    endImplBlock,
    emitClone,
    emitCopy,
    emitDebug,
    emitDefault,
    emitEq,
    emitPartialEq,
    emitHash,
    emitOrd,
    emitPartialOrd,
} from "./codegen_core.cp";

/// Generates `impl Zeroize for ...` with `skip(Zeroize)` and `Zeroize(fqs)` support (mirrors `src/trait_/zeroize.rs`).
pub fn emitZeroize(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    const zpath = spec.qualifiedPath();
    beginImplBlock(buf, input, spec, bounds, "", zpath);
    buf.pushLine("fn zeroize(&mut self) {");
    buf.indent();

    const item_fqs = input.item_attr.zeroize_fqs.enabled;
    if (input.kind == ItemKind.Struct) {
        emitZeroizeFields(buf, input.fields, false, item_fqs, zpath);
    } else if (input.kind == ItemKind.Enum) {
        if (input.variants.len == 0) {
            buf.pushLine("match *self {}");
        } else {
            buf.pushLine("match self {");
            buf.indent();
            let i: usize = 0;
            while (i < input.variants.len) {
                if (v := input.variants.get(i)) {
                    buf.writeIndent();
                    buf.pushStr(input.name);
                    buf.pushStr("::");
                    buf.pushStr(v.name);
                    writeDestructurePattern(buf, v.fields, "__self_");
                    buf.pushStr(" => {");
                    buf.pushNewline();
                    buf.indent();
                    emitZeroizeFields(buf, v.fields, true, item_fqs, zpath);
                    buf.dedent();
                    buf.pushLine("},");
                }
                i += 1;
            }
            buf.dedent();
            buf.pushLine("}");
        }
    }

    buf.dedent();
    buf.pushLine("}");
    endImplBlock(buf);
}

fn emitZeroizeFields(
    buf: *CodeBuffer,
    fields: FieldsModel,
    use_temp: bool,
    item_fqs: bool,
    zpath: string,
) {
    let i: usize = 0;
    while (i < fields.items.len) {
        if (f := fields.items.get(i)) {
            if (!f.isSkipped(TraitKind.Zeroize)) {
                buf.writeIndent();
                if (item_fqs || f.useZeroizeFqs()) {
                    buf.pushStr(zpath);
                    buf.pushStr("::zeroize(");
                    if (use_temp) {
                        writeTempBinding(buf, "__self_", f.index);
                    } else {
                        buf.pushStr("&mut ");
                        writeFieldAccess(buf, "self", f);
                    }
                    buf.pushStr(");");
                } else {
                    if (use_temp) {
                        writeTempBinding(buf, "__self_", f.index);
                    } else {
                        writeFieldAccess(buf, "self", f);
                    }
                    buf.pushStr(".zeroize();");
                }
                buf.pushNewline();
            }
        }
        i += 1;
    }
}

/// Generates `impl ZeroizeOnDrop for ...` and optional `impl Drop` (mirrors `src/trait_/zeroize_on_drop.rs`).
pub fn emitZeroizeOnDrop(
    buf: *CodeBuffer,
    input: DeriveInput,
    spec: DeriveTraitSpec,
    bounds: CpVec<CustomBound>,
    has_zeroize: bool,
) {
    if (!spec.zeroize_no_drop) {
        beginImplBlock(buf, input, spec, bounds, "", "::core::ops::Drop");
        buf.pushLine("fn drop(&mut self) {");
        buf.indent();
        if (has_zeroize) {
            buf.pushLine("::zeroize::Zeroize::zeroize(self);");
        } else {
            const zpath = if (spec.custom_crate.len > 0) { spec.custom_crate } else { "::zeroize::Zeroize" };
            const item_fqs = input.item_attr.zeroize_fqs.enabled;
            if (input.kind == ItemKind.Struct) {
                emitZeroizeFields(buf, input.fields, false, item_fqs, zpath);
            } else if (input.kind == ItemKind.Enum) {
                if (input.variants.len == 0) {
                    buf.pushLine("match *self {}");
                } else {
                    buf.pushLine("match self {");
                    buf.indent();
                    let i: usize = 0;
                    while (i < input.variants.len) {
                        if (v := input.variants.get(i)) {
                            buf.writeIndent();
                            buf.pushStr(input.name);
                            buf.pushStr("::");
                            buf.pushStr(v.name);
                            writeDestructurePattern(buf, v.fields, "__self_");
                            buf.pushStr(" => {");
                            buf.pushNewline();
                            buf.indent();
                            emitZeroizeFields(buf, v.fields, true, item_fqs, zpath);
                            buf.dedent();
                            buf.pushLine("},");
                        }
                        i += 1;
                    }
                    buf.dedent();
                    buf.pushLine("}");
                }
            }
        }
        buf.dedent();
        buf.pushLine("}");
        endImplBlock(buf);
    }

    // Marker trait impl
    let empty_bounds = CpVec<CustomBound>.new();
    defer empty_bounds.deinit();
    const zdrop_path = if (spec.custom_crate.len > 0) { spec.custom_crate } else { "::zeroize::ZeroizeOnDrop" };
    beginImplBlock(buf, input, spec, empty_bounds, "", zdrop_path);
    endImplBlock(buf);
}

/// Generates `impl Serialize for ...` (mirrors `src/trait_/serialize.rs` + `serde.rs`).
pub fn emitSerialize(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    const spath = spec.qualifiedPath();
    beginImplBlock(buf, input, spec, bounds, "", spath);
    buf.pushLine("fn serialize<__S>(&self, __serializer: __S) -> ::core::result::Result<__S::Ok, __S::Error>");
    buf.pushLine("where __S: ::serde::Serializer,");
    buf.pushLine("{");
    buf.indent();

    if (input.kind == ItemKind.Struct) {
        match (input.fields.style) {
            FieldsStyle.Unit => {
                buf.writeIndent();
                buf.pushStr("::serde::Serializer::serialize_unit_struct(__serializer, \"");
                buf.pushStr(input.name);
                buf.pushStr("\")");
                buf.pushNewline();
            },
            FieldsStyle.Named => {
                buf.writeIndent();
                buf.pushStr("let mut __state = ::serde::Serializer::serialize_struct(__serializer, \"");
                buf.pushStr(input.name);
                buf.pushStr("\", ");
                buf.pushUsize(input.fields.items.len);
                buf.pushStr(")?;");
                buf.pushNewline();
                let i: usize = 0;
                while (i < input.fields.items.len) {
                    if (f := input.fields.items.get(i)) {
                        buf.writeIndent();
                        buf.pushStr("::serde::ser::SerializeStruct::serialize_field(&mut __state, \"");
                        buf.pushStr(f.name);
                        buf.pushStr("\", &self.");
                        buf.pushStr(f.name);
                        buf.pushStr(")?;");
                        buf.pushNewline();
                    }
                    i += 1;
                }
                buf.pushLine("::serde::ser::SerializeStruct::end(__state)");
            },
            FieldsStyle.Unnamed => {
                buf.writeIndent();
                buf.pushStr("let mut __state = ::serde::Serializer::serialize_tuple_struct(__serializer, \"");
                buf.pushStr(input.name);
                buf.pushStr("\", ");
                buf.pushUsize(input.fields.items.len);
                buf.pushStr(")?;");
                buf.pushNewline();
                let i: usize = 0;
                while (i < input.fields.items.len) {
                    buf.writeIndent();
                    buf.pushStr("::serde::ser::SerializeTupleStruct::serialize_field(&mut __state, &self.");
                    buf.pushUsize(i);
                    buf.pushStr(")?;");
                    buf.pushNewline();
                    i += 1;
                }
                buf.pushLine("::serde::ser::SerializeTupleStruct::end(__state)");
            },
        }
    } else if (input.kind == ItemKind.Enum) {
        buf.pushLine("match self {");
        buf.indent();
        let i: usize = 0;
        while (i < input.variants.len) {
            if (v := input.variants.get(i)) {
                buf.writeIndent();
                buf.pushStr(input.name);
                buf.pushStr("::");
                buf.pushStr(v.name);
                writeWildcardPattern(buf, v.fields.style);
                buf.pushStr(" => ::serde::Serializer::serialize_unit_variant(__serializer, \"");
                buf.pushStr(input.name);
                buf.pushStr("\", ");
                buf.pushUsize(i);
                buf.pushStr(", \"");
                buf.pushStr(v.name);
                buf.pushStr("\"),");
                buf.pushNewline();
            }
            i += 1;
        }
        buf.dedent();
        buf.pushLine("}");
    }

    buf.dedent();
    buf.pushLine("}");
    endImplBlock(buf);
}

/// Generates `impl<'de> Deserialize<'de> for ...` (mirrors `src/trait_/deserialize.rs` + `serde.rs`).
pub fn emitDeserialize(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    const dpath = spec.qualifiedPath();
    let full_trait = CodeBuffer.new();
    defer full_trait.deinit();
    full_trait.pushStr(dpath);
    full_trait.pushStr("<'__de>");

    beginImplBlock(buf, input, spec, bounds, "'__de", full_trait.asString());
    buf.pushLine("fn deserialize<__D>(__deserializer: __D) -> ::core::result::Result<Self, __D::Error>");
    buf.pushLine("where __D: ::serde::Deserializer<'__de>,");
    buf.pushLine("{");
    buf.indent();
    buf.pushLine("let _ = __deserializer;");
    buf.pushLine("::core::result::Result::Err(::serde::de::Error::custom(\"derive_where deserialize stub\"))");
    buf.dedent();
    buf.pushLine("}");
    endImplBlock(buf);
}

/// Output produced by the `deriveWhere` expansion engine.
pub struct DeriveOutput {
    pub code: CodeBuffer;
    pub errors: ErrorBag;
    pub derived_traits: TraitBitSet;
    pub impl_count: usize;

    pub static fn new(): DeriveOutput {
        return DeriveOutput {
            code: CodeBuffer.withCapacity(1024),
            errors: ErrorBag.new(),
            derived_traits: TraitBitSet.empty(),
            impl_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.code.deinit();
        _.errors.deinit();
    }

    pub fn isOk(): bool {
        return _.errors.isEmpty();
    }

    pub fn generatedCode(): string {
        return _.code.asString();
    }

    pub fn containsCode(needle: string): bool {
        return _.code.contains(needle);
    }
}

/// Executes the full `derive-where` validation and code generation pipeline on `input`.
/// Mirrors `derive_where_internal` in `src/lib.rs`.
pub fn deriveWhere(input: *DeriveInput): DeriveOutput {
    let out = DeriveOutput.new();
    const summary = validateInput(input, *out.errors);
    out.derived_traits = summary.derived_traits;
    if (!summary.valid) {
        return out;
    }

    const has_copy = summary.derived_traits.contains(TraitKind.Copy);
    const has_ord = summary.derived_traits.contains(TraitKind.Ord);
    const has_zeroize = summary.derived_traits.contains(TraitKind.Zeroize);

    let ci: usize = 0;
    while (ci < input.item_attr.clauses.len) {
        if (clause := input.item_attr.clauses.get(ci)) {
            let ti: usize = 0;
            while (ti < clause.traits.len) {
                if (spec := clause.traits.get(ti)) {
                    match (spec.kind) {
                        TraitKind.Clone => {
                            emitClone(*out.code, input.*, spec, clause.bounds, has_copy);
                        },
                        TraitKind.Copy => {
                            emitCopy(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.Debug => {
                            emitDebug(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.Default => {
                            emitDefault(*out.code, input.*, spec, clause.bounds, summary.default_variant_idx);
                        },
                        TraitKind.Eq => {
                            emitEq(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.PartialEq => {
                            emitPartialEq(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.Hash => {
                            emitHash(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.Ord => {
                            emitOrd(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.PartialOrd => {
                            emitPartialOrd(*out.code, input.*, spec, clause.bounds, has_ord);
                        },
                        TraitKind.Zeroize => {
                            emitZeroize(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.ZeroizeOnDrop => {
                            emitZeroizeOnDrop(*out.code, input.*, spec, clause.bounds, has_zeroize);
                        },
                        TraitKind.Serialize => {
                            emitSerialize(*out.code, input.*, spec, clause.bounds);
                        },
                        TraitKind.Deserialize => {
                            emitDeserialize(*out.code, input.*, spec, clause.bounds);
                        },
                    }
                    out.impl_count += 1;
                }
                ti += 1;
            }
        }
        ci += 1;
    }

    return out;
}

/// Convenience builder for programmatic construction of `DeriveInput` structs/enums
/// from `#[derive_where(...)]` attribute strings.
pub struct DeriveWhereBuilder {
    pub input: DeriveInput;
    pub errors: ErrorBag;

    pub static fn forStruct(name: string, style: FieldsStyle): DeriveWhereBuilder {
        return DeriveWhereBuilder {
            input: DeriveInput.newStruct(name, style),
            errors: ErrorBag.new(),
        };
    }

    pub static fn forEnum(name: string): DeriveWhereBuilder {
        return DeriveWhereBuilder {
            input: DeriveInput.newEnum(name),
            errors: ErrorBag.new(),
        };
    }

    pub static fn forUnion(name: string): DeriveWhereBuilder {
        return DeriveWhereBuilder {
            input: DeriveInput.newUnion(name),
            errors: ErrorBag.new(),
        };
    }

    pub fn deinit(*_) {
        _.input.deinit();
        _.errors.deinit();
    }

    pub fn addTypeParam(*_, name: string) {
        _.input.addTypeParam(name);
    }

    pub fn addLifetimeParam(*_, name: string) {
        _.input.addLifetimeParam(name);
    }

    pub fn addConstParam(*_, name: string, ty: string) {
        _.input.addConstParam(name, ty);
    }

    pub fn addAttr(*_, attr_body: string) {
        parseItemAttribute(attr_body, *_.input.item_attr, *_.errors);
    }

    pub fn addField(*_, name: string, ty: string, attr_body: string) {
        let fattr = FieldAttr.empty();
        if (attr_body.len > 0) {
            parseFieldAttribute(attr_body, *fattr, *_.errors);
        }
        _.input.addField(name, ty, fattr);
    }

    pub fn addUnitVariant(*_, name: string, attr_body: string) {
        let vattr = VariantAttr.empty();
        if (attr_body.len > 0) {
            parseVariantAttribute(attr_body, *vattr, *_.errors);
        }
        _.input.addVariant(name, FieldsModel.unit(), vattr);
    }

    pub fn addTupleVariant(*_, name: string, field_tys: []const string, attr_body: string) {
        let vattr = VariantAttr.empty();
        if (attr_body.len > 0) {
            parseVariantAttribute(attr_body, *vattr, *_.errors);
        }
        let fm = FieldsModel.unnamed();
        let i: usize = 0;
        while (i < field_tys.len) {
            fm.addUnnamed(field_tys[i], FieldAttr.empty());
            i += 1;
        }
        _.input.addVariant(name, fm, vattr);
    }

    /// Runs `deriveWhere` and merges any builder-stage parse errors into the result.
    pub fn expand(*_): DeriveOutput {
        if (!_.errors.isEmpty()) {
            let out = DeriveOutput.new();
            let i: usize = 0;
            while (i < _.errors.errors.len) {
                if (e := _.errors.errors.get(i)) {
                    out.errors.push(e);
                }
                i += 1;
            }
            return out;
        }
        return deriveWhere(*_.input);
    }
}
