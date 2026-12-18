// packages/utoipa-gen/src/component_schema.cp — Component struct/newtype ToSchema generator and $ref collector
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/component.rs & src/component/schema.rs)

import { CpVec } from "cap:col";
import { TextBuf, strEq } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { SchemaTypeKind, schemaTypeKindName, KnownFormat, knownFormatName, ParsedTypeTree, GenericWrapperKind, resolveTypeName } from "./schema_type.cp";
import { SerdeContainer, SerdeValue } from "./serde_attrs.cp";
import { SchemaFeatures } from "./features_validation.cp";
import { XmlAttr } from "./schema_xml_enum.cp";

/// Structural shape of a schema container.
pub enum StructStyle {
    Named,
    UnnamedNewtype,
    UnnamedTuple,
    Unit,
}

/// Field specification inside a `ComponentSchemaSpec`.
pub struct FieldSpec {
    pub name: string;
    pub type_name: string;
    pub description: string;
    pub serde: SerdeValue;
    pub features: SchemaFeatures;
    pub xml: XmlAttr;

    pub static fn new(name: string, type_name: string): FieldSpec {
        return FieldSpec {
            name: name,
            type_name: type_name,
            description: "",
            serde: SerdeValue.defaults(),
            features: SchemaFeatures.empty(),
            xml: XmlAttr.empty(),
        };
    }

    pub fn deinit(*_) {
        _.features.deinit();
    }

    /// Determines whether this field belongs in the OpenAPI `"required"` array.
    pub fn isRequired(container_default: bool): bool {
        if (ov := _.features.required_override) {
            return ov;
        }
        if (_.serde.is_default || container_default) {
            return false;
        }
        let tree = ParsedTypeTree.parse(_.type_name);
        if (tree.is_option) {
            return false;
        }
        return true;
    }
}

/// Emits the JSON Schema for an arbitrary type expression (handling `Option<T>`, `CpVec<T>`, `HashMap<K,V>`,
/// `Box<T>`, primitives, formats, and `#/components/schemas/Name` `$ref`s), while recording referenced
/// component schema names into `refs_out`.
pub fn emitTypeSchemaJson(
    raw_type: string,
    features: SchemaFeatures,
    refs_out: *CpVec<string>,
    out: *TextBuf,
) {
    let effective_type = raw_type;
    if (features.value_type_override.len > 0) {
        effective_type = features.value_type_override;
    }

    let parsed = ParsedTypeTree.parse(effective_type).unwrapTransparent();

    // Option<T> -> nullable schema of T
    if (parsed.is_option) {
        let inner_feat = SchemaFeatures.empty();
        defer inner_feat.deinit();
        inner_feat.nullable = true;
        inner_feat.title = features.title;
        inner_feat.description = features.description;
        inner_feat.example = features.example;
        inner_feat.default_value = features.default_value;
        inner_feat.format_override = features.format_override;
        inner_feat.read_only = features.read_only;
        inner_feat.write_only = features.write_only;
        inner_feat.deprecated = features.deprecated;
        inner_feat.validation = features.validation;
        emitTypeSchemaJson(parsed.inner_type, inner_feat, refs_out, out);
        return;
    }

    // CpVec<u8> / []u8 -> binary string
    if (parsed.is_binary_vec) {
        out.pushStr("{");
        let prev = false;
        if (features.nullable) {
            out.pushStr("\"type\": [\"string\", \"null\"]");
        } else {
            out.pushStr("\"type\": \"string\"");
        }
        prev = true;
        if (features.format_override == KnownFormat.None) {
            out.pushJsonKvStr("format", "binary", prev);
        }
        features.emitJsonProperties(out, *prev);
        out.pushStr("}");
        return;
    }

    // CpVec<T> / HashSet<T> -> array schema
    if (parsed.is_array) {
        out.pushStr("{");
        let prev = false;
        if (features.nullable) {
            out.pushStr("\"type\": [\"array\", \"null\"]");
        } else {
            out.pushStr("\"type\": \"array\"");
        }
        prev = true;
        out.pushStr(", \"items\": ");
        let item_feat = SchemaFeatures.empty();
        defer item_feat.deinit();
        emitTypeSchemaJson(parsed.inner_type, item_feat, refs_out, out);
        if (parsed.wrapper == GenericWrapperKind.Set && !features.validation.unique_items) {
            out.pushJsonKvBool("uniqueItems", true, prev);
        }
        features.emitJsonProperties(out, *prev);
        out.pushStr("}");
        return;
    }

    // HashMap<K, V> / BTreeMap<K, V> -> object with additionalProperties
    if (parsed.is_map) {
        out.pushStr("{");
        let prev = false;
        if (features.nullable) {
            out.pushStr("\"type\": [\"object\", \"null\"]");
        } else {
            out.pushStr("\"type\": \"object\"");
        }
        prev = true;
        out.pushStr(", \"additionalProperties\": ");
        let val_feat = SchemaFeatures.empty();
        defer val_feat.deinit();
        emitTypeSchemaJson(parsed.map_val_type, val_feat, refs_out, out);
        features.emitJsonProperties(out, *prev);
        out.pushStr("}");
        return;
    }

    // Primitive or Component $ref
    let resolved = resolveTypeName(parsed.raw);
    if (resolved.is_primitive) {
        out.pushStr("{");
        let prev = false;
        if (features.nullable) {
            out.pushStr("\"type\": [");
            out.pushJsonString(schemaTypeKindName(resolved.kind));
            out.pushStr(", \"null\"]");
        } else {
            out.pushStr("\"type\": ");
            out.pushJsonString(schemaTypeKindName(resolved.kind));
        }
        prev = true;
        if (features.format_override == KnownFormat.None && resolved.format != KnownFormat.None) {
            out.pushJsonKvStr("format", knownFormatName(resolved.format), prev);
        }
        if (resolved.is_unsigned && features.validation.minimum == null) {
            out.pushJsonKvI64("minimum", 0, prev);
        }
        features.emitJsonProperties(out, *prev);
        out.pushStr("}");
        return;
    }

    // Component reference: record in refs_out
    recordUniqueRef(refs_out, resolved.ref_name);
    if (features.nullable) {
        out.pushStr("{\"oneOf\": [{\"type\": \"null\"}, {\"$ref\": \"#/components/schemas/");
        out.pushStr(resolved.ref_name);
        out.pushStr("\"}]}");
    } else {
        out.pushStr("{\"$ref\": \"#/components/schemas/");
        out.pushStr(resolved.ref_name);
        out.pushStr("\"}");
    }
}

