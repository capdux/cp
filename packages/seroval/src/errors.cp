const std = @import("std");

pub const DOCS_ERRORS_URL: []const u8 = "https://seroval.pages.dev/docs/errors";

pub const ERR_UNSUPPORTED_TYPE: []const u8 = "SRV001";
pub const ERR_UNSUPPORTED_NODE: []const u8 = "SRV002";
pub const ERR_MISSING_PLUGIN: []const u8 = "SRV003";
pub const ERR_MISSING_INSTANCE: []const u8 = "SRV004";
pub const ERR_MISSING_REFERENCE: []const u8 = "SRV005";
pub const ERR_MISSING_REFERENCE_FOR_ID: []const u8 = "SRV006";
pub const ERR_UNKNOWN_TYPED_ARRAY: []const u8 = "SRV007";
pub const ERR_MALFORMED_NODE: []const u8 = "SRV008";
pub const ERR_CONFLICTED_NODE_ID: []const u8 = "SRV009";
pub const ERR_DEPTH_LIMIT: []const u8 = "SRV010";
pub const ERR_ABORTED: []const u8 = "SRV011";
pub const ERR_LIVE_STREAM: []const u8 = "SRV012";
pub const ERR_PLUGIN_VALIDATION: []const u8 = "SRV013";
pub const ERR_PARSE_FAILURE: []const u8 = "SRV014";
pub const ERR_SERIALIZE_FAILURE: []const u8 = "SRV015";
pub const ERR_DESERIALIZE_FAILURE: []const u8 = "SRV016";
pub const ERR_STREAM_CONSUMED: []const u8 = "SRV017";
pub const ERR_STREAM_OUTPUT_UNAVAILABLE: []const u8 = "SRV018";
pub const ERR_INVALID_MAX_BASE64_LENGTH: []const u8 = "SRV019";
pub const ERR_BASE64_LENGTH_LIMIT: []const u8 = "SRV020";
pub const ERR_MALFORMED_BINARY_SOURCE: []const u8 = "SRV021";
pub const ERR_MALFORMED_BINARY_TYPE: []const u8 = "SRV022";
pub const ERR_UNKNOWN_BINARY_TYPE: []const u8 = "SRV023";
pub const ERR_UNEXPECTED_BINARY_TYPE: []const u8 = "SRV024";
pub const ERR_MISSING_BINARY_REF: []const u8 = "SRV025";
pub const ERR_INVALID_BINARY_LIMIT: []const u8 = "SRV026";
pub const ERR_ARRAY_BUFFER_LENGTH_LIMIT: []const u8 = "SRV027";
pub const ERR_ARRAY_LENGTH_LIMIT: []const u8 = "SRV028";

pub err SerovalError {
    UnsupportedType,
    UnsupportedNode,
    MissingPlugin,
    MissingInstance,
    MissingReference,
    MissingReferenceForId,
    UnknownTypedArray,
    MalformedNode,
    ConflictedNodeId,
    DepthLimit,
    Aborted,
    LiveStream,
    PluginValidation,
    ParseFailure,
    SerializeFailure,
    DeserializeFailure,
    StreamConsumed,
    StreamOutputUnavailable,
    InvalidMaxBase64Length,
    Base64LengthLimit,
    MalformedBinarySource,
    MalformedBinaryType,
    UnknownBinaryType,
    UnexpectedBinaryType,
    MissingBinaryRef,
    InvalidBinaryLimit,
    ArrayBufferLengthLimit,
    ArrayLengthLimit,
}

pub enum ErrorStep {
    None,
    Parse,
    Serialize,
    Deserialize,
}

pub fn errorStepName(step: ErrorStep): []const u8 {
    if (step == ErrorStep.Parse) return "parse";
    if (step == ErrorStep.Serialize) return "serialize";
    if (step == ErrorStep.Deserialize) return "deserialize";
    return "";
}

pub struct CatalogEntry {
    pub code: []const u8,
    pub name: []const u8,
    pub summary: []const u8,
}

