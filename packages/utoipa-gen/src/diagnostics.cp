// packages/utoipa-gen/src/diagnostics.cp — Diagnostics, Suggestions, and error reporting for utoipa-gen
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/token_stream.rs)

import { Vec } from "cap:collections";
import { TextBuf } from "./text_buf.cp";

/// Severity level of a `utoipa-gen` macro diagnostic.
pub enum DiagnosticLevel {
    Error,
    Warning,
    Help,
    Note,
}

/// Structured suggestion attached to a diagnostic (matching `token_stream.rs::Suggestion`).
pub enum SuggestionKind {
    None,
    HelpMessage,
    UseInstead,
    AddAttribute,
    RemoveAttribute,
}

/// Complete catalog of `utoipa-gen` macro and OpenAPI specification validation error codes.
pub enum UtoipaErrorCode {
    InvalidAttribute,
    UnknownAttributeKey,
    DuplicateAttribute,
    MissingRequiredField,
    InvalidHttpMethod,
    InvalidPathTemplate,
    UnmatchedPathParam,
    InvalidStatusCode,
    DuplicateStatusCode,
    InvalidMediaType,
    InvalidParameterIn,
    InvalidParameterStyle,
    PathParamNotRequired,
    InvalidSchemaType,
    UnknownFormat,
    InvalidValidationConstraint,
    MinGreaterThanMax,
    InvalidRegexPattern,
    InvalidSerdeRule,
    ConflictingSerdeTag,
    UnsupportedUnionSchema,
    EmptyEnumSchema,
    InvalidDiscriminator,
    InvalidXmlAttribute,
    InvalidServerUrl,
    UndefinedServerVariable,
    InvalidSecurityScheme,
    InvalidOpenApiVersion,
    DuplicateComponentName,
    CircularSchemaRef,
    InvalidRouteExtractor,
    InvalidLinkTarget,
    InvalidHeaderName,
    InvalidExampleValue,
    InternalCodegenError,
}

/// Returns the error code tag (e.g. `"UT001"`) for a `UtoipaErrorCode`.
pub fn errorCodeTag(code: UtoipaErrorCode): string {
    match (code) {
        UtoipaErrorCode.InvalidAttribute => return "UT001",
        UtoipaErrorCode.UnknownAttributeKey => return "UT002",
        UtoipaErrorCode.DuplicateAttribute => return "UT003",
        UtoipaErrorCode.MissingRequiredField => return "UT004",
        UtoipaErrorCode.InvalidHttpMethod => return "UT005",
        UtoipaErrorCode.InvalidPathTemplate => return "UT006",
        UtoipaErrorCode.UnmatchedPathParam => return "UT007",
        UtoipaErrorCode.InvalidStatusCode => return "UT008",
        UtoipaErrorCode.DuplicateStatusCode => return "UT009",
        UtoipaErrorCode.InvalidMediaType => return "UT010",
        UtoipaErrorCode.InvalidParameterIn => return "UT011",
        UtoipaErrorCode.InvalidParameterStyle => return "UT012",
        UtoipaErrorCode.PathParamNotRequired => return "UT013",
        UtoipaErrorCode.InvalidSchemaType => return "UT014",
        UtoipaErrorCode.UnknownFormat => return "UT015",
        UtoipaErrorCode.InvalidValidationConstraint => return "UT016",
        UtoipaErrorCode.MinGreaterThanMax => return "UT017",
        UtoipaErrorCode.InvalidRegexPattern => return "UT018",
        UtoipaErrorCode.InvalidSerdeRule => return "UT019",
        UtoipaErrorCode.ConflictingSerdeTag => return "UT020",
        UtoipaErrorCode.UnsupportedUnionSchema => return "UT021",
        UtoipaErrorCode.EmptyEnumSchema => return "UT022",
        UtoipaErrorCode.InvalidDiscriminator => return "UT023",
        UtoipaErrorCode.InvalidXmlAttribute => return "UT024",
        UtoipaErrorCode.InvalidServerUrl => return "UT025",
        UtoipaErrorCode.UndefinedServerVariable => return "UT026",
        UtoipaErrorCode.InvalidSecurityScheme => return "UT027",
        UtoipaErrorCode.InvalidOpenApiVersion => return "UT028",
        UtoipaErrorCode.DuplicateComponentName => return "UT029",
        UtoipaErrorCode.CircularSchemaRef => return "UT030",
        UtoipaErrorCode.InvalidRouteExtractor => return "UT031",
        UtoipaErrorCode.InvalidLinkTarget => return "UT032",
        UtoipaErrorCode.InvalidHeaderName => return "UT033",
        UtoipaErrorCode.InvalidExampleValue => return "UT034",
        UtoipaErrorCode.InternalCodegenError => return "UT099",
    }
}

