// packages/utoipa-gen/src/into_params.cp — OpenAPI Parameter & IntoParams derive generator
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/component/into_params.rs & src/path/parameter.rs)

import { CpVec } from "cap:col";
import { TextBuf, strEq } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { SchemaFeatures } from "./features_validation.cp";
import { emitTypeSchemaJson } from "./component_schema.cp";
import { SerdeContainer, SerdeValue } from "./serde_attrs.cp";

/// OpenAPI parameter location (`in` field).
pub enum ParameterIn {
    Query,
    Header,
    Path,
    Cookie,
}

/// Returns the OpenAPI `"in"` string value for a `ParameterIn`.
pub fn parameterInName(loc: ParameterIn): string {
    match (loc) {
        ParameterIn.Query => return "query",
        ParameterIn.Header => return "header",
        ParameterIn.Path => return "path",
        ParameterIn.Cookie => return "cookie",
    }
}

/// Parses a parameter location string ("query", "header", "path", "cookie").
pub fn parseParameterIn(raw: string): ParameterIn? {
    if (strEq(raw, "query") || strEq(raw, "Query")) { return ParameterIn.Query; }
    if (strEq(raw, "header") || strEq(raw, "Header")) { return ParameterIn.Header; }
    if (strEq(raw, "path") || strEq(raw, "Path")) { return ParameterIn.Path; }
    if (strEq(raw, "cookie") || strEq(raw, "Cookie")) { return ParameterIn.Cookie; }
    return null;
}

/// OpenAPI parameter serialization styles (`src/path/parameter.rs::ParameterStyle`).
pub enum ParameterStyle {
    Default,
    Matrix,
    Label,
    Form,
    Simple,
    SpaceDelimited,
    PipeDelimited,
    DeepObject,
}

/// Returns the OpenAPI `"style"` keyword string, or `""` for `Default`.
pub fn parameterStyleName(style: ParameterStyle): string {
    match (style) {
        ParameterStyle.Default => return "",
        ParameterStyle.Matrix => return "matrix",
        ParameterStyle.Label => return "label",
        ParameterStyle.Form => return "form",
        ParameterStyle.Simple => return "simple",
        ParameterStyle.SpaceDelimited => return "spaceDelimited",
        ParameterStyle.PipeDelimited => return "pipeDelimited",
        ParameterStyle.DeepObject => return "deepObject",
    }
}

/// Parses a parameter style string.
pub fn parseParameterStyle(raw: string): ParameterStyle? {
    if (strEq(raw, "matrix") || strEq(raw, "Matrix")) { return ParameterStyle.Matrix; }
    if (strEq(raw, "label") || strEq(raw, "Label")) { return ParameterStyle.Label; }
    if (strEq(raw, "form") || strEq(raw, "Form")) { return ParameterStyle.Form; }
    if (strEq(raw, "simple") || strEq(raw, "Simple")) { return ParameterStyle.Simple; }
    if (strEq(raw, "spaceDelimited") || strEq(raw, "SpaceDelimited")) { return ParameterStyle.SpaceDelimited; }
    if (strEq(raw, "pipeDelimited") || strEq(raw, "PipeDelimited")) { return ParameterStyle.PipeDelimited; }
    if (strEq(raw, "deepObject") || strEq(raw, "DeepObject")) { return ParameterStyle.DeepObject; }
    return null;
}

/// Validates whether a `ParameterStyle` is permitted for a given `ParameterIn` location per OpenAPI 3.1.
pub fn isStyleValidForLocation(style: ParameterStyle, loc: ParameterIn): bool {
    if (style == ParameterStyle.Default) {
        return true;
    }
    match (loc) {
        ParameterIn.Path => return style == ParameterStyle.Matrix || style == ParameterStyle.Label || style == ParameterStyle.Simple,
        ParameterIn.Query => return style == ParameterStyle.Form || style == ParameterStyle.SpaceDelimited || style == ParameterStyle.PipeDelimited || style == ParameterStyle.DeepObject,
        ParameterIn.Header => return style == ParameterStyle.Simple,
        ParameterIn.Cookie => return style == ParameterStyle.Form,
    }
}

