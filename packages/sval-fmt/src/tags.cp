// Tags for fragments of formatted values.
// Ported 1:1 from crates.io/sval_fmt@2.22.0 src/tags.rs.

import { Tag, NUMBER } from "../../sval/src/index.cp";

export { NUMBER };

/// A tag for an atom (such as `true`, `false`, or `()`).
pub const ATOM: Tag = Tag {
    id: 0x464D_545F_4154_4F01,
    data: "FMT_ATOM",
};

/// A tag for punctuation (such as `:`, `,`, `{`, `}`, `[`, `]`, `(`, `)`).
pub const PUNCT: Tag = Tag {
    id: 0x464D_545F_5055_4E02,
    data: "FMT_PUNCT",
};

/// A tag for an identifier (type names and field names).
pub const IDENT: Tag = Tag {
    id: 0x464D_545F_4944_4503,
    data: "FMT_IDENT",
};

/// A tag for generic text fragments and quotes.
pub const TEXT: Tag = Tag {
    id: 0x464D_545F_5445_5804,
    data: "FMT_TEXT",
};

/// A tag for whitespace.
pub const WS: Tag = Tag {
    id: 0x464D_545F_5753_0005,
    data: "FMT_WS",
};

/// Check whether a tag is one of the `sval_fmt` formatting tags.
pub fn isFmtTag(tag: Tag): bool {
    return tag.eql(ATOM)
        || tag.eql(PUNCT)
        || tag.eql(IDENT)
        || tag.eql(TEXT)
        || tag.eql(WS)
        || tag.eql(NUMBER);
}

/// Return a human-readable category name for a formatting tag.
pub fn fmtTagKindName(tag: Tag): []const u8 {
    if (tag.eql(ATOM)) return "atom";
    if (tag.eql(PUNCT)) return "punct";
    if (tag.eql(IDENT)) return "ident";
    if (tag.eql(TEXT)) return "text";
    if (tag.eql(WS)) return "ws";
    if (tag.eql(NUMBER)) return "number";
    return tag.asStr();
}
