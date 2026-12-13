// Source: crates.io/onig@6.5.3 (https://github.com/iwillspeak/rust-onig, MIT) | Upstream LOC: 3404 -> CP LOC: 2739 (80.5%)
//
// Pure-CP Oniguruma-compatible regular expression engine ported 1:1 from `crates.io/onig@6.5.3`.
//
// Core components:
// - `Regex`: Full regex compiler & matcher (`new`, `withOptions`, `isMatch`, `isMatchWhole`, `find`, `findAll`,
//   `captures`, `captureByName`, `searchWithOptions`, `matchWithOptions`, `split`, `splitN`, `replace`, `replaceAll`)
// - `Region`, `RegionPos`, `RegionIter`, `CaptureTree`, `CaptureTreeNode`: Capture group & history tree storage
// - `Syntax`, `MetaChar`: All Oniguruma / Perl / Java / Ruby / POSIX / Emacs / Grep / ASIS syntax presets
// - `RegexOptions`, `SearchOptions`, `MatchParam`, `OnigError`: Compilation & evaluation flags and limits
// - `EncodedBytes`, `EncodedChars`, `EncodingKind`: Multi-encoding buffer & char-offset utilities

export {
    REGEX_OPTION_NONE,
    REGEX_OPTION_IGNORECASE,
    REGEX_OPTION_EXTEND,
    REGEX_OPTION_MULTILINE,
    REGEX_OPTION_SINGLELINE,
    REGEX_OPTION_FIND_LONGEST,
    REGEX_OPTION_FIND_NOT_EMPTY,
    REGEX_OPTION_NEGATE_SINGLELINE,
    REGEX_OPTION_DONT_CAPTURE_GROUP,
    REGEX_OPTION_CAPTURE_GROUP,
    RegexOptions,
    SEARCH_OPTION_NONE,
    SEARCH_OPTION_NOTBOL,
    SEARCH_OPTION_NOTEOL,
    SEARCH_OPTION_WHOLE_STRING,
    SearchOptions,
    SYNTAX_OPERATOR_DOT_ANYCHAR,
    SYNTAX_OPERATOR_ASTERISK_ZERO_INF,
    SYNTAX_OPERATOR_PLUS_ONE_INF,
    SYNTAX_OPERATOR_QMARK_ZERO_ONE,
    SYNTAX_OPERATOR_BRACE_INTERVAL,
    SYNTAX_OPERATOR_ESC_BRACE_INTERVAL,
    SYNTAX_OPERATOR_VBAR_ALT,
    SYNTAX_OPERATOR_ESC_VBAR_ALT,
    SYNTAX_OPERATOR_LPAREN_SUBEXP,
    SYNTAX_OPERATOR_ESC_LPAREN_SUBEXP,
    SYNTAX_OPERATOR_ESC_AZ_BUF_ANCHOR,
    SYNTAX_OPERATOR_ESC_CAPITAL_G_BEGIN_ANCHOR,
    SYNTAX_OPERATOR_DECIMAL_BACKREF,
    SYNTAX_OPERATOR_BRACKET_CC,
    SYNTAX_OPERATOR_ESC_W_WORD,
    SYNTAX_OPERATOR_ESC_B_WORD_BOUND,
    SYNTAX_OPERATOR_ESC_D_DIGIT,
    SYNTAX_OPERATOR_ESC_S_WHITE_SPACE,
    SYNTAX_OPERATOR_LINE_ANCHOR,
    SYNTAX_OPERATOR_QMARK_NON_GREEDY,
    SYNTAX_OPERATOR_QMARK_GROUP_EFFECT,
    SYNTAX_OPERATOR_QMARK_LT_NAMED_GROUP,
    SYNTAX_OPERATOR_QMARK_CAPITAL_P_NAME,
    SYNTAX_BEHAVIOR_CONTEXT_INDEP_ANCHORS,
    SYNTAX_BEHAVIOR_CONTEXT_INDEP_REPEAT_OPS,
    SYNTAX_BEHAVIOR_ALLOW_EMPTY_RANGE_IN_CC,
    SYNTAX_BEHAVIOR_ALLOW_DOUBLE_RANGE_OP_IN_CC,
    SYNTAX_BEHAVIOR_BACKSLASH_ESCAPE_IN_CC,
    SYNTAX_BEHAVIOR_ALLOW_INTERVAL_LOW_ABBREV,
    SYNTAX_BEHAVIOR_DIFFERENT_LEN_ALT_LOOK_BEHIND,
    SYNTAX_BEHAVIOR_CAPTURE_ONLY_NAMED_GROUP,
    SYNTAX_BEHAVIOR_ALLOW_MULTIPLEX_DEFINITION_NAME,
    TraverseCallbackAt,
    OnigErrorCode,
    OnigError,
    version,
    copyright,
    CodePointRange,
    UserProperty,
} from "./flags.cp";

export {
    MetaChar,
    Syntax,
} from "./syntax.cp";

export {
    REGION_NOTPOS,
    RegionPos,
    RegionIter,
    CaptureTreeNode,
    CaptureTree,
    Region,
} from "./region.cp";

export {
    DEFAULT_RETRY_LIMIT_IN_MATCH,
    DEFAULT_RETRY_LIMIT_IN_SEARCH,
    DEFAULT_SUBEXP_CALL_MAX_NEST_LEVEL,
    MatchParam,
    EncodingKind,
    encodingName,
    encodingMinByteWidth,
    EncodedBytes,
    EncodedChars,
} from "./match_param.cp";

export {
    OpCode,
    Inst,
    ByteRange,
    CompiledCharClass,
    CaptureNameEntry,
    CompiledProgram,
    CompileResult,
    compilePattern,
    vmMatchAt,
} from "./engine.cp";

export {
    Captures,
    SubCaptures,
    SubCapturesPos,
    Regex,
    FindMatches,
    Replacer,
} from "./regex.cp";

export {
    SearchStepKind,
    SearchStep,
    RegexSearcher,
    CaptureNamesIter,
    UserPropertyRegistry,
    isRegexMetaChar,
    escapeRegexLiteral,
    RegexSet,
    countMatches,
    shortestMatchEnd,
    findFirstCapture,
} from "./pattern.cp";
