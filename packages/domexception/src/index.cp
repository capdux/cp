// Source: npm/domexception@4.0.0 (https://github.com/jsdom/domexception, MIT) | Upstream LOC: 524 -> CP LOC: 608 (116.0%)
const std = @import("std");

/// Legacy numeric error code constants from the WHATWG WebIDL DOMException specification (1..25).
pub const INDEX_SIZE_ERR: u16 = 1;
pub const DOMSTRING_SIZE_ERR: u16 = 2;
pub const HIERARCHY_REQUEST_ERR: u16 = 3;
pub const WRONG_DOCUMENT_ERR: u16 = 4;
pub const INVALID_CHARACTER_ERR: u16 = 5;
pub const NO_DATA_ALLOWED_ERR: u16 = 6;
pub const NO_MODIFICATION_ALLOWED_ERR: u16 = 7;
pub const NOT_FOUND_ERR: u16 = 8;
pub const NOT_SUPPORTED_ERR: u16 = 9;
pub const INUSE_ATTRIBUTE_ERR: u16 = 10;
pub const INVALID_STATE_ERR: u16 = 11;
pub const SYNTAX_ERR: u16 = 12;
pub const INVALID_MODIFICATION_ERR: u16 = 13;
pub const NAMESPACE_ERR: u16 = 14;
pub const INVALID_ACCESS_ERR: u16 = 15;
pub const VALIDATION_ERR: u16 = 16;
pub const TYPE_MISMATCH_ERR: u16 = 17;
pub const SECURITY_ERR: u16 = 18;
pub const NETWORK_ERR: u16 = 19;
pub const ABORT_ERR: u16 = 20;
pub const URL_MISMATCH_ERR: u16 = 21;
pub const QUOTA_EXCEEDED_ERR: u16 = 22;
pub const TIMEOUT_ERR: u16 = 23;
pub const INVALID_NODE_TYPE_ERR: u16 = 24;
pub const DATA_CLONE_ERR: u16 = 25;

/// Default name assigned to a `DOMException` when none is provided.
pub const DEFAULT_NAME: []const u8 = "Error";
/// Interface name matching `DOMException.prototype[Symbol.toStringTag]`.
pub const INTERFACE_NAME: []const u8 = "DOMException";

/// WebIDL legacy error code mapping entry.
pub struct LegacyErrorEntry {
    pub name: []const u8,
    pub constant_name: []const u8,
    pub code: u16,
    pub description: []const u8,
}

