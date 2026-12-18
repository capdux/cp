// packages/utoipa-gen/src/derive_responses_params.cp — ToResponse, IntoResponses, and IntoParams derive engines
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/path/response/derive.rs & src/component/into_params.rs)

import { CpVec } from "cap:col";
import { TextBuf, strEq } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { ParameterSpec, ParameterIn, parameterInName, ParameterStyle, parameterStyleName, IntoParamsSpec } from "./into_params.cp";
import { ResponseSpec, HeaderSpec, LinkSpec, normalizeStatusCode } from "./path_response.cp";
import { MediaTypeSpec, ExampleSpec } from "./path_media_body.cp";
import { emitTypeBuilderExpr } from "./codegen_builders.cp";

/// Shape of a Rust/CP item deriving `ToResponse`.
pub enum DeriveResponseShape {
    NamedStruct,
    UnnamedStruct,
    UnitStruct,
    Enum,
}

/// Complete specification for `#[derive(ToResponse)]`.
pub struct ToResponseDeriveSpec {
    pub ident: string;
    pub shape: DeriveResponseShape;
    pub description: string;
    pub content_type: string;
    pub body_type: string;
    pub example_json: string;
    pub headers: CpVec<HeaderSpec>;
    pub examples: CpVec<ExampleSpec>;

    pub static fn namedStruct(ident: string, description: string): ToResponseDeriveSpec {
        return ToResponseDeriveSpec {
            ident: ident,
            shape: DeriveResponseShape.NamedStruct,
            description: description,
            content_type: "application/json",
            body_type: ident,
            example_json: "",
            headers: CpVec<HeaderSpec>.new(),
            examples: CpVec<ExampleSpec>.new(),
        };
    }

    pub static fn unnamedStruct(ident: string, inner_type: string, description: string): ToResponseDeriveSpec {
        return ToResponseDeriveSpec {
            ident: ident,
            shape: DeriveResponseShape.UnnamedStruct,
            description: description,
            content_type: "application/json",
            body_type: inner_type,
            example_json: "",
            headers: CpVec<HeaderSpec>.new(),
            examples: CpVec<ExampleSpec>.new(),
        };
    }

    pub static fn unitStruct(ident: string, description: string): ToResponseDeriveSpec {
        return ToResponseDeriveSpec {
            ident: ident,
            shape: DeriveResponseShape.UnitStruct,
            description: description,
            content_type: "",
            body_type: "",
            example_json: "",
            headers: CpVec<HeaderSpec>.new(),
            examples: CpVec<ExampleSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        _.headers.deinit();
        _.examples.deinit();
    }

    pub fn addHeader(*_, hdr: HeaderSpec) {
        _.headers.push(hdr);
    }

    pub fn addExample(*_, ex: ExampleSpec) {
        _.examples.push(ex);
    }

    /// Lowers this derive spec into a runtime `ResponseSpec`.
    pub fn toResponseSpec(status: string): ResponseSpec {
        let r = ResponseSpec.new(status, _.description);
        if (_.body_type.len > 0) {
            let mt = MediaTypeSpec.new(_.content_type, _.body_type);
            mt.example_json = _.example_json;
            r.addContent(mt);
        }
        let i: usize = 0;
        while (i < _.headers.len) {
            r.addHeader(_.headers.data[i]);
            i += 1;
        }
        return r;
    }

    /// Emits `impl utoipa::ToResponse for <Ident>` code into `out`.
    pub fn emitDeriveCode(out: *TextBuf) {
        out.pushStr("impl<'r> utoipa::ToResponse<'r> for ");
        out.pushStr(_.ident);
        out.pushLine(" {");
        out.pushLine("    fn response() -> (&'r str, utoipa::openapi::RefOr<utoipa::openapi::response::Response>) {");
        out.pushStr("        (");
        out.pushJsonString(_.ident);
        out.pushLine(", utoipa::openapi::ResponseBuilder::new()");
        out.pushStr("            .description(");
        out.pushJsonString(_.description);
        out.pushLine(")");
        if (_.body_type.len > 0) {
            out.pushStr("            .content(");
            out.pushJsonString(_.content_type);
            out.pushStr(", utoipa::openapi::ContentBuilder::new().schema(Some(");
            emitTypeBuilderExpr(_.body_type, out);
            out.pushLine(")).build())");
        }
        let hi: usize = 0;
        while (hi < _.headers.len) {
            let h = _.headers.data[hi];
            out.pushStr("            .header(");
            out.pushJsonString(h.name);
            out.pushStr(", utoipa::openapi::HeaderBuilder::new().description(Some(");
            out.pushJsonString(h.description);
            out.pushLine(")).build())");
            hi += 1;
        }
        out.pushLine("            .build().into())");
        out.pushLine("    }");
        out.pushLine("}");
    }
}

/// Variant specification inside `#[derive(IntoResponses)]`.
pub struct IntoResponseVariant {
    pub variant_name: string;
    pub status: string;
    pub description: string;
    pub content_type: string;
    pub body_type: string;
    pub headers: CpVec<HeaderSpec>;

