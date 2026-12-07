// packages/referencing/src/error.cp
// Error types for JSON Schema reference resolution and resource handling.

const std = @import("std");

/// Category of URI error during parsing or resolution.
pub enum UriErrorKind {
    None,
    Parse,
    ParseReference,
    Resolve,
}

/// Errors that can occur during URI parsing, normalization, or resolution.
pub struct UriError {
    kind: UriErrorKind = .None,
    uri: []const u8 = "",
    base: []const u8 = "",
    detail: []const u8 = "",

    pub static fn parse(uri: []const u8, detail: []const u8): UriError {
        return UriError{
            kind: .Parse,
            uri: uri,
            base: "",
            detail: detail,
        };
    }

    pub static fn parseReference(uri: []const u8, detail: []const u8): UriError {
        return UriError{
            kind: .ParseReference,
            uri: uri,
            base: "",
            detail: detail,
        };
    }

    pub static fn resolve(uri: []const u8, base: []const u8, detail: []const u8): UriError {
        return UriError{
            kind: .Resolve,
            uri: uri,
            base: base,
            detail: detail,
        };
    }

    pub fn isReference(): bool {
        return _.kind == .ParseReference;
    }

    pub fn isResolve(): bool {
        return _.kind == .Resolve;
    }

    pub fn isParse(): bool {
        return _.kind == .Parse || _.kind == .ParseReference;
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_.kind) {
            .None => std.fmt.allocPrint(allocator, "No URI error", .{}),
            .Parse => std.fmt.allocPrint(allocator, "Invalid URI '{s}': {s}", .{ _.uri, _.detail }),
            .ParseReference => std.fmt.allocPrint(allocator, "Invalid URI reference '{s}': {s}", .{ _.uri, _.detail }),
            .Resolve => std.fmt.allocPrint(allocator, "Failed to resolve '{s}' against '{s}': {s}", .{ _.uri, _.base, _.detail }),
        };
    }

    pub fn equals(other: UriError): bool {
        return _.kind == other.kind &&
            std.mem.eql(u8, _.uri, other.uri) &&
            std.mem.eql(u8, _.base, other.base) &&
            std.mem.eql(u8, _.detail, other.detail);
    }
}

/// Discriminant for all errors that can occur during reference resolution.
pub enum RefErrorKind {
    None,
    /// A resource is not present in a registry and retrieving it failed.
    Unretrievable,
    /// A JSON Pointer leads to a part of a document that does not exist.
    PointerToNowhere,
    /// JSON Pointer contains invalid percent-encoded data (not valid UTF-8).
    InvalidPercentEncoding,
    /// Failed to parse array index in JSON Pointer.
    InvalidArrayIndex,
    /// An anchor does not exist within a particular resource.
    NoSuchAnchor,
    /// An anchor which could never exist in a resource was dereferenced.
    InvalidAnchor,
    /// An error occurred while parsing or manipulating a URI.
    InvalidUri,
    /// An unknown JSON Schema specification was encountered.
    UnknownSpecification,
    /// A circular reference was detected in a meta-schema chain.
    CircularMetaschema,
    /// Specification cannot be determined from schema contents.
    CannotDetermineSpecification,
    /// Memory allocation failure.
    OutOfMemory,
}

/// Rich error value produced by `referencing` operations.
pub struct RefError {
    kind: RefErrorKind = .None,
    uri: []const u8 = "",
    pointer: []const u8 = "",
    index: []const u8 = "",
    anchor: []const u8 = "",
    specification: []const u8 = "",
    detail: []const u8 = "",
    uri_err: UriError = .{},

    pub static fn none(): RefError {
        return RefError{};
    }

    pub static fn unretrievable(uri: []const u8, source: []const u8): RefError {
        return RefError{
            kind: .Unretrievable,
            uri: uri,
            detail: source,
        };
    }

    pub static fn pointerToNowhere(ptr: []const u8): RefError {
        return RefError{
            kind: .PointerToNowhere,
            pointer: ptr,
        };
    }

    pub static fn invalidPercentEncoding(ptr: []const u8, detail: []const u8): RefError {
        return RefError{
            kind: .InvalidPercentEncoding,
            pointer: ptr,
            detail: detail,
        };
    }

    pub static fn invalidArrayIndex(ptr: []const u8, index: []const u8, detail: []const u8): RefError {
        return RefError{
            kind: .InvalidArrayIndex,
            pointer: ptr,
            index: index,
            detail: detail,
        };
    }

    pub static fn noSuchAnchor(anchor_name: []const u8): RefError {
        return RefError{
            kind: .NoSuchAnchor,
            anchor: anchor_name,
        };
    }

    pub static fn invalidAnchor(anchor_name: []const u8): RefError {
        return RefError{
            kind: .InvalidAnchor,
            anchor: anchor_name,
        };
    }

    pub static fn invalidUri(ue: UriError): RefError {
        return RefError{
            kind: .InvalidUri,
            uri: ue.uri,
            detail: ue.detail,
            uri_err: ue,
        };
    }

    pub static fn uriParsingError(uri: []const u8, detail: []const u8): RefError {
        return RefError.invalidUri(UriError.parse(uri, detail));
    }

    pub static fn uriReferenceParsingError(uri: []const u8, detail: []const u8): RefError {
        return RefError.invalidUri(UriError.parseReference(uri, detail));
    }