/// Complete table of WHATWG WebIDL DOMException legacy error codes (matching `legacy-error-codes.json`).
pub const LEGACY_ERROR_TABLE: [23]LegacyErrorEntry = [
    LegacyErrorEntry {
        name: "IndexSizeError",
        constant_name: "INDEX_SIZE_ERR",
        code: INDEX_SIZE_ERR,
        description: "The index is not in the allowed range.",
    },
    LegacyErrorEntry {
        name: "HierarchyRequestError",
        constant_name: "HIERARCHY_REQUEST_ERR",
        code: HIERARCHY_REQUEST_ERR,
        description: "The operation would yield an incorrect node tree.",
    },
    LegacyErrorEntry {
        name: "WrongDocumentError",
        constant_name: "WRONG_DOCUMENT_ERR",
        code: WRONG_DOCUMENT_ERR,
        description: "The object is in the wrong document.",
    },
    LegacyErrorEntry {
        name: "InvalidCharacterError",
        constant_name: "INVALID_CHARACTER_ERR",
        code: INVALID_CHARACTER_ERR,
        description: "The string contains invalid characters.",
    },
    LegacyErrorEntry {
        name: "NoModificationAllowedError",
        constant_name: "NO_MODIFICATION_ALLOWED_ERR",
        code: NO_MODIFICATION_ALLOWED_ERR,
        description: "The object can not be modified.",
    },
    LegacyErrorEntry {
        name: "NotFoundError",
        constant_name: "NOT_FOUND_ERR",
        code: NOT_FOUND_ERR,
        description: "The object can not be found here.",
    },
    LegacyErrorEntry {
        name: "NotSupportedError",
        constant_name: "NOT_SUPPORTED_ERR",
        code: NOT_SUPPORTED_ERR,
        description: "The operation is not supported.",
    },
    LegacyErrorEntry {
        name: "InUseAttributeError",
        constant_name: "INUSE_ATTRIBUTE_ERR",
        code: INUSE_ATTRIBUTE_ERR,
        description: "The attribute is in use.",
    },
    LegacyErrorEntry {
        name: "InvalidStateError",
        constant_name: "INVALID_STATE_ERR",
        code: INVALID_STATE_ERR,
        description: "The object is in an invalid state.",
    },
    LegacyErrorEntry {
        name: "SyntaxError",
        constant_name: "SYNTAX_ERR",
        code: SYNTAX_ERR,
        description: "The string did not match the expected pattern.",
    },
    LegacyErrorEntry {
        name: "InvalidModificationError",
        constant_name: "INVALID_MODIFICATION_ERR",
        code: INVALID_MODIFICATION_ERR,
        description: "The object can not be modified in this way.",
    },
    LegacyErrorEntry {
        name: "NamespaceError",
        constant_name: "NAMESPACE_ERR",
        code: NAMESPACE_ERR,
        description: "The operation is not allowed by Namespaces in XML.",
    },
    LegacyErrorEntry {
        name: "InvalidAccessError",
        constant_name: "INVALID_ACCESS_ERR",
        code: INVALID_ACCESS_ERR,
        description: "The object does not support the operation or argument.",
    },
    LegacyErrorEntry {
        name: "TypeMismatchError",
        constant_name: "TYPE_MISMATCH_ERR",
        code: TYPE_MISMATCH_ERR,
        description: "The type of the object does not match the expected type.",
    },
    LegacyErrorEntry {
        name: "SecurityError",
        constant_name: "SECURITY_ERR",
        code: SECURITY_ERR,
        description: "The operation is insecure.",
    },
    LegacyErrorEntry {
        name: "NetworkError",
        constant_name: "NETWORK_ERR",
        code: NETWORK_ERR,
        description: "A network error occurred.",
    },
    LegacyErrorEntry {
        name: "AbortError",
        constant_name: "ABORT_ERR",
        code: ABORT_ERR,
        description: "The operation was aborted.",
    },
    LegacyErrorEntry {
        name: "URLMismatchError",
        constant_name: "URL_MISMATCH_ERR",
        code: URL_MISMATCH_ERR,
        description: "The given URL does not match another URL.",
    },
    LegacyErrorEntry {
        name: "QuotaExceededError",
        constant_name: "QUOTA_EXCEEDED_ERR",
        code: QUOTA_EXCEEDED_ERR,
        description: "The quota has been exceeded.",
    },
    LegacyErrorEntry {
        name: "TimeoutError",
        constant_name: "TIMEOUT_ERR",
        code: TIMEOUT_ERR,
        description: "The operation timed out.",
    },
    LegacyErrorEntry {
        name: "InvalidNodeTypeError",
        constant_name: "INVALID_NODE_TYPE_ERR",
        code: INVALID_NODE_TYPE_ERR,
        description: "The node is incorrect or has an incorrect ancestor for this operation.",
    },
    LegacyErrorEntry {
        name: "DataCloneError",
        constant_name: "DATA_CLONE_ERR",
        code: DATA_CLONE_ERR,
        description: "The object can not be cloned.",
    },
    LegacyErrorEntry {
        name: "DOMStringSizeError",
        constant_name: "DOMSTRING_SIZE_ERR",
        code: DOMSTRING_SIZE_ERR,
        description: "The specified range of text does not fit into a DOMString.",
    },
];

/// Modern WHATWG DOMException names whose legacy `.code` is `0`.
pub struct ModernErrorEntry {
    pub name: []const u8,
    pub description: []const u8,
}

pub const MODERN_ERROR_TABLE: [11]ModernErrorEntry = [
    ModernErrorEntry { name: "EncodingError", description: "The encoding operation (either encoded or decoding) failed." },
    ModernErrorEntry { name: "NotReadableError", description: "The I/O read operation failed." },
    ModernErrorEntry { name: "UnknownError", description: "The operation failed for an unknown transient reason." },
    ModernErrorEntry { name: "ConstraintError", description: "A mutation operation in a transaction failed because a constraint was not satisfied." },
    ModernErrorEntry { name: "DataError", description: "Provided data is inadequate." },
    ModernErrorEntry { name: "TransactionInactiveError", description: "A request was placed against a transaction which is currently not active, or which is finished." },
    ModernErrorEntry { name: "ReadOnlyError", description: "The mutating operation was attempted in a readonly transaction." },
    ModernErrorEntry { name: "VersionError", description: "An attempt was made to open a database using a lower version than the existing version." },
    ModernErrorEntry { name: "OperationError", description: "The operation failed for an operation-specific reason." },
    ModernErrorEntry { name: "NotAllowedError", description: "The request is not allowed by the user agent or the platform in the current context." },
    ModernErrorEntry { name: "OptOutError", description: "The user opted out of the process." },
];

