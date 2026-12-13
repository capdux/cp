// Type definitions for CP

export enum ClassificationMarker {
    Validation
}

export enum TagNameErrorKind {
    InvalidByte,
    StartsWithSlash,
    RepeatedSlash,
    RepeatedDot,
    LockFileSuffix,
    ReflogPortion,
    Asterisk,
    StartsWithDot,
    EndsWithDot,
    EndsWithSlash,
    Empty
}

export class TagNameError {
    kind: TagNameErrorKind,
    invalid_byte: u8,
    fn invalidByte(b: u8): TagNameError;
    fn fromKind(k: TagNameErrorKind): TagNameError;
    fn displayMessage(): string;
    fn classification(): ClassificationMarker;
    fn isValidation(): bool;
}

export class TagNameResult {
    ok: bool,
    value: &[]u8,
    err: TagNameError,
    fn fromOk(val: &[]u8): TagNameResult;
    fn fromErr(e: TagNameError): TagNameResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum TagMode {
    Sanitize,
    Validate
}

export class TagInnerResult {
    ok: bool,
    has_sanitized: bool,
    sanitized: []u8,
    err: TagNameError,
    fn okNone(): TagInnerResult;
    fn okSome(buf: []u8): TagInnerResult;
    fn fromErr(e: TagNameError): TagInnerResult;
    fn deinit(_: auto);
}

export fn tagName(input: &[]u8): TagNameResult;
export fn tagNameInner(input: &[]u8, mode: TagMode): TagInnerResult;
export enum ReferenceNameErrorKind {
    InvalidByte,
    StartsWithSlash,
    RepeatedSlash,
    RepeatedDot,
    LockFileSuffix,
    ReflogPortion,
    Asterisk,
    StartsWithDot,
    EndsWithDot,
    EndsWithSlash,
    Empty,
    SomeLowercase,
    Reserved
}

export class ReferenceNameError {
    kind: ReferenceNameErrorKind,
    invalid_byte: u8,
    reserved_name: &[]u8,
    fn fromTagError(e: TagNameError): ReferenceNameError;
    fn someLowercase(): ReferenceNameError;
    fn reserved(ref_name: &[]u8): ReferenceNameError;
    fn displayMessage(): string;
    fn classification(): ClassificationMarker;
    fn isValidation(): bool;
}

export class ReferenceNameResult {
    ok: bool,
    value: &[]u8,
    err: ReferenceNameError,
    fn fromOk(val: &[]u8): ReferenceNameResult;
    fn fromErr(e: ReferenceNameError): ReferenceNameResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn referenceName(path: &[]u8): ReferenceNameResult;
export fn referenceBranchName(path: &[]u8): ReferenceNameResult;
export fn referenceNamePartial(path: &[]u8): ReferenceNameResult;
export fn referenceNamePartialOrSanitize(path: &[]u8): []u8;
export enum SubmoduleNameErrorKind {
    Empty,
    NulByte,
    ParentComponent
}

export class SubmoduleNameError {
    kind: SubmoduleNameErrorKind,
    fn fromKind(k: SubmoduleNameErrorKind): SubmoduleNameError;
    fn displayMessage(): string;
    fn classification(): ClassificationMarker;
    fn isValidation(): bool;
}

export class SubmoduleNameResult {
    ok: bool,
    value: &[]u8,
    err: SubmoduleNameError,
    fn fromOk(val: &[]u8): SubmoduleNameResult;
    fn fromErr(e: SubmoduleNameError): SubmoduleNameResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn submoduleName(sub_name: &[]u8): SubmoduleNameResult;
export enum PathComponentErrorKind {
    Empty,
    PathSeparator,
    WindowsPathPrefix,
    WindowsReservedName,
    WindowsIllegalCharacter,
    DotGitDir,
    SymlinkedGitModules,
    Relative
}

export class PathComponentError {
    kind: PathComponentErrorKind,
    fn fromKind(k: PathComponentErrorKind): PathComponentError;
    fn displayMessage(): string;
    fn classification(): ClassificationMarker;
    fn isValidation(): bool;
}

export class PathComponentOptions {
    protect_windows: bool,
    protect_hfs: bool,
    protect_ntfs: bool,
    fn defaultOptions(): PathComponentOptions;
    fn none(): PathComponentOptions;
}

export enum PathComponentMode {
    Symlink
}

export class PathComponentResult {
    ok: bool,
    value: &[]u8,
    err: PathComponentError,
    fn fromOk(val: &[]u8): PathComponentResult;
    fn fromErr(e: PathComponentError): PathComponentResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn pathComponent(input: &[]u8, mode: PathComponentMode?, options: PathComponentOptions): PathComponentResult;
export fn componentIsWindowsDevice(input: &[]u8): bool;
