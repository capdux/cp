// packages/utoipa-gen/src/codegen_client_models.cp — OpenAPI-to-CP & TypeScript model & client emitter
// Generates strongly-typed CP structs, enums, and HTTP client stubs from utoipa-gen schemas & operations

import { Vec } from "cap:collections";
import { TextBuf, strEq, convertToPascalCase, convertToCamelCase, convertToSnakeCase } from "./text_buf.cp";
import { SchemaTypeKind, KnownFormat, ParsedTypeTree, resolveTypeName } from "./schema_type.cp";
import { ComponentSchemaSpec, FieldSpec, StructStyle } from "./component_schema.cp";
import { EnumSchemaSpec, EnumVariantKind } from "./schema_xml_enum.cp";
import { OperationSpec, httpMethodName } from "./path_operation.cp";
import { OpenApiDocument } from "./openapi_info_server.cp";

/// Maps a Rust/OpenAPI type expression to an idiomatic CP type string.
pub fn mapTypeToCp(raw_type: string, out: *TextBuf) {
    out.clear();
    let parsed = ParsedTypeTree.parse(raw_type).unwrapTransparent();
    if (parsed.is_option) {
        let inner = TextBuf.new();
        defer inner.deinit();
        mapTypeToCp(parsed.inner_type, *inner);
        out.pushStr(inner.asSlice());
        out.pushByte(63); // '?'
        return;
    }
    if (parsed.is_binary_vec) {
        out.pushStr("[]u8");
        return;
    }
    if (parsed.is_array) {
        let inner = TextBuf.new();
        defer inner.deinit();
        mapTypeToCp(parsed.inner_type, *inner);
        out.pushStr("Vec<");
        out.pushStr(inner.asSlice());
        out.pushByte(62);
        return;
    }
    let resolved = resolveTypeName(parsed.raw);
    if (!resolved.is_primitive) {
        out.pushStr(resolved.ref_name);
        return;
    }
    match (resolved.kind) {
        SchemaTypeKind.String => out.pushStr("string"),
        SchemaTypeKind.Boolean => out.pushStr("bool"),
        SchemaTypeKind.Number => {
            if (resolved.format == KnownFormat.Float) { out.pushStr("f32"); }
            else { out.pushStr("f64"); }
        },
        SchemaTypeKind.Integer => {
            match (resolved.format) {
                KnownFormat.Int8 => out.pushStr("i8"),
                KnownFormat.Int16 => out.pushStr("i16"),
                KnownFormat.Int32 => out.pushStr("i32"),
                KnownFormat.Int64 => out.pushStr("i64"),
                KnownFormat.UInt8 => out.pushStr("u8"),
                KnownFormat.UInt16 => out.pushStr("u16"),
                KnownFormat.UInt32 => out.pushStr("u32"),
                KnownFormat.UInt64 => out.pushStr("u64"),
                _ => out.pushStr("i64"),
            }
        },
        _ => out.pushStr("string"),
    }
}

/// Maps a Rust/OpenAPI type expression to a TypeScript type string.
pub fn mapTypeToTs(raw_type: string, out: *TextBuf) {
    out.clear();
    let parsed = ParsedTypeTree.parse(raw_type).unwrapTransparent();
    if (parsed.is_option) {
        let inner = TextBuf.new();
        defer inner.deinit();
        mapTypeToTs(parsed.inner_type, *inner);
        out.pushStr(inner.asSlice());
        out.pushStr(" | null");
        return;
    }
    if (parsed.is_array) {
        let inner = TextBuf.new();
        defer inner.deinit();
        mapTypeToTs(parsed.inner_type, *inner);
        out.pushStr(inner.asSlice());
        out.pushStr("[]");
        return;
    }
    if (parsed.is_map) {
        let val = TextBuf.new();
        defer val.deinit();
        mapTypeToTs(parsed.map_val_type, *val);
        out.pushStr("Record<string, ");
        out.pushStr(val.asSlice());
        out.pushByte(62);
        return;
    }
    let resolved = resolveTypeName(parsed.raw);
    if (!resolved.is_primitive) {
        out.pushStr(resolved.ref_name);
        return;
    }
    match (resolved.kind) {
        SchemaTypeKind.String => out.pushStr("string"),
        SchemaTypeKind.Boolean => out.pushStr("boolean"),
        SchemaTypeKind.Integer => out.pushStr("number"),
        SchemaTypeKind.Number => out.pushStr("number"),
        SchemaTypeKind.Null => out.pushStr("null"),
        _ => out.pushStr("unknown"),
    }
}