/// Complete OpenAPI Parameter object specification.
pub struct ParameterSpec {
    pub name: string;
    pub location: ParameterIn;
    pub type_name: string;
    pub description: string;
    pub required: bool;
    pub deprecated: bool;
    pub style: ParameterStyle;
    pub explode: bool?;
    pub allow_reserved: bool;
    pub features: SchemaFeatures;
    pub serde: SerdeValue;

    pub static fn new(name: string, location: ParameterIn, type_name: string, required: bool): ParameterSpec {
        return ParameterSpec {
            name: name,
            location: location,
            type_name: type_name,
            description: "",
            required: required,
            deprecated: false,
            style: ParameterStyle.Default,
            explode: null,
            allow_reserved: false,
            features: SchemaFeatures.empty(),
            serde: SerdeValue.defaults(),
        };
    }

    pub fn deinit(*_) {
        _.features.deinit();
    }

    pub fn validate(diags: *DiagnosticBag): bool {
        let ok = true;
        if (_.location == ParameterIn.Path && !_.required) {
            diags.pushError(UtoipaErrorCode.PathParamNotRequired, _.name);
            ok = false;
        }
        if (!isStyleValidForLocation(_.style, _.location)) {
            diags.pushError(UtoipaErrorCode.InvalidParameterStyle, _.name);
            ok = false;
        }
        return ok;
    }

    /// Emits this OpenAPI Parameter object as JSON into `out`.
    pub fn emitJson(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        * = _.validate(diags);
        out.pushStr("{");
        out.pushJsonKvStr("name", _.name, false);
        out.pushJsonKvStr("in", parameterInName(_.location), true);
        if (_.description.len > 0) {
            out.pushJsonKvStr("description", _.description, true);
        }
        if (_.required || _.location == ParameterIn.Path) {
            out.pushJsonKvBool("required", true, true);
        }
        if (_.deprecated) {
            out.pushJsonKvBool("deprecated", true, true);
        }
        if (_.style != ParameterStyle.Default) {
            out.pushJsonKvStr("style", parameterStyleName(_.style), true);
        }
        if (ex := _.explode) {
            out.pushJsonKvBool("explode", ex, true);
        }
        if (_.allow_reserved) {
            out.pushJsonKvBool("allowReserved", true, true);
        }
        out.pushStr(", \"schema\": ");
        emitTypeSchemaJson(_.type_name, _.features, refs_out, out);
        out.pushStr("}");
    }
}

/// Struct-level `#[derive(IntoParams)]` specification generating a list of OpenAPI Parameters.
pub struct IntoParamsSpec {
    pub struct_name: string;
    pub default_location: ParameterIn;
    pub serde: SerdeContainer;
    pub params: CpVec<ParameterSpec>;

    pub static fn new(struct_name: string, default_location: ParameterIn): IntoParamsSpec {
        return IntoParamsSpec {
            struct_name: struct_name,
            default_location: default_location,
            serde: SerdeContainer.defaults(),
            params: CpVec<ParameterSpec>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.params.len) {
            _.params.data[i].deinit();
            i += 1;
        }
        _.params.deinit();
    }

    pub fn addParam(*_, p: ParameterSpec) {
        _.params.push(p);
    }

    /// Emits a JSON array of all expanded parameters into `out`.
    pub fn emitJsonArray(refs_out: *CpVec<string>, out: *TextBuf, diags: *DiagnosticBag) {
        out.pushStr("[");
        let emitted: usize = 0;
        let i: usize = 0;
        while (i < _.params.len) {
            if (!_.params.data[i].serde.isSkipped()) {
                if (emitted > 0) { out.pushStr(", "); }
                _.params.data[i].emitJson(refs_out, out, diags);
                emitted += 1;
            }
            i += 1;
        }
        out.pushStr("]");
    }
}