    pub static fn uriResolvingError(uri: []const u8, base: []const u8, detail: []const u8): RefError {
        return RefError.invalidUri(UriError.resolve(uri, base, detail));
    }

    pub static fn unknownSpecification(spec_uri: []const u8): RefError {
        return RefError{
            kind: .UnknownSpecification,
            specification: spec_uri,
        };
    }

    pub static fn circularMetaschema(uri: []const u8): RefError {
        return RefError{
            kind: .CircularMetaschema,
            uri: uri,
        };
    }

    pub static fn cannotDetermineSpecification(detail: []const u8): RefError {
        return RefError{
            kind: .CannotDetermineSpecification,
            detail: detail,
        };
    }

    pub static fn outOfMemory(): RefError {
        return RefError{
            kind: .OutOfMemory,
            detail: "Out of memory",
        };
    }

    pub fn isNone(): bool {
        return _.kind == .None;
    }

    pub fn isUnretrievable(): bool {
        return _.kind == .Unretrievable;
    }

    pub fn isPointerToNowhere(): bool {
        return _.kind == .PointerToNowhere;
    }

    pub fn isInvalidPercentEncoding(): bool {
        return _.kind == .InvalidPercentEncoding;
    }

    pub fn isInvalidArrayIndex(): bool {
        return _.kind == .InvalidArrayIndex;
    }

    pub fn isNoSuchAnchor(): bool {
        return _.kind == .NoSuchAnchor;
    }

    pub fn isInvalidAnchor(): bool {
        return _.kind == .InvalidAnchor;
    }

    pub fn isInvalidUri(): bool {
        return _.kind == .InvalidUri;
    }

    pub fn isUnknownSpecification(): bool {
        return _.kind == .UnknownSpecification;
    }

    pub fn isCircularMetaschema(): bool {
        return _.kind == .CircularMetaschema;
    }

    pub fn isCannotDetermineSpecification(): bool {
        return _.kind == .CannotDetermineSpecification;
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_.kind) {
            .None => std.fmt.allocPrint(allocator, "No error", .{}),
            .Unretrievable => std.fmt.allocPrint(
                allocator,
                "Resource '{s}' is not present in a registry and retrieving it failed: {s}",
                .{ _.uri, _.detail },
            ),
            .PointerToNowhere => std.fmt.allocPrint(
                allocator,
                "Pointer '{s}' does not exist",
                .{_.pointer},
            ),
            .InvalidPercentEncoding => std.fmt.allocPrint(
                allocator,
                "Invalid percent encoding in pointer '{s}': the decoded bytes do not represent valid UTF-8",
                .{_.pointer},
            ),
            .InvalidArrayIndex => std.fmt.allocPrint(
                allocator,
                "Failed to parse array index '{s}' in pointer '{s}'",
                .{ _.index, _.pointer },
            ),
            .NoSuchAnchor => std.fmt.allocPrint(
                allocator,
                "Anchor '{s}' does not exist",
                .{_.anchor},
            ),
            .InvalidAnchor => std.fmt.allocPrint(
                allocator,
                "Anchor '{s}' is invalid",
                .{_.anchor},
            ),
            .InvalidUri => _.uri_err.formatAlloc(allocator),
            .UnknownSpecification => std.fmt.allocPrint(
                allocator,
                "Unknown meta-schema: '{s}'. Custom meta-schemas must be registered in the registry before use",
                .{_.specification},
            ),
            .CircularMetaschema => std.fmt.allocPrint(
                allocator,
                "Circular meta-schema reference detected at '{s}'",
                .{_.uri},
            ),
            .CannotDetermineSpecification => std.fmt.allocPrint(
                allocator,
                "Cannot determine specification: {s}",
                .{_.detail},
            ),
            .OutOfMemory => std.fmt.allocPrint(allocator, "Out of memory", .{}),
        };
    }

    pub fn equals(other: RefError): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .None, .OutOfMemory => true,
            .Unretrievable => std.mem.eql(u8, _.uri, other.uri) && std.mem.eql(u8, _.detail, other.detail),
            .PointerToNowhere => std.mem.eql(u8, _.pointer, other.pointer),
            .InvalidPercentEncoding => std.mem.eql(u8, _.pointer, other.pointer),
            .InvalidArrayIndex => std.mem.eql(u8, _.pointer, other.pointer) && std.mem.eql(u8, _.index, other.index),
            .NoSuchAnchor, .InvalidAnchor => std.mem.eql(u8, _.anchor, other.anchor),
            .InvalidUri => _.uri_err.equals(other.uri_err),
            .UnknownSpecification => std.mem.eql(u8, _.specification, other.specification),
            .CircularMetaschema => std.mem.eql(u8, _.uri, other.uri),
            .CannotDetermineSpecification => std.mem.eql(u8, _.detail, other.detail),
        };
    }
}

/// Named alias matching upstream `Unresolvable` / `PointerToNowhere` / `NoSuchAnchor` style helpers.
pub struct VoidResult {
    ok: bool = true,
    err: RefError = .{},

    pub static fn success(): VoidResult {
        return VoidResult{ ok: true, err: RefError.none() };
    }

    pub static fn failure(e: RefError): VoidResult {
        return VoidResult{ ok: false, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}
