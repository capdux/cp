// packages/utoipa-gen/src/features_validation.cp — Schema features, JSON Schema validation constraints, and extensions
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/component/features/{attributes,validation,validators,attributes/extensions}.rs)

import { Vec } from "cap:collections";
import { TextBuf, trimAscii, unquote, strEq, strStartsWith, splitTopLevel, parseI64, parseUsize } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { KnownFormat, parseKnownFormat, knownFormatName } from "./schema_type.cp";
import { findAssignPos } from "./serde_attrs.cp";

/// Vendor extension `x-*` attached to a schema, operation, or OpenAPI document.
pub struct SchemaExtension {
    pub key: string;
    pub json_value: string;

    pub static fn new(key: string, json_value: string): SchemaExtension {
        return SchemaExtension { key: key, json_value: json_value };
    }
}

/// JSON Schema numeric, string, array, and object validation constraints
/// (`src/component/features/validation.rs`).
pub struct ValidationConstraints {
    pub multiple_of: i64?;
    pub maximum: i64?;
    pub minimum: i64?;
    pub exclusive_maximum: i64?;
    pub exclusive_minimum: i64?;
    pub max_length: usize?;
    pub min_length: usize?;
    pub pattern: string;
    pub max_items: usize?;
    pub min_items: usize?;
    pub unique_items: bool;
    pub max_properties: usize?;
    pub min_properties: usize?;

    pub static fn empty(): ValidationConstraints {
        return ValidationConstraints {
            multiple_of: null,
            maximum: null,
            minimum: null,
            exclusive_maximum: null,
            exclusive_minimum: null,
            max_length: null,
            min_length: null,
            pattern: "",
            max_items: null,
            min_items: null,
            unique_items: false,
            max_properties: null,
            min_properties: null,
        };
    }

    /// Validates internal consistency (e.g. `minimum <= maximum`, `minLength <= maxLength`).
    pub fn validate(diags: *DiagnosticBag): bool {
        let ok = true;
        if (mn := _.minimum) {
            if (mx := _.maximum) {
                if (mn > mx) {
                    diags.pushError(UtoipaErrorCode.MinGreaterThanMax, "minimum exceeds maximum");
                    ok = false;
                }
            }
        }
        if (mn_l := _.min_length) {
            if (mx_l := _.max_length) {
                if (mn_l > mx_l) {
                    diags.pushError(UtoipaErrorCode.MinGreaterThanMax, "minLength exceeds maxLength");
                    ok = false;
                }
            }
        }
        if (mn_i := _.min_items) {
            if (mx_i := _.max_items) {
                if (mn_i > mx_i) {
                    diags.pushError(UtoipaErrorCode.MinGreaterThanMax, "minItems exceeds maxItems");
                    ok = false;
                }
            }
        }
        if (mn_p := _.min_properties) {
            if (mx_p := _.max_properties) {
                if (mn_p > mx_p) {
                    diags.pushError(UtoipaErrorCode.MinGreaterThanMax, "minProperties exceeds maxProperties");
                    ok = false;
                }
            }
        }
        if (mo := _.multiple_of) {
            if (mo <= 0) {
                diags.pushError(UtoipaErrorCode.InvalidValidationConstraint, "multipleOf must be strictly positive");
                ok = false;
            }
        }
        return ok;
    }

