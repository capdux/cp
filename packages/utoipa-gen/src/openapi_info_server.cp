// packages/utoipa-gen/src/openapi_info_server.cp — OpenApi document, Info, Contact, License, Server, SecurityScheme, Tag, and JSON emitter
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/openapi.rs, src/openapi/info.rs, src/server.rs)

import { CpVec } from "cap:col";
import { TextBuf, trimAscii, strEq } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { ComponentSchemaSpec } from "./component_schema.cp";
import { EnumSchemaSpec } from "./schema_xml_enum.cp";
import { OperationSpec, httpMethodName, SecurityRequirementSpec } from "./path_operation.cp";
import { ResponseSpec } from "./path_response.cp";

/// Supported OpenAPI specification versions (`src/openapi.rs::OpenApiVersionAttr`).
pub enum OpenApiVersion {
    V3_0_3,
    V3_1_0,
}

pub fn openApiVersionString(v: OpenApiVersion): string {
    match (v) {
        OpenApiVersion.V3_0_3 => return "3.0.3",
        OpenApiVersion.V3_1_0 => return "3.1.0",
    }
}

/// OpenAPI Contact metadata (`src/openapi/info.rs`).
pub struct ContactSpec {
    pub name: string;
    pub email: string;
    pub url: string;

    pub static fn new(name: string, email: string, url: string): ContactSpec {
        return ContactSpec { name: name, email: email, url: url };
    }

    pub static fn empty(): ContactSpec {
        return ContactSpec { name: "", email: "", url: "" };
    }

    /// Parses Cargo author format `"Jane Doe <jane@example.com>"` into a `ContactSpec`
    /// (matching `src/openapi/info.rs::get_parsed_author`).
    pub static fn parseAuthor(author: string): ContactSpec {
        let lt: usize? = null;
        let gt: usize? = null;
        let i: usize = 0;
        while (i < author.len) {
            if (author[i] == 60) { lt = i; }
            else if (author[i] == 62) { gt = i; }
            i += 1;
        }
        if (l := lt) {
            if (g := gt) {
                if (g > l + 1) {
                    return ContactSpec {
                        name: trimAscii(author[0..l]),
                        email: trimAscii(author[l + 1..g]),
                        url: "",
                    };
                }
            }
        }
        return ContactSpec { name: trimAscii(author), email: "", url: "" };
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0 && _.email.len == 0 && _.url.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.name.len > 0) { out.pushJsonKvStr("name", _.name, prev); prev = true; }
        if (_.url.len > 0) { out.pushJsonKvStr("url", _.url, prev); prev = true; }
        if (_.email.len > 0) { out.pushJsonKvStr("email", _.email, prev); }
        out.pushStr("}");
    }
}

/// OpenAPI License metadata (`src/openapi/info.rs`).
pub struct LicenseSpec {
    pub name: string;
    pub identifier: string;
    pub url: string;

    pub static fn spdx(name: string, identifier: string): LicenseSpec {
        return LicenseSpec { name: name, identifier: identifier, url: "" };
    }

    pub static fn empty(): LicenseSpec {
        return LicenseSpec { name: "", identifier: "", url: "" };
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("name", _.name, false);
        if (_.identifier.len > 0) { out.pushJsonKvStr("identifier", _.identifier, true); }
        if (_.url.len > 0) { out.pushJsonKvStr("url", _.url, true); }
        out.pushStr("}");
    }
}

/// OpenAPI Info object (`src/openapi/info.rs`).
pub struct InfoSpec {
    pub title: string;
    pub version: string;
    pub description: string;
    pub terms_of_service: string;
    pub contact: ContactSpec;
    pub license: LicenseSpec;

    pub static fn new(title: string, version: string): InfoSpec {
        return InfoSpec {
            title: title,
            version: version,
            description: "",
            terms_of_service: "",
            contact: ContactSpec.empty(),
            license: LicenseSpec.empty(),
        };
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("title", _.title, false);
        out.pushJsonKvStr("version", _.version, true);
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        if (_.terms_of_service.len > 0) { out.pushJsonKvStr("termsOfService", _.terms_of_service, true); }
        if (!_.contact.isEmpty()) {
            out.pushStr(", \"contact\": ");
            _.contact.emitJson(out);
        }
        if (!_.license.isEmpty()) {
            out.pushStr(", \"license\": ");
            _.license.emitJson(out);
        }
        out.pushStr("}");
    }
}

