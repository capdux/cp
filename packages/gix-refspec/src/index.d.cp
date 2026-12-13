// Type definitions for CP

export enum Operation {
    Push,
    Fetch
}

export enum Mode {
    Normal,
    Force,
    Negative
}

export enum PushKind {
    AllMatchingBranches,
    Delete,
    Matching,
    Exclude
}

export class PushInstruction {
    kind: PushKind,
    src: &[]u8,
    dst: &[]u8,
    ref_or_pattern: &[]u8,
    allow_non_fast_forward: bool,
    fn allMatchingBranches(allow_nff: bool): PushInstruction;
    fn deleteRef(ref_or_pattern: &[]u8): PushInstruction;
    fn matching(src: &[]u8, dst: &[]u8, allow_nff: bool): PushInstruction;
    fn exclude(src: &[]u8): PushInstruction;
    fn eq(other: PushInstruction): bool;
}

export enum FetchKind {
    Only,
    Exclude,
    AndUpdate
}

export class FetchInstruction {
    kind: FetchKind,
    src: &[]u8,
    dst: &[]u8,
    allow_non_fast_forward: bool,
    fn only(src: &[]u8): FetchInstruction;
    fn exclude(src: &[]u8): FetchInstruction;
    fn andUpdate(src: &[]u8, dst: &[]u8, allow_nff: bool): FetchInstruction;
    fn eq(other: FetchInstruction): bool;
}

export enum InstructionKind {
    Push,
    Fetch
}

export class Instruction {
    kind: InstructionKind,
    push: PushInstruction,
    fetch: FetchInstruction,
    fn fromPush(p: PushInstruction): Instruction;
    fn fromFetch(f: FetchInstruction): Instruction;
    fn operation(): Operation;
    fn writeTo(out: &mut []u8);
    fn toBString(): []u8;
    fn eq(other: Instruction): bool;
}

export fn isFullObjectHash(spec: &[]u8): bool;
export fn looksLikeObjectHash(spec: &[]u8): bool;
export fn isValidPartialRefName(name: &[]u8): bool;
export fn expandPartialNameCandidates(name: &[]u8, out: &mut []ByteBuf);
export fn matchesPartialName(partial: &[]u8, fullRefName: &[]u8): bool;
export class RefSpec {
    mode: Mode,
    op: Operation,
    has_src: bool,
    src: []u8,
    has_dst: bool,
    dst: []u8,
    fn toRef(): RefSpecRef;
    fn allowNonFastForward(): bool;
    fn allow_non_fast_forward(): bool;
    fn eq(other: RefSpec): bool;
    fn deinit(_: auto);
}

export class RefSpecRef {
    mode: Mode,
    op: Operation,
    src: (&[]u8)?,
    dst: (&[]u8)?,
    fn source(): (&[]u8)?;
    fn destination(): (&[]u8)?;
    fn remote(): (&[]u8)?;
    fn local(): (&[]u8)?;
    fn allowNonFastForward(): bool;
    fn prefix(): (&[]u8)?;
    fn expandPrefixes(out: &mut []ByteBuf);
    fn expand_prefixes(out: &mut []ByteBuf);
    fn instruction(): Instruction;
    fn writeTo(out: &mut []u8);
    fn toBString(): []u8;
    fn to_bstring(): []u8;
    fn toOwned(): RefSpec;
    fn to_owned(): RefSpec;
    fn eq(other: RefSpecRef): bool;
}

export enum ParseErrorKind {
    None,
    EmptyPushSpec,
    NegativeHasDestination,
    PushEmptyDestination,
    MismatchedPattern,
    NegativeObjectHash,
    NegativeEmpty,
    MultipleGlobs,
    InvalidRefName
}

export class ParseError {
    kind: ParseErrorKind,
    message: string,
    input: &[]u8,
    fn none(): ParseError;
    fn create(kind: ParseErrorKind, message: string, input: &[]u8): ParseError;
}

export class ParseResult {
    ok: bool,
    value: RefSpecRef,
    err: ParseError,
    fn fromOk(spec: RefSpecRef): ParseResult;
    fn fromErr(err: ParseError): ParseResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn parse(inputSpec: &[]u8, operation: Operation): ParseResult;
export class Item {
    full_ref_name: &[]u8,
    target: (&[]u8)?,
    object: (&[]u8)?,
    fn create(full_ref_name: &[]u8, target: (&[]u8)?, object: (&[]u8)?): Item;
    fn fromName(full_ref_name: &[]u8): Item;
}

export enum SourceKind {
    FullName,
    ObjectId
}

export class SourceRef {
    kind: SourceKind,
    value: []u8,
    fn fullName(name: &[]u8): SourceRef;
    fn objectId(oidHex: &[]u8): SourceRef;
    fn asSlice(): &[]u8;
    fn clone(): SourceRef;
    fn eq(other: SourceRef): bool;
    fn deinit(_: auto);
}

export class Mapping {
    item_index: usize?,
    lhs: SourceRef,
    has_rhs: bool,
    rhs: []u8,
    spec_index: usize,
    fn rhsSlice(): (&[]u8)?;
    fn sameEndpoints(other: Mapping): bool;
    fn clone(): Mapping;
    fn deinit(_: auto);
}

export enum NeedleKind {
    FullName,
    PartialName,
    Glob,
    Object
}

export class Needle {
    kind: NeedleKind,
    name: &[]u8,
    asterisk_pos: usize,
    fn fromSlice(v: &[]u8): Needle;
    fn literalOrGlob(v: &[]u8): Needle;
    fn toBStringReplace(has_capture: bool, captured: &[]u8): []u8;
    fn toBString(): []u8;
}

export class MatchStep {
    matched: bool,
    has_mapped: bool,
    mapped: []u8,
    fn deinit(_: auto);
}

export class Matcher {
    has_lhs: bool,
    lhs: Needle,
    has_rhs: bool,
    rhs: Needle,
    active: bool,
    fn fromSpec(v: RefSpecRef): Matcher;
    fn forReverseMapping(v: RefSpecRef): Matcher;
    fn matchesLhs(item: Item): MatchStep;
    fn matchesRhs(item: Item): MatchStep;
}

export class ConflictIssue {
    destination_full_ref_name: []u8,
    sources: []SourceRef,
    specs: []ByteBuf,
    fn deinit(_: auto);
}

export class ValidationFix {
    name: []u8,
    spec: RefSpec,
    fn deinit(_: auto);
}

export class ValidationError {
    issues: []ConflictIssue,
    fn deinit(_: auto);
}

export class ValidationResult {
    ok: bool,
    mappings: []Mapping,
    fixes: []ValidationFix,
    err: ValidationError,
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export class MatchOutcome {
    specs: []RefSpecRef,
    mappings: []Mapping,
    fn validated(): ValidationResult;
    fn deinit(_: auto);
}

export class MatchGroup {
    specs: []RefSpecRef,
    fn empty(): MatchGroup;
    fn fromFetchSpecs(inputSpecs: &[]RefSpecRef): MatchGroup;
    fn from_fetch_specs(inputSpecs: &[]RefSpecRef): MatchGroup;
    fn fromPushSpecs(inputSpecs: &[]RefSpecRef): MatchGroup;
    fn from_push_specs(inputSpecs: &[]RefSpecRef): MatchGroup;
    fn matchLhs(items: &[]Item): MatchOutcome;
    fn match_lhs(items: &[]Item): MatchOutcome;
    fn matchRhs(items: &[]Item): MatchOutcome;
    fn match_rhs(items: &[]Item): MatchOutcome;
    fn deinit(_: auto);
}

