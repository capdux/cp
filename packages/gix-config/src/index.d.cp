// Type definitions for CP

export { Boolean, Integer, Color, Path, InterpolateContext, homeForUser } from "gix-config-value";
export enum Source {
    GitInstallation = 0,
    System = 1,
    Git = 2,
    User = 3,
    Local = 4,
    Worktree = 5,
    Env = 6,
    Cli = 7,
    Api = 8,
    EnvOverride = 9
}

export fn defaultProcessEnvVar(alloc: std.mem.Allocator, name: &[]u8): ([]u8)?;
export fn installationConfigIsSystem(): bool;
export enum SourceKind {
    GitInstallation = 0,
    System = 1,
    Global = 2,
    Repository = 3,
    Override = 4
}

export class KeyRef {
    section_name: &[]u8,
    subsection_name: (&[]u8)?,
    value_name: &[]u8,
    fn init(section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): KeyRef;
    fn parseUnvalidated(input: &[]u8): KeyRef?;
    fn tryFromBytes(input: &[]u8): KeyRef?;
    fn eql(other: KeyRef): bool;
    fn eqlSemantic(other: KeyRef): bool;
    fn toOwnedString(alloc: std.mem.Allocator): ([]u8)?;
    fn toOwned(alloc: std.mem.Allocator): Key?;
}

export class Key {
    section_name: []u8,
    subsection_name: ([]u8)?,
    value_name: []u8,
    fn parseOwned(alloc: std.mem.Allocator, input: &[]u8): Key?;
    fn asRef(): KeyRef;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionKeyRef {
    section_name: &[]u8,
    subsection_name: (&[]u8)?,
    fn init(section_name: &[]u8, subsection_name: (&[]u8)?): SectionKeyRef;
    fn parse(input: &[]u8): SectionKeyRef?;
    fn eql(other: SectionKeyRef): bool;
    fn eqlSemantic(other: SectionKeyRef): bool;
}

export enum LookupErrorKind {
    None = 0,
    SectionMissing = 1,
    SubsectionMissing = 2,
    KeyMissing = 3,
    FailedConversion = 4,
    InvalidKey = 5,
    InvalidSectionName = 6,
    InvalidSubsectionName = 7,
    InvalidValueName = 8,
    SpanOverflow = 9,
    ParseError = 10,
    IoError = 11,
    IncludeMaxDepthExceeded = 12,
    InterpolationFailed = 13,
    MissingConfigPath = 14,
    MissingGitDir = 15,
    OutOfMemory = 16
}

export class LookupError {
    kind: LookupErrorKind,
    message: &[]u8,
    line_number: usize,
    fn none(): LookupError;
    fn sectionMissing(): LookupError;
    fn subsectionMissing(): LookupError;
    fn keyMissing(): LookupError;
    fn failedConversion(msg: &[]u8): LookupError;
    fn invalidKey(msg: &[]u8): LookupError;
    fn invalidSectionName(): LookupError;
    fn invalidSubsectionName(): LookupError;
    fn invalidValueName(): LookupError;
    fn spanOverflow(): LookupError;
    fn parseError(msg: &[]u8, line: usize): LookupError;
    fn ioError(msg: &[]u8): LookupError;
    fn includeMaxDepthExceeded(): LookupError;
    fn interpolationFailed(msg: &[]u8): LookupError;
    fn missingConfigPath(): LookupError;
    fn missingGitDir(): LookupError;
    fn outOfMemory(): LookupError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isNotFound(): bool;
    fn isValidation(): bool;
}

export class Metadata {
    path: (&[]u8)?,
    path_owned: bool,
    source: Source,
    level: u8,
    trust: Trust,
    fn api(): Metadata;
    fn defaultMeta(): Metadata;
    fn fromSource(source: Source): Metadata;
    fn tryFromPath(alloc: std.mem.Allocator, path: &[]u8, source: Source): MetadataResult;
    fn withTrust(trust: Trust): Metadata;
    fn atBorrowed(path: &[]u8): Metadata;
    fn atOwned(alloc: std.mem.Allocator, path: &[]u8): Metadata?;
    fn clone(alloc: std.mem.Allocator): Metadata?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: Metadata): bool;
}

export class MetadataResult {
    value: Metadata,
    err: LookupError,
    fn isOk(): bool;
}

export fn acceptAllMeta(meta: &Metadata): bool;
export fn acceptFullTrustMeta(meta: &Metadata): bool;
export class Index {
    value: usize,
    fn init(v: usize): Index;
    fn add(size: Size): Index;
}

export class Size {
    value: usize,
    fn init(v: usize): Size;
    fn addAssign(_: auto, rhs: usize);
}

export class SectionId {
    id: usize,
    fn init(v: usize): SectionId;
    fn invalid(): SectionId;
    fn isValid(): bool;
    fn eql(other: SectionId): bool;
    fn cmp(other: SectionId): i8;
}