/// Server URL variable substitution (`src/server.rs::ServerVariable`).
pub struct ServerVariableSpec {
    pub name: string;
    pub default_value: string;
    pub description: string;
    pub enum_values: CpVec<string>;

    pub static fn new(name: string, default_value: string, description: string): ServerVariableSpec {
        return ServerVariableSpec {
            name: name,
            default_value: default_value,
            description: description,
            enum_values: CpVec<string>.new(),
        };
    }

    pub fn deinit(*_) {
        _.enum_values.deinit();
    }

    pub fn addEnumValue(*_, val: string) {
        _.enum_values.push(val);
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("default", _.default_value, false);
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        if (_.enum_values.len > 0) {
            out.pushStr(", \"enum\": [");
            let i: usize = 0;
            while (i < _.enum_values.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.enum_values.data[i]);
                i += 1;
            }
            out.pushStr("]");
        }
        out.pushStr("}");
    }
}

/// OpenAPI Server object (`src/server.rs::Server`).
pub struct ServerSpec {
    pub url: string;
    pub description: string;
    pub variables: CpVec<ServerVariableSpec>;

    pub static fn new(url: string, description: string): ServerSpec {
        return ServerSpec {
            url: url,
            description: description,
            variables: CpVec<ServerVariableSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.variables.len) { _.variables.data[i].deinit(); i += 1; }
        _.variables.deinit();
    }

    pub fn addVariable(*_, v: ServerVariableSpec) {
        _.variables.push(v);
    }

    pub fn emitJson(out: *TextBuf, diags: *DiagnosticBag) {
        if (_.url.len == 0) {
            diags.pushError(UtoipaErrorCode.InvalidServerUrl, "server url cannot be empty");
        }
        out.pushStr("{");
        out.pushJsonKvStr("url", _.url, false);
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        if (_.variables.len > 0) {
            out.pushStr(", \"variables\": {");
            let i: usize = 0;
            while (i < _.variables.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.variables.data[i].name);
                out.pushStr(": ");
                _.variables.data[i].emitJson(out);
                i += 1;
            }
            out.pushStr("}");
        }
        out.pushStr("}");
    }
}

/// OpenAPI Tag object (`src/openapi.rs::Tag`).
pub struct TagSpec {
    pub name: string;
    pub description: string;
    pub external_docs_url: string;
    pub external_docs_desc: string;

    pub static fn new(name: string, description: string): TagSpec {
        return TagSpec {
            name: name,
            description: description,
            external_docs_url: "",
            external_docs_desc: "",
        };
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        out.pushJsonKvStr("name", _.name, false);
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        if (_.external_docs_url.len > 0) {
            out.pushStr(", \"externalDocs\": {");
            out.pushJsonKvStr("url", _.external_docs_url, false);
            if (_.external_docs_desc.len > 0) { out.pushJsonKvStr("description", _.external_docs_desc, true); }
            out.pushStr("}");
        }
        out.pushStr("}");
    }
}

/// OpenAPI Security Scheme type.
pub enum SecuritySchemeKind {
    ApiKeyHeader,
    ApiKeyQuery,
    ApiKeyCookie,
    HttpBearer,
    HttpBasic,
    OpenIdConnect,
}

/// OpenAPI Security Scheme specification for `components.securitySchemes`.
pub struct SecuritySchemeSpec {
    pub key: string;
    pub kind: SecuritySchemeKind;
    pub param_name: string;
    pub bearer_format: string;
    pub openid_connect_url: string;
    pub description: string;

    pub static fn bearerJwt(key: string): SecuritySchemeSpec {
        return SecuritySchemeSpec {
            key: key,
            kind: SecuritySchemeKind.HttpBearer,
            param_name: "",
            bearer_format: "JWT",
            openid_connect_url: "",
            description: "Bearer JWT authentication",
        };
    }