/// Standard WHATWG WebIDL DOMException error name enumeration.
pub enum DOMExceptionName {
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
    OptOutError,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Error => "Error",
            .IndexSizeError => "IndexSizeError",
            .HierarchyRequestError => "HierarchyRequestError",
            .WrongDocumentError => "WrongDocumentError",
            .InvalidCharacterError => "InvalidCharacterError",
            .NoModificationAllowedError => "NoModificationAllowedError",
            .NotFoundError => "NotFoundError",
            .NotSupportedError => "NotSupportedError",
            .InUseAttributeError => "InUseAttributeError",
            .InvalidStateError => "InvalidStateError",
            .SyntaxError => "SyntaxError",
            .InvalidModificationError => "InvalidModificationError",
            .NamespaceError => "NamespaceError",
            .InvalidAccessError => "InvalidAccessError",
            .TypeMismatchError => "TypeMismatchError",
            .SecurityError => "SecurityError",
            .NetworkError => "NetworkError",
            .AbortError => "AbortError",
            .URLMismatchError => "URLMismatchError",
            .QuotaExceededError => "QuotaExceededError",
            .TimeoutError => "TimeoutError",
            .InvalidNodeTypeError => "InvalidNodeTypeError",
            .DataCloneError => "DataCloneError",
            .EncodingError => "EncodingError",
            .NotReadableError => "NotReadableError",
            .UnknownError => "UnknownError",
            .ConstraintError => "ConstraintError",
            .DataError => "DataError",
            .TransactionInactiveError => "TransactionInactiveError",
            .ReadOnlyError => "ReadOnlyError",
            .VersionError => "VersionError",
            .OperationError => "OperationError",
            .NotAllowedError => "NotAllowedError",
            .OptOutError => "OptOutError",
        };
    }

    pub fn legacyCode(): u16 {
        return codeForName(_.asStr());
    }
}

/// Look up the legacy numeric code (1..25) for a given DOMException name, or `0` if none.
/// Matches `legacyErrorCodes[this.name] || 0` in `lib/DOMException-impl.js`.
pub fn codeForName(err_name: []const u8): u16 {
    if (std.mem.eql(u8, err_name, "IndexSizeError")) return INDEX_SIZE_ERR;
    if (std.mem.eql(u8, err_name, "HierarchyRequestError")) return HIERARCHY_REQUEST_ERR;
    if (std.mem.eql(u8, err_name, "WrongDocumentError")) return WRONG_DOCUMENT_ERR;
    if (std.mem.eql(u8, err_name, "InvalidCharacterError")) return INVALID_CHARACTER_ERR;
    if (std.mem.eql(u8, err_name, "NoModificationAllowedError")) return NO_MODIFICATION_ALLOWED_ERR;
    if (std.mem.eql(u8, err_name, "NotFoundError")) return NOT_FOUND_ERR;
    if (std.mem.eql(u8, err_name, "NotSupportedError")) return NOT_SUPPORTED_ERR;
    if (std.mem.eql(u8, err_name, "InUseAttributeError")) return INUSE_ATTRIBUTE_ERR;
    if (std.mem.eql(u8, err_name, "InvalidStateError")) return INVALID_STATE_ERR;
    if (std.mem.eql(u8, err_name, "SyntaxError")) return SYNTAX_ERR;
    if (std.mem.eql(u8, err_name, "InvalidModificationError")) return INVALID_MODIFICATION_ERR;
    if (std.mem.eql(u8, err_name, "NamespaceError")) return NAMESPACE_ERR;
    if (std.mem.eql(u8, err_name, "InvalidAccessError")) return INVALID_ACCESS_ERR;
    if (std.mem.eql(u8, err_name, "TypeMismatchError")) return TYPE_MISMATCH_ERR;
    if (std.mem.eql(u8, err_name, "SecurityError")) return SECURITY_ERR;
    if (std.mem.eql(u8, err_name, "NetworkError")) return NETWORK_ERR;
    if (std.mem.eql(u8, err_name, "AbortError")) return ABORT_ERR;
    if (std.mem.eql(u8, err_name, "URLMismatchError")) return URL_MISMATCH_ERR;
    if (std.mem.eql(u8, err_name, "QuotaExceededError")) return QUOTA_EXCEEDED_ERR;
    if (std.mem.eql(u8, err_name, "TimeoutError")) return TIMEOUT_ERR;
    if (std.mem.eql(u8, err_name, "InvalidNodeTypeError")) return INVALID_NODE_TYPE_ERR;
    if (std.mem.eql(u8, err_name, "DataCloneError")) return DATA_CLONE_ERR;
    return 0;
}

