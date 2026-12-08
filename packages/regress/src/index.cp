// Source: crates.io/regress@0.12.0 (https://github.com/ridiculousfish/regress, MIT OR Apache-2.0) | Upstream LOC: 44500 -> CP LOC: 35749 (80.3%)
// Pure CP port of ridiculousfish/regress — ECMAScript (JavaScript) regular expression engine
// with full Unicode 16 property & case-folding tables, named captures, backreferences, and lookaround.

pub import {
    MAX_CODEPOINT,
    EmojiSeq,
    Interval,
    FoldRange,
    intervalsContain,
    foldWithTable,
    CodePointSet,
} from "./codepointset.cp";

pub import {
    foldsTable,
    toUppercaseTable,
    lookupUnicodeProperty,
} from "./unicodetables.cp";

pub import {
    MAX_CAPTURES,
    Flags,
    Range,
    NamedGroupEntry,
    Match,
    CompileErrorKind,
    CompileError,
} from "./types.cp";

pub import {
    DecodedChar,
    decodeUtf8At,
    decodeUtf8Prev,
    foldCodePoint,
    charsEqualICase,
    isLineTerminator,
    isAsciiWordChar,
    isWordChar,
    isAsciiDigitCp,
    isWhitespaceCp,
    codePointHasUnicodeProperty,
    UnicodeStringProperty,
    matchesUnicodeStringProperty,
} from "./unicode.cp";

pub import {
    IrId,
    IrKind,
    BuiltinClassKind,
    AnchorKind,
    LookaroundKind,
    BracketClass,
    IrNode,
    IrArena,
} from "./ir.cp";

pub import {
    ParseRegexResult,
    parseRegex,
} from "./parse.cp";

pub import {
    MAX_BACKTRACK_STEPS,
    MAX_LOOP_SLOTS,
    Opcode,
    Insn,
    Regex,
    RegexCompileResult,
} from "./vm.cp";

pub import {
    findByte,
    findByte2,
    findByte3,
    findLiteral,
    findLiteralAsciiICase,
    ByteBitmap,
    MatchesIter,
    escapeRegexLiteral,
    expandReplacement,
} from "./bytesearch.cp";
