// packages/utoipa-gen/src/codegen_builders.cp — Rust/CP utoipa::openapi::* Builder code generator
// Ported from crates.io/utoipa-gen@6.0.1 (ToTokens codegen in src/component/schema.rs, src/path.rs, src/openapi.rs)

import { Vec } from "cap:collections";
import { TextBuf, strEq } from "./text_buf.cp";
import { SchemaTypeKind, schemaTypeKindName, KnownFormat, knownFormatName, ParsedTypeTree, resolveTypeName } from "./schema_type.cp";
import { ComponentSchemaSpec, FieldSpec, StructStyle } from "./component_schema.cp";
import { EnumSchemaSpec, EnumVariantKind } from "./schema_xml_enum.cp";
import { ParameterSpec, parameterInName, parameterStyleName, ParameterStyle } from "./into_params.cp";
import { OperationSpec, httpMethodName, formatPathIdent } from "./path_operation.cp";
import { OpenApiDocument, openApiVersionString } from "./openapi_info_server.cp";

/// Maps `SchemaTypeKind` to its Rust `utoipa::openapi::schema::Type::*` variant path.
pub fn rustSchemaTypePath(kind: SchemaTypeKind): string {
    match (kind) {
        SchemaTypeKind.Object => return "utoipa::openapi::schema::Type::Object",
        SchemaTypeKind.String => return "utoipa::openapi::schema::Type::String",
        SchemaTypeKind.Integer => return "utoipa::openapi::schema::Type::Integer",
        SchemaTypeKind.Number => return "utoipa::openapi::schema::Type::Number",
        SchemaTypeKind.Boolean => return "utoipa::openapi::schema::Type::Boolean",
        SchemaTypeKind.Array => return "utoipa::openapi::schema::Type::Array",
        SchemaTypeKind.Null => return "utoipa::openapi::schema::Type::Null",
    }
}

/// Maps `HttpMethod` to its Rust `utoipa::openapi::path::HttpMethod::*` variant path.
pub fn rustHttpMethodPath(method_lower: string): string {
    if (strEq(method_lower, "get")) { return "utoipa::openapi::path::HttpMethod::Get"; }
    if (strEq(method_lower, "post")) { return "utoipa::openapi::path::HttpMethod::Post"; }
    if (strEq(method_lower, "put")) { return "utoipa::openapi::path::HttpMethod::Put"; }
    if (strEq(method_lower, "delete")) { return "utoipa::openapi::path::HttpMethod::Delete"; }
    if (strEq(method_lower, "options")) { return "utoipa::openapi::path::HttpMethod::Options"; }
    if (strEq(method_lower, "head")) { return "utoipa::openapi::path::HttpMethod::Head"; }
    if (strEq(method_lower, "patch")) { return "utoipa::openapi::path::HttpMethod::Patch"; }
    if (strEq(method_lower, "trace")) { return "utoipa::openapi::path::HttpMethod::Trace"; }
    return "utoipa::openapi::path::HttpMethod::Connect";
}

/// Generates a Rust `utoipa::openapi::ObjectBuilder` / `ArrayBuilder` / `Ref` expression for a type.
pub fn emitTypeBuilderExpr(raw_type: string, out: *TextBuf) {
    let parsed = ParsedTypeTree.parse(raw_type).unwrapTransparent();
    if (parsed.is_option) {
        emitTypeBuilderExpr(parsed.inner_type, out);
        return;
    }
    if (parsed.is_array) {
        out.pushStr("utoipa::openapi::ArrayBuilder::new().items(");
        emitTypeBuilderExpr(parsed.inner_type, out);
        out.pushStr(").build()");
        return;
    }
    if (parsed.is_map) {
        out.pushStr("utoipa::openapi::ObjectBuilder::new().additional_properties(Some(");
        emitTypeBuilderExpr(parsed.map_val_type, out);
        out.pushStr(")).build()");
        return;
    }
    let resolved = resolveTypeName(parsed.raw);
    if (resolved.is_primitive) {
        out.pushStr("utoipa::openapi::ObjectBuilder::new().schema_type(");
        out.pushStr(rustSchemaTypePath(resolved.kind));
        out.pushStr(")");
        if (resolved.format != KnownFormat.None) {
            out.pushStr(".format(Some(utoipa::openapi::SchemaFormat::Custom(\"");
            out.pushStr(knownFormatName(resolved.format));
            out.pushStr("\".into())))");
        }
        out.pushStr(".build()");
        return;
    }
    out.pushStr("utoipa::openapi::Ref::from_schema_name(\"");
    out.pushStr(resolved.ref_name);
    out.pushStr("\")");
}