/// Returns a descriptive default message for each `UtoipaErrorCode`.
pub fn errorCodeMessage(code: UtoipaErrorCode): string {
    match (code) {
        UtoipaErrorCode.InvalidAttribute => return "invalid utoipa attribute syntax",
        UtoipaErrorCode.UnknownAttributeKey => return "unrecognized key in utoipa attribute",
        UtoipaErrorCode.DuplicateAttribute => return "duplicate utoipa attribute option specified",
        UtoipaErrorCode.MissingRequiredField => return "missing required attribute argument",
        UtoipaErrorCode.InvalidHttpMethod => return "invalid HTTP method in #[utoipa::path(...)]",
        UtoipaErrorCode.InvalidPathTemplate => return "invalid OpenAPI path template (must start with '/')",
        UtoipaErrorCode.UnmatchedPathParam => return "path template placeholder has no matching parameter",
        UtoipaErrorCode.InvalidStatusCode => return "invalid HTTP status code in response specification",
        UtoipaErrorCode.DuplicateStatusCode => return "duplicate HTTP status code in responses",
        UtoipaErrorCode.InvalidMediaType => return "invalid MIME media type specification",
        UtoipaErrorCode.InvalidParameterIn => return "invalid parameter location (expected query, header, path, or cookie)",
        UtoipaErrorCode.InvalidParameterStyle => return "invalid OpenAPI parameter serialization style",
        UtoipaErrorCode.PathParamNotRequired => return "OpenAPI path parameters must always be required",
        UtoipaErrorCode.InvalidSchemaType => return "invalid or unsupported OpenAPI schema type",
        UtoipaErrorCode.UnknownFormat => return "unrecognized OpenAPI schema format identifier",
        UtoipaErrorCode.InvalidValidationConstraint => return "invalid JSON Schema validation constraint",
        UtoipaErrorCode.MinGreaterThanMax => return "minimum constraint cannot exceed maximum constraint",
        UtoipaErrorCode.InvalidRegexPattern => return "invalid regular expression pattern in schema validation",
        UtoipaErrorCode.InvalidSerdeRule => return "unrecognized #[serde(rename_all = ...)] case rule",
        UtoipaErrorCode.ConflictingSerdeTag => return "conflicting #[serde(tag/content/untagged)] enum attributes",
        UtoipaErrorCode.UnsupportedUnionSchema => return "Rust unions are not supported by #[derive(ToSchema)]",
        UtoipaErrorCode.EmptyEnumSchema => return "cannot derive ToSchema for an uninhabited enum with no variants",
        UtoipaErrorCode.InvalidDiscriminator => return "discriminator requires tagged enum or oneOf schema",
        UtoipaErrorCode.InvalidXmlAttribute => return "invalid #[xml(...)] attribute configuration",
        UtoipaErrorCode.InvalidServerUrl => return "server URL cannot be empty",
        UtoipaErrorCode.UndefinedServerVariable => return "server URL references an undefined {variable}",
        UtoipaErrorCode.InvalidSecurityScheme => return "invalid OpenAPI security scheme configuration",
        UtoipaErrorCode.InvalidOpenApiVersion => return "unsupported OpenAPI version (expected 3.0.3 or 3.1.0)",
        UtoipaErrorCode.DuplicateComponentName => return "duplicate component schema or response name registered",
        UtoipaErrorCode.CircularSchemaRef => return "unbounded circular schema reference without $ref indirection",
        UtoipaErrorCode.InvalidRouteExtractor => return "unsupported web framework route extractor signature",
        UtoipaErrorCode.InvalidLinkTarget => return "response link must specify either operationRef or operationId",
        UtoipaErrorCode.InvalidHeaderName => return "response header name cannot be empty",
        UtoipaErrorCode.InvalidExampleValue => return "example cannot specify both value and externalValue",
        UtoipaErrorCode.InternalCodegenError => return "internal utoipa-gen code generation error",
    }
}

