// packages/utoipa-gen/src/schema_xml_enum.cp — XML metadata, Discriminator, and Enum schema generation
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/component/schema/{xml,enums,features}.rs)

import { CpVec } from "cap:col";
import { TextBuf, trimAscii, unquote, strEq, splitTopLevel } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { SerdeContainer, SerdeEnumRepr, SerdeValue, applyRenameRule, findAssignPos } from "./serde_attrs.cp";
import { SchemaTypeKind, schemaTypeKindName, resolveTypeName } from "./schema_type.cp";

/// OpenAPI XML object metadata (`src/component/schema/xml.rs::XmlAttr`).
pub struct XmlAttr {
    pub name: string;
    pub namespace: string;
    pub prefix: string;
    pub is_attribute: bool;
    pub is_wrapped: bool;

    pub static fn empty(): XmlAttr {
        return XmlAttr {
            name: "",
            namespace: "",
            prefix: "",
            is_attribute: false,
            is_wrapped: false,
        };
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0 && _.namespace.len == 0 && _.prefix.len == 0 && !_.is_attribute && !_.is_wrapped;
    }

    pub fn parseAttr(*_, attr_body: string, diags: *DiagnosticBag) {
        let parts = splitTopLevel(attr_body, 44);
        defer parts.deinit();
        let i: usize = 0;
        while (i < parts.len) {
            let item = trimAscii(parts.data[i]);
            if (strEq(item, "attribute")) {
                _.is_attribute = true;
            } else if (strEq(item, "wrapped")) {
                _.is_wrapped = true;
            } else if (eq_pos := findAssignPos(item)) {
                let k = trimAscii(item[0..eq_pos]);
                let v = unquote(item[eq_pos + 1..item.len]);
                if (strEq(k, "name")) { _.name = v; }
                else if (strEq(k, "namespace")) { _.namespace = v; }
                else if (strEq(k, "prefix")) { _.prefix = v; }
                else if (strEq(k, "attribute")) { _.is_attribute = strEq(v, "true"); }
                else if (strEq(k, "wrapped")) { _.is_wrapped = strEq(v, "true"); }
                else { diags.pushError(UtoipaErrorCode.InvalidXmlAttribute, k); }
            }
            i += 1;
        }
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.name.len > 0) { out.pushJsonKvStr("name", _.name, prev); prev = true; }
        if (_.namespace.len > 0) { out.pushJsonKvStr("namespace", _.namespace, prev); prev = true; }
        if (_.prefix.len > 0) { out.pushJsonKvStr("prefix", _.prefix, prev); prev = true; }
        if (_.is_attribute) { out.pushJsonKvBool("attribute", true, prev); prev = true; }
        if (_.is_wrapped) { out.pushJsonKvBool("wrapped", true, prev); }
        out.pushStr("}");
    }
}

/// Discriminator mapping entry `(tag_value -> #/components/schemas/Target)`.
pub struct DiscriminatorMapping {
    pub key: string;
    pub schema_ref: string;
}

/// OpenAPI Discriminator object for polymorphic `oneOf`/`anyOf` enum schemas.
pub struct DiscriminatorSpec {
    pub property_name: string;
    pub mappings: CpVec<DiscriminatorMapping>;

    pub static fn new(property_name: string): DiscriminatorSpec {
        return DiscriminatorSpec {
            property_name: property_name,
            mappings: CpVec<DiscriminatorMapping>.new(),
        };
    }

    pub fn deinit(*_) {
        _.mappings.deinit();
    }

    pub fn addMapping(*_, key: string, schema_ref: string) {
        _.mappings.push(DiscriminatorMapping { key: key, schema_ref: schema_ref });
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{\"propertyName\": ");
        out.pushJsonString(_.property_name);
        if (_.mappings.len > 0) {
            out.pushStr(", \"mapping\": {");
            let i: usize = 0;
            while (i < _.mappings.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.mappings.data[i].key);
                out.pushStr(": ");
                out.pushJsonString(_.mappings.data[i].schema_ref);
                i += 1;
            }
            out.pushStr("}");
        }
        out.pushStr("}");
    }
}

/// Shape of an enum variant.
pub enum EnumVariantKind {
    Unit,
    UnnamedSingle,
    NamedFields,
}

/// Field inside a named enum variant.
pub struct VariantFieldSpec {
    pub name: string;
    pub type_name: string;
    pub required: bool;
}

/// Single enum variant specification for `ToSchema` enum codegen.
pub struct EnumVariantSpec {
    pub name: string;
    pub kind: EnumVariantKind;
    pub payload_type: string;
    pub fields: CpVec<VariantFieldSpec>;
    pub serde: SerdeValue;
    pub title: string;
    pub description: string;