    pub static fn apiKeyHeader(key: string, header_name: string): SecuritySchemeSpec {
        return SecuritySchemeSpec {
            key: key,
            kind: SecuritySchemeKind.ApiKeyHeader,
            param_name: header_name,
            bearer_format: "",
            openid_connect_url: "",
            description: "",
        };
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        match (_.kind) {
            SecuritySchemeKind.ApiKeyHeader => {
                out.pushJsonKvStr("type", "apiKey", false);
                out.pushJsonKvStr("in", "header", true);
                out.pushJsonKvStr("name", _.param_name, true);
            },
            SecuritySchemeKind.ApiKeyQuery => {
                out.pushJsonKvStr("type", "apiKey", false);
                out.pushJsonKvStr("in", "query", true);
                out.pushJsonKvStr("name", _.param_name, true);
            },
            SecuritySchemeKind.ApiKeyCookie => {
                out.pushJsonKvStr("type", "apiKey", false);
                out.pushJsonKvStr("in", "cookie", true);
                out.pushJsonKvStr("name", _.param_name, true);
            },
            SecuritySchemeKind.HttpBearer => {
                out.pushJsonKvStr("type", "http", false);
                out.pushJsonKvStr("scheme", "bearer", true);
                if (_.bearer_format.len > 0) { out.pushJsonKvStr("bearerFormat", _.bearer_format, true); }
            },
            SecuritySchemeKind.HttpBasic => {
                out.pushJsonKvStr("type", "http", false);
                out.pushJsonKvStr("scheme", "basic", true);
            },
            SecuritySchemeKind.OpenIdConnect => {
                out.pushJsonKvStr("type", "openIdConnect", false);
                out.pushJsonKvStr("openIdConnectUrl", _.openid_connect_url, true);
            },
        }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        out.pushStr("}");
    }
}

/// Top-level `#[derive(OpenApi)]` document model assembling info, servers, paths, components, tags, and security.
pub struct OpenApiDocument {
    pub version: OpenApiVersion;
    pub info: InfoSpec;
    pub servers: CpVec<ServerSpec>;
    pub tags: CpVec<TagSpec>;
    pub operations: CpVec<OperationSpec>;
    pub struct_schemas: CpVec<ComponentSchemaSpec>;
    pub enum_schemas: CpVec<EnumSchemaSpec>;
    pub component_responses: CpVec<ResponseSpec>;
    pub security_schemes: CpVec<SecuritySchemeSpec>;
    pub global_security: CpVec<SecurityRequirementSpec>;

    pub static fn new(title: string, version: string): OpenApiDocument {
        return OpenApiDocument {
            version: OpenApiVersion.V3_1_0,
            info: InfoSpec.new(title, version),
            servers: CpVec<ServerSpec>.new(),
            tags: CpVec<TagSpec>.new(),
            operations: CpVec<OperationSpec>.new(),
            struct_schemas: CpVec<ComponentSchemaSpec>.new(),
            enum_schemas: CpVec<EnumSchemaSpec>.new(),
            component_responses: CpVec<ResponseSpec>.new(),
            security_schemes: CpVec<SecuritySchemeSpec>.new(),
            global_security: CpVec<SecurityRequirementSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.servers.len) { _.servers.data[i].deinit(); i += 1; }
        _.servers.deinit();
        _.tags.deinit();
        i = 0;
        while (i < _.operations.len) { _.operations.data[i].deinit(); i += 1; }
        _.operations.deinit();
        i = 0;
        while (i < _.struct_schemas.len) { _.struct_schemas.data[i].deinit(); i += 1; }
        _.struct_schemas.deinit();
        i = 0;
        while (i < _.enum_schemas.len) { _.enum_schemas.data[i].deinit(); i += 1; }
        _.enum_schemas.deinit();
        i = 0;
        while (i < _.component_responses.len) { _.component_responses.data[i].deinit(); i += 1; }
        _.component_responses.deinit();
        _.security_schemes.deinit();
        i = 0;
        while (i < _.global_security.len) { _.global_security.data[i].deinit(); i += 1; }
        _.global_security.deinit();
    }