    /// Emits all active validation keywords as JSON object properties into `out`.
    pub fn emitJsonProperties(out: *TextBuf, has_prev: *bool) {
        if (v := _.multiple_of) {
            out.pushJsonKvI64("multipleOf", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.maximum) {
            out.pushJsonKvI64("maximum", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.minimum) {
            out.pushJsonKvI64("minimum", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.exclusive_maximum) {
            out.pushJsonKvI64("exclusiveMaximum", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.exclusive_minimum) {
            out.pushJsonKvI64("exclusiveMinimum", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.max_length) {
            out.pushJsonKvUsize("maxLength", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.min_length) {
            out.pushJsonKvUsize("minLength", v, has_prev.*);
            has_prev.* = true;
        }
        if (_.pattern.len > 0) {
            out.pushJsonKvStr("pattern", _.pattern, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.max_items) {
            out.pushJsonKvUsize("maxItems", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.min_items) {
            out.pushJsonKvUsize("minItems", v, has_prev.*);
            has_prev.* = true;
        }
        if (_.unique_items) {
            out.pushJsonKvBool("uniqueItems", true, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.max_properties) {
            out.pushJsonKvUsize("maxProperties", v, has_prev.*);
            has_prev.* = true;
        }
        if (v := _.min_properties) {
            out.pushJsonKvUsize("minProperties", v, has_prev.*);
            has_prev.* = true;
        }
    }
}

/// Complete `#[schema(...)]` feature set attached to a schema, field, or parameter.
/// Matches `utoipa-gen/src/component/features.rs::Feature`.
pub struct SchemaFeatures {
    pub title: string;
    pub description: string;
    pub example: string;
    pub default_value: string;
    pub format_override: KnownFormat;
    pub value_type_override: string;
    pub content_encoding: string;
    pub content_media_type: string;
    pub inline_schema: bool;
    pub nullable: bool;
    pub read_only: bool;
    pub write_only: bool;
    pub deprecated: bool;
    pub required_override: bool?;
    pub ignore: bool;
    pub additional_properties: bool?;
    pub validation: ValidationConstraints;
    pub extensions: Vec<SchemaExtension>;

    pub static fn empty(): SchemaFeatures {
        return SchemaFeatures {
            title: "",
            description: "",
            example: "",
            default_value: "",
            format_override: KnownFormat.None,
            value_type_override: "",
            content_encoding: "",
            content_media_type: "",
            inline_schema: false,
            nullable: false,
            read_only: false,
            write_only: false,
            deprecated: false,
            required_override: null,
            ignore: false,
            additional_properties: null,
            validation: ValidationConstraints.empty(),
            extensions: Vec<SchemaExtension>.new(),
        };
    }

    pub fn deinit(*_) {
        _.extensions.deinit();
    }

    pub fn addExtension(*_, key: string, json_val: string) {
        _.extensions.push(SchemaExtension.new(key, json_val));
    }

    /// Parses the body of a `#[schema(...)]` attribute string.
    pub fn parseAttr(*_, attr_body: string, diags: *DiagnosticBag) {
        let parts = splitTopLevel(attr_body, 44);
        defer parts.deinit();

        let i: usize = 0;
        while (i < parts.len) {
            let item = trimAscii(parts.data[i]);
            if (item.len == 0) {
                i += 1;
                continue;
            }
            if (strEq(item, "inline")) {
                _.inline_schema = true;
            } else if (strEq(item, "nullable")) {
                _.nullable = true;
            } else if (strEq(item, "read_only")) {
                _.read_only = true;
            } else if (strEq(item, "write_only")) {
                _.write_only = true;
            } else if (strEq(item, "deprecated")) {
                _.deprecated = true;
            } else if (strEq(item, "required")) {
                _.required_override = true;
            } else if (strEq(item, "ignore")) {
                _.ignore = true;
            } else if (strEq(item, "unique_items")) {
                _.validation.unique_items = true;
            } else if (eq_pos := findAssignPos(item)) {
                let k = trimAscii(item[0..eq_pos]);
                let raw_v = trimAscii(item[eq_pos + 1..item.len]);
                let v = unquote(raw_v);

                if (strEq(k, "title")) { _.title = v; }
                else if (strEq(k, "description")) { _.description = v; }
                else if (strEq(k, "example")) { _.example = v; }
                else if (strEq(k, "default")) { _.default_value = v; }
                else if (strEq(k, "value_type")) { _.value_type_override = v; }
                else if (strEq(k, "content_encoding")) { _.content_encoding = v; }
                else if (strEq(k, "content_media_type")) { _.content_media_type = v; }
                else if (strEq(k, "pattern")) { _.validation.pattern = v; }
                else if (strEq(k, "format")) {
                    if (fmt := parseKnownFormat(v)) {
                        _.format_override = fmt;
                    } else {
                        diags.pushError(UtoipaErrorCode.UnknownFormat, v);
                    }
                } else if (strEq(k, "nullable")) {
                    _.nullable = strEq(v, "true");
                } else if (strEq(k, "read_only")) {
                    _.read_only = strEq(v, "true");
                } else if (strEq(k, "write_only")) {
                    _.write_only = strEq(v, "true");
                } else if (strEq(k, "deprecated")) {
                    _.deprecated = strEq(v, "true");
                } else if (strEq(k, "required")) {
                    _.required_override = strEq(v, "true");
                } else if (strEq(k, "additional_properties")) {
                    _.additional_properties = strEq(v, "true");
                } else if (strEq(k, "minimum")) {
                    _.validation.minimum = parseI64(v);
                } else if (strEq(k, "maximum")) {
                    _.validation.maximum = parseI64(v);
                } else if (strEq(k, "exclusive_minimum")) {
                    _.validation.exclusive_minimum = parseI64(v);
                } else if (strEq(k, "exclusive_maximum")) {
                    _.validation.exclusive_maximum = parseI64(v);
                } else if (strEq(k, "multiple_of")) {
                    _.validation.multiple_of = parseI64(v);
                } else if (strEq(k, "min_length")) {
                    _.validation.min_length = parseUsize(v);
                } else if (strEq(k, "max_length")) {
                    _.validation.max_length = parseUsize(v);
                } else if (strEq(k, "min_items")) {
                    _.validation.min_items = parseUsize(v);
                } else if (strEq(k, "max_items")) {
                    _.validation.max_items = parseUsize(v);
                } else if (strEq(k, "min_properties")) {
                    _.validation.min_properties = parseUsize(v);
                } else if (strEq(k, "max_properties")) {
                    _.validation.max_properties = parseUsize(v);
                } else if (strStartsWith(k, "x-")) {
                    _.addExtension(k, raw_v);
                } else {
                    diags.pushError(UtoipaErrorCode.UnknownAttributeKey, k);
                }
            } else {
                diags.pushError(UtoipaErrorCode.UnknownAttributeKey, item);
            }
            i += 1;
        }
        * = _.validation.validate(diags);
    }

    /// Emits all metadata, validation constraints, and extensions as JSON properties into `out`.
    pub fn emitJsonProperties(out: *TextBuf, has_prev: *bool) {
        if (_.title.len > 0) {
            out.pushJsonKvStr("title", _.title, has_prev.*);
            has_prev.* = true;
        }
        if (_.description.len > 0) {
            out.pushJsonKvStr("description", _.description, has_prev.*);
            has_prev.* = true;
        }
        if (_.format_override != KnownFormat.None) {
            out.pushJsonKvStr("format", knownFormatName(_.format_override), has_prev.*);
            has_prev.* = true;
        }
        if (_.example.len > 0) {
            out.pushJsonKvStr("example", _.example, has_prev.*);
            has_prev.* = true;
        }
        if (_.default_value.len > 0) {
            out.pushJsonKvStr("default", _.default_value, has_prev.*);
            has_prev.* = true;
        }
        if (_.content_encoding.len > 0) {
            out.pushJsonKvStr("contentEncoding", _.content_encoding, has_prev.*);
            has_prev.* = true;
        }
        if (_.content_media_type.len > 0) {
            out.pushJsonKvStr("contentMediaType", _.content_media_type, has_prev.*);
            has_prev.* = true;
        }
        if (_.read_only) {
            out.pushJsonKvBool("readOnly", true, has_prev.*);
            has_prev.* = true;
        }
        if (_.write_only) {
            out.pushJsonKvBool("writeOnly", true, has_prev.*);
            has_prev.* = true;
        }
        if (_.deprecated) {
            out.pushJsonKvBool("deprecated", true, has_prev.*);
            has_prev.* = true;
        }
        if (ap := _.additional_properties) {
            out.pushJsonKvBool("additionalProperties", ap, has_prev.*);
            has_prev.* = true;
        }
        _.validation.emitJsonProperties(out, has_prev);
        let i: usize = 0;
        while (i < _.extensions.len) {
            if (has_prev.* == true) { out.pushStr(", "); }
            out.pushJsonString(_.extensions.data[i].key);
            out.pushStr(": ");
            out.pushStr(_.extensions.data[i].json_value);
            has_prev.* = true;
            i += 1;
        }
    }
}