/// Emits a CP `pub struct` definition from a `ComponentSchemaSpec` into `out`.
pub fn emitCpStructFromSchema(spec: ComponentSchemaSpec, out: *TextBuf) {
    if (spec.description.len > 0) {
        out.pushStr("/// ");
        out.pushLine(spec.description);
    }
    out.pushStr("pub struct ");
    out.pushStr(spec.schemaName());
    out.pushLine(" {");
    let ty_buf = TextBuf.new();
    defer ty_buf.deinit();
    let i: usize = 0;
    while (i < spec.fields.len) {
        let f = spec.fields.data[i];
        if (!f.serde.isSkipped() && !f.features.ignore) {
            mapTypeToCp(f.type_name, *ty_buf);
            out.pushStr("    pub ");
            out.pushStr(f.name);
            out.pushStr(": ");
            out.pushStr(ty_buf.asSlice());
            out.pushLine(";");
        }
        i += 1;
    }
    out.pushLine("}");
}

/// Emits a TypeScript `export interface` definition from a `ComponentSchemaSpec` into `out`.
pub fn emitTsInterfaceFromSchema(spec: ComponentSchemaSpec, out: *TextBuf) {
    if (spec.description.len > 0) {
        out.pushStr("/** ");
        out.pushStr(spec.description);
        out.pushLine(" */");
    }
    out.pushStr("export interface ");
    out.pushStr(spec.schemaName());
    out.pushLine(" {");
    let ty_buf = TextBuf.new();
    defer ty_buf.deinit();
    let name_buf = TextBuf.new();
    defer name_buf.deinit();
    let i: usize = 0;
    while (i < spec.fields.len) {
        let f = spec.fields.data[i];
        if (!f.serde.isSkipped() && !f.features.ignore) {
            f.serde.effectiveName(f.name, spec.serde.rename_all, *name_buf);
            mapTypeToTs(f.type_name, *ty_buf);
            out.pushStr("    ");
            out.pushStr(name_buf.asSlice());
            if (!f.isRequired(spec.serde.is_default)) {
                out.pushByte(63);
            }
            out.pushStr(": ");
            out.pushStr(ty_buf.asSlice());
            out.pushLine(";");
        }
        i += 1;
    }
    out.pushLine("}");
}

/// Emits a TypeScript union type from a plain `EnumSchemaSpec` into `out`.
pub fn emitTsEnumFromSchema(spec: EnumSchemaSpec, out: *TextBuf) {
    out.pushStr("export type ");
    out.pushStr(spec.name);
    out.pushStr(" = ");
    let name_buf = TextBuf.new();
    defer name_buf.deinit();
    let emitted: usize = 0;
    let i: usize = 0;
    while (i < spec.variants.len) {
        let v = spec.variants.data[i];
        if (!v.serde.isSkipped()) {
            if (emitted > 0) { out.pushStr(" | "); }
            v.serde.effectiveName(v.name, spec.serde.rename_all, *name_buf);
            out.pushJsonString(name_buf.asSlice());
            emitted += 1;
        }
        i += 1;
    }
    if (emitted == 0) { out.pushStr("never"); }
    out.pushLine(";");
}

/// Emits all schemas in an `OpenApiDocument` as TypeScript definitions into `out`.
pub fn emitAllTsDefinitions(doc: OpenApiDocument, out: *TextBuf) {
    out.clear();
    out.pushStr("// Generated by utoipa-gen for ");
    out.pushStr(doc.info.title);
    out.pushStr(" v");
    out.pushLine(doc.info.version);
    out.pushByte(10);

    let i: usize = 0;
    while (i < doc.struct_schemas.len) {
        emitTsInterfaceFromSchema(doc.struct_schemas.data[i], out);
        out.pushByte(10);
        i += 1;
    }
    i = 0;
    while (i < doc.enum_schemas.len) {
        emitTsEnumFromSchema(doc.enum_schemas.data[i], out);
        out.pushByte(10);
        i += 1;
    }
}
