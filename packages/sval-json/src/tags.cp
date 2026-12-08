// JSON-specific sval tags (`JSON_VALUE`, `JSON_TEXT`, `JSON_NUMBER`).
// Ported 1:1 from crates.io/sval_json@2.22.0 src/tags.rs.

import { Tag } from "../../sval/src/index.cp";

/// A tag for strings that contain an embedded raw JSON value.
/// Valid datatypes: `text`.
pub const JSON_VALUE: Tag = Tag {
    id: 0x4A53_4F4E_5641_4C01,
    data: "JSON_VALUE",
};

/// A tag for strings that either don't contain characters needing JSON escaping
/// or are already escaped.
/// Valid datatypes: `text`.
pub const JSON_TEXT: Tag = Tag {
    id: 0x4A53_4F4E_5458_5402,
    data: "JSON_TEXT",
};

/// A tag for numbers that are already JSON compatible (no leading zeroes, no `+` sign).
/// Sub-type of `sval::tags::NUMBER`.
/// Valid datatypes: `text`.
pub const JSON_NUMBER: Tag = Tag {
    id: 0x4A53_4F4E_4E55_4D03,
    data: "JSON_NUMBER",
};
