// Source: crates.io/gix-refspec@0.48.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1337 -> CP LOC: 2049 (153.3%)
//
// Parse git ref-specs, represent them as structured instructions, expand remote prefixes,
// and match/validate groups of refspecs with glob capture and negation support.

export {
    ByteBuf,
    Operation,
    Mode,
    PushKind,
    PushInstruction,
    FetchKind,
    FetchInstruction,
    InstructionKind,
    Instruction,
    isFullObjectHash,
    looksLikeObjectHash,
    isValidPartialRefName,
} from "./types.cp";

export {
    RefSpec,
    RefSpecRef,
    expandPartialNameCandidates,
    matchesPartialName,
} from "./spec.cp";

export {
    ParseErrorKind,
    ParseError,
    ParseResult,
    parse,
} from "./parse.cp";

export {
    Item,
    SourceKind,
    SourceRef,
    Mapping,
    NeedleKind,
    Needle,
    MatchStep,
    Matcher,
    ConflictIssue,
    ValidationFix,
    ValidationError,
    ValidationResult,
    MatchOutcome,
    MatchGroup,
} from "./match_group.cp";
