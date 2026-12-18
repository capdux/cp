// packages/utoipa-gen/src/path_media_body.cp — MediaType, Encoding, Example, and RequestBody specs
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/path/{media_type,media_type/encoding,request_body,example}.rs)

import { CpVec } from "cap:col";
import { TextBuf, strEq } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { SchemaFeatures } from "./features_validation.cp";
import { emitTypeSchemaJson } from "./component_schema.cp";
import { ParsedTypeTree, resolveTypeName, SchemaTypeKind } from "./schema_type.cp";

/// OpenAPI Example object (`src/path/example.rs::Example`).
pub struct ExampleSpec {
    pub name: string;
    pub summary: string;
    pub description: string;
    pub value_json: string;
    pub external_value: string;

    pub static fn inlineValue(name: string, summary: string, value_json: string): ExampleSpec {
        return ExampleSpec {
            name: name,
            summary: summary,
            description: "",
            value_json: value_json,
            external_value: "",
        };
    }

    pub static fn external(name: string, summary: string, url: string): ExampleSpec {
        return ExampleSpec {
            name: name,
            summary: summary,
            description: "",
            value_json: "",
            external_value: url,
        };
    }

    pub fn validate(diags: *DiagnosticBag): bool {
        if (_.value_json.len > 0 && _.external_value.len > 0) {
            diags.pushError(UtoipaErrorCode.InvalidExampleValue, _.name);
            return false;
        }
        return true;
    }

    pub fn emitJson(out: *TextBuf, diags: *DiagnosticBag) {
        * = _.validate(diags);
        out.pushStr("{");
        let prev = false;
        if (_.summary.len > 0) { out.pushJsonKvStr("summary", _.summary, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.value_json.len > 0) {
            if (prev) { out.pushStr(", "); }
            out.pushStr("\"value\": ");
            out.pushStr(_.value_json);
            prev = true;
        }
        if (_.external_value.len > 0) { out.pushJsonKvStr("externalValue", _.external_value, prev); }
        out.pushStr("}");
    }
}

/// OpenAPI Media Type Encoding object (`src/path/media_type/encoding.rs::Encoding`).
pub struct EncodingSpec {
    pub property_name: string;
    pub content_type: string;
    pub style: string;
    pub explode: bool?;
    pub allow_reserved: bool;

    pub static fn new(property_name: string, content_type: string): EncodingSpec {
        return EncodingSpec {
            property_name: property_name,
            content_type: content_type,
            style: "",
            explode: null,
            allow_reserved: false,
        };
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.content_type.len > 0) { out.pushJsonKvStr("contentType", _.content_type, prev); prev = true; }
        if (_.style.len > 0) { out.pushJsonKvStr("style", _.style, prev); prev = true; }
        if (ex := _.explode) { out.pushJsonKvBool("explode", ex, prev); prev = true; }
        if (_.allow_reserved) { out.pushJsonKvBool("allowReserved", true, prev); }
        out.pushStr("}");
    }
}

/// Infers default MIME content type from a Rust/CP type expression
/// (matching `utoipa-gen/src/path/media_type.rs::default_content_type`).
pub fn inferDefaultContentType(type_name: string): string {
    let parsed = ParsedTypeTree.parse(type_name).unwrapTransparent();
    if (parsed.is_option) {
        return inferDefaultContentType(parsed.inner_type);
    }
    if (parsed.is_binary_vec) {
        return "application/octet-stream";
    }
    if (parsed.is_array || parsed.is_map) {
        return "application/json";
    }
    let resolved = resolveTypeName(parsed.raw);
    if (resolved.is_primitive) {
        if (resolved.kind == SchemaTypeKind.String || resolved.kind == SchemaTypeKind.Integer || resolved.kind == SchemaTypeKind.Number || resolved.kind == SchemaTypeKind.Boolean) {
            return "text/plain";
        }
    }
    return "application/json";
}

/// OpenAPI Media Type entry (content-type + schema + examples + encodings).
pub struct MediaTypeSpec {
    pub content_type: string;
    pub type_name: string;
    pub example_json: string;
    pub examples: CpVec<ExampleSpec>;
    pub encodings: CpVec<EncodingSpec>;

    pub static fn new(content_type: string, type_name: string): MediaTypeSpec {
        let ct = content_type;
        if (ct.len == 0) {
            ct = inferDefaultContentType(type_name);
        }
        return MediaTypeSpec {
            content_type: ct,
            type_name: type_name,
            example_json: "",
            examples: CpVec<ExampleSpec>.new(),
            encodings: CpVec<EncodingSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        _.examples.deinit();
        _.encodings.deinit();
    }

    pub fn addExample(*_, ex: ExampleSpec) {
        _.examples.push(ex);
    }

    pub fn addEncoding(*_, enc: EncodingSpec) {
        _.encodings.push(enc);
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        out.pushStr("{\"schema\": ");
        let feat = SchemaFeatures.empty();
        defer feat.deinit();
        emitTypeSchemaJson(_.type_name, feat, refs_out, out);
        if (_.example_json.len > 0) {
            out.pushStr(", \"example\": ");
            out.pushStr(_.example_json);
        }
        if (_.examples.len > 0) {
            out.pushStr(", \"examples\": {");
            let i: usize = 0;
            while (i < _.examples.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.examples.data[i].name);
                out.pushStr(": ");
                _.examples.data[i].emitJson(out, diags);
                i += 1;
            }
            out.pushStr("}");
        }
        if (_.encodings.len > 0) {
            out.pushStr(", \"encoding\": {");
            let i: usize = 0;
            while (i < _.encodings.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.encodings.data[i].property_name);
                out.pushStr(": ");
                _.encodings.data[i].emitJson(out);
                i += 1;
            }
            out.pushStr("}");
        }
        out.pushStr("}");
    }
}

/// OpenAPI Request Body specification (`src/path/request_body.rs::RequestBodyAttr`).
pub struct RequestBodySpec {
    pub description: string;
    pub required: bool;
    pub contents: CpVec<MediaTypeSpec>;

    pub static fn json(type_name: string, description: string, required: bool): RequestBodySpec {
        let rb = RequestBodySpec {
            description: description,
            required: required,
            contents: CpVec<MediaTypeSpec>.new(),
        };
        rb.contents.push(MediaTypeSpec.new("application/json", type_name));
        return rb;
    }

    pub static fn empty(description: string, required: bool): RequestBodySpec {
        return RequestBodySpec {
            description: description,
            required: required,
            contents: CpVec<MediaTypeSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.contents.len) {
            _.contents.data[i].deinit();
            i += 1;
        }
        _.contents.deinit();
    }

    pub fn addContent(*_, mt: MediaTypeSpec) {
        _.contents.push(mt);
    }

    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        out.pushStr("{");
        let prev = false;
        if (_.description.len > 0) {
            out.pushJsonKvStr("description", _.description, prev);
            prev = true;
        }
        if (_.required) {
            out.pushJsonKvBool("required", true, prev);
            prev = true;
        }
        if (prev) { out.pushStr(", "); }
        out.pushStr("\"content\": {");
        let i: usize = 0;
        while (i < _.contents.len) {
            if (i > 0) { out.pushStr(", "); }
            out.pushJsonString(_.contents.data[i].content_type);
            out.pushStr(": ");
            _.contents.data[i].emitJson(refs_out, out, diags);
            i += 1;
        }
        out.pushStr("}}");
    }
}
