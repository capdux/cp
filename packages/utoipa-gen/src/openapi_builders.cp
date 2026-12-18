// packages/utoipa-gen/src/openapi_builders.cp — Fluent OpenAPI 3.1 Builder APIs
// Mirrors utoipa::openapi::* builders emitted by crates.io/utoipa-gen@6.0.1

import { CpVec } from "cap:col";
import { TextBuf, strEq } from "./text_buf.cp";
import { SchemaTypeKind, schemaTypeKindName, KnownFormat, knownFormatName } from "./schema_type.cp";
import { ValidationConstraints, SchemaExtension } from "./features_validation.cp";
import { XmlAttr, DiscriminatorSpec } from "./schema_xml_enum.cp";
import { ParameterIn, ParameterStyle, ParameterSpec } from "./into_params.cp";
import { HttpMethod, OperationSpec, SecurityRequirementSpec } from "./path_operation.cp";
import { ResponseSpec, HeaderSpec, LinkSpec } from "./path_response.cp";
import { MediaTypeSpec, RequestBodySpec, ExampleSpec, EncodingSpec } from "./path_media_body.cp";
import {
    OpenApiDocument,
    OpenApiVersion,
    InfoSpec,
    ContactSpec,
    LicenseSpec,
    ServerSpec,
    ServerVariableSpec,
    TagSpec,
    SecuritySchemeSpec,
    SecuritySchemeKind,
} from "./openapi_info_server.cp";
import { ComponentSchemaSpec, FieldSpec } from "./component_schema.cp";
import { DiagnosticBag } from "./diagnostics.cp";

/// OAuth2 Flow configuration (`authorizationCode`, `implicit`, `password`, `clientCredentials`).
pub struct OAuthFlowSpec {
    pub flow_kind: string;
    pub authorization_url: string;
    pub token_url: string;
    pub refresh_url: string;
    pub scope_names: CpVec<string>;
    pub scope_descs: CpVec<string>;

    pub static fn authorizationCode(auth_url: string, token_url: string): OAuthFlowSpec {
        return OAuthFlowSpec {
            flow_kind: "authorizationCode",
            authorization_url: auth_url,
            token_url: token_url,
            refresh_url: "",
            scope_names: CpVec<string>.new(),
            scope_descs: CpVec<string>.new(),
        };
    }

    pub static fn clientCredentials(token_url: string): OAuthFlowSpec {
        return OAuthFlowSpec {
            flow_kind: "clientCredentials",
            authorization_url: "",
            token_url: token_url,
            refresh_url: "",
            scope_names: CpVec<string>.new(),
            scope_descs: CpVec<string>.new(),
        };
    }

    pub static fn implicitFlow(auth_url: string): OAuthFlowSpec {
        return OAuthFlowSpec {
            flow_kind: "implicit",
            authorization_url: auth_url,
            token_url: "",
            refresh_url: "",
            scope_names: CpVec<string>.new(),
            scope_descs: CpVec<string>.new(),
        };
    }

    pub static fn passwordFlow(token_url: string): OAuthFlowSpec {
        return OAuthFlowSpec {
            flow_kind: "password",
            authorization_url: "",
            token_url: token_url,
            refresh_url: "",
            scope_names: CpVec<string>.new(),
            scope_descs: CpVec<string>.new(),
        };
    }

    pub fn deinit(*_) {
        _.scope_names.deinit();
        _.scope_descs.deinit();
    }

    pub fn addScope(*_, name: string, desc: string) {
        _.scope_names.push(name);
        _.scope_descs.push(desc);
    }