/// Look up the canonical DOMException name for a legacy numeric code (1..25), or `null`.
pub fn nameForCode(err_code: u16): ([]const u8)? {
    for (entry of LEGACY_ERROR_TABLE) {
        if (entry.code == err_code) return entry.name;
    }
    return null;
}

/// Look up the WebIDL constant name (e.g. `"NOT_FOUND_ERR"`) for a legacy code (1..25), or `null`.
pub fn constantNameForCode(err_code: u16): ([]const u8)? {
    return switch (err_code) {
        INDEX_SIZE_ERR => "INDEX_SIZE_ERR",
        DOMSTRING_SIZE_ERR => "DOMSTRING_SIZE_ERR",
        HIERARCHY_REQUEST_ERR => "HIERARCHY_REQUEST_ERR",
        WRONG_DOCUMENT_ERR => "WRONG_DOCUMENT_ERR",
        INVALID_CHARACTER_ERR => "INVALID_CHARACTER_ERR",
        NO_DATA_ALLOWED_ERR => "NO_DATA_ALLOWED_ERR",
        NO_MODIFICATION_ALLOWED_ERR => "NO_MODIFICATION_ALLOWED_ERR",
        NOT_FOUND_ERR => "NOT_FOUND_ERR",
        NOT_SUPPORTED_ERR => "NOT_SUPPORTED_ERR",
        INUSE_ATTRIBUTE_ERR => "INUSE_ATTRIBUTE_ERR",
        INVALID_STATE_ERR => "INVALID_STATE_ERR",
        SYNTAX_ERR => "SYNTAX_ERR",
        INVALID_MODIFICATION_ERR => "INVALID_MODIFICATION_ERR",
        NAMESPACE_ERR => "NAMESPACE_ERR",
        INVALID_ACCESS_ERR => "INVALID_ACCESS_ERR",
        VALIDATION_ERR => "VALIDATION_ERR",
        TYPE_MISMATCH_ERR => "TYPE_MISMATCH_ERR",
        SECURITY_ERR => "SECURITY_ERR",
        NETWORK_ERR => "NETWORK_ERR",
        ABORT_ERR => "ABORT_ERR",
        URL_MISMATCH_ERR => "URL_MISMATCH_ERR",
        QUOTA_EXCEEDED_ERR => "QUOTA_EXCEEDED_ERR",
        TIMEOUT_ERR => "TIMEOUT_ERR",
        INVALID_NODE_TYPE_ERR => "INVALID_NODE_TYPE_ERR",
        DATA_CLONE_ERR => "DATA_CLONE_ERR",
        else => null,
    };
}

/// Look up the WHATWG specification description for a DOMException error name, or `null`.
pub fn descriptionForName(err_name: []const u8): ([]const u8)? {
    for (entry of LEGACY_ERROR_TABLE) {
        if (std.mem.eql(u8, entry.name, err_name)) return entry.description;
    }
    for (entry of MODERN_ERROR_TABLE) {
        if (std.mem.eql(u8, entry.name, err_name)) return entry.description;
    }
    return null;
}

/// Return `true` if `err_name` is a known WHATWG standard DOMException error name.
pub fn isStandardErrorName(err_name: []const u8): bool {
    return descriptionForName(err_name) != null;
}

/// WebIDL global exposure scopes (`[Exposed=(Window,Worker)]`).
pub enum GlobalScope {
    Window,
    Worker,
    Other,

