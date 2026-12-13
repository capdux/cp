// packages/utoipa-gen/src/serde_attrs.cp — Serde rename_all, enum tagging, and field attribute parser
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/component/serde.rs)

import { Vec } from "cap:collections";
import {
    TextBuf,
    trimAscii,
    unquote,
    strEq,
    strStartsWith,
    splitTopLevel,
    convertToLowerCase,
    convertToUpperCase,
    convertToSnakeCase,
    convertToScreamingSnakeCase,
    convertToKebabCase,
    convertToScreamingKebabCase,
    convertToCamelCase,
    convertToPascalCase,
} from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";

/// Serde `#[serde(rename_all = "...")]` naming conventions.
pub enum RenameRule {
    None,
    LowerCase,
    UpperCase,
    PascalCase,
    CamelCase,
    SnakeCase,
    ScreamingSnakeCase,
    KebabCase,
    ScreamingKebabCase,
}

/// Parses a serde `rename_all` rule string.
pub fn parseRenameRule(raw: string): RenameRule? {
    let s = unquote(raw);
    if (strEq(s, "lowercase")) { return RenameRule.LowerCase; }
    if (strEq(s, "UPPERCASE")) { return RenameRule.UpperCase; }
    if (strEq(s, "PascalCase")) { return RenameRule.PascalCase; }
    if (strEq(s, "camelCase")) { return RenameRule.CamelCase; }
    if (strEq(s, "snake_case")) { return RenameRule.SnakeCase; }
    if (strEq(s, "SCREAMING_SNAKE_CASE")) { return RenameRule.ScreamingSnakeCase; }
    if (strEq(s, "kebab-case")) { return RenameRule.KebabCase; }
    if (strEq(s, "SCREAMING-KEBAB-CASE")) { return RenameRule.ScreamingKebabCase; }
    return null;
}

/// Applies a `RenameRule` to `ident`, writing the renamed identifier into `out`.
pub fn applyRenameRule(rule: RenameRule, ident: string, out: *TextBuf) {
    match (rule) {
        RenameRule.None => {
            out.clear();
            out.pushStr(ident);
        },
        RenameRule.LowerCase => convertToLowerCase(ident, out),
        RenameRule.UpperCase => convertToUpperCase(ident, out),
        RenameRule.PascalCase => convertToPascalCase(ident, out),
        RenameRule.CamelCase => convertToCamelCase(ident, out),
        RenameRule.SnakeCase => convertToSnakeCase(ident, out),
        RenameRule.ScreamingSnakeCase => convertToScreamingSnakeCase(ident, out),
        RenameRule.KebabCase => convertToKebabCase(ident, out),
        RenameRule.ScreamingKebabCase => convertToScreamingKebabCase(ident, out),
    }
}

/// Serde enum tagging representation (`src/component/serde.rs::SerdeEnumRepr`).
pub enum SerdeEnumRepr {
    ExternallyTagged,
    InternallyTagged,
    AdjacentlyTagged,
    Untagged,
}

/// Container-level `#[serde(...)]` attributes (`src/component/serde.rs::SerdeContainer`).
pub struct SerdeContainer {
    pub rename_all: RenameRule;
    pub enum_repr: SerdeEnumRepr;
    pub tag_name: string;
    pub content_name: string;
    pub deny_unknown_fields: bool;
    pub transparent: bool;
    pub is_default: bool;

    pub static fn defaults(): SerdeContainer {
        return SerdeContainer {
            rename_all: RenameRule.None,
            enum_repr: SerdeEnumRepr.ExternallyTagged,
            tag_name: "",
            content_name: "",
            deny_unknown_fields: false,
            transparent: false,
            is_default: false,
        };
    }