export fn gitIsSpace(c: u8): bool;
export fn containsAnyByte(input: &[]u8, set: &[]u8): bool;
export class NormalizedValue {
    bytes: &[]u8,
    owned_buf: ([]u8)?,
    fn borrowed(slice: &[]u8): NormalizedValue;
    fn fromOwned(slice: []u8): NormalizedValue;
    fn isOwned(): bool;
    fn toOwned(alloc: std.mem.Allocator): ([]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn normalizeCow(alloc: std.mem.Allocator, input: &[]u8): NormalizedValue?;
export fn normalize(alloc: std.mem.Allocator, input: &[]u8): ([]u8)?;
export fn needsQuoting(value: &[]u8): bool;
export fn escapeValue(alloc: std.mem.Allocator, value: &[]u8): ([]u8)?;
export fn writeEscapedSubsection(alloc: std.mem.Allocator, name: &[]u8, out: &mut std.ArrayList(u8)): bool;
export fn isValidSubsection(name: &[]u8): bool;
export fn isValidSectionName(name: &[]u8): bool;
export fn isValidHeaderSectionName(name: &[]u8): bool;
export fn isValidValueName(name: &[]u8): bool;
export fn cmpIgnoreAsciiCase(a: &[]u8, b: &[]u8): i8;
export fn hashIgnoreAsciiCase(bytes: &[]u8): u64;
export fn toAsciiLowerOwned(alloc: std.mem.Allocator, bytes: &[]u8): ([]u8)?;
export class SectionName {
    bytes: &[]u8,
    owned: bool,
    fn fromStrUnchecked(s: &[]u8): SectionName;
    fn tryFromBorrowed(s: &[]u8): SectionNameResult;
    fn tryFromOwned(alloc: std.mem.Allocator, s: &[]u8): SectionNameResult;
    fn asStr(): &[]u8;
    fn eql(other: SectionName): bool;
    fn cmp(other: SectionName): i8;
    fn hash(): u64;
    fn clone(alloc: std.mem.Allocator): SectionName?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionNameResult {
    value: SectionName,
    err: LookupError,
    fn isOk(): bool;
}

export class ValueName {
    bytes: &[]u8,
    owned: bool,
    fn fromStrUnchecked(s: &[]u8): ValueName;
    fn tryFromBorrowed(s: &[]u8): ValueNameResult;
    fn tryFromOwned(alloc: std.mem.Allocator, s: &[]u8): ValueNameResult;
    fn asStr(): &[]u8;
    fn eql(other: ValueName): bool;
    fn cmp(other: ValueName): i8;
    fn hash(): u64;
    fn clone(alloc: std.mem.Allocator): ValueName?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValueNameResult {
    value: ValueName,
    err: LookupError,
    fn isOk(): bool;
}

export class Span {
    start: u32,
    len: u32,
    fn empty(): Span;
    fn range(start: usize, len: usize): Span?;
    fn append(alloc: std.mem.Allocator, backing: &mut std.ArrayList(u8), bytes: &[]u8): Span?;
    fn asSliceIn(backing: &[]u8): &[]u8;
    fn toOwnedIn(alloc: std.mem.Allocator, backing: &[]u8): ([]u8)?;
    fn copyToBackingIn(alloc: std.mem.Allocator, source: &[]u8, target: &mut std.ArrayList(u8)): Span?;
    fn rebase(_: auto, offset: usize): bool;
    fn isEmpty(): bool;
    fn eql(other: Span): bool;
}

export class MaybeDecoded {
    raw: Span,
    decoded: ([]u8)?,
    fn fromRaw(raw: Span): MaybeDecoded;
    fn fromDecoded(raw: Span, decoded: []u8): MaybeDecoded;
    fn rawSpan(): Span;
    fn rawValueIn(backing: &[]u8): &[]u8;
    fn valueIn(backing: &[]u8): &[]u8;
    fn rebase(_: auto, offset: usize): bool;
    fn clone(alloc: std.mem.Allocator): MaybeDecoded?;
    fn copyToBackingIn(alloc: std.mem.Allocator, source: &[]u8, target: &mut std.ArrayList(u8)): MaybeDecoded?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Comment {
    tag: u8,
    text: Span,
    fn init(tag: u8, text: Span): Comment;
    fn copyToBackingIn(alloc: std.mem.Allocator, source: &[]u8, target: &mut std.ArrayList(u8)): Comment?;
    fn writeToIn(alloc: std.mem.Allocator, backing: &[]u8, out: &mut std.ArrayList(u8)): bool;
}

export class HeaderData {
    name: Span,
    separator: Span?,
    subsection_name: MaybeDecoded?,
    fn newIn(alloc: std.mem.Allocator, name: &[]u8, subsection: (&[]u8)?, backing: &mut std.ArrayList(u8)): HeaderDataResult;
    fn isLegacy(backing: &[]u8): bool;
    fn subsectionName(backing: &[]u8): (&[]u8)?;
    fn subsectionNameOriginal(backing: &[]u8): (&[]u8)?;
    fn rebase(_: auto, offset: usize): bool;
    fn clone(alloc: std.mem.Allocator): HeaderData?;
    fn copyToBackingIn(alloc: std.mem.Allocator, source: &[]u8, target: &mut std.ArrayList(u8)): HeaderData?;
    fn writeToIn(alloc: std.mem.Allocator, backing: &[]u8, out: &mut std.ArrayList(u8)): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HeaderDataResult {
    value: HeaderData,
    err: LookupError,
    fn isOk(): bool;
}

export enum EventKind {
    Comment = 0,
    SectionHeader = 1,
    SectionValueName = 2,
    Value = 3,
    Newline = 4,
    ValueNotDone = 5,
    ValueDone = 6,
    Whitespace = 7,
    KeyValueSeparator = 8
}

export class ParseEvent {
    kind: EventKind,
    span: Span,
    comment: Comment,
    header: HeaderData,
    fn makeComment(c: Comment): ParseEvent;
    fn makeSectionHeader(h: HeaderData): ParseEvent;
    fn makeSectionValueName(s: Span): ParseEvent;
    fn makeValue(s: Span): ParseEvent;
    fn makeNewline(s: Span): ParseEvent;
    fn makeValueNotDone(s: Span): ParseEvent;
    fn makeValueDone(s: Span): ParseEvent;
    fn makeWhitespace(s: Span): ParseEvent;
    fn makeKeyValueSeparator(): ParseEvent;
    fn rebase(_: auto, offset: usize): bool;
    fn clone(alloc: std.mem.Allocator): ParseEvent?;
    fn copyToBackingIn(alloc: std.mem.Allocator, source: &[]u8, target: &mut std.ArrayList(u8)): ParseEvent?;
    fn asRefIn(backing: &[]u8): EventRef;
    fn toBstrLossyIn(backing: &[]u8): &[]u8;
    fn writeToIn(alloc: std.mem.Allocator, backing: &[]u8, out: &mut std.ArrayList(u8)): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EventRef {
    kind: EventKind,
    bytes: &[]u8,
    comment_tag: u8,
    header_separator: (&[]u8)?,
    header_subsection: (&[]u8)?,
    fn toBstrLossy(): &[]u8;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): bool;
    fn toOwnedString(alloc: std.mem.Allocator): ([]u8)?;
    fn eql(other: EventRef): bool;
}

export class ParsedSectionData {
    header: HeaderData,
    events: std.ArrayList(ParseEvent),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ParseNode {
    SectionHeader = 0,
    Name = 1,
    Value = 2
}

export enum ParseErrorKind {
    None = 0,
    Parse = 1,
    InputTooLarge = 2,
    OutOfMemory = 3
}

export class ParseError {
    kind: ParseErrorKind,
    raw_line: usize,
    last_attempted_parser: ParseNode,
    remaining: ([]u8)?,
    actual_size: usize,
    fn none(): ParseError;
    fn parse(alloc: std.mem.Allocator, zero_based_line: usize, node: ParseNode, remaining_slice: &[]u8): ParseError;
    fn inputTooLarge(actual: usize): ParseError;
    fn outOfMemory(): ParseError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn lineNumber(): usize;
    fn remainingData(): &[]u8;
    fn formatMessage(alloc: std.mem.Allocator): ([]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn bomLen(input: &[]u8): usize;
export fn isSectionChar(c: u8): bool;
export class SectionParseRef {
    header: &HeaderData,
    events: &[]ParseEvent,
    backing: &[]u8,
    fn headerEvent(): EventRef;
    fn bodyLen(): usize;
    fn bodyEventAt(idx: usize): EventRef;
}

export class Events {
    backing: std.ArrayList(u8),
    frontmatter: std.ArrayList(ParseEvent),
    sections: std.ArrayList(ParsedSectionData),
    fn fromBytes(alloc: std.mem.Allocator, input: &[]u8, filter: EventFilterFn?): EventsResult;
    fn fromStr(alloc: std.mem.Allocator, input: &[]u8): EventsResult;
    fn frontmatterLen(): usize;
    fn frontmatterAt(idx: usize): EventRef;
    fn sectionsLen(): usize;
    fn sectionAt(_: auto, idx: usize): SectionParseRef;
    fn collectAllEvents(_: auto, alloc: std.mem.Allocator): std.ArrayList(EventRef)?;
    fn toOwnedBytes(alloc: std.mem.Allocator): ([]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EventsResult {
    value: Events,
    err: ParseError,
    fn isOk(): bool;
}

export enum IndentKind {
    Tabs = 0,
    Spaces = 1
}

export class Indent {
    kind: IndentKind,
    count: usize,
    fn tabs(n: usize): Indent;
    fn spaces(n: usize): Indent;
    fn appendTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): bool;
    fn eql(other: Indent): bool;
}

export enum Newline {
    Detect = 0,
    Lf = 1,
    CrLf = 2
}

export class FormatOptions {
    root_comment_indent: Indent?,
    key_value_indent: Indent,
    spaces_around_separator: bool,
    newline: Newline,
    ensure_trailing_newline: bool,
    max_leading_blank_lines: usize?,
    max_consecutive_blank_lines: usize?,
    fn defaultOptions(): FormatOptions;
}

export class FormatResult {
    bytes: ([]u8)?,
    err: ParseError,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn detectNewline(events: &[]EventRef): &[]u8;
export fn normalizeEvents(alloc: std.mem.Allocator, events: &[]EventRef, options: FormatOptions): ([]u8)?;
export fn formatNormalize(alloc: std.mem.Allocator, input: &[]u8, options: FormatOptions): FormatResult;
export enum ParseIndentationKind {
    Tab = 0,
    Spaces = 1,
    None = 2
}

export class ParseIndentation {
    kind: ParseIndentationKind,
    spaces: usize,
    fn tab(): ParseIndentation;
    fn spacesCount(n: usize): ParseIndentation;
    fn none(): ParseIndentation;
    fn toIndent(): Indent;
}

export class ParseFormatOptions {
    indentation: ParseIndentation,
    spaces_around_separator: bool,
    newline: Newline,
    ensure_trailing_newline: bool,
    max_consecutive_blank_lines: usize?,
    fn defaultOptions(): ParseFormatOptions;
    fn toFormatOptions(): FormatOptions;
}

export fn parseFormatNormalize(alloc: std.mem.Allocator, input: &[]u8, options: ParseFormatOptions): FormatResult;
export class EventRange {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): EventRange;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class KeyAndValueRange {
    key_range: EventRange,
    value_range: EventRange?,
}

export class ImplicitValueResult {
    found: bool,
    value: ([]u8)?,
    fn missing(): ImplicitValueResult;
    fn implicit(): ImplicitValueResult;
    fn explicit(val: []u8): ImplicitValueResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class KeyValuePair {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn containsSubstr(haystack: &[]u8, needle: &[]u8): bool;
export fn isAllAsciiWhitespace(slice: &[]u8): bool;
export fn endsWithNewline(events: &[]ParseEvent, backing: &[]u8, nl: &[]u8, default_val: bool): bool;
export fn extractNewline(ev: &ParseEvent, backing: &[]u8): (&[]u8)?;
export fn platformNewline(): &[]u8;
export class BodyData {
    events: std.ArrayList(ParseEvent),
    fn empty(): BodyData;
    fn detectNewlineStyleIn(backing: &[]u8): (&[]u8)?;
    fn keyAndValueRangeByIn(backing: &[]u8, value_name: &[]u8): KeyAndValueRange?;
    fn valueImplicitIn(alloc: std.mem.Allocator, backing: &[]u8, value_name: &[]u8): ImplicitValueResult;
    fn valuesIn(alloc: std.mem.Allocator, backing: &[]u8, value_name: &[]u8): std.ArrayList([]u8)?;
    fn containsValueNameIn(backing: &[]u8, value_name: &[]u8): bool;
    fn numValues(): usize;
    fn isVoid(): bool;
    fn valueNamesIn(alloc: std.mem.Allocator, backing: &[]u8): std.ArrayList([]u8)?;
    fn copyToBackingIn(alloc: std.mem.Allocator, source: &[]u8, target: &mut std.ArrayList(u8)): BodyData?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HeaderRef {
    header: &HeaderData,
    backing: &[]u8,
    fn isLegacy(): bool;
    fn subsectionName(): (&[]u8)?;
    fn subsectionNameOriginal(): (&[]u8)?;
    fn name(): &[]u8;
    fn toBstring(alloc: std.mem.Allocator): ([]u8)?;
}

export class BodyRefIter {
    events: &[]ParseEvent,
    backing: &[]u8,
    index: usize,
    fn next(_: auto, alloc: std.mem.Allocator): KeyValuePair?;
}

export class BodyRef {
    body: &BodyData,
    backing: &[]u8,
    fn value(alloc: std.mem.Allocator, value_name: &[]u8): ([]u8)?;
    fn valueImplicit(alloc: std.mem.Allocator, value_name: &[]u8): ImplicitValueResult;
    fn values(alloc: std.mem.Allocator, value_name: &[]u8): std.ArrayList([]u8)?;
    fn valueNames(alloc: std.mem.Allocator): std.ArrayList([]u8)?;
    fn containsValueName(value_name: &[]u8): bool;
    fn numValues(): usize;
    fn isVoid(): bool;
    fn iter(): BodyRefIter;
}

export class FileSectionData {
    header: HeaderData,
    body: BodyData,
    meta: Metadata,
    id: SectionId,
    fn new(alloc: std.mem.Allocator, name: &[]u8, subsection: (&[]u8)?, meta: Metadata, backing: &mut std.ArrayList(u8)): FileSectionDataResult;
    fn copyToBackingIn(alloc: std.mem.Allocator, source: &[]u8, target: &mut std.ArrayList(u8)): FileSectionData?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FileSectionDataResult {
    value: FileSectionData,
    err: LookupError,
    fn isOk(): bool;
}

export class SectionRef {
    data: &FileSectionData,
    backing: &[]u8,
    fn fromData(data: &FileSectionData, backing: &[]u8): SectionRef;
    fn header(): HeaderRef;
    fn id(): SectionId;
    fn body(): BodyRef;
    fn meta(): &Metadata;
    fn value(alloc: std.mem.Allocator, value_name: &[]u8): ([]u8)?;
    fn valueImplicit(alloc: std.mem.Allocator, value_name: &[]u8): ImplicitValueResult;
    fn values(alloc: std.mem.Allocator, value_name: &[]u8): std.ArrayList([]u8)?;
    fn valueNames(alloc: std.mem.Allocator): std.ArrayList([]u8)?;
    fn containsValueName(value_name: &[]u8): bool;
    fn numValues(): usize;
    fn isVoid(): bool;
    fn toOwned(alloc: std.mem.Allocator): Section?;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): bool;
    fn writeToWithNewline(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), nl: &[]u8): bool;
    fn toBstring(alloc: std.mem.Allocator): ([]u8)?;
}

export class Section {
    backing: std.ArrayList(u8),
    data: FileSectionData,
    fn new(alloc: std.mem.Allocator, name: &[]u8, subsection: (&[]u8)?, meta: Metadata): SectionResult;
    fn fromData(alloc: std.mem.Allocator, data: &FileSectionData, source: &[]u8): Section?;
    fn toRef(_: auto): SectionRef;
    fn intoData(_: auto, alloc: std.mem.Allocator, target: &mut std.ArrayList(u8)): FileSectionData?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionResult {
    value: Section,
    err: LookupError,
    fn isOk(): bool;
}

export class SubsectionBucket {
    name: []u8,
    ids: std.ArrayList(SectionId),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionLookup {
    name_lower: []u8,
    without_subsection: std.ArrayList(SectionId),
    by_subsection: std.ArrayList(SubsectionBucket),
    fn findSubsection(_: auto, sub_name: &[]u8): (&mut SubsectionBucket)?;
    fn findSubsectionConst(_: auto, sub_name: &[]u8): (&SubsectionBucket)?;
    fn isEmpty(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Whitespace {
    pre_key: ([]u8)?,
    pre_sep: ([]u8)?,
    post_sep: ([]u8)?,
    fn defaultWs(alloc: std.mem.Allocator): Whitespace?;
    fn fromBody(alloc: std.mem.Allocator, body: &BodyData, backing: &[]u8): Whitespace?;
    fn keyValueSeparators(alloc: std.mem.Allocator, backing: &mut std.ArrayList(u8)): std.ArrayList(ParseEvent)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LookupMut {
    tree: &mut std.ArrayList(SectionLookup),
    order: &[]SectionId,
}

export class OptionalBytesResult {
    value: ([]u8)?,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BytesResult {
    value: []u8,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BytesListResult {
    values: std.ArrayList([]u8),
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionMut {
    alloc: std.mem.Allocator,
    section: &mut FileSectionData,
    backing: &mut std.ArrayList(u8),
    lookup: LookupMut?,
    implicit_newline: bool,
    whitespace: Whitespace,
    newline: &[]u8,
    fn new(alloc: std.mem.Allocator, section: &mut FileSectionData, backing: &mut std.ArrayList(u8), lookup: LookupMut?, newline: &[]u8): SectionMut?;
    fn deinit(_: auto);
    fn rename(_: auto, name: &[]u8, subsection_name: (&[]u8)?): LookupError;
    fn push(_: auto, value_name: &[]u8, val: (&[]u8)?): LookupError;
    fn pushWithComment(_: auto, value_name: &[]u8, val: (&[]u8)?, comment: &[]u8): LookupError;
    fn pushWithCommentInner(_: auto, value_name: &[]u8, val: (&[]u8)?, comment: (&[]u8)?): LookupError;
    fn pop(_: auto): KeyValuePair?;
    fn set(_: auto, value_name: &[]u8, val: &[]u8): OptionalBytesResult;
    fn setInner(_: auto, value_name: &[]u8, val: &[]u8): OptionalBytesResult;
    fn setTrust(_: auto, trust: Trust);
    fn remove(_: auto, value_name: &[]u8): ([]u8)?;
    fn pushNewline(_: auto): LookupError;
    fn newlineStr(): &[]u8;
    fn setImplicitNewline(_: auto, on: bool);
    fn setLeadingWhitespace(_: auto, ws: (&[]u8)?): LookupError;
    fn leadingWhitespace(): (&[]u8)?;
    fn toSectionRef(): SectionRef;
    fn header(): HeaderRef;
    fn id(): SectionId;
    fn body(): BodyRef;
    fn toBstring(): ([]u8)?;
    fn meta(): &Metadata;
    fn value(value_name: &[]u8): ([]u8)?;
    fn valueImplicit(value_name: &[]u8): ImplicitValueResult;
    fn values(value_name: &[]u8): std.ArrayList([]u8)?;
    fn containsValueName(value_name: &[]u8): bool;
    fn numValues(): usize;
    fn isVoid(): bool;
    fn getInRange(key: &[]u8, start: Index, end: Index): BytesResult;
    fn deleteRange(_: auto, start: Index, end: Index);
    fn deleteReplacedValue(_: auto, start: Index, end: Index);
    fn setInternal(_: auto, index: Index, key: &[]u8, val: &[]u8): Size?;
    fn removeInternal(_: auto, range: EventRange, fix_whitespace: bool): ([]u8)?;
}

export class ValueMut {
    section: SectionMut,
    key: ValueName,
    index: Index,
    size: Size,
    fn get(): BytesResult;
    fn set(_: auto, input: &[]u8): LookupError;
    fn setString(_: auto, input: &[]u8): LookupError;
    fn delete(_: auto);
    fn sectionRef(): SectionRef;
    fn deinit(_: auto);
}

export class EntryData {
    section_id: SectionId,
    offset_index: usize,
}

export class SectionOffsets {
    section_id: SectionId,
    sizes: std.ArrayList(usize),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionSlotRef {
    id: SectionId,
    data: &mut FileSectionData,
}

export class MultiValueMut {
    alloc: std.mem.Allocator,
    section_refs: std.ArrayList(SectionSlotRef),
    backing: &mut std.ArrayList(u8),
    key: ValueName,
    entries: std.ArrayList(EntryData),
    offsets: std.ArrayList(SectionOffsets),
    fn findSection(id: SectionId): (&mut FileSectionData)?;
    fn findOffsetsConst(_: auto, id: SectionId): (&SectionOffsets)?;
    fn findOffsetsMut(_: auto, id: SectionId): (&mut SectionOffsets)?;
    fn indexAndSize(_: auto, id: SectionId, offset_index: usize): EventRange;
    fn get(_: auto): BytesListResult;
    fn len(): usize;
    fn isEmpty(): bool;
    fn setValueInner(_: auto, section_id: SectionId, offset_index: usize, value: &[]u8): LookupError;
    fn setAt(_: auto, index: usize, value: &[]u8): LookupError;
    fn setStringAt(_: auto, index: usize, value: &[]u8): LookupError;
    fn setValues(_: auto, values: &[]&[]u8): LookupError;
    fn setAll(_: auto, input: &[]u8): LookupError;
    fn delete(_: auto, index: usize);
    fn deleteAll(_: auto);
    fn deinit(_: auto);
}

export fn acceptAllSections(sec: &SectionRef): bool;
export class PostMatterEntry {
    section_id: SectionId,
    events: std.ArrayList(ParseEvent),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionSlot {
    alive: bool,
    data: FileSectionData,
}

export class SectionIdsResult {
    ids: &[]SectionId,
    err: LookupError,
    fn isOk(): bool;
}

export class FileStorage {
    alloc: std.mem.Allocator,
    backing: std.ArrayList(u8),
    frontmatter_events: std.ArrayList(ParseEvent),
    frontmatter_post_section: std.ArrayList(PostMatterEntry),
    section_lookup_tree: std.ArrayList(SectionLookup),
    sections: std.ArrayList(SectionSlot),
    next_section_id: usize,
    section_order: std.ArrayList(SectionId),
    meta: Metadata,
    fn new(alloc: std.mem.Allocator, meta: Metadata): FileStorage;
    fn defaultStorage(alloc: std.mem.Allocator): FileStorage;
    fn deinit(_: auto);
    fn allocateSectionId(_: auto): SectionId;
    fn getSectionConst(_: auto, id: SectionId): (&FileSectionData)?;
    fn getSectionMut(_: auto, id: SectionId): (&mut FileSectionData)?;
    fn sectionOrderPosition(id: SectionId): usize?;
    fn pushSectionInternal(_: auto, section_in: FileSectionData): SectionId?;
    fn insertSectionAfter(_: auto, section_in: FileSectionData, before: SectionId): SectionId?;
    fn sectionIdsByNameAndSubname(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?): SectionIdsResult;
    fn sectionIdsByName(alloc: std.mem.Allocator, section_name: &[]u8): std.ArrayList(SectionId)?;
    fn sectionMutFromId(_: auto, id: SectionId, newline: &[]u8): SectionMut?;
    fn detectNewlineStyle(_: auto): &[]u8;
    fn findPostMatterConst(section_id: SectionId): (&[]ParseEvent)?;
    fn getOrCreatePostMatter(_: auto, section_id: SectionId): (&mut std.ArrayList(ParseEvent))?;
    fn takePostMatter(_: auto, section_id: SectionId): std.ArrayList(ParseEvent)?;
    fn writeToFilter(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), filter: SectionFilterFn): bool;
    fn writeTo(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): bool;
    fn toBstring(_: auto, alloc: std.mem.Allocator): ([]u8)?;
    fn rebaseEvents(_: auto, offset: usize): bool;
    fn appendOrInsert(_: auto, other: &mut FileStorage, insert_after_in: SectionId?): LookupError;
    fn eql(_: auto, other: &mut FileStorage): bool;
}

export class ValueWithSection {
    value: []u8,
    section: SectionRef,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValueWithSectionResult {
    value: []u8,
    section: SectionRef?,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValuesWithSectionsResult {
    items: std.ArrayList(ValueWithSection),
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionRefResult {
    section: SectionRef?,
    err: LookupError,
    fn isOk(): bool;
}

export class OptionalBoolResult {
    value: bool?,
    err: LookupError,
    fn isOk(): bool;
}

export class OptionalI64Result {
    value: i64?,
    err: LookupError,
    fn isOk(): bool;
}

export class OptionalI64ListResult {
    found: bool,
    values: std.ArrayList(i64),
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OptionalColorResult {
    value: Color?,
    err: LookupError,
    fn isOk(): bool;
}

export class OwnedConfigPath {
    raw_buf: []u8,
    path: Path,
    fn fromOwned(buf: []u8): OwnedConfigPath;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SectionMutResult {
    section: SectionMut?,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export class ValueMutResult {
    value: ValueMut?,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export class MultiValueMutResult {
    multi: MultiValueMut?,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export class ConditionalContext {
    git_dir: (&[]u8)?,
    branch_name: (&[]u8)?,
    fn defaultCtx(): ConditionalContext;
}

export class IncludeOptions {
    max_depth: u8,
    err_on_max_depth_exceeded: bool,
    err_on_interpolation_failure: bool,
    err_on_missing_config_path: bool,
    interpolate: InterpolateContext,
    conditional: ConditionalContext,
    fn noFollow(): IncludeOptions;
    fn follow(interpolate: InterpolateContext, conditional: ConditionalContext): IncludeOptions;
    fn followWithoutConditional(home_dir: (&[]u8)?): IncludeOptions;
    fn strict(): IncludeOptions;
    fn interpolateWith(ctx: InterpolateContext): IncludeOptions;
}

export class InitOptions {
    includes: IncludeOptions,
    lossy: bool,
    ignore_io_errors: bool,
    fn defaultOptions(): InitOptions;
    fn toEventFilter(): EventFilterFn?;
}

export fn discardNonessentialEvents(ev: EventRef): bool;
export class ConditionMatchResult {
    matched: bool,
    err: LookupError,
    fn isOk(): bool;
}

export class ResolvedPathResult {
    path: ([]u8)?,
    err: LookupError,
    fn isOk(): bool;
}

export fn resolveIncludePath(alloc: std.mem.Allocator, raw_path: &[]u8, target_config_path: (&[]u8)?, opts: IncludeOptions): ResolvedPathResult;
export fn onbranchMatches(alloc: std.mem.Allocator, condition: &[]u8, ctx: ConditionalContext): bool;
export fn gitdirMatches(alloc: std.mem.Allocator, condition_path: &[]u8, target_config_path: (&[]u8)?, opts: IncludeOptions, extra_mode: WildmatchMode): ConditionMatchResult;
export fn hasconfigMatches(search_config: &mut FileStorage, condition: &[]u8): bool;
export fn includeConditionMatch(alloc: std.mem.Allocator, condition: &[]u8, target_config_path: (&[]u8)?, search_config: &mut FileStorage, opts: IncludeOptions): ConditionMatchResult;
export fn resolveIncludesWithObserver(fs: &mut FileStorage, options: InitOptions, observe: IncludeObserverFn?): LookupError;
export fn resolveIncludes(fs: &mut FileStorage, options: InitOptions): LookupError;
export class StorageInitResult {
    storage: FileStorage?,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export class FileResult {
    file: File?,
    err: LookupError,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export class File {
    storage: FileStorage,
    fn new(alloc: std.mem.Allocator, meta_in: Metadata): File;
    fn defaultFile(alloc: std.mem.Allocator): File;
    fn fromStr(alloc: std.mem.Allocator, input: &[]u8): FileResult;
    fn fromBytesNoIncludes(alloc: std.mem.Allocator, input: &[]u8, meta_in: Metadata, options: InitOptions): FileResult;
    fn fromBytesOwned(alloc: std.mem.Allocator, input: &[]u8, meta_in: Metadata, options: InitOptions): FileResult;
    fn fromParseEventsNoIncludes(alloc: std.mem.Allocator, events: &mut Events, meta_in: Metadata): File;
    fn fromPathNoIncludes(alloc: std.mem.Allocator, file_path: &[]u8, source: Source): FileResult;
    fn fromPathsMetadata(alloc: std.mem.Allocator, metas: &[]Metadata, err_on_non_existing_paths: bool, options: InitOptions): FileResult;
    fn fromEnv(alloc: std.mem.Allocator, options: InitOptions): FileResult;
    fn fromEnvWithLookup(alloc: std.mem.Allocator, options: InitOptions, env_lookup: &(std.mem.Allocator, &[]u8) => OptBytes): FileResult;
    fn fromGlobals(alloc: std.mem.Allocator): FileResult;
    fn fromEnvironmentOverrides(alloc: std.mem.Allocator): FileResult;
    fn fromGitDir(alloc: std.mem.Allocator, git_dir: &[]u8): FileResult;
    fn deinit(_: auto);
    fn rawValue(_: auto, key: &[]u8): BytesResult;
    fn rawValueBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): BytesResult;
    fn rawValueFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): BytesResult;
    fn rawValueFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): BytesResult;
    fn rawValueWithSection(_: auto, key: &[]u8): ValueWithSectionResult;
    fn rawValueWithSectionBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): ValueWithSectionResult;
    fn rawValueWithSectionFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): ValueWithSectionResult;
    fn rawValueWithSectionFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): ValueWithSectionResult;
    fn rawValues(_: auto, key: &[]u8): BytesListResult;
    fn rawValuesBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): BytesListResult;
    fn rawValuesFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): BytesListResult;
    fn rawValuesFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): BytesListResult;
    fn rawValuesWithSections(_: auto, key: &[]u8): ValuesWithSectionsResult;
    fn rawValuesWithSectionsBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): ValuesWithSectionsResult;
    fn rawValuesWithSectionsFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): ValuesWithSectionsResult;
    fn rawValuesWithSectionsFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): ValuesWithSectionsResult;
    fn string(_: auto, key: &[]u8): ([]u8)?;
    fn stringBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): ([]u8)?;
    fn stringFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): ([]u8)?;
    fn stringFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): ([]u8)?;
    fn stringImplicit(_: auto, key: &[]u8): ImplicitValueResult;
    fn stringImplicitBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): ImplicitValueResult;
    fn stringImplicitFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): ImplicitValueResult;
    fn stringImplicitFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): ImplicitValueResult;
    fn strings(_: auto, key: &[]u8): std.ArrayList([]u8)?;
    fn stringsBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): std.ArrayList([]u8)?;
    fn stringsFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): std.ArrayList([]u8)?;
    fn stringsFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): std.ArrayList([]u8)?;
    fn boolean(_: auto, key: &[]u8): OptionalBoolResult;
    fn booleanBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): OptionalBoolResult;
    fn booleanFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): OptionalBoolResult;
    fn booleanFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): OptionalBoolResult;
    fn integer(_: auto, key: &[]u8): OptionalI64Result;
    fn integerBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): OptionalI64Result;
    fn integerFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): OptionalI64Result;
    fn integerFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): OptionalI64Result;
    fn integers(_: auto, key: &[]u8): OptionalI64ListResult;
    fn integersBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): OptionalI64ListResult;
    fn integersFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): OptionalI64ListResult;
    fn integersFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): OptionalI64ListResult;
    fn path(_: auto, key: &[]u8): OwnedConfigPath?;
    fn pathBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): OwnedConfigPath?;
    fn pathFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): OwnedConfigPath?;
    fn pathFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): OwnedConfigPath?;
    fn color(_: auto, key: &[]u8): OptionalColorResult;
    fn colorBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): OptionalColorResult;
    fn colorFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): OptionalColorResult;
    fn colorFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): OptionalColorResult;
    fn section(_: auto, name: &[]u8, subsection_name: (&[]u8)?): SectionRefResult;
    fn sectionByKey(_: auto, section_key: &[]u8): SectionRefResult;
    fn sectionFilter(_: auto, name: &[]u8, subsection_name: (&[]u8)?, filter: &(&Metadata) => bool): SectionRefResult;
    fn sectionFilterByKey(_: auto, section_key: &[]u8, filter: &(&Metadata) => bool): SectionRefResult;
    fn sectionsByName(_: auto, name: &[]u8): std.ArrayList(SectionRef)?;
    fn sectionsByNameAndFilter(_: auto, name: &[]u8, filter: &(&Metadata) => bool): std.ArrayList(SectionRef)?;
    fn sections(_: auto): std.ArrayList(SectionRef)?;
    fn numValues(_: auto): usize;
    fn isVoid(_: auto): bool;
    fn meta(_: auto): &Metadata;
    fn setMeta(_: auto, new_meta: Metadata): bool;
    fn frontmatter(_: auto): std.ArrayList(EventRef)?;
    fn detectNewlineStyle(_: auto): &[]u8;
    fn sectionMut(_: auto, name: &[]u8, subsection_name: (&[]u8)?): SectionMutResult;
    fn sectionMutByKey(_: auto, key: &[]u8): SectionMutResult;
    fn sectionMutById(_: auto, id: SectionId): SectionMut?;
    fn sectionMutFilter(_: auto, name: &[]u8, subsection_name: (&[]u8)?, filter: &(&Metadata) => bool): SectionMutResult;
    fn sectionMutFilterByKey(_: auto, key: &[]u8, filter: &(&Metadata) => bool): SectionMutResult;
    fn sectionMutOrCreateNew(_: auto, name: &[]u8, subsection_name: (&[]u8)?): SectionMutResult;
    fn sectionMutOrCreateNewFilter(_: auto, name: &[]u8, subsection_name: (&[]u8)?, filter: &(&Metadata) => bool): SectionMutResult;
    fn newSection(_: auto, name: &[]u8, subsection: (&[]u8)?): SectionMutResult;
    fn newSectionWithMeta(_: auto, name: &[]u8, subsection: (&[]u8)?, meta_in: Metadata): SectionMutResult;
    fn removeSection(_: auto, name: &[]u8, subsection_name: (&[]u8)?): Section?;
    fn removeSectionById(_: auto, id: SectionId): Section?;
    fn removeSectionFilter(_: auto, name: &[]u8, subsection_name: (&[]u8)?, filter: &(&Metadata) => bool): Section?;
    fn pushSection(_: auto, sec: &mut Section): SectionMutResult;
    fn renameSection(_: auto, name: &[]u8, subsection_name: (&[]u8)?, new_name: &[]u8, new_subsection_name: (&[]u8)?): LookupError;
    fn renameSectionFilter(_: auto, name: &[]u8, subsection_name: (&[]u8)?, new_name: &[]u8, new_subsection_name: (&[]u8)?, filter: &(&Metadata) => bool): LookupError;
    fn rawValueMut(_: auto, key: &[]u8): ValueMutResult;
    fn rawValueMutBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): ValueMutResult;
    fn rawValueMutFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): ValueMutResult;
    fn rawValueMutFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): ValueMutResult;
    fn rawValuesMut(_: auto, key: &[]u8): MultiValueMutResult;
    fn rawValuesMutBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8): MultiValueMutResult;
    fn rawValuesMutFilter(_: auto, key: &[]u8, filter: &(&Metadata) => bool): MultiValueMutResult;
    fn rawValuesMutFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, filter: &(&Metadata) => bool): MultiValueMutResult;
    fn setExistingRawValue(_: auto, key: &[]u8, new_value: &[]u8): LookupError;
    fn setExistingRawValueBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, new_value: &[]u8): LookupError;
    fn setRawValue(_: auto, key: &[]u8, new_value: &[]u8): OptionalBytesResult;
    fn setRawValueBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, new_value: &[]u8): OptionalBytesResult;
    fn setRawValueFilter(_: auto, key: &[]u8, new_value: &[]u8, filter: &(&Metadata) => bool): OptionalBytesResult;
    fn setRawValueFilterBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, new_value: &[]u8, filter: &(&Metadata) => bool): OptionalBytesResult;
    fn setExistingRawMultiValue(_: auto, key: &[]u8, new_values: &[]&[]u8): LookupError;
    fn setExistingRawMultiValueBy(_: auto, section_name: &[]u8, subsection_name: (&[]u8)?, value_name: &[]u8, new_values: &[]&[]u8): LookupError;
    fn append(_: auto, other: &mut File): LookupError;
    fn resolveIncludes(_: auto, options: InitOptions): LookupError;
    fn resolveIncludesWithObserver(_: auto, options: InitOptions, observe: IncludeObserverFn?): LookupError;
    fn writeTo(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): bool;
    fn writeToFilter(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), filter: SectionFilterFn): bool;
    fn toBstring(_: auto, alloc: std.mem.Allocator): ([]u8)?;
    fn eql(_: auto, other: &mut File): bool;
}