    pub fn setRefreshUrl(*_, url: string) {
        _.refresh_url = url;
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.authorization_url.len > 0) {
            out.pushJsonKvStr("authorizationUrl", _.authorization_url, prev);
            prev = true;
        }
        if (_.token_url.len > 0) {
            out.pushJsonKvStr("tokenUrl", _.token_url, prev);
            prev = true;
        }
        if (_.refresh_url.len > 0) {
            out.pushJsonKvStr("refreshUrl", _.refresh_url, prev);
            prev = true;
        }
        if (prev) { out.pushStr(", "); }
        out.pushStr("\"scopes\": {");
        let i: usize = 0;
        while (i < _.scope_names.len && i < _.scope_descs.len) {
            if (i > 0) { out.pushStr(", "); }
            out.pushJsonString(_.scope_names.data[i]);
            out.pushStr(": ");
            out.pushJsonString(_.scope_descs.data[i]);
            i += 1;
        }
        out.pushStr("}}");
    }
}

/// Fluent builder for constructing OpenAPI `Object` schemas (`ObjectBuilder`).
pub struct ObjectSchemaBuilder {
    pub schema_type: SchemaTypeKind;
    pub format: KnownFormat;
    pub title: string;
    pub description: string;
    pub default_val: string;
    pub example_val: string;
    pub nullable: bool;
    pub read_only: bool;
    pub write_only: bool;
    pub deprecated: bool;
    pub prop_names: CpVec<string>;
    pub prop_schemas: CpVec<string>;
    pub required_fields: CpVec<string>;
    pub validation: ValidationConstraints;
    pub xml: XmlAttr;
    pub extensions: CpVec<SchemaExtension>;

    pub static fn new(): ObjectSchemaBuilder {
        return ObjectSchemaBuilder {
            schema_type: SchemaTypeKind.Object,
            format: KnownFormat.None,
            title: "",
            description: "",
            default_val: "",
            example_val: "",
            nullable: false,
            read_only: false,
            write_only: false,
            deprecated: false,
            prop_names: CpVec<string>.new(),
            prop_schemas: CpVec<string>.new(),
            required_fields: CpVec<string>.new(),
            validation: ValidationConstraints.empty(),
            xml: XmlAttr.empty(),
            extensions: CpVec<SchemaExtension>.new(),
        };
    }

    pub fn deinit(*_) {
        _.prop_names.deinit();
        _.prop_schemas.deinit();
        _.required_fields.deinit();
        _.extensions.deinit();
    }

    pub fn schemaType(*_, kind: SchemaTypeKind) { _.schema_type = kind; }
    pub fn formatKind(*_, fmt: KnownFormat) { _.format = fmt; }
    pub fn withTitle(*_, t: string) { _.title = t; }
    pub fn withDescription(*_, d: string) { _.description = d; }
    pub fn withDefault(*_, v: string) { _.default_val = v; }
    pub fn withExample(*_, v: string) { _.example_val = v; }
    pub fn setNullable(*_, b: bool) { _.nullable = b; }
    pub fn setReadOnly(*_, b: bool) { _.read_only = b; }
    pub fn setWriteOnly(*_, b: bool) { _.write_only = b; }
    pub fn setDeprecated(*_, b: bool) { _.deprecated = b; }
    pub fn setMinimum(*_, v: i64) { _.validation.minimum = v; }
    pub fn setMaximum(*_, v: i64) { _.validation.maximum = v; }
    pub fn setMinLength(*_, v: usize) { _.validation.min_length = v; }
    pub fn setMaxLength(*_, v: usize) { _.validation.max_length = v; }
    pub fn setPattern(*_, p: string) { _.validation.pattern = p; }
    pub fn setXml(*_, x: XmlAttr) { _.xml = x; }

    pub fn addProperty(*_, name: string, schema_json: string) {
        _.prop_names.push(name);
        _.prop_schemas.push(schema_json);
    }

    pub fn addRequired(*_, name: string) {
        _.required_fields.push(name);
    }