    pub static fn new(variant_name: string, status: string, description: string, body_type: string): IntoResponseVariant {
        return IntoResponseVariant {
            variant_name: variant_name,
            status: status,
            description: description,
            content_type: "application/json",
            body_type: body_type,
            headers: CpVec<HeaderSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        _.headers.deinit();
    }
}

/// Complete specification for `#[derive(IntoResponses)]` on an enum or struct.
pub struct IntoResponsesDeriveSpec {
    pub ident: string;
    pub variants: CpVec<IntoResponseVariant>;

    pub static fn new(ident: string): IntoResponsesDeriveSpec {
        return IntoResponsesDeriveSpec {
            ident: ident,
            variants: CpVec<IntoResponseVariant>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.variants.len) { _.variants.data[i].deinit(); i += 1; }
        _.variants.deinit();
    }

    pub fn addVariant(*_, v: IntoResponseVariant) {
        _.variants.push(v);
    }

    /// Emits `impl utoipa::IntoResponses for <Ident>` code into `out`.
    pub fn emitDeriveCode(out: *TextBuf, diags: *DiagnosticBag) {
        out.pushStr("impl utoipa::IntoResponses for ");
        out.pushStr(_.ident);
        out.pushLine(" {");
        out.pushLine("    fn responses() -> std::collections::BTreeMap<String, utoipa::openapi::RefOr<utoipa::openapi::response::Response>> {");
        out.pushLine("        utoipa::openapi::ResponsesBuilder::new()");
        let i: usize = 0;
        while (i < _.variants.len) {
            let v = _.variants.data[i];
            let norm_status = v.status;
            if (ns := normalizeStatusCode(v.status)) {
                norm_status = ns;
            } else {
                diags.pushError(UtoipaErrorCode.InvalidStatusCode, v.status);
            }
            out.pushStr("            .response(");
            out.pushJsonString(norm_status);
            out.pushStr(", utoipa::openapi::ResponseBuilder::new().description(");
            out.pushJsonString(v.description);
            out.pushStr(")");
            if (v.body_type.len > 0) {
                out.pushStr(".content(");
                out.pushJsonString(v.content_type);
                out.pushStr(", utoipa::openapi::ContentBuilder::new().schema(Some(");
                emitTypeBuilderExpr(v.body_type, out);
                out.pushStr(")).build())");
            }
            out.pushLine(".build())");
            i += 1;
        }
        out.pushLine("            .build().into()");
        out.pushLine("    }");
        out.pushLine("}");
    }
}

/// Emits `impl utoipa::IntoParams for <Ident>` code into `out`.
pub fn emitIntoParamsDeriveCode(spec: IntoParamsSpec, out: *TextBuf) {
    out.pushStr("impl utoipa::IntoParams for ");
    out.pushStr(spec.struct_name);
    out.pushLine(" {");
    out.pushLine("    fn into_params(parameter_in_provider: impl Fn() -> Option<utoipa::openapi::path::ParameterIn>) -> CpVec<utoipa::openapi::path::Parameter> {");
    out.pushLine("        let _ = parameter_in_provider;");
    out.pushLine("        vec![");
    let i: usize = 0;
    while (i < spec.params.len) {
        let p = spec.params.data[i];
        if (!p.serde.isSkipped()) {
            out.pushLine("            utoipa::openapi::path::ParameterBuilder::new()");
            out.pushStr("                .name(");
            out.pushJsonString(p.name);
            out.pushLine(")");
            out.pushStr("                .parameter_in(utoipa::openapi::path::ParameterIn::");
            if (p.location == ParameterIn.Path) { out.pushStr("Path"); }
            else if (p.location == ParameterIn.Header) { out.pushStr("Header"); }
            else if (p.location == ParameterIn.Cookie) { out.pushStr("Cookie"); }
            else { out.pushStr("Query"); }
            out.pushLine(")");
            if (p.required || p.location == ParameterIn.Path) {
                out.pushLine("                .required(utoipa::openapi::Required::True)");
            } else {
                out.pushLine("                .required(utoipa::openapi::Required::False)");
            }
            if (p.description.len > 0) {
                out.pushStr("                .description(Some(");
                out.pushJsonString(p.description);
                out.pushLine("))");
            }
            out.pushStr("                .schema(Some(");
            emitTypeBuilderExpr(p.type_name, out);
            out.pushLine("))");
            out.pushLine("                .build(),");
        }
        i += 1;
    }
    out.pushLine("        ]");
    out.pushLine("    }");
    out.pushLine("}");
}
