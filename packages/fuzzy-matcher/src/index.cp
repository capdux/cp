// Source: crates.io/fuzzy-matcher@0.3.7 (https://github.com/lotabout/fuzzy-matcher, MIT) | Upstream LOC: 1710 -> CP LOC: 1475 (86.3%)
//
// Fuzzy string matching algorithms ported 1:1 from Rust `fuzzy-matcher` 0.3.7:
//   - `SkimMatcherV2`: affine-gap sequence alignment DP (used by skim)
//   - `SkimMatcher`: V1 Sublime-style fuzzy matcher
//   - `ClangdMatcher`: LLVM clangd FuzzyMatch DP algorithm

export {
    IndexType,
    ScoreType,
    CaseMatching,
    MatchResult,
    CharType,
    CharRole,
    decodeUtf8Chars,
    charEqual,
    charTypeOf,
    charRole,
    cheapMatches,
    wrapMatches,
} from "./util.cp";

export {
    ClangdMatcher,
    clangdFuzzyIndices,
    clangdFuzzyMatch,
} from "./clangd.cp";

export {
    SkimScoreConfig,
    SkimMatcher,
    SkimMatcherV2,
    skimV1FuzzyIndices,
    skimV1FuzzyMatch,
} from "./skim.cp";
