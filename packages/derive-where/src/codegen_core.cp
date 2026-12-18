// packages/derive-where/src/codegen_core.cp — Code generators for Clone, Copy, Debug, Default, Eq, PartialEq, Hash, Ord, PartialOrd
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/trait_/{clone,copy,debug,default,eq,partial_eq,hash,common_ord,ord,partial_ord}.rs)

import { CpVec } from "cap:collections";
import {
    TraitKind,
    DeriveTraitSpec,
} from "./trait_spec.cp";
import { CustomBound } from "./attr.cp";
import {
    DeriveInput,
    ItemKind,
    FieldsModel,
    FieldsStyle,
    VariantModel,
} from "./data.cp";
import {
    CodeBuffer,
    writeImplGenerics,
    writeTypeGenerics,
    writeWhereClause,
    writeTempBinding,
    writeFieldAccess,
    writeDestructurePattern,
    writeWildcardPattern,
} from "./codegen_buf.cp";

/// Emits the opening `#[automatically_derived] impl<...> Trait for Name<...> where ... {`.
pub fn beginImplBlock(
    buf: *CodeBuffer,
    input: DeriveInput,
    spec: DeriveTraitSpec,
    bounds: CpVec<CustomBound>,
    extra_lifetime: string,
    trait_override: string,
) {
    buf.pushLine("#[automatically_derived]");
    buf.writeIndent();
    buf.pushStr("impl");
    writeImplGenerics(buf, input, extra_lifetime);
    buf.pushStr(" ");
    if (trait_override.len > 0) {
        buf.pushStr(trait_override);
    } else {
        buf.pushStr(spec.qualifiedPath());
    }
    buf.pushStr(" for ");
    buf.pushStr(input.name);
    writeTypeGenerics(buf, input);
    writeWhereClause(buf, input, spec, bounds);
    buf.pushStr(" {");
    buf.pushNewline();
    buf.indent();
}

/// Closes an `impl` block opened by `beginImplBlock`.
pub fn endImplBlock(buf: *CodeBuffer) {
    buf.dedent();
    buf.pushLine("}");
    buf.pushNewline();
}