    pub fn addServer(*_, srv: ServerSpec) { _.servers.push(srv); }
    pub fn addTag(*_, tag: TagSpec) { _.tags.push(tag); }
    pub fn addOperation(*_, op: OperationSpec) { _.operations.push(op); }
    pub fn addStructSchema(*_, sc: ComponentSchemaSpec) { _.struct_schemas.push(sc); }
    pub fn addEnumSchema(*_, ec: EnumSchemaSpec) { _.enum_schemas.push(ec); }
    pub fn addComponentResponse(*_, r: ResponseSpec) { _.component_responses.push(r); }
    pub fn addSecurityScheme(*_, ss: SecuritySchemeSpec) { _.security_schemes.push(ss); }
    pub fn addGlobalSecurity(*_, sec: SecurityRequirementSpec) { _.global_security.push(sec); }

    /// Emits the complete OpenAPI 3.0 / 3.1 JSON document into `out` and returns all referenced component names.
    pub fn emitJson(out: *TextBuf, diags: *DiagnosticBag): CpVec<string> {
        let refs = CpVec<string>.new();
        out.clear();
        out.pushStr("{");
        out.pushJsonKvStr("openapi", openApiVersionString(_.version), false);
        out.pushStr(", \"info\": ");
        _.info.emitJson(out);

        if (_.servers.len > 0) {
            out.pushStr(", \"servers\": [");
            let i: usize = 0;
            while (i < _.servers.len) {
                if (i > 0) { out.pushStr(", "); }
                _.servers.data[i].emitJson(out, diags);
                i += 1;
            }
            out.pushStr("]");
        }

        // Paths
        out.pushStr(", \"paths\": {");
        let path_buf = TextBuf.new();
        defer path_buf.deinit();
        let i: usize = 0;
        while (i < _.operations.len) {
            if (i > 0) { out.pushStr(", "); }
            _.operations.data[i].fullPath(*path_buf);
            out.pushJsonString(path_buf.asSlice());
            out.pushStr(": {");
            out.pushJsonString(httpMethodName(_.operations.data[i].method));
            out.pushStr(": ");
            _.operations.data[i].emitJson(*refs, out, diags);
            out.pushStr("}");
            i += 1;
        }
        out.pushStr("}");

        // Components
        let has_schemas = (_.struct_schemas.len + _.enum_schemas.len) > 0;
        let has_resps = _.component_responses.len > 0;
        let has_sec = _.security_schemes.len > 0;
        if (has_schemas || has_resps || has_sec) {
            out.pushStr(", \"components\": {");
            let comp_prev = false;
            if (has_schemas) {
                out.pushStr("\"schemas\": {");
                let sc_count: usize = 0;
                i = 0;
                while (i < _.struct_schemas.len) {
                    if (sc_count > 0) { out.pushStr(", "); }
                    out.pushJsonString(_.struct_schemas.data[i].schemaName());
                    out.pushStr(": ");
                    _.struct_schemas.data[i].emitJson(*refs, out, diags);
                    sc_count += 1;
                    i += 1;
                }
                i = 0;
                while (i < _.enum_schemas.len) {
                    if (sc_count > 0) { out.pushStr(", "); }
                    out.pushJsonString(_.enum_schemas.data[i].name);
                    out.pushStr(": ");
                    _.enum_schemas.data[i].emitJson(out, diags);
                    sc_count += 1;
                    i += 1;
                }
                out.pushStr("}");
                comp_prev = true;
            }
            if (has_sec) {
                if (comp_prev) { out.pushStr(", "); }
                out.pushStr("\"securitySchemes\": {");
                i = 0;
                while (i < _.security_schemes.len) {
                    if (i > 0) { out.pushStr(", "); }
                    out.pushJsonString(_.security_schemes.data[i].key);
                    out.pushStr(": ");
                    _.security_schemes.data[i].emitJson(out);
                    i += 1;
                }
                out.pushStr("}");
            }
            out.pushStr("}");
        }

        if (_.tags.len > 0) {
            out.pushStr(", \"tags\": [");
            i = 0;
            while (i < _.tags.len) {
                if (i > 0) { out.pushStr(", "); }
                _.tags.data[i].emitJson(out);
                i += 1;
            }
            out.pushStr("]");
        }

        if (_.global_security.len > 0) {
            out.pushStr(", \"security\": [");
            i = 0;
            while (i < _.global_security.len) {
                if (i > 0) { out.pushStr(", "); }
                _.global_security.data[i].emitJson(out);
                i += 1;
            }
            out.pushStr("]");
        }

        out.pushStr("}");
        return refs;
    }
}