    /// Parses the inside of `#[serde(...)]` on a struct or enum container.
    pub fn parseInto(*_, attr_body: string, diags: *DiagnosticBag) {
        let parts = splitTopLevel(attr_body, 44);
        defer parts.deinit();

        let has_tag = false;
        let has_content = false;
        let has_untagged = false;

        let i: usize = 0;
        while (i < parts.len) {
            let item = trimAscii(parts.data[i]);
            if (item.len == 0) {
                i += 1;
                continue;
            }
            if (strEq(item, "untagged")) {
                has_untagged = true;
                _.enum_repr = SerdeEnumRepr.Untagged;
            } else if (strEq(item, "deny_unknown_fields")) {
                _.deny_unknown_fields = true;
            } else if (strEq(item, "transparent")) {
                _.transparent = true;
            } else if (strEq(item, "default")) {
                _.is_default = true;
            } else if (strStartsWith(item, "rename_all")) {
                if (eq_pos := findAssignPos(item)) {
                    let rhs = trimAscii(item[eq_pos + 1..item.len]);
                    if (rule := parseRenameRule(rhs)) {
                        _.rename_all = rule;
                    } else {
                        diags.pushError(UtoipaErrorCode.InvalidSerdeRule, rhs);
                    }
                }
            } else if (strStartsWith(item, "tag")) {
                if (eq_pos := findAssignPos(item)) {
                    _.tag_name = unquote(item[eq_pos + 1..item.len]);
                    has_tag = true;
                }
            } else if (strStartsWith(item, "content")) {
                if (eq_pos := findAssignPos(item)) {
                    _.content_name = unquote(item[eq_pos + 1..item.len]);
                    has_content = true;
                }
            }
            i += 1;
        }

        if (has_untagged && (has_tag || has_content)) {
            diags.pushError(UtoipaErrorCode.ConflictingSerdeTag, "cannot combine #[serde(untagged)] with tag/content");
        } else if (has_tag && has_content) {
            _.enum_repr = SerdeEnumRepr.AdjacentlyTagged;
        } else if (has_tag) {
            _.enum_repr = SerdeEnumRepr.InternallyTagged;
        } else if (has_content && !has_tag) {
            diags.pushError(UtoipaErrorCode.ConflictingSerdeTag, "#[serde(content = ...)] requires #[serde(tag = ...)]");
        }
    }
}

/// Field or variant level `#[serde(...)]` attributes (`src/component/serde.rs::SerdeValue`).
pub struct SerdeValue {
    pub skip: bool;
    pub skip_serializing: bool;
    pub skip_deserializing: bool;
    pub rename: string;
    pub rename_all: RenameRule;
    pub is_default: bool;
    pub flatten: bool;
    pub skip_serializing_if: string;

    pub static fn defaults(): SerdeValue {
        return SerdeValue {
            skip: false,
            skip_serializing: false,
            skip_deserializing: false,
            rename: "",
            rename_all: RenameRule.None,
            is_default: false,
            flatten: false,
            skip_serializing_if: "",
        };
    }

    pub fn parseInto(*_, attr_body: string, diags: *DiagnosticBag) {
        let parts = splitTopLevel(attr_body, 44);
        defer parts.deinit();
        let i: usize = 0;
        while (i < parts.len) {
            let item = trimAscii(parts.data[i]);
            if (strEq(item, "skip")) {
                _.skip = true;
            } else if (strEq(item, "skip_serializing")) {
                _.skip_serializing = true;
            } else if (strEq(item, "skip_deserializing")) {
                _.skip_deserializing = true;
            } else if (strEq(item, "default") || strStartsWith(item, "default ")) {
                _.is_default = true;
            } else if (strEq(item, "flatten")) {
                _.flatten = true;
            } else if (strStartsWith(item, "rename_all")) {
                if (eq_pos := findAssignPos(item)) {
                    if (rule := parseRenameRule(item[eq_pos + 1..item.len])) {
                        _.rename_all = rule;
                    } else {
                        diags.pushError(UtoipaErrorCode.InvalidSerdeRule, item);
                    }
                }
            } else if (strStartsWith(item, "rename")) {
                if (eq_pos := findAssignPos(item)) {
                    _.rename = unquote(item[eq_pos + 1..item.len]);
                }
            } else if (strStartsWith(item, "skip_serializing_if")) {
                if (eq_pos := findAssignPos(item)) {
                    _.skip_serializing_if = unquote(item[eq_pos + 1..item.len]);
                }
            }
            i += 1;
        }
    }

    pub fn isSkipped(): bool {
        return _.skip || (_.skip_serializing && _.skip_deserializing);
    }

    pub fn isReadOnly(): bool {
        return _.skip_deserializing && !_.skip_serializing;
    }

    pub fn isWriteOnly(): bool {
        return _.skip_serializing && !_.skip_deserializing;
    }

    /// Computes the effective serialized property name for `orig_name` given container `rename_all`.
    pub fn effectiveName(orig_name: string, container_rule: RenameRule, out: *TextBuf) {
        if (_.rename.len > 0) {
            out.clear();
            out.pushStr(_.rename);
            return;
        }
        applyRenameRule(container_rule, orig_name, out);
    }
}

/// Helper to locate `=` inside an attribute key-value item.
pub fn findAssignPos(item: string): usize? {
    let i: usize = 0;
    while (i < item.len) {
        if (item[i] == 61) {
            return i;
        }
        i += 1;
    }
    return null;
}