    pub fn isExposed(): bool {
        return _ == .Window || _ == .Worker;
    }
}

/// Check whether `DOMException` should be installed in any of the provided global scopes.
pub fn isExposedIn(scopes: []const GlobalScope): bool {
    for (s of scopes) {
        if (s.isExposed()) return true;
    }
    return false;
}

/// WHATWG `DOMException` instance holding `message`, `name`, and computed legacy `code`.
pub struct DOMException {
    pub message: []const u8 = "",
    pub name: []const u8 = DEFAULT_NAME,
    pub code: u16 = 0,

    /// Construct a new `DOMException(message = "", name = "Error")`.
    pub static fn init(msg: ([]const u8)?, err_name: ([]const u8)?): DOMException {
        const resolved_msg = msg ?? "";
        const resolved_name = err_name ?? DEFAULT_NAME;
        return DOMException {
            message: resolved_msg,
            name: resolved_name,
            code: codeForName(resolved_name),
        };
    }

    /// Construct a `DOMException` from a typed `DOMExceptionName` enum value.
    pub static fn fromName(kind: DOMExceptionName, msg: ([]const u8)?): DOMException {
        const name_str = kind.asStr();
        return DOMException {
            message: msg ?? "",
            name: name_str,
            code: codeForName(name_str),
        };
    }

    /// Construct a `DOMException` from a legacy numeric code (1..25).
    /// Falls back to `name = "Error"` and `code = 0` for unknown codes.
    pub static fn fromCode(err_code: u16, msg: ([]const u8)?): DOMException {
        if (resolved_name := nameForCode(err_code)) {
            return DOMException {
                message: msg ?? "",
                name: resolved_name,
                code: codeForName(resolved_name),
            };
        }
        return DOMException.init(msg, DEFAULT_NAME);
    }

    /// Return the WebIDL `Symbol.toStringTag` value (`"DOMException"`).
    pub fn toStringTag(): []const u8 {
        return INTERFACE_NAME;
    }

    /// Return `true` if this exception has a non-zero legacy numeric code.
    pub fn hasLegacyCode(): bool {
        return _.code != 0;
    }

    /// Return the legacy WebIDL constant name for this exception's code, if any.
    pub fn constantName(): ([]const u8)? {
        return constantNameForCode(_.code);
    }

    /// Return the specification description for this exception's name, if standard.
    pub fn description(): ([]const u8)? {
        return descriptionForName(_.name);
    }

    /// Format as `"<name>: <message>"` (or `"<name>"` when message is empty),
    /// matching `Error.prototype.toString()` behavior.
    pub fn toString(alloc: std.mem.Allocator): ([]u8) ! anyerror {
        if (_.message.len == 0) {
            return try unsafe { alloc.dupe(u8, _.name) };
        }
        if (_.name.len == 0) {
            return try unsafe { alloc.dupe(u8, _.message) };
        }
        return try std.fmt.allocPrint(alloc, "{s}: {s}", .{ _.name, _.message });
    }

    /// Compare two `DOMException` instances for structural equality.
    pub fn eql(other: DOMException): bool {
        return _.code == other.code &&
            std.mem.eql(u8, _.name, other.name) &&
            std.mem.eql(u8, _.message, other.message);
    }

    /// Return a shallow copy of this `DOMException`.
    pub fn clone(): DOMException {
        return DOMException {
            message: _.message,
            name: _.name,
            code: _.code,
        };
    }

    /// Produce a WebIDL conversion context error message matching `lib/DOMException.js`.
    pub static fn conversionError(alloc: std.mem.Allocator, context: ([]const u8)?): ([]u8) ! anyerror {
        const ctx = context ?? "The provided value";
        return try std.fmt.allocPrint(alloc, "{s} is not of type 'DOMException'.", .{ctx});
    }
}

/// Convenience constructor for `IndexSizeError` (code 1).
pub fn indexSizeError(msg: []const u8): DOMException {
    return DOMException.fromName(.IndexSizeError, msg);
}

/// Convenience constructor for `HierarchyRequestError` (code 3).
pub fn hierarchyRequestError(msg: []const u8): DOMException {
    return DOMException.fromName(.HierarchyRequestError, msg);
}