/// Generates `impl Clone for ...` (mirrors `src/trait_/clone.rs`).
pub fn emitClone(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>, has_copy: bool) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    buf.pushLine("#[inline]");
    buf.pushLine("fn clone(&self) -> Self {");
    buf.indent();

    if (has_copy || input.kind == ItemKind.Union) {
        buf.pushLine("*self");
    } else if (input.kind == ItemKind.Struct) {
        emitCloneFieldsBody(buf, input.name, input.fields, false);
    } else {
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
                    buf.pushStr(" => ");
                    emitCloneVariantExpr(buf, input.name, v);
                    buf.pushStr(",");
                    buf.pushNewline();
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

fn emitCloneFieldsBody(buf: *CodeBuffer, ctor: string, fields: FieldsModel, use_temp: bool) {
    buf.writeIndent();
    buf.pushStr(ctor);
    match (fields.style) {
        FieldsStyle.Unit => {},
        FieldsStyle.Named => {
            buf.pushStr(" { ");
            let i: usize = 0;
            while (i < fields.items.len) {
                if (f := fields.items.get(i)) {
                    if (i > 0) buf.pushStr(", ");
                    buf.pushStr(f.name);
                    buf.pushStr(": ::core::clone::Clone::clone(");
                    if (use_temp) {
                        writeTempBinding(buf, "__self_", f.index);
                    } else {
                        buf.pushStr("&");
                        writeFieldAccess(buf, "self", f);
                    }
                    buf.pushStr(")");
                }
                i += 1;
            }
            buf.pushStr(" }");
        },
        FieldsStyle.Unnamed => {
            buf.pushStr("(");
            let i: usize = 0;
            while (i < fields.items.len) {
                if (f := fields.items.get(i)) {
                    if (i > 0) buf.pushStr(", ");
                    buf.pushStr("::core::clone::Clone::clone(");
                    if (use_temp) {
                        writeTempBinding(buf, "__self_", f.index);
                    } else {
                        buf.pushStr("&");
                        writeFieldAccess(buf, "self", f);
                    }
                    buf.pushStr(")");
                }
                i += 1;
            }
            buf.pushStr(")");
        },
    }
    buf.pushNewline();
}

fn emitCloneVariantExpr(buf: *CodeBuffer, enum_name: string, v: VariantModel) {
    buf.pushStr(enum_name);
    buf.pushStr("::");
    buf.pushStr(v.name);
    match (v.fields.style) {
        FieldsStyle.Unit => {},
        FieldsStyle.Named => {
            buf.pushStr(" { ");
            let i: usize = 0;
            while (i < v.fields.items.len) {
                if (f := v.fields.items.get(i)) {
                    if (i > 0) buf.pushStr(", ");
                    buf.pushStr(f.name);
                    buf.pushStr(": ::core::clone::Clone::clone(");
                    writeTempBinding(buf, "__self_", f.index);
                    buf.pushStr(")");
                }
                i += 1;
            }
            buf.pushStr(" }");
        },
        FieldsStyle.Unnamed => {
            buf.pushStr("(");
            let i: usize = 0;
            while (i < v.fields.items.len) {
                if (f := v.fields.items.get(i)) {
                    if (i > 0) buf.pushStr(", ");
                    buf.pushStr("::core::clone::Clone::clone(");
                    writeTempBinding(buf, "__self_", f.index);
                    buf.pushStr(")");
                }
                i += 1;
            }
            buf.pushStr(")");
        },
    }
}

/// Generates `impl Copy for ...` (mirrors `src/trait_/copy.rs`).
pub fn emitCopy(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    endImplBlock(buf);
}

/// Generates `impl Debug for ...` with `skip(Debug)` support (mirrors `src/trait_/debug.rs`).
pub fn emitDebug(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    buf.pushLine("fn fmt(&self, __f: &mut ::core::fmt::Formatter<'_>) -> ::core::fmt::Result {");
    buf.indent();

    if (input.kind == ItemKind.Struct) {
        emitDebugFields(buf, input.name, input.fields, false);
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
                    emitDebugFields(buf, v.name, v.fields, true);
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

fn emitDebugFields(buf: *CodeBuffer, type_label: string, fields: FieldsModel, use_temp: bool) {
    const active = fields.activeFieldCount(TraitKind.Debug);
    if (fields.style == FieldsStyle.Unit || active == 0) {
        buf.writeIndent();
        buf.pushStr("::core::fmt::Formatter::write_str(__f, \"");
        buf.pushStr(type_label);
        buf.pushStr("\")");
        buf.pushNewline();
        return;
    }

    if (fields.style == FieldsStyle.Named) {
        buf.writeIndent();
        buf.pushStr("let mut __builder = ::core::fmt::Formatter::debug_struct(__f, \"");
        buf.pushStr(type_label);
        buf.pushStr("\");");
        buf.pushNewline();
        let i: usize = 0;
        while (i < fields.items.len) {
            if (f := fields.items.get(i)) {
                if (!f.isSkipped(TraitKind.Debug)) {
                    buf.writeIndent();
                    buf.pushStr("::core::fmt::DebugStruct::field(&mut __builder, \"");
                    buf.pushStr(f.name);
                    buf.pushStr("\", ");
                    if (use_temp) {
                        buf.pushStr("&");
                        writeTempBinding(buf, "__self_", f.index);
                    } else {
                        buf.pushStr("&&");
                        writeFieldAccess(buf, "self", f);
                    }
                    buf.pushStr(");");
                    buf.pushNewline();
                }
            }
            i += 1;
        }
        buf.pushLine("::core::fmt::DebugStruct::finish(&mut __builder)");
    } else {
        buf.writeIndent();
        buf.pushStr("let mut __builder = ::core::fmt::Formatter::debug_tuple(__f, \"");
        buf.pushStr(type_label);
        buf.pushStr("\");");
        buf.pushNewline();
        let i: usize = 0;
        while (i < fields.items.len) {
            if (f := fields.items.get(i)) {
                if (!f.isSkipped(TraitKind.Debug)) {
                    buf.writeIndent();
                    buf.pushStr("::core::fmt::DebugTuple::field(&mut __builder, ");
                    if (use_temp) {
                        buf.pushStr("&");
                        writeTempBinding(buf, "__self_", f.index);
                    } else {
                        buf.pushStr("&&");
                        writeFieldAccess(buf, "self", f);
                    }
                    buf.pushStr(");");
                    buf.pushNewline();
                }
            }
            i += 1;
        }
        buf.pushLine("::core::fmt::DebugTuple::finish(&mut __builder)");
    }
}

/// Generates `impl Default for ...` (mirrors `src/trait_/default.rs`).
pub fn emitDefault(
    buf: *CodeBuffer,
    input: DeriveInput,
    spec: DeriveTraitSpec,
    bounds: CpVec<CustomBound>,
    default_variant_idx: usize?,
) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    buf.pushLine("#[inline]");
    buf.pushLine("fn default() -> Self {");
    buf.indent();

    if (input.kind == ItemKind.Struct) {
        emitDefaultCtor(buf, input.name, input.fields);
    } else if (input.kind == ItemKind.Enum) {
        if (idx := default_variant_idx) {
            if (v := input.variants.get(idx)) {
                buf.writeIndent();
                buf.pushStr(input.name);
                buf.pushStr("::");
                buf.pushStr(v.name);
                emitDefaultFieldArgs(buf, v.fields);
                buf.pushNewline();
            }
        }
    }

    buf.dedent();
    buf.pushLine("}");
    endImplBlock(buf);
}

fn emitDefaultCtor(buf: *CodeBuffer, ctor: string, fields: FieldsModel) {
    buf.writeIndent();
    buf.pushStr(ctor);
    emitDefaultFieldArgs(buf, fields);
    buf.pushNewline();
}

fn emitDefaultFieldArgs(buf: *CodeBuffer, fields: FieldsModel) {
    match (fields.style) {
        FieldsStyle.Unit => {},
        FieldsStyle.Named => {
            buf.pushStr(" { ");
            let i: usize = 0;
            while (i < fields.items.len) {
                if (f := fields.items.get(i)) {
                    if (i > 0) buf.pushStr(", ");
                    buf.pushStr(f.name);
                    buf.pushStr(": ::core::default::Default::default()");
                }
                i += 1;
            }
            buf.pushStr(" }");
        },
        FieldsStyle.Unnamed => {
            buf.pushStr("(");
            let i: usize = 0;
            while (i < fields.items.len) {
                if (i > 0) buf.pushStr(", ");
                buf.pushStr("::core::default::Default::default()");
                i += 1;
            }
            buf.pushStr(")");
        },
    }
}

/// Generates `impl Eq for ...` (mirrors `src/trait_/eq.rs`).
pub fn emitEq(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    endImplBlock(buf);
}

/// Generates `impl PartialEq for ...` with `skip(EqHashOrd)` and `incomparable` support (mirrors `src/trait_/partial_eq.rs`).
pub fn emitPartialEq(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    buf.pushLine("#[inline]");
    buf.pushLine("fn eq(&self, __other: &Self) -> bool {");
    buf.indent();

    if (input.kind == ItemKind.Struct) {
        emitPartialEqFields(buf, input.fields, false);
    } else if (input.kind == ItemKind.Enum) {
        if (input.variants.len == 0) {
            buf.pushLine("match *self {}");
        } else if (input.item_attr.incomparable.incomparable) {
            buf.pushLine("false");
        } else {
            buf.pushLine("match (self, __other) {");
            buf.indent();
            let i: usize = 0;
            while (i < input.variants.len) {
                if (v := input.variants.get(i)) {
                    if (!v.isIncomparable()) {
                        buf.writeIndent();
                        buf.pushStr("(");
                        buf.pushStr(input.name);
                        buf.pushStr("::");
                        buf.pushStr(v.name);
                        writeDestructurePattern(buf, v.fields, "__self_");
                        buf.pushStr(", ");
                        buf.pushStr(input.name);
                        buf.pushStr("::");
                        buf.pushStr(v.name);
                        writeDestructurePattern(buf, v.fields, "__other_");
                        buf.pushStr(") => ");
                        emitPartialEqFieldsInline(buf, v.fields, true);
                        buf.pushStr(",");
                        buf.pushNewline();
                    }
                }
                i += 1;
            }
            buf.pushLine("_ => false,");
            buf.dedent();
            buf.pushLine("}");
        }
    }

    buf.dedent();
    buf.pushLine("}");
    endImplBlock(buf);
}

fn emitPartialEqFields(buf: *CodeBuffer, fields: FieldsModel, use_temp: bool) {
    buf.writeIndent();
    emitPartialEqFieldsInline(buf, fields, use_temp);
    buf.pushNewline();
}

fn emitPartialEqFieldsInline(buf: *CodeBuffer, fields: FieldsModel, use_temp: bool) {
    let emitted: usize = 0;
    let i: usize = 0;
    while (i < fields.items.len) {
        if (f := fields.items.get(i)) {
            if (!f.isSkipped(TraitKind.PartialEq)) {
                if (emitted > 0) {
                    buf.pushStr(" && ");
                }
                buf.pushStr("::core::cmp::PartialEq::eq(");
                if (use_temp) {
                    writeTempBinding(buf, "__self_", f.index);
                    buf.pushStr(", ");
                    writeTempBinding(buf, "__other_", f.index);
                } else {
                    buf.pushStr("&");
                    writeFieldAccess(buf, "self", f);
                    buf.pushStr(", &");
                    writeFieldAccess(buf, "__other", f);
                }
                buf.pushStr(")");
                emitted += 1;
            }
        }
        i += 1;
    }
    if (emitted == 0) {
        buf.pushStr("true");
    }
}

/// Generates `impl Hash for ...` with `skip(EqHashOrd)` support (mirrors `src/trait_/hash.rs`).
pub fn emitHash(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    buf.pushLine("#[inline]");
    buf.pushLine("fn hash<__H: ::core::hash::Hasher>(&self, __state: &mut __H) {");
    buf.indent();

    if (input.kind == ItemKind.Struct) {
        emitHashFields(buf, input.fields, false);
    } else if (input.kind == ItemKind.Enum) {
        if (input.variants.len == 0) {
            buf.pushLine("match *self {}");
        } else {
            buf.pushLine("::core::hash::Hash::hash(&::core::mem::discriminant(self), __state);");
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
                    emitHashFields(buf, v.fields, true);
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

fn emitHashFields(buf: *CodeBuffer, fields: FieldsModel, use_temp: bool) {
    let i: usize = 0;
    while (i < fields.items.len) {
        if (f := fields.items.get(i)) {
            if (!f.isSkipped(TraitKind.Hash)) {
                buf.writeIndent();
                buf.pushStr("::core::hash::Hash::hash(");
                if (use_temp) {
                    writeTempBinding(buf, "__self_", f.index);
                } else {
                    buf.pushStr("&");
                    writeFieldAccess(buf, "self", f);
                }
                buf.pushStr(", __state);");
                buf.pushNewline();
            }
        }
        i += 1;
    }
}

/// Emits helper discriminant integer mapping for `Ord` / `PartialOrd` on enums (mirrors `src/trait_/common_ord.rs`).
fn emitDiscriminantFn(buf: *CodeBuffer, input: DeriveInput) {
    buf.pushLine("let __self_tag: usize = match self {");
    buf.indent();
    let i: usize = 0;
    while (i < input.variants.len) {
        if (v := input.variants.get(i)) {
            buf.writeIndent();
            buf.pushStr(input.name);
            buf.pushStr("::");
            buf.pushStr(v.name);
            writeWildcardPattern(buf, v.fields.style);
            buf.pushStr(" => ");
            buf.pushUsize(i);
            buf.pushStr(",");
            buf.pushNewline();
        }
        i += 1;
    }
    buf.dedent();
    buf.pushLine("};");

    buf.pushLine("let __other_tag: usize = match __other {");
    buf.indent();
    let j: usize = 0;
    while (j < input.variants.len) {
        if (v := input.variants.get(j)) {
            buf.writeIndent();
            buf.pushStr(input.name);
            buf.pushStr("::");
            buf.pushStr(v.name);
            writeWildcardPattern(buf, v.fields.style);
            buf.pushStr(" => ");
            buf.pushUsize(j);
            buf.pushStr(",");
            buf.pushNewline();
        }
        j += 1;
    }
    buf.dedent();
    buf.pushLine("};");
}

/// Generates `impl Ord for ...` (mirrors `src/trait_/ord.rs` + `common_ord.rs`).
pub fn emitOrd(buf: *CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: CpVec<CustomBound>) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    buf.pushLine("#[inline]");
    buf.pushLine("fn cmp(&self, __other: &Self) -> ::core::cmp::Ordering {");
    buf.indent();

    if (input.kind == ItemKind.Struct) {
        emitOrdFields(buf, input.fields, false);
    } else if (input.kind == ItemKind.Enum) {
        if (input.variants.len == 0) {
            buf.pushLine("match *self {}");
        } else {
            emitDiscriminantFn(buf, input);
            buf.pushLine("match ::core::cmp::Ord::cmp(&__self_tag, &__other_tag) {");
            buf.indent();
            buf.pushLine("::core::cmp::Ordering::Equal => match (self, __other) {");
            buf.indent();
            let i: usize = 0;
            while (i < input.variants.len) {
                if (v := input.variants.get(i)) {
                    buf.writeIndent();
                    buf.pushStr("(");
                    buf.pushStr(input.name);
                    buf.pushStr("::");
                    buf.pushStr(v.name);
                    writeDestructurePattern(buf, v.fields, "__self_");
                    buf.pushStr(", ");
                    buf.pushStr(input.name);
                    buf.pushStr("::");
                    buf.pushStr(v.name);
                    writeDestructurePattern(buf, v.fields, "__other_");
                    buf.pushStr(") => {");
                    buf.pushNewline();
                    buf.indent();
                    emitOrdFields(buf, v.fields, true);
                    buf.dedent();
                    buf.pushLine("},");
                }
                i += 1;
            }
            buf.pushLine("_ => ::core::unreachable!(),");
            buf.dedent();
            buf.pushLine("},");
            buf.pushLine("__ord => __ord,");
            buf.dedent();
            buf.pushLine("}");
        }
    }

    buf.dedent();
    buf.pushLine("}");
    endImplBlock(buf);
}

fn emitOrdFields(buf: *CodeBuffer, fields: FieldsModel, use_temp: bool) {
    let i: usize = 0;
    while (i < fields.items.len) {
        if (f := fields.items.get(i)) {
            if (!f.isSkipped(TraitKind.Ord)) {
                buf.writeIndent();
                buf.pushStr("match ::core::cmp::Ord::cmp(");
                if (use_temp) {
                    writeTempBinding(buf, "__self_", f.index);
                    buf.pushStr(", ");
                    writeTempBinding(buf, "__other_", f.index);
                } else {
                    buf.pushStr("&");
                    writeFieldAccess(buf, "self", f);
                    buf.pushStr(", &");
                    writeFieldAccess(buf, "__other", f);
                }
                buf.pushStr(") { ::core::cmp::Ordering::Equal => {}, __ord => return __ord }");
                buf.pushNewline();
            }
        }
        i += 1;
    }
    buf.pushLine("::core::cmp::Ordering::Equal");
}

/// Generates `impl PartialOrd for ...` (mirrors `src/trait_/partial_ord.rs` + `common_ord.rs`).
pub fn emitPartialOrd(
    buf: *CodeBuffer,
    input: DeriveInput,
    spec: DeriveTraitSpec,
    bounds: CpVec<CustomBound>,
    has_ord: bool,
) {
    beginImplBlock(buf, input, spec, bounds, "", "");
    buf.pushLine("#[inline]");
    buf.pushLine("fn partial_cmp(&self, __other: &Self) -> ::core::option::Option<::core::cmp::Ordering> {");
    buf.indent();

    if (has_ord) {
        buf.pushLine("::core::option::Option::Some(::core::cmp::Ord::cmp(self, __other))");
    } else if (input.kind == ItemKind.Struct) {
        emitPartialOrdFields(buf, input.fields, false);
    } else if (input.kind == ItemKind.Enum) {
        if (input.variants.len == 0) {
            buf.pushLine("match *self {}");
        } else if (input.item_attr.incomparable.incomparable) {
            buf.pushLine("::core::option::Option::None");
        } else {
            emitDiscriminantFn(buf, input);
            buf.pushLine("match ::core::cmp::Ord::cmp(&__self_tag, &__other_tag) {");
            buf.indent();
            buf.pushLine("::core::cmp::Ordering::Equal => match (self, __other) {");
            buf.indent();
            let i: usize = 0;
            while (i < input.variants.len) {
                if (v := input.variants.get(i)) {
                    buf.writeIndent();
                    buf.pushStr("(");
                    buf.pushStr(input.name);
                    buf.pushStr("::");
                    buf.pushStr(v.name);
                    writeDestructurePattern(buf, v.fields, "__self_");
                    buf.pushStr(", ");
                    buf.pushStr(input.name);
                    buf.pushStr("::");
                    buf.pushStr(v.name);
                    writeDestructurePattern(buf, v.fields, "__other_");
                    buf.pushStr(") => {");
                    buf.pushNewline();
                    buf.indent();
                    if (v.isIncomparable()) {
                        buf.pushLine("::core::option::Option::None");
                    } else {
                        emitPartialOrdFields(buf, v.fields, true);
                    }
                    buf.dedent();
                    buf.pushLine("},");
                }
                i += 1;
            }
            buf.pushLine("_ => ::core::unreachable!(),");
            buf.dedent();
            buf.pushLine("},");
            buf.pushLine("__ord => ::core::option::Option::Some(__ord),");
            buf.dedent();
            buf.pushLine("}");
        }
    }

    buf.dedent();
    buf.pushLine("}");
    endImplBlock(buf);
}

fn emitPartialOrdFields(buf: *CodeBuffer, fields: FieldsModel, use_temp: bool) {
    let i: usize = 0;
    while (i < fields.items.len) {
        if (f := fields.items.get(i)) {
            if (!f.isSkipped(TraitKind.PartialOrd)) {
                buf.writeIndent();
                buf.pushStr("match ::core::cmp::PartialOrd::partial_cmp(");
                if (use_temp) {
                    writeTempBinding(buf, "__self_", f.index);
                    buf.pushStr(", ");
                    writeTempBinding(buf, "__other_", f.index);
                } else {
                    buf.pushStr("&");
                    writeFieldAccess(buf, "self", f);
                    buf.pushStr(", &");
                    writeFieldAccess(buf, "__other", f);
                }
                buf.pushStr(") { ::core::option::Option::Some(::core::cmp::Ordering::Equal) => {}, __ord => return __ord }");
                buf.pushNewline();
            }
        }
        i += 1;
    }
    buf.pushLine("::core::option::Option::Some(::core::cmp::Ordering::Equal)");
}
