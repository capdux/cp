// packages/referencing/src/spec/ids.cp
// Meta-schema URI constants and schema ID extraction helpers (`id` vs `$id`).

const std = @import("std");
import { JsonValue } from "cap:json";

// Canonical JSON Schema specification meta-schema URI constants
pub const DRAFT4: []const u8 = "http://json-schema.org/draft-04/schema#";
pub const DRAFT4_HTTPS: []const u8 = "https://json-schema.org/draft-04/schema#";
pub const DRAFT4_NO_HASH: []const u8 = "http://json-schema.org/draft-04/schema";

pub const DRAFT6: []const u8 = "http://json-schema.org/draft-06/schema#";
pub const DRAFT6_HTTPS: []const u8 = "https://json-schema.org/draft-06/schema#";
pub const DRAFT6_NO_HASH: []const u8 = "http://json-schema.org/draft-06/schema";

pub const DRAFT7: []const u8 = "http://json-schema.org/draft-07/schema#";
pub const DRAFT7_HTTPS: []const u8 = "https://json-schema.org/draft-07/schema#";
pub const DRAFT7_NO_HASH: []const u8 = "http://json-schema.org/draft-07/schema";

pub const DRAFT201909: []const u8 = "https://json-schema.org/draft/2019-09/schema";
pub const DRAFT201909_HTTP: []const u8 = "http://json-schema.org/draft/2019-09/schema";
pub const DRAFT201909_CORE: []const u8 = "https://json-schema.org/draft/2019-09/meta/core";
pub const DRAFT201909_APPLICATOR: []const u8 = "https://json-schema.org/draft/2019-09/meta/applicator";
pub const DRAFT201909_VALIDATION: []const u8 = "https://json-schema.org/draft/2019-09/meta/validation";
pub const DRAFT201909_META_DATA: []const u8 = "https://json-schema.org/draft/2019-09/meta/meta-data";
pub const DRAFT201909_FORMAT: []const u8 = "https://json-schema.org/draft/2019-09/meta/format";
pub const DRAFT201909_CONTENT: []const u8 = "https://json-schema.org/draft/2019-09/meta/content";

pub const DRAFT202012: []const u8 = "https://json-schema.org/draft/2020-12/schema";
pub const DRAFT202012_HTTP: []const u8 = "http://json-schema.org/draft/2020-12/schema";
pub const DRAFT202012_CORE: []const u8 = "https://json-schema.org/draft/2020-12/meta/core";
pub const DRAFT202012_APPLICATOR: []const u8 = "https://json-schema.org/draft/2020-12/meta/applicator";
pub const DRAFT202012_UNEVALUATED: []const u8 = "https://json-schema.org/draft/2020-12/meta/unevaluated";
pub const DRAFT202012_VALIDATION: []const u8 = "https://json-schema.org/draft/2020-12/meta/validation";
pub const DRAFT202012_META_DATA: []const u8 = "https://json-schema.org/draft/2020-12/meta/meta-data";
pub const DRAFT202012_FORMAT_ANNOTATION: []const u8 = "https://json-schema.org/draft/2020-12/meta/format-annotation";
pub const DRAFT202012_FORMAT_ASSERTION: []const u8 = "https://json-schema.org/draft/2020-12/meta/format-assertion";
pub const DRAFT202012_CONTENT: []const u8 = "https://json-schema.org/draft/2020-12/meta/content";

pub const VERSIONLESS_SCHEMA: []const u8 = "https://json-schema.org/schema";
pub const VERSIONLESS_SCHEMA_HTTP: []const u8 = "http://json-schema.org/schema";

/// Extract `$id` string from Draft 2019-09 / Draft 2020-12 schema object.
pub fn dollarId(contents: JsonValue): ([]const u8)? {
    if (!contents.isObject()) return null;
    const id_val = contents.get("$id") ?? return null;
    return id_val.asString();
}

/// Extract `$id` string from Draft 6 / Draft 7 schema object.
/// In Draft 6/7, `$ref` suppresses `$id` and bare `#anchor` values are anchors rather than IDs.
pub fn legacyDollarId(contents: JsonValue): ([]const u8)? {
    if (!contents.isObject()) return null;
    if (contents.get("$ref") != null) return null;
    const id_val = contents.get("$id") ?? return null;
    const id_str = id_val.asString() ?? return null;
    if (id_str.len > 0 && id_str[0] == '#') return null;
    return id_str;
}

/// Extract `id` string from Draft 4 schema object.
/// In Draft 4, `$ref` suppresses `id` and bare `#anchor` values are anchors rather than IDs.
pub fn legacyId(contents: JsonValue): ([]const u8)? {
    if (!contents.isObject()) return null;
    if (contents.get("$ref") != null) return null;
    const id_val = contents.get("id") ?? return null;
    const id_str = id_val.asString() ?? return null;
    if (id_str.len > 0 && id_str[0] == '#') return null;
    return id_str;
}