/// Appends `name` to `refs` if not already present.
pub fn recordUniqueRef(refs: *CpVec<string>, name: string) {
    let i: usize = 0;
    while (i < refs.len) {
        if (strEq(refs.data[i], name)) {
            return;
        }
        i += 1;
    }
    refs.push(name);
}

/// Full struct/newtype component schema specification for `#[derive(ToSchema)]`.
pub struct ComponentSchemaSpec {
    pub name: string;
    pub alias: string;
    pub style: StructStyle;
    pub description: string;
    pub serde: SerdeContainer;
    pub features: SchemaFeatures;
    pub xml: XmlAttr;
    pub fields: CpVec<FieldSpec>;

    pub static fn namedStruct(name: string): ComponentSchemaSpec {
        return ComponentSchemaSpec {
            name: name,
            alias: "",
            style: StructStyle.Named,
            description: "",
            serde: SerdeContainer.defaults(),
            features: SchemaFeatures.empty(),
            xml: XmlAttr.empty(),
            fields: CpVec<FieldSpec>.new(),
        };
    }

    pub static fn newtype(name: string, inner_type: string): ComponentSchemaSpec {
        let s = ComponentSchemaSpec {
            name: name,
            alias: "",
            style: StructStyle.UnnamedNewtype,
            description: "",
            serde: SerdeContainer.defaults(),
            features: SchemaFeatures.empty(),
            xml: XmlAttr.empty(),
            fields: CpVec<FieldSpec>.new(),
        };
        s.fields.push(FieldSpec.new("0", inner_type));
        return s;
    }

    pub fn deinit(*_) {
        _.features.deinit();
        let i: usize = 0;
        while (i < _.fields.len) {
            _.fields.data[i].deinit();
            i += 1;
        }
        _.fields.deinit();
    }

    pub fn schemaName(): string {
        if (_.alias.len > 0) {
            return _.alias;
        }
        return _.name;
    }

    pub fn addField(*_, field: FieldSpec) {
        _.fields.push(field);
    }

    /// Emits the complete OpenAPI 3.1 JSON Schema object for this component into `out`,
    /// collecting all nested `$ref` names into `refs_out`.
    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        * = diags;
        if (_.style == StructStyle.UnnamedNewtype && _.fields.len == 1) {
            emitTypeSchemaJson(_.fields.data[0].type_name, _.features, refs_out, out);
            return;
        }

        if (_.style == StructStyle.Unit) {
            out.pushStr("{\"type\": \"null\"}");
            return;
        }

        out.pushStr("{\"type\": \"object\"");
        let prev = true;
        if (_.description.len > 0 && _.features.description.len == 0) {
            out.pushJsonKvStr("description", _.description, prev);
        }
        _.features.emitJsonProperties(out, *prev);

        if (_.serde.deny_unknown_fields && _.features.additional_properties == null) {
            out.pushJsonKvBool("additionalProperties", false, prev);
        }

        if (!_.xml.isEmpty()) {
            out.pushStr(", \"xml\": ");
            _.xml.emitJson(out);
        }

        // Emit properties
        out.pushStr(", \"properties\": {");
        let name_buf = TextBuf.new();
        defer name_buf.deinit();
        let prop_count: usize = 0;
        let i: usize = 0;
        while (i < _.fields.len) {
            let f = _.fields.data[i];
            if (f.serde.isSkipped() || f.features.ignore) {
                i += 1;
                continue;
            }
            if (prop_count > 0) {
                out.pushStr(", ");
            }
            f.serde.effectiveName(f.name, _.serde.rename_all, *name_buf);
            out.pushJsonString(name_buf.asSlice());
            out.pushStr(": ");
            emitTypeSchemaJson(f.type_name, f.features, refs_out, out);
            prop_count += 1;
            i += 1;
        }
        out.pushStr("}");

        // Emit required array
        let req_count: usize = 0;
        i = 0;
        while (i < _.fields.len) {
            let f = _.fields.data[i];
            if (!f.serde.isSkipped() && !f.features.ignore && f.isRequired(_.serde.is_default)) {
                if (req_count == 0) {
                    out.pushStr(", \"required\": [");
                } else {
                    out.pushStr(", ");
                }
                f.serde.effectiveName(f.name, _.serde.rename_all, *name_buf);
                out.pushJsonString(name_buf.asSlice());
                req_count += 1;
            }
            i += 1;
        }
        if (req_count > 0) {
            out.pushStr("]");
        }
        out.pushStr("}");
    }
}