/// Generates a complete `impl utoipa::ToSchema for <Name>` Rust/CP implementation block into `out`.
pub fn emitToSchemaImpl(spec: ComponentSchemaSpec, out: *TextBuf) {
    out.pushStr("impl utoipa::ToSchema for ");
    out.pushStr(spec.name);
    out.pushLine(" {");
    out.pushLine("    fn name() -> std::borrow::Cow<'static, str> {");
    out.pushStr("        std::borrow::Cow::Borrowed(");
    out.pushJsonString(spec.schemaName());
    out.pushLine(")");
    out.pushLine("    }");
    out.pushLine("    fn schema() -> utoipa::openapi::RefOr<utoipa::openapi::schema::Schema> {");
    out.pushLine("        utoipa::openapi::ObjectBuilder::new()");

    let name_buf = TextBuf.new();
    defer name_buf.deinit();
    let i: usize = 0;
    while (i < spec.fields.len) {
        let f = spec.fields.data[i];
        if (!f.serde.isSkipped() && !f.features.ignore) {
            f.serde.effectiveName(f.name, spec.serde.rename_all, *name_buf);
            out.pushStr("            .property(");
            out.pushJsonString(name_buf.asSlice());
            out.pushStr(", ");
            emitTypeBuilderExpr(f.type_name, out);
            out.pushLine(")");
            if (f.isRequired(spec.serde.is_default)) {
                out.pushStr("            .required(");
                out.pushJsonString(name_buf.asSlice());
                out.pushLine(")");
            }
        }
        i += 1;
    }
    out.pushLine("            .into()");
    out.pushLine("    }");
    out.pushLine("}");
}

/// Generates a complete `impl utoipa::Path for __path_<op>` implementation block into `out`.
pub fn emitPathImpl(op: OperationSpec, out: *TextBuf) {
    let ident_buf = TextBuf.new();
    defer ident_buf.deinit();
    formatPathIdent(op.operation_id, *ident_buf);

    let full_path = TextBuf.new();
    defer full_path.deinit();
    op.fullPath(*full_path);

    out.pushStr("pub struct ");
    out.pushStr(ident_buf.asSlice());
    out.pushLine(";");
    out.pushStr("impl utoipa::Path for ");
    out.pushStr(ident_buf.asSlice());
    out.pushLine(" {");
    out.pushLine("    fn methods() -> Vec<utoipa::openapi::path::HttpMethod> {");
    out.pushStr("        vec![");
    out.pushStr(rustHttpMethodPath(httpMethodName(op.method)));
    out.pushLine("]");
    out.pushLine("    }");
    out.pushLine("    fn path() -> String {");
    out.pushStr("        String::from(");
    out.pushJsonString(full_path.asSlice());
    out.pushLine(")");
    out.pushLine("    }");
    out.pushLine("    fn operation() -> utoipa::openapi::path::Operation {");
    out.pushLine("        utoipa::openapi::path::OperationBuilder::new()");
    if (op.operation_id.len > 0) {
        out.pushStr("            .operation_id(Some(");
        out.pushJsonString(op.operation_id);
        out.pushLine("))");
    }
    if (op.summary.len > 0) {
        out.pushStr("            .summary(Some(");
        out.pushJsonString(op.summary);
        out.pushLine("))");
    }
    if (op.description.len > 0) {
        out.pushStr("            .description(Some(");
        out.pushJsonString(op.description);
        out.pushLine("))");
    }
    let ti: usize = 0;
    while (ti < op.tags.len) {
        out.pushStr("            .tag(");
        out.pushJsonString(op.tags.data[ti]);
        out.pushLine(")");
        ti += 1;
    }
    let ri: usize = 0;
    while (ri < op.responses.items.len) {
        let resp = op.responses.items.data[ri];
        out.pushStr("            .response(");
        out.pushJsonString(resp.status);
        out.pushStr(", utoipa::openapi::ResponseBuilder::new().description(");
        out.pushJsonString(resp.description);
        out.pushLine(").build())");
        ri += 1;
    }
    out.pushLine("            .build()");
    out.pushLine("    }");
    out.pushLine("}");
}

/// Generates a complete `impl utoipa::OpenApi for <ApiDocName>` block into `out`.
pub fn emitOpenApiImpl(doc_struct_name: string, doc: OpenApiDocument, out: *TextBuf) {
    out.pushStr("impl utoipa::OpenApi for ");
    out.pushStr(doc_struct_name);
    out.pushLine(" {");
    out.pushLine("    fn openapi() -> utoipa::openapi::OpenApi {");
    out.pushLine("        utoipa::openapi::OpenApiBuilder::new()");
    out.pushStr("            .info(utoipa::openapi::InfoBuilder::new().title(");
    out.pushJsonString(doc.info.title);
    out.pushStr(").version(");
    out.pushJsonString(doc.info.version);
    out.pushLine(").build())");
    let si: usize = 0;
    while (si < doc.servers.len) {
        out.pushStr("            .server(utoipa::openapi::ServerBuilder::new().url(");
        out.pushJsonString(doc.servers.data[si].url);
        out.pushLine(").build())");
        si += 1;
    }
    out.pushLine("            .build()");
    out.pushLine("    }");
    out.pushLine("}");
}