/// Source span attached to a `Diagnostic`.
pub struct DiagSpan {
    pub line: usize;
    pub col: usize;
    pub item_name: string;

    pub static fn unknown(): DiagSpan {
        return DiagSpan { line: 0, col: 0, item_name: "" };
    }

    pub static fn forItem(item_name: string, line: usize, col: usize): DiagSpan {
        return DiagSpan { line: line, col: col, item_name: item_name };
    }
}

/// Single diagnostic message with optional suggestion and help text.
/// Matches `utoipa-gen/src/token_stream.rs::Diagnostics`.
pub struct Diagnostic {
    pub code: UtoipaErrorCode;
    pub level: DiagnosticLevel;
    pub message: string;
    pub help: string;
    pub note: string;
    pub suggestion_kind: SuggestionKind;
    pub span: DiagSpan;

    pub static fn err(code: UtoipaErrorCode, detail: string): Diagnostic {
        let msg = detail;
        if (msg.len == 0) {
            msg = errorCodeMessage(code);
        }
        return Diagnostic {
            code: code,
            level: DiagnosticLevel.Error,
            message: msg,
            help: "",
            note: "",
            suggestion_kind: SuggestionKind.None,
            span: DiagSpan.unknown(),
        };
    }

    pub static fn errWithHelp(code: UtoipaErrorCode, detail: string, help: string): Diagnostic {
        let d = Diagnostic.err(code, detail);
        d.help = help;
        d.suggestion_kind = SuggestionKind.HelpMessage;
        return d;
    }

    pub static fn warn(code: UtoipaErrorCode, detail: string): Diagnostic {
        let d = Diagnostic.err(code, detail);
        d.level = DiagnosticLevel.Warning;
        return d;
    }

    pub fn formatInto(out: *TextBuf) {
        if (_.level == DiagnosticLevel.Error) {
            out.pushStr("error[");
        } else if (_.level == DiagnosticLevel.Warning) {
            out.pushStr("warning[");
        } else {
            out.pushStr("note[");
        }
        out.pushStr(errorCodeTag(_.code));
        out.pushStr("]: ");
        out.pushLine(_.message);
        if (_.help.len > 0) {
            out.pushStr("  = help: ");
            out.pushLine(_.help);
        }
        if (_.note.len > 0) {
            out.pushStr("  = note: ");
            out.pushLine(_.note);
        }
    }
}

/// Accumulates diagnostics emitted across schema, path, and OpenAPI generation passes.
pub struct DiagnosticBag {
    pub items: Vec<Diagnostic>;
    pub error_count: usize;
    pub warning_count: usize;

    pub static fn new(): DiagnosticBag {
        return DiagnosticBag {
            items: Vec<Diagnostic>.new(),
            error_count: 0,
            warning_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn push(*_, d: Diagnostic) {
        if (d.level == DiagnosticLevel.Error) {
            _.error_count += 1;
        } else if (d.level == DiagnosticLevel.Warning) {
            _.warning_count += 1;
        }
        _.items.push(d);
    }

    pub fn pushError(*_, code: UtoipaErrorCode, detail: string) {
        _.push(Diagnostic.err(code, detail));
    }

    pub fn pushErrorWithHelp(*_, code: UtoipaErrorCode, detail: string, help: string) {
        _.push(Diagnostic.errWithHelp(code, detail, help));
    }

    pub fn pushWarning(*_, code: UtoipaErrorCode, detail: string) {
        _.push(Diagnostic.warn(code, detail));
    }

    pub fn hasErrors(): bool {
        return _.error_count > 0;
    }

    pub fn isClean(): bool {
        return _.error_count == 0 && _.warning_count == 0;
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn clear(*_) {
        _.items.clear();
        _.error_count = 0;
        _.warning_count = 0;
    }

    pub fn hasCode(code: UtoipaErrorCode): bool {
        let i: usize = 0;
        while (i < _.items.len) {
            if (_.items.data[i].code == code) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn formatAll(out: *TextBuf) {
        out.clear();
        let i: usize = 0;
        while (i < _.items.len) {
            _.items.data[i].formatInto(out);
            i += 1;
        }
    }
}