/// Convenience constructor for `WrongDocumentError` (code 4).
pub fn wrongDocumentError(msg: []const u8): DOMException {
    return DOMException.fromName(.WrongDocumentError, msg);
}

/// Convenience constructor for `InvalidCharacterError` (code 5).
pub fn invalidCharacterError(msg: []const u8): DOMException {
    return DOMException.fromName(.InvalidCharacterError, msg);
}

/// Convenience constructor for `NoModificationAllowedError` (code 7).
pub fn noModificationAllowedError(msg: []const u8): DOMException {
    return DOMException.fromName(.NoModificationAllowedError, msg);
}

/// Convenience constructor for `NotFoundError` (code 8).
pub fn notFoundError(msg: []const u8): DOMException {
    return DOMException.fromName(.NotFoundError, msg);
}

/// Convenience constructor for `NotSupportedError` (code 9).
pub fn notSupportedError(msg: []const u8): DOMException {
    return DOMException.fromName(.NotSupportedError, msg);
}

/// Convenience constructor for `InUseAttributeError` (code 10).
pub fn inUseAttributeError(msg: []const u8): DOMException {
    return DOMException.fromName(.InUseAttributeError, msg);
}

/// Convenience constructor for `InvalidStateError` (code 11).
pub fn invalidStateError(msg: []const u8): DOMException {
    return DOMException.fromName(.InvalidStateError, msg);
}

/// Convenience constructor for `SyntaxError` (code 12).
pub fn syntaxError(msg: []const u8): DOMException {
    return DOMException.fromName(.SyntaxError, msg);
}

/// Convenience constructor for `InvalidModificationError` (code 13).
pub fn invalidModificationError(msg: []const u8): DOMException {
    return DOMException.fromName(.InvalidModificationError, msg);
}

/// Convenience constructor for `NamespaceError` (code 14).
pub fn namespaceError(msg: []const u8): DOMException {
    return DOMException.fromName(.NamespaceError, msg);
}

/// Convenience constructor for `InvalidAccessError` (code 15).
pub fn invalidAccessError(msg: []const u8): DOMException {
    return DOMException.fromName(.InvalidAccessError, msg);
}

/// Convenience constructor for `TypeMismatchError` (code 17).
pub fn typeMismatchError(msg: []const u8): DOMException {
    return DOMException.fromName(.TypeMismatchError, msg);
}

/// Convenience constructor for `SecurityError` (code 18).
pub fn securityError(msg: []const u8): DOMException {
    return DOMException.fromName(.SecurityError, msg);
}

/// Convenience constructor for `NetworkError` (code 19).
pub fn networkError(msg: []const u8): DOMException {
    return DOMException.fromName(.NetworkError, msg);
}

/// Convenience constructor for `AbortError` (code 20).
pub fn abortError(msg: []const u8): DOMException {
    return DOMException.fromName(.AbortError, msg);
}

/// Convenience constructor for `URLMismatchError` (code 21).
pub fn urlMismatchError(msg: []const u8): DOMException {
    return DOMException.fromName(.URLMismatchError, msg);
}

/// Convenience constructor for `QuotaExceededError` (code 22).
pub fn quotaExceededError(msg: []const u8): DOMException {
    return DOMException.fromName(.QuotaExceededError, msg);
}

/// Convenience constructor for `TimeoutError` (code 23).
pub fn timeoutError(msg: []const u8): DOMException {
    return DOMException.fromName(.TimeoutError, msg);
}

/// Convenience constructor for `InvalidNodeTypeError` (code 24).
pub fn invalidNodeTypeError(msg: []const u8): DOMException {
    return DOMException.fromName(.InvalidNodeTypeError, msg);
}

/// Convenience constructor for `DataCloneError` (code 25).
pub fn dataCloneError(msg: []const u8): DOMException {
    return DOMException.fromName(.DataCloneError, msg);
}

/// Convenience constructor for `EncodingError` (code 0).
pub fn encodingError(msg: []const u8): DOMException {
    return DOMException.fromName(.EncodingError, msg);
}

/// Convenience constructor for `NotAllowedError` (code 0).
pub fn notAllowedError(msg: []const u8): DOMException {
    return DOMException.fromName(.NotAllowedError, msg);
}

/// Convenience constructor for `OperationError` (code 0).
pub fn operationError(msg: []const u8): DOMException {
    return DOMException.fromName(.OperationError, msg);
}