    pub static fn unit(name: string): EnumVariantSpec {
        return EnumVariantSpec {
            name: name,
            kind: EnumVariantKind.Unit,
            payload_type: "",
            fields: CpVec<VariantFieldSpec>.new(),
            serde: SerdeValue.defaults(),
            title: "",
            description: "",
        };
    }

    pub static fn unnamed(name: string, payload_type: string): EnumVariantSpec {
        return EnumVariantSpec {
            name: name,
            kind: EnumVariantKind.UnnamedSingle,
            payload_type: payload_type,
            fields: CpVec<VariantFieldSpec>.new(),
            serde: SerdeValue.defaults(),
            title: "",
            description: "",
        };
    }

    pub static fn named(name: string): EnumVariantSpec {
        return EnumVariantSpec {
            name: name,
            kind: EnumVariantKind.NamedFields,
            payload_type: "",
            fields: CpVec<VariantFieldSpec>.new(),
            serde: SerdeValue.defaults(),
            title: "",
            description: "",
        };
    }

    pub fn deinit(*_) {
        _.fields.deinit();
    }

    pub fn addField(*_, name: string, type_name: string, required: bool) {
        _.fields.push(VariantFieldSpec { name: name, type_name: type_name, required: required });
    }
}

/// Complete OpenAPI Enum schema specification supporting plain string enums,
/// externally-tagged, internally-tagged (`tag`), adjacently-tagged (`tag`+`content`), and `untagged` enums.
pub struct EnumSchemaSpec {
    pub name: string;
    pub description: string;
    pub serde: SerdeContainer;
    pub variants: CpVec<EnumVariantSpec>;
    pub discriminator: DiscriminatorSpec?;

    pub static fn new(name: string): EnumSchemaSpec {
        return EnumSchemaSpec {
            name: name,
            description: "",
            serde: SerdeContainer.defaults(),
            variants: CpVec<EnumVariantSpec>.new(),
            discriminator: null,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.variants.len) {
            _.variants.data[i].deinit();
            i += 1;
        }
        _.variants.deinit();
    }

    pub fn addVariant(*_, v: EnumVariantSpec) {
        _.variants.push(v);
    }

