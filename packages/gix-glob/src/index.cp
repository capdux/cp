// Source: crates.io/gix-glob@0.30.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 976 -> CP LOC: 846 (86.7%)
export { GLOB_CHARACTERS, PatternMode, ParsedPattern, isAsciiWhitespace, isGlobChar, containsByte, firstWildcardPos, parsePattern } from "./parse.cp";
export { WildmatchMode, WildmatchResult, RECURSION_LIMIT, gitIsSpace, matchRecursive, wildmatch } from "./wildmatch.cp";
export { Case, Pattern, eqIgnoreAsciiCase, bytesEq, startsWith, endsWith, rfindByte } from "./pattern.cp";
export { Mapping, StrippedPath, stripBaseHandleRecomputeBasenamePos, pathParent, pathStripPrefix, DefaultIgnoreParser, SearchList, searchListFromBytes } from "./search.cp";
import { Pattern } from "./pattern.cp";
pub fn parse(text: []const u8): Pattern? { return Pattern.fromBytes(text); }
