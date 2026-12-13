// packages/utoipa-gen/src/openapi_builders_ext.cp — Fluent OpenAPI 3.1 Object Builders & Rust/JSON Emitters
// Ported from crates.io/utoipa-gen@6.0.1 builder codegen targets

import { TextBuf, strEq } from "./text_buf.cp";

/// Fluent builder for OpenAPI `Info` objects (`utoipa::openapi::InfoBuilder`).
pub struct InfoBuilder {
    pub title: string;
    pub version: string;
    pub description: string;
    pub terms_of_service: string;
    pub summary: string;

    pub static fn new(): InfoBuilder {
        return InfoBuilder {
            title: "",
            version: "",
            description: "",
            terms_of_service: "",
            summary: "",
        };
    }

    pub fn withTitle(*_, val: string) {
        _.title = val;
    }

    pub fn withVersion(*_, val: string) {
        _.version = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withTermsOfService(*_, val: string) {
        _.terms_of_service = val;
    }

    pub fn withSummary(*_, val: string) {
        _.summary = val;
    }

    pub fn isEmpty(): bool {
        return _.title.len == 0 && _.version.len == 0 && _.description.len == 0 && _.terms_of_service.len == 0 && _.summary.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.title.len > 0) { out.pushJsonKvStr("title", _.title, prev); prev = true; }
        if (_.version.len > 0) { out.pushJsonKvStr("version", _.version, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.terms_of_service.len > 0) { out.pushJsonKvStr("termsOfService", _.terms_of_service, prev); prev = true; }
        if (_.summary.len > 0) { out.pushJsonKvStr("summary", _.summary, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::InfoBuilder::new()");
        if (_.title.len > 0) {
            out.pushStr(".title(");
            out.pushJsonString(_.title);
            out.pushStr(")");
        }
        if (_.version.len > 0) {
            out.pushStr(".version(");
            out.pushJsonString(_.version);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.terms_of_service.len > 0) {
            out.pushStr(".terms_of_service(");
            out.pushJsonString(_.terms_of_service);
            out.pushStr(")");
        }
        if (_.summary.len > 0) {
            out.pushStr(".summary(");
            out.pushJsonString(_.summary);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Contact` objects (`utoipa::openapi::ContactBuilder`).
pub struct ContactBuilder {
    pub name: string;
    pub url: string;
    pub email: string;

    pub static fn new(): ContactBuilder {
        return ContactBuilder {
            name: "",
            url: "",
            email: "",
        };
    }

    pub fn withName(*_, val: string) {
        _.name = val;
    }

    pub fn withUrl(*_, val: string) {
        _.url = val;
    }

    pub fn withEmail(*_, val: string) {
        _.email = val;
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0 && _.url.len == 0 && _.email.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.name.len > 0) { out.pushJsonKvStr("name", _.name, prev); prev = true; }
        if (_.url.len > 0) { out.pushJsonKvStr("url", _.url, prev); prev = true; }
        if (_.email.len > 0) { out.pushJsonKvStr("email", _.email, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ContactBuilder::new()");
        if (_.name.len > 0) {
            out.pushStr(".name(");
            out.pushJsonString(_.name);
            out.pushStr(")");
        }
        if (_.url.len > 0) {
            out.pushStr(".url(");
            out.pushJsonString(_.url);
            out.pushStr(")");
        }
        if (_.email.len > 0) {
            out.pushStr(".email(");
            out.pushJsonString(_.email);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `License` objects (`utoipa::openapi::LicenseBuilder`).
pub struct LicenseBuilder {
    pub name: string;
    pub identifier: string;
    pub url: string;

    pub static fn new(): LicenseBuilder {
        return LicenseBuilder {
            name: "",
            identifier: "",
            url: "",
        };
    }

    pub fn withName(*_, val: string) {
        _.name = val;
    }

    pub fn withIdentifier(*_, val: string) {
        _.identifier = val;
    }

    pub fn withUrl(*_, val: string) {
        _.url = val;
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0 && _.identifier.len == 0 && _.url.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.name.len > 0) { out.pushJsonKvStr("name", _.name, prev); prev = true; }
        if (_.identifier.len > 0) { out.pushJsonKvStr("identifier", _.identifier, prev); prev = true; }
        if (_.url.len > 0) { out.pushJsonKvStr("url", _.url, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::LicenseBuilder::new()");
        if (_.name.len > 0) {
            out.pushStr(".name(");
            out.pushJsonString(_.name);
            out.pushStr(")");
        }
        if (_.identifier.len > 0) {
            out.pushStr(".identifier(");
            out.pushJsonString(_.identifier);
            out.pushStr(")");
        }
        if (_.url.len > 0) {
            out.pushStr(".url(");
            out.pushJsonString(_.url);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `ExternalDocs` objects (`utoipa::openapi::ExternalDocsBuilder`).
pub struct ExternalDocsBuilder {
    pub url: string;
    pub description: string;

    pub static fn new(): ExternalDocsBuilder {
        return ExternalDocsBuilder {
            url: "",
            description: "",
        };
    }

    pub fn withUrl(*_, val: string) {
        _.url = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn isEmpty(): bool {
        return _.url.len == 0 && _.description.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.url.len > 0) { out.pushJsonKvStr("url", _.url, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ExternalDocsBuilder::new()");
        if (_.url.len > 0) {
            out.pushStr(".url(");
            out.pushJsonString(_.url);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Server` objects (`utoipa::openapi::ServerBuilder`).
pub struct ServerBuilder {
    pub url: string;
    pub description: string;

    pub static fn new(): ServerBuilder {
        return ServerBuilder {
            url: "",
            description: "",
        };
    }

    pub fn withUrl(*_, val: string) {
        _.url = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn isEmpty(): bool {
        return _.url.len == 0 && _.description.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.url.len > 0) { out.pushJsonKvStr("url", _.url, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ServerBuilder::new()");
        if (_.url.len > 0) {
            out.pushStr(".url(");
            out.pushJsonString(_.url);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `ServerVariable` objects (`utoipa::openapi::ServerVariableBuilder`).
pub struct ServerVariableBuilder {
    pub default_value: string;
    pub description: string;

    pub static fn new(): ServerVariableBuilder {
        return ServerVariableBuilder {
            default_value: "",
            description: "",
        };
    }

    pub fn withDefaultValue(*_, val: string) {
        _.default_value = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn isEmpty(): bool {
        return _.default_value.len == 0 && _.description.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.default_value.len > 0) { out.pushJsonKvStr("default", _.default_value, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ServerVariableBuilder::new()");
        if (_.default_value.len > 0) {
            out.pushStr(".default_value(");
            out.pushJsonString(_.default_value);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Tag` objects (`utoipa::openapi::TagBuilder`).
pub struct TagBuilder {
    pub name: string;
    pub description: string;

    pub static fn new(): TagBuilder {
        return TagBuilder {
            name: "",
            description: "",
        };
    }

    pub fn withName(*_, val: string) {
        _.name = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0 && _.description.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.name.len > 0) { out.pushJsonKvStr("name", _.name, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::TagBuilder::new()");
        if (_.name.len > 0) {
            out.pushStr(".name(");
            out.pushJsonString(_.name);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Header` objects (`utoipa::openapi::HeaderBuilder`).
pub struct HeaderBuilder {
    pub description: string;
    pub schema_ref: string;

    pub static fn new(): HeaderBuilder {
        return HeaderBuilder {
            description: "",
            schema_ref: "",
        };
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withSchemaRef(*_, val: string) {
        _.schema_ref = val;
    }

    pub fn isEmpty(): bool {
        return _.description.len == 0 && _.schema_ref.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.schema_ref.len > 0) { out.pushJsonKvStr("$ref", _.schema_ref, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::HeaderBuilder::new()");
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.schema_ref.len > 0) {
            out.pushStr(".schema_ref(");
            out.pushJsonString(_.schema_ref);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Link` objects (`utoipa::openapi::LinkBuilder`).
pub struct LinkBuilder {
    pub operation_ref: string;
    pub operation_id: string;
    pub description: string;
    pub request_body: string;

    pub static fn new(): LinkBuilder {
        return LinkBuilder {
            operation_ref: "",
            operation_id: "",
            description: "",
            request_body: "",
        };
    }

    pub fn withOperationRef(*_, val: string) {
        _.operation_ref = val;
    }

    pub fn withOperationId(*_, val: string) {
        _.operation_id = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withRequestBody(*_, val: string) {
        _.request_body = val;
    }

    pub fn isEmpty(): bool {
        return _.operation_ref.len == 0 && _.operation_id.len == 0 && _.description.len == 0 && _.request_body.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.operation_ref.len > 0) { out.pushJsonKvStr("operationRef", _.operation_ref, prev); prev = true; }
        if (_.operation_id.len > 0) { out.pushJsonKvStr("operationId", _.operation_id, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.request_body.len > 0) { out.pushJsonKvStr("requestBody", _.request_body, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::LinkBuilder::new()");
        if (_.operation_ref.len > 0) {
            out.pushStr(".operation_ref(");
            out.pushJsonString(_.operation_ref);
            out.pushStr(")");
        }
        if (_.operation_id.len > 0) {
            out.pushStr(".operation_id(");
            out.pushJsonString(_.operation_id);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.request_body.len > 0) {
            out.pushStr(".request_body(");
            out.pushJsonString(_.request_body);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Encoding` objects (`utoipa::openapi::EncodingBuilder`).
pub struct EncodingBuilder {
    pub content_type: string;
    pub style: string;

    pub static fn new(): EncodingBuilder {
        return EncodingBuilder {
            content_type: "",
            style: "",
        };
    }

    pub fn withContentType(*_, val: string) {
        _.content_type = val;
    }

    pub fn withStyle(*_, val: string) {
        _.style = val;
    }

    pub fn isEmpty(): bool {
        return _.content_type.len == 0 && _.style.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.content_type.len > 0) { out.pushJsonKvStr("contentType", _.content_type, prev); prev = true; }
        if (_.style.len > 0) { out.pushJsonKvStr("style", _.style, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::EncodingBuilder::new()");
        if (_.content_type.len > 0) {
            out.pushStr(".content_type(");
            out.pushJsonString(_.content_type);
            out.pushStr(")");
        }
        if (_.style.len > 0) {
            out.pushStr(".style(");
            out.pushJsonString(_.style);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Example` objects (`utoipa::openapi::ExampleBuilder`).
pub struct ExampleBuilder {
    pub summary: string;
    pub description: string;
    pub external_value: string;

    pub static fn new(): ExampleBuilder {
        return ExampleBuilder {
            summary: "",
            description: "",
            external_value: "",
        };
    }

    pub fn withSummary(*_, val: string) {
        _.summary = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withExternalValue(*_, val: string) {
        _.external_value = val;
    }

    pub fn isEmpty(): bool {
        return _.summary.len == 0 && _.description.len == 0 && _.external_value.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.summary.len > 0) { out.pushJsonKvStr("summary", _.summary, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.external_value.len > 0) { out.pushJsonKvStr("externalValue", _.external_value, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ExampleBuilder::new()");
        if (_.summary.len > 0) {
            out.pushStr(".summary(");
            out.pushJsonString(_.summary);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.external_value.len > 0) {
            out.pushStr(".external_value(");
            out.pushJsonString(_.external_value);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `MediaType` objects (`utoipa::openapi::MediaTypeBuilder`).
pub struct MediaTypeBuilder {
    pub content_type: string;
    pub schema_ref: string;

    pub static fn new(): MediaTypeBuilder {
        return MediaTypeBuilder {
            content_type: "",
            schema_ref: "",
        };
    }

    pub fn withContentType(*_, val: string) {
        _.content_type = val;
    }

    pub fn withSchemaRef(*_, val: string) {
        _.schema_ref = val;
    }

    pub fn isEmpty(): bool {
        return _.content_type.len == 0 && _.schema_ref.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.content_type.len > 0) { out.pushJsonKvStr("contentType", _.content_type, prev); prev = true; }
        if (_.schema_ref.len > 0) { out.pushJsonKvStr("$ref", _.schema_ref, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::MediaTypeBuilder::new()");
        if (_.content_type.len > 0) {
            out.pushStr(".content_type(");
            out.pushJsonString(_.content_type);
            out.pushStr(")");
        }
        if (_.schema_ref.len > 0) {
            out.pushStr(".schema_ref(");
            out.pushJsonString(_.schema_ref);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `RequestBody` objects (`utoipa::openapi::RequestBodyBuilder`).
pub struct RequestBodyBuilder {
    pub description: string;
    pub content_type: string;
    pub schema_ref: string;

    pub static fn new(): RequestBodyBuilder {
        return RequestBodyBuilder {
            description: "",
            content_type: "",
            schema_ref: "",
        };
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withContentType(*_, val: string) {
        _.content_type = val;
    }

    pub fn withSchemaRef(*_, val: string) {
        _.schema_ref = val;
    }

    pub fn isEmpty(): bool {
        return _.description.len == 0 && _.content_type.len == 0 && _.schema_ref.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.content_type.len > 0) { out.pushJsonKvStr("contentType", _.content_type, prev); prev = true; }
        if (_.schema_ref.len > 0) { out.pushJsonKvStr("$ref", _.schema_ref, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::RequestBodyBuilder::new()");
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.content_type.len > 0) {
            out.pushStr(".content_type(");
            out.pushJsonString(_.content_type);
            out.pushStr(")");
        }
        if (_.schema_ref.len > 0) {
            out.pushStr(".schema_ref(");
            out.pushJsonString(_.schema_ref);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Response` objects (`utoipa::openapi::ResponseBuilder`).
pub struct ResponseBuilder {
    pub status: string;
    pub description: string;
    pub content_type: string;
    pub schema_ref: string;

    pub static fn new(): ResponseBuilder {
        return ResponseBuilder {
            status: "",
            description: "",
            content_type: "",
            schema_ref: "",
        };
    }

    pub fn withStatus(*_, val: string) {
        _.status = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withContentType(*_, val: string) {
        _.content_type = val;
    }

    pub fn withSchemaRef(*_, val: string) {
        _.schema_ref = val;
    }

    pub fn isEmpty(): bool {
        return _.status.len == 0 && _.description.len == 0 && _.content_type.len == 0 && _.schema_ref.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.status.len > 0) { out.pushJsonKvStr("status", _.status, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.content_type.len > 0) { out.pushJsonKvStr("contentType", _.content_type, prev); prev = true; }
        if (_.schema_ref.len > 0) { out.pushJsonKvStr("$ref", _.schema_ref, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ResponseBuilder::new()");
        if (_.status.len > 0) {
            out.pushStr(".status(");
            out.pushJsonString(_.status);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.content_type.len > 0) {
            out.pushStr(".content_type(");
            out.pushJsonString(_.content_type);
            out.pushStr(")");
        }
        if (_.schema_ref.len > 0) {
            out.pushStr(".schema_ref(");
            out.pushJsonString(_.schema_ref);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Parameter` objects (`utoipa::openapi::ParameterBuilder`).
pub struct ParameterBuilder {
    pub name: string;
    pub param_in: string;
    pub description: string;
    pub style: string;

    pub static fn new(): ParameterBuilder {
        return ParameterBuilder {
            name: "",
            param_in: "",
            description: "",
            style: "",
        };
    }

    pub fn withName(*_, val: string) {
        _.name = val;
    }

    pub fn withParamIn(*_, val: string) {
        _.param_in = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withStyle(*_, val: string) {
        _.style = val;
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0 && _.param_in.len == 0 && _.description.len == 0 && _.style.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.name.len > 0) { out.pushJsonKvStr("name", _.name, prev); prev = true; }
        if (_.param_in.len > 0) { out.pushJsonKvStr("in", _.param_in, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.style.len > 0) { out.pushJsonKvStr("style", _.style, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ParameterBuilder::new()");
        if (_.name.len > 0) {
            out.pushStr(".name(");
            out.pushJsonString(_.name);
            out.pushStr(")");
        }
        if (_.param_in.len > 0) {
            out.pushStr(".param_in(");
            out.pushJsonString(_.param_in);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.style.len > 0) {
            out.pushStr(".style(");
            out.pushJsonString(_.style);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Operation` objects (`utoipa::openapi::OperationBuilder`).
pub struct OperationBuilder {
    pub operation_id: string;
    pub summary: string;
    pub description: string;
    pub tag: string;

    pub static fn new(): OperationBuilder {
        return OperationBuilder {
            operation_id: "",
            summary: "",
            description: "",
            tag: "",
        };
    }

    pub fn withOperationId(*_, val: string) {
        _.operation_id = val;
    }

    pub fn withSummary(*_, val: string) {
        _.summary = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn withTag(*_, val: string) {
        _.tag = val;
    }

    pub fn isEmpty(): bool {
        return _.operation_id.len == 0 && _.summary.len == 0 && _.description.len == 0 && _.tag.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.operation_id.len > 0) { out.pushJsonKvStr("operationId", _.operation_id, prev); prev = true; }
        if (_.summary.len > 0) { out.pushJsonKvStr("summary", _.summary, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (_.tag.len > 0) { out.pushJsonKvStr("tag", _.tag, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::OperationBuilder::new()");
        if (_.operation_id.len > 0) {
            out.pushStr(".operation_id(");
            out.pushJsonString(_.operation_id);
            out.pushStr(")");
        }
        if (_.summary.len > 0) {
            out.pushStr(".summary(");
            out.pushJsonString(_.summary);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        if (_.tag.len > 0) {
            out.pushStr(".tag(");
            out.pushJsonString(_.tag);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Xml` objects (`utoipa::openapi::XmlBuilder`).
pub struct XmlBuilder {
    pub name: string;
    pub namespace: string;
    pub prefix: string;

    pub static fn new(): XmlBuilder {
        return XmlBuilder {
            name: "",
            namespace: "",
            prefix: "",
        };
    }

    pub fn withName(*_, val: string) {
        _.name = val;
    }

    pub fn withNamespace(*_, val: string) {
        _.namespace = val;
    }

    pub fn withPrefix(*_, val: string) {
        _.prefix = val;
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0 && _.namespace.len == 0 && _.prefix.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.name.len > 0) { out.pushJsonKvStr("name", _.name, prev); prev = true; }
        if (_.namespace.len > 0) { out.pushJsonKvStr("namespace", _.namespace, prev); prev = true; }
        if (_.prefix.len > 0) { out.pushJsonKvStr("prefix", _.prefix, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::XmlBuilder::new()");
        if (_.name.len > 0) {
            out.pushStr(".name(");
            out.pushJsonString(_.name);
            out.pushStr(")");
        }
        if (_.namespace.len > 0) {
            out.pushStr(".namespace(");
            out.pushJsonString(_.namespace);
            out.pushStr(")");
        }
        if (_.prefix.len > 0) {
            out.pushStr(".prefix(");
            out.pushJsonString(_.prefix);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Discriminator` objects (`utoipa::openapi::DiscriminatorBuilder`).
pub struct DiscriminatorBuilder {
    pub property_name: string;

    pub static fn new(): DiscriminatorBuilder {
        return DiscriminatorBuilder {
            property_name: "",
        };
    }

    pub fn withPropertyName(*_, val: string) {
        _.property_name = val;
    }

    pub fn isEmpty(): bool {
        return _.property_name.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.property_name.len > 0) { out.pushJsonKvStr("propertyName", _.property_name, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::DiscriminatorBuilder::new()");
        if (_.property_name.len > 0) {
            out.pushStr(".property_name(");
            out.pushJsonString(_.property_name);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `SecurityScheme` objects (`utoipa::openapi::SecuritySchemeBuilder`).
pub struct SecuritySchemeBuilder {
    pub scheme_type: string;
    pub scheme: string;
    pub bearer_format: string;
    pub param_in: string;
    pub param_name: string;
    pub description: string;

    pub static fn new(): SecuritySchemeBuilder {
        return SecuritySchemeBuilder {
            scheme_type: "",
            scheme: "",
            bearer_format: "",
            param_in: "",
            param_name: "",
            description: "",
        };
    }

    pub fn withSchemeType(*_, val: string) {
        _.scheme_type = val;
    }

    pub fn withScheme(*_, val: string) {
        _.scheme = val;
    }

    pub fn withBearerFormat(*_, val: string) {
        _.bearer_format = val;
    }

    pub fn withParamIn(*_, val: string) {
        _.param_in = val;
    }

    pub fn withParamName(*_, val: string) {
        _.param_name = val;
    }

    pub fn withDescription(*_, val: string) {
        _.description = val;
    }

    pub fn isEmpty(): bool {
        return _.scheme_type.len == 0 && _.scheme.len == 0 && _.bearer_format.len == 0 && _.param_in.len == 0 && _.param_name.len == 0 && _.description.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.scheme_type.len > 0) { out.pushJsonKvStr("type", _.scheme_type, prev); prev = true; }
        if (_.scheme.len > 0) { out.pushJsonKvStr("scheme", _.scheme, prev); prev = true; }
        if (_.bearer_format.len > 0) { out.pushJsonKvStr("bearerFormat", _.bearer_format, prev); prev = true; }
        if (_.param_in.len > 0) { out.pushJsonKvStr("in", _.param_in, prev); prev = true; }
        if (_.param_name.len > 0) { out.pushJsonKvStr("name", _.param_name, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::SecuritySchemeBuilder::new()");
        if (_.scheme_type.len > 0) {
            out.pushStr(".scheme_type(");
            out.pushJsonString(_.scheme_type);
            out.pushStr(")");
        }
        if (_.scheme.len > 0) {
            out.pushStr(".scheme(");
            out.pushJsonString(_.scheme);
            out.pushStr(")");
        }
        if (_.bearer_format.len > 0) {
            out.pushStr(".bearer_format(");
            out.pushJsonString(_.bearer_format);
            out.pushStr(")");
        }
        if (_.param_in.len > 0) {
            out.pushStr(".param_in(");
            out.pushJsonString(_.param_in);
            out.pushStr(")");
        }
        if (_.param_name.len > 0) {
            out.pushStr(".param_name(");
            out.pushJsonString(_.param_name);
            out.pushStr(")");
        }
        if (_.description.len > 0) {
            out.pushStr(".description(");
            out.pushJsonString(_.description);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

/// Fluent builder for OpenAPI `Components` objects (`utoipa::openapi::ComponentsBuilder`).
pub struct ComponentsBuilder {
    pub default_schema: string;
    pub default_response: string;

    pub static fn new(): ComponentsBuilder {
        return ComponentsBuilder {
            default_schema: "",
            default_response: "",
        };
    }

    pub fn withDefaultSchema(*_, val: string) {
        _.default_schema = val;
    }

    pub fn withDefaultResponse(*_, val: string) {
        _.default_response = val;
    }

    pub fn isEmpty(): bool {
        return _.default_schema.len == 0 && _.default_response.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.default_schema.len > 0) { out.pushJsonKvStr("defaultSchema", _.default_schema, prev); prev = true; }
        if (_.default_response.len > 0) { out.pushJsonKvStr("defaultResponse", _.default_response, prev); prev = true; }
        out.pushStr("}");
    }

    pub fn emitRustCode(out: *TextBuf) {
        out.pushStr("utoipa::openapi::ComponentsBuilder::new()");
        if (_.default_schema.len > 0) {
            out.pushStr(".default_schema(");
            out.pushJsonString(_.default_schema);
            out.pushStr(")");
        }
        if (_.default_response.len > 0) {
            out.pushStr(".default_response(");
            out.pushJsonString(_.default_response);
            out.pushStr(")");
        }
        out.pushStr(".build()");
    }
}

