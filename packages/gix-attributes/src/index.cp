// Source: crates.io/gix-attributes@0.38.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1481 -> CP LOC: 1594 (107.6%)
//
// Parse `.gitattributes` files and provide utilities to match paths against them,
// including built-in and custom macro expansion, base-path scoping, and selection queries.

export { Pattern, PatternMode, Case, WildmatchMode } from "gix-glob";

export {
    AttrError,
    isValidAttrName,
    NameRef,
    Name,
    ValueRef,
    Value,
    StateRef,
    State,
    AssignmentRef,
    Assignment,
    Source,
} from "./types.cp";

export {
    bomLen,
    checkAttr,
    Kind,
    AttrIter,
    parseAttrToken,
    ParsedLine,
    Lines,
    parse,
} from "./parse.cp";

export {
    UNASSIGNED_ATTR_ID,
    AttributeId,
    TrackedAssignment,
    SearchValue,
    PatternMapping,
    PatternList,
    Metadata,
    MetadataCollection,
    MatchKind,
    MatchLocation,
    Match,
    Outcome,
    Search,
} from "./search.cp";