    pub fn addExtension(*_, key: string, val_json: string) {
        _.extensions.push(SchemaExtension.new(key, val_json));
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        if (_.nullable) {
            out.pushStr("\"type\": [");
            out.pushJsonString(schemaTypeKindName(_.schema_type));
            out.pushStr(", \"null\"]");
        } else {
            out.pushStr("\"type\": ");
            out.pushJsonString(schemaTypeKindName(_.schema_type));
        }
        let prev = true;
        if (_.format != KnownFormat.None) {
            out.pushJsonKvStr("format", knownFormatName(_.format), prev);
        }
        if (_.title.len > 0) { out.pushJsonKvStr("title", _.title, prev); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); }
        if (_.default_val.len > 0) { out.pushJsonKvStr("default", _.default_val, prev); }
        if (_.example_val.len > 0) { out.pushJsonKvStr("example", _.example_val, prev); }
        if (_.read_only) { out.pushJsonKvBool("readOnly", true, prev); }
        if (_.write_only) { out.pushJsonKvBool("writeOnly", true, prev); }
        if (_.deprecated) { out.pushJsonKvBool("deprecated", true, prev); }
        _.validation.emitJsonProperties(out, *prev);

        if (!_.xml.isEmpty()) {
            out.pushStr(", \"xml\": ");
            _.xml.emitJson(out);
        }

        if (_.prop_names.len > 0) {
            out.pushStr(", \"properties\": {");
            let i: usize = 0;
            while (i < _.prop_names.len && i < _.prop_schemas.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.prop_names.data[i]);
                out.pushStr(": ");
                out.pushStr(_.prop_schemas.data[i]);
                i += 1;
            }
            out.pushStr("}");
        }

        if (_.required_fields.len > 0) {
            out.pushStr(", \"required\": [");
            let i: usize = 0;
            while (i < _.required_fields.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushJsonString(_.required_fields.data[i]);
                i += 1;
            }
            out.pushStr("]");
        }

        let ei: usize = 0;
        while (ei < _.extensions.len) {
            out.pushStr(", ");
            out.pushJsonString(_.extensions.data[ei].key);
            out.pushStr(": ");
            out.pushStr(_.extensions.data[ei].json_value);
            ei += 1;
        }
        out.pushStr("}");
    }
}

/// Fluent builder for `Array` schemas (`ArrayBuilder`).
pub struct ArraySchemaBuilder {
    pub item_schema_json: string;
    pub title: string;
    pub description: string;
    pub min_items: usize?;
    pub max_items: usize?;
    pub unique_items: bool;
    pub nullable: bool;

    pub static fn new(item_schema_json: string): ArraySchemaBuilder {
        return ArraySchemaBuilder {
            item_schema_json: item_schema_json,
            title: "",
            description: "",
            min_items: null,
            max_items: null,
            unique_items: false,
            nullable: false,
        };
    }

    pub fn withTitle(*_, t: string) { _.title = t; }
    pub fn withDescription(*_, d: string) { _.description = d; }
    pub fn setMinItems(*_, n: usize) { _.min_items = n; }
    pub fn setMaxItems(*_, n: usize) { _.max_items = n; }
    pub fn setUniqueItems(*_, b: bool) { _.unique_items = b; }
    pub fn setNullable(*_, b: bool) { _.nullable = b; }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        if (_.nullable) {
            out.pushStr("\"type\": [\"array\", \"null\"]");
        } else {
            out.pushStr("\"type\": \"array\"");
        }
        out.pushStr(", \"items\": ");
        out.pushStr(_.item_schema_json);
        if (_.title.len > 0) { out.pushJsonKvStr("title", _.title, true); }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, true); }
        if (mn := _.min_items) { out.pushJsonKvUsize("minItems", mn, true); }
        if (mx := _.max_items) { out.pushJsonKvUsize("maxItems", mx, true); }
        if (_.unique_items) { out.pushJsonKvBool("uniqueItems", true, true); }
        out.pushStr("}");
    }
}

/// Composition keyword (`oneOf`, `allOf`, `anyOf`).
pub enum CompositionKind {
    OneOf,
    AllOf,
    AnyOf,
}