pub const ERROR_CATALOG: [28]CatalogEntry = [
    CatalogEntry{ code: "SRV001", name: "UnsupportedType", summary: "Value type is not supported by seroval" },
    CatalogEntry{ code: "SRV002", name: "UnsupportedNode", summary: "AST node type is not supported" },
    CatalogEntry{ code: "SRV003", name: "MissingPlugin", summary: "Required plugin tag is not registered" },
    CatalogEntry{ code: "SRV004", name: "MissingInstance", summary: "Required runtime instance is missing" },
    CatalogEntry{ code: "SRV005", name: "MissingReference", summary: "Reference key not found in reference map" },
    CatalogEntry{ code: "SRV006", name: "MissingReferenceForId", summary: "Reference id not found in scope" },
    CatalogEntry{ code: "SRV007", name: "UnknownTypedArray", summary: "Unknown TypedArray constructor tag" },
    CatalogEntry{ code: "SRV008", name: "MalformedNode", summary: "Serialized AST node is malformed" },
    CatalogEntry{ code: "SRV009", name: "ConflictedNodeId", summary: "Duplicate node id in cross-context stream" },
    CatalogEntry{ code: "SRV010", name: "DepthLimit", summary: "Maximum serialization recursion depth exceeded" },
    CatalogEntry{ code: "SRV011", name: "Aborted", summary: "Serialization was aborted via signal" },
    CatalogEntry{ code: "SRV012", name: "LiveStream", summary: "LiveStream operation error" },
    CatalogEntry{ code: "SRV013", name: "PluginValidation", summary: "Plugin payload failed schema validation" },
    CatalogEntry{ code: "SRV014", name: "ParseFailure", summary: "Failed while parsing value into AST" },
    CatalogEntry{ code: "SRV015", name: "SerializeFailure", summary: "Failed while serializing AST to output" },
    CatalogEntry{ code: "SRV016", name: "DeserializeFailure", summary: "Failed while deserializing payload" },
    CatalogEntry{ code: "SRV017", name: "StreamConsumed", summary: "Stream has already been consumed" },
    CatalogEntry{ code: "SRV018", name: "StreamOutputUnavailable", summary: "Stream output sink is unavailable" },
    CatalogEntry{ code: "SRV019", name: "InvalidMaxBase64Length", summary: "Invalid maxBase64Length configuration" },
    CatalogEntry{ code: "SRV020", name: "Base64LengthLimit", summary: "Base64 buffer exceeds configured limit" },
    CatalogEntry{ code: "SRV021", name: "MalformedBinarySource", summary: "Binary payload is truncated or corrupted" },
    CatalogEntry{ code: "SRV022", name: "MalformedBinaryType", summary: "Malformed binary type tag in wire stream" },
    CatalogEntry{ code: "SRV023", name: "UnknownBinaryType", summary: "Unknown binary type tag in wire stream" },
    CatalogEntry{ code: "SRV024", name: "UnexpectedBinaryType", summary: "Unexpected binary type tag at position" },
    CatalogEntry{ code: "SRV025", name: "MissingBinaryRef", summary: "Binary back-reference id does not exist" },
    CatalogEntry{ code: "SRV026", name: "InvalidBinaryLimit", summary: "Invalid binary decoder limit configuration" },
    CatalogEntry{ code: "SRV027", name: "ArrayBufferLengthLimit", summary: "ArrayBuffer byte length exceeds limit" },
    CatalogEntry{ code: "SRV028", name: "ArrayLengthLimit", summary: "Array length exceeds configured limit" },
];

pub fn getCatalogEntry(code: []const u8): CatalogEntry? {
    let i: usize = 0;
    while (i < ERROR_CATALOG.len) : (i += 1) {
        if (std.mem.eql(u8, ERROR_CATALOG[i].code, code)) return ERROR_CATALOG[i];
    }
    return null;
}

pub fn getProdMessage(allocator: std.mem.Allocator, code: []const u8, step: ErrorStep): ![]u8 {
    const sname = errorStepName(step);
    if (sname.len > 0) {
        return try std.fmt.allocPrint(allocator, "Seroval {s} ({s}): {s}/{s}", .{ code, sname, DOCS_ERRORS_URL, code });
    }
    return try std.fmt.allocPrint(allocator, "Seroval {s}: {s}/{s}", .{ code, DOCS_ERRORS_URL, code });
}

pub fn errorToCode(e: SerovalError): []const u8 {
    if (e == SerovalError.UnsupportedType) return ERR_UNSUPPORTED_TYPE;
    if (e == SerovalError.UnsupportedNode) return ERR_UNSUPPORTED_NODE;
    if (e == SerovalError.MissingPlugin) return ERR_MISSING_PLUGIN;
    if (e == SerovalError.MissingInstance) return ERR_MISSING_INSTANCE;
    if (e == SerovalError.MissingReference) return ERR_MISSING_REFERENCE;
    if (e == SerovalError.MissingReferenceForId) return ERR_MISSING_REFERENCE_FOR_ID;
    if (e == SerovalError.UnknownTypedArray) return ERR_UNKNOWN_TYPED_ARRAY;
    if (e == SerovalError.MalformedNode) return ERR_MALFORMED_NODE;
    if (e == SerovalError.ConflictedNodeId) return ERR_CONFLICTED_NODE_ID;
    if (e == SerovalError.DepthLimit) return ERR_DEPTH_LIMIT;
    if (e == SerovalError.Aborted) return ERR_ABORTED;
    if (e == SerovalError.LiveStream) return ERR_LIVE_STREAM;
    if (e == SerovalError.PluginValidation) return ERR_PLUGIN_VALIDATION;
    if (e == SerovalError.ParseFailure) return ERR_PARSE_FAILURE;
    if (e == SerovalError.SerializeFailure) return ERR_SERIALIZE_FAILURE;
    if (e == SerovalError.DeserializeFailure) return ERR_DESERIALIZE_FAILURE;
    if (e == SerovalError.StreamConsumed) return ERR_STREAM_CONSUMED;
    if (e == SerovalError.StreamOutputUnavailable) return ERR_STREAM_OUTPUT_UNAVAILABLE;
    if (e == SerovalError.InvalidMaxBase64Length) return ERR_INVALID_MAX_BASE64_LENGTH;
    if (e == SerovalError.Base64LengthLimit) return ERR_BASE64_LENGTH_LIMIT;
    if (e == SerovalError.MalformedBinarySource) return ERR_MALFORMED_BINARY_SOURCE;
    if (e == SerovalError.MalformedBinaryType) return ERR_MALFORMED_BINARY_TYPE;
    if (e == SerovalError.UnknownBinaryType) return ERR_UNKNOWN_BINARY_TYPE;
    if (e == SerovalError.UnexpectedBinaryType) return ERR_UNEXPECTED_BINARY_TYPE;
    if (e == SerovalError.MissingBinaryRef) return ERR_MISSING_BINARY_REF;
    if (e == SerovalError.InvalidBinaryLimit) return ERR_INVALID_BINARY_LIMIT;
    if (e == SerovalError.ArrayBufferLengthLimit) return ERR_ARRAY_BUFFER_LENGTH_LIMIT;
    return ERR_ARRAY_LENGTH_LIMIT;
}
