// Type definitions for CP

export class LegacyErrorEntry {
    name: &[]u8,
    constant_name: &[]u8,
    code: u16,
    description: &[]u8,
}

export class ModernErrorEntry {
    name: &[]u8,
    description: &[]u8,
}

export enum DOMExceptionName {
    Error,
    IndexSizeError,
    HierarchyRequestError,
    WrongDocumentError,
    InvalidCharacterError,
    NoModificationAllowedError,
    NotFoundError,
    NotSupportedError,
    InUseAttributeError,
    InvalidStateError,
    SyntaxError,
    InvalidModificationError,
    NamespaceError,
    InvalidAccessError,
    TypeMismatchError,
    SecurityError,
    NetworkError,
    AbortError,
    URLMismatchError,
    QuotaExceededError,
    TimeoutError,
    InvalidNodeTypeError,
    DataCloneError,
    EncodingError,
    NotReadableError,
    UnknownError,
    ConstraintError,
    DataError,
    TransactionInactiveError,
    ReadOnlyError,
    VersionError,
    OperationError,
    NotAllowedError,
    OptOutError
}

export fn codeForName(err_name: &[]u8): u16;
export fn nameForCode(err_code: u16): (&[]u8)?;
export fn constantNameForCode(err_code: u16): (&[]u8)?;
export fn descriptionForName(err_name: &[]u8): (&[]u8)?;
export fn isStandardErrorName(err_name: &[]u8): bool;
export enum GlobalScope {
    Window,
    Worker,
    Other
}

export fn isExposedIn(scopes: &[]GlobalScope): bool;
export class DOMException {
    message: &[]u8,
    name: &[]u8,
    code: u16,
    fn init(msg: (&[]u8)?, err_name: (&[]u8)?): DOMException;
    fn fromName(kind: DOMExceptionName, msg: (&[]u8)?): DOMException;
    fn fromCode(err_code: u16, msg: (&[]u8)?): DOMException;
    fn toStringTag(): &[]u8;
    fn hasLegacyCode(): bool;
    fn constantName(): (&[]u8)?;
    fn description(): (&[]u8)?;
    fn toString(alloc: std.mem.Allocator): []u8 ! AnyErr;
    fn eql(other: DOMException): bool;
    fn clone(): DOMException;
    fn conversionError(alloc: std.mem.Allocator, context: (&[]u8)?): []u8 ! AnyErr;
}

export fn indexSizeError(msg: &[]u8): DOMException;
export fn hierarchyRequestError(msg: &[]u8): DOMException;
export fn wrongDocumentError(msg: &[]u8): DOMException;
export fn invalidCharacterError(msg: &[]u8): DOMException;
export fn noModificationAllowedError(msg: &[]u8): DOMException;
export fn notFoundError(msg: &[]u8): DOMException;
export fn notSupportedError(msg: &[]u8): DOMException;
export fn inUseAttributeError(msg: &[]u8): DOMException;
export fn invalidStateError(msg: &[]u8): DOMException;
export fn syntaxError(msg: &[]u8): DOMException;
export fn invalidModificationError(msg: &[]u8): DOMException;
export fn namespaceError(msg: &[]u8): DOMException;
export fn invalidAccessError(msg: &[]u8): DOMException;
export fn typeMismatchError(msg: &[]u8): DOMException;
export fn securityError(msg: &[]u8): DOMException;
export fn networkError(msg: &[]u8): DOMException;
export fn abortError(msg: &[]u8): DOMException;
export fn urlMismatchError(msg: &[]u8): DOMException;
export fn quotaExceededError(msg: &[]u8): DOMException;
export fn timeoutError(msg: &[]u8): DOMException;
export fn invalidNodeTypeError(msg: &[]u8): DOMException;
export fn dataCloneError(msg: &[]u8): DOMException;
export fn encodingError(msg: &[]u8): DOMException;
export fn notAllowedError(msg: &[]u8): DOMException;
export fn operationError(msg: &[]u8): DOMException;