/// Fluent builder for `OneOf`, `AllOf`, and `AnyOf` polymorphic schemas.
pub struct CompositeSchemaBuilder {
    pub kind: CompositionKind;
    pub title: string;
    pub description: string;
    pub items_json: CpVec<string>;
    pub discriminator: DiscriminatorSpec?;

    pub static fn oneOf(): CompositeSchemaBuilder {
        return CompositeSchemaBuilder {
            kind: CompositionKind.OneOf,
            title: "",
            description: "",
            items_json: CpVec<string>.new(),
            discriminator: null,
        };
    }

    pub static fn allOf(): CompositeSchemaBuilder {
        return CompositeSchemaBuilder {
            kind: CompositionKind.AllOf,
            title: "",
            description: "",
            items_json: CpVec<string>.new(),
            discriminator: null,
        };
    }

    pub static fn anyOf(): CompositeSchemaBuilder {
        return CompositeSchemaBuilder {
            kind: CompositionKind.AnyOf,
            title: "",
            description: "",
            items_json: CpVec<string>.new(),
            discriminator: null,
        };
    }

    pub fn deinit(*_) {
        _.items_json.deinit();
    }

    pub fn addItem(*_, schema_json: string) {
        _.items_json.push(schema_json);
    }

    pub fn setTitle(*_, t: string) { _.title = t; }
    pub fn setDescription(*_, d: string) { _.description = d; }
    pub fn setDiscriminator(*_, disc: DiscriminatorSpec) { _.discriminator = disc; }

    pub fn keyword(): string {
        match (_.kind) {
            CompositionKind.OneOf => return "oneOf",
            CompositionKind.AllOf => return "allOf",
            CompositionKind.AnyOf => return "anyOf",
        }
    }

    pub fn emitJson(out: *TextBuf) {
        out.pushStr("{");
        let prev = false;
        if (_.title.len > 0) { out.pushJsonKvStr("title", _.title, prev); prev = true; }
        if (_.description.len > 0) { out.pushJsonKvStr("description", _.description, prev); prev = true; }
        if (prev) { out.pushStr(", "); }
        out.pushJsonString(_.keyword());
        out.pushStr(": [");
        let i: usize = 0;
        while (i < _.items_json.len) {
            if (i > 0) { out.pushStr(", "); }
            out.pushStr(_.items_json.data[i]);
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

/// High-level fluent `OpenApiBuilder` wrapping `OpenApiDocument`.
pub struct OpenApiBuilder {
    pub doc: OpenApiDocument;

    pub static fn new(title: string, api_version: string): OpenApiBuilder {
        return OpenApiBuilder { doc: OpenApiDocument.new(title, api_version) };
    }

    pub fn deinit(*_) {
        _.doc.deinit();
    }

    pub fn version(*_, v: OpenApiVersion) { _.doc.version = v; }
    pub fn description(*_, desc: string) { _.doc.info.description = desc; }
    pub fn termsOfService(*_, tos: string) { _.doc.info.terms_of_service = tos; }
    pub fn contact(*_, c: ContactSpec) { _.doc.info.contact = c; }
    pub fn license(*_, l: LicenseSpec) { _.doc.info.license = l; }
    pub fn server(*_, srv: ServerSpec) { _.doc.addServer(srv); }
    pub fn tag(*_, t: TagSpec) { _.doc.addTag(t); }
    pub fn operation(*_, op: OperationSpec) { _.doc.addOperation(op); }
    pub fn schema(*_, sc: ComponentSchemaSpec) { _.doc.addStructSchema(sc); }
    pub fn securityScheme(*_, ss: SecuritySchemeSpec) { _.doc.addSecurityScheme(ss); }
    pub fn security(*_, sec: SecurityRequirementSpec) { _.doc.addGlobalSecurity(sec); }

    pub fn buildJson(out: *TextBuf, diags: *DiagnosticBag): CpVec<string> {
        return _.doc.emitJson(out, diags);
    }
}
