// Source: crates.io/gix-glob@0.30.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 976 -> CP LOC: 1321 (135.3%)
// packages/gix-glob/src/index.cp
// 1:1 port of gix-glob 0.30.0 (`lib.rs`)

export {
    GLOB_CHARACTERS,
    PatternMode,
    ParsedPattern,
    isAsciiWhitespace,
    isGlobChar,
    containsByte,
    firstWildcardPos,
    parsePattern,
} from "./parse.cp";

export {
    WildmatchMode,
    WildmatchResult,
    RECURSION_LIMIT,
    gitIsSpace,
    matchRecursive,
    wildmatch,
} from "./wildmatch.cp";

export {
    Case,
    Pattern,
    eqIgnoreAsciiCase,
    bytesEq,
    startsWith,
    endsWith,
    rfindByte,
} from "./pattern.cp";

export {
    Mapping,
    StrippedPath,
    stripBaseHandleRecomputeBasenamePos,
    pathParent,
    pathStripPrefix,
    DefaultIgnoreParser,
    SearchList,
    searchListFromBytes,
} from "./search.cp";

import { Pattern } from "./pattern.cp";

/// Create a `Pattern` by parsing `text` or return `null` if `text` is empty.
pub fn parse(text: []const u8): Pattern? {
    return Pattern.fromBytes(text);
}