    /// Returns true if all non-skipped variants are unit variants (plain enum).
    pub fn isPlainEnum(): bool {
        let i: usize = 0;
        while (i < _.variants.len) {
            if (!_.variants.data[i].serde.isSkipped() && _.variants.data[i].kind != EnumVariantKind.Unit) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Emits the OpenAPI 3.1 JSON Schema for this enum into `out`.
    pub fn emitJson(out: *TextBuf, diags: *DiagnosticBag) {
        if (_.variants.len == 0) {
            diags.pushError(UtoipaErrorCode.EmptyEnumSchema, _.name);
            out.pushStr("{}");
            return;
        }

        let name_buf = TextBuf.new();
        defer name_buf.deinit();

        // Plain unit-only enum -> `{"type": "string", "enum": [...]}`
        if (_.isPlainEnum() && _.serde.enum_repr == SerdeEnumRepr.ExternallyTagged) {
            out.pushStr("{\"type\": \"string\"");
            if (_.description.len > 0) {
                out.pushJsonKvStr("description", _.description, true);
            }
            out.pushStr(", \"enum\": [");
            let emitted: usize = 0;
            let i: usize = 0;
            while (i < _.variants.len) {
                let v = _.variants.data[i];
                if (!v.serde.isSkipped()) {
                    if (emitted > 0) { out.pushStr(", "); }
                    v.serde.effectiveName(v.name, _.serde.rename_all, *name_buf);
                    out.pushJsonString(name_buf.asSlice());
                    emitted += 1;
                }
                i += 1;
            }
            out.pushStr("]}");
            return;
        }

        // Complex / tagged / untagged enum -> `{"oneOf": [...]}`
        out.pushStr("{\"oneOf\": [");
        let emitted: usize = 0;
        let i: usize = 0;
        while (i < _.variants.len) {
            let v = _.variants.data[i];
            if (v.serde.isSkipped()) {
                i += 1;
                continue;
            }
            if (emitted > 0) { out.pushStr(", "); }
            v.serde.effectiveName(v.name, _.serde.rename_all, *name_buf);
            let vname = name_buf.asSlice();

            if (_.serde.enum_repr == SerdeEnumRepr.InternallyTagged) {
                out.pushStr("{\"type\": \"object\", \"properties\": {");
                out.pushJsonString(_.serde.tag_name);
                out.pushStr(": {\"type\": \"string\", \"enum\": [");
                out.pushJsonString(vname);
                out.pushStr("]}");
                if (v.kind == EnumVariantKind.NamedFields) {
                    let fi: usize = 0;
                    while (fi < v.fields.len) {
                        out.pushStr(", ");
                        out.pushJsonString(v.fields.data[fi].name);
                        out.pushStr(": ");
                        emitSimpleTypeRef(v.fields.data[fi].type_name, out);
                        fi += 1;
                    }
                }
                out.pushStr("}, \"required\": [");
                out.pushJsonString(_.serde.tag_name);
                out.pushStr("]}");
            } else if (_.serde.enum_repr == SerdeEnumRepr.AdjacentlyTagged) {
                out.pushStr("{\"type\": \"object\", \"properties\": {");
                out.pushJsonString(_.serde.tag_name);
                out.pushStr(": {\"type\": \"string\", \"enum\": [");
                out.pushJsonString(vname);
                out.pushStr("]}");
                if (v.kind == EnumVariantKind.UnnamedSingle) {
                    out.pushStr(", ");
                    out.pushJsonString(_.serde.content_name);
                    out.pushStr(": ");
                    emitSimpleTypeRef(v.payload_type, out);
                }
                out.pushStr("}, \"required\": [");
                out.pushJsonString(_.serde.tag_name);
                if (v.kind != EnumVariantKind.Unit) {
                    out.pushStr(", ");
                    out.pushJsonString(_.serde.content_name);
                }
                out.pushStr("]}");
            } else if (_.serde.enum_repr == SerdeEnumRepr.Untagged) {
                if (v.kind == EnumVariantKind.Unit) {
                    out.pushStr("{\"type\": \"null\"}");
                } else if (v.kind == EnumVariantKind.UnnamedSingle) {
                    emitSimpleTypeRef(v.payload_type, out);
                } else {
                    out.pushStr("{\"type\": \"object\", \"properties\": {");
                    let fi: usize = 0;
                    while (fi < v.fields.len) {
                        if (fi > 0) { out.pushStr(", "); }
                        out.pushJsonString(v.fields.data[fi].name);
                        out.pushStr(": ");
                        emitSimpleTypeRef(v.fields.data[fi].type_name, out);
                        fi += 1;
                    }
                    out.pushStr("}}");
                }
            } else {
                // Externally tagged
                if (v.kind == EnumVariantKind.Unit) {
                    out.pushStr("{\"type\": \"string\", \"enum\": [");
                    out.pushJsonString(vname);
                    out.pushStr("]}");
                } else if (v.kind == EnumVariantKind.UnnamedSingle) {
                    out.pushStr("{\"type\": \"object\", \"properties\": {");
                    out.pushJsonString(vname);
                    out.pushStr(": ");
                    emitSimpleTypeRef(v.payload_type, out);
                    out.pushStr("}, \"required\": [");
                    out.pushJsonString(vname);
                    out.pushStr("]}");
                } else {
                    out.pushStr("{\"type\": \"object\", \"properties\": {");
                    out.pushJsonString(vname);
                    out.pushStr(": {\"type\": \"object\", \"properties\": {");
                    let fi: usize = 0;
                    while (fi < v.fields.len) {
                        if (fi > 0) { out.pushStr(", "); }
                        out.pushJsonString(v.fields.data[fi].name);
                        out.pushStr(": ");
                        emitSimpleTypeRef(v.fields.data[fi].type_name, out);
                        fi += 1;
                    }
                    out.pushStr("}}}, \"required\": [");
                    out.pushJsonString(vname);
                    out.pushStr("]}");
                }
            }
            emitted += 1;
            i += 1;
        }
        out.pushStr("]");
        if (disc := _.discriminator) {
            out.pushStr(", \"discriminator\": ");
            disc.emitJson(out);
        }
        out.pushStr("}");
    }
}

/// Emits either a primitive JSON Schema `{"type": "..."}` or a `$ref` for `type_name`.
pub fn emitSimpleTypeRef(type_name: string, out: *TextBuf) {
    let resolved = resolveTypeName(type_name);
    if (resolved.is_primitive) {
        out.pushStr("{\"type\": ");
        out.pushJsonString(schemaTypeKindName(resolved.kind));
        out.pushStr("}");
    } else {
        out.pushStr("{\"$ref\": \"#/components/schemas/");
        out.pushStr(resolved.ref_name);
        out.pushStr("\"}");
    }
}
