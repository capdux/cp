// YAML 1.2 Schema definitions (FAILSAFE, JSON, CORE, DEFAULT_SAFE, DEFAULT_FULL) and JS extension types,
// ported from yaml-ast-parser/src/schema/*.ts and src/type/js/*.ts (Apache-2.0).
const std = @import("std");
import { YAMLNode, Kind } from "./ast.cp";
import {
    SchemaKind, YamlTagKind,
    resolveYamlNull, resolveYamlBool, resolveYamlInt, resolveYamlFloat,
    resolveYamlTimestamp, resolveYamlBinary, resolveYamlMerge,
    validateOmap, validatePairs, validateSet,
} from "./types.cp";

pub enum TypeNodeKind {
    scalar,
    sequence,
    mapping,
}

pub struct YamlTypeDef {
    tag: []const u8,
    kind: TypeNodeKind,
    tag_kind: YamlTagKind,
    default_style: []const u8,
}

pub struct ParsedRegExp {
    pattern: []const u8,
    flags: []const u8,
    has_g: bool,
    has_i: bool,
    has_m: bool,
    has_s: bool,
    has_u: bool,
    has_y: bool,
}

// --- JS extension types (src/type/js/regexp.ts, undefined.ts, function.ts) ---
pub fn resolveJsUndefined(data: []const u8): bool {
    return data.len == 0;
}

pub fn resolveJsRegExp(data: []const u8): bool {
    if (data.len == 0) return false;
    if (data[0] != '/') return true;
    const last_slash = std.mem.lastIndexOfScalar(u8, data, '/') orelse return false;
    if (last_slash == 0) return false;
    const modifiers = data[(last_slash + 1)..data.len];
    if (modifiers.len > 6) return false;
    let seen_g = false;
    let seen_i = false;
    let seen_m = false;
    let seen_s = false;
    let seen_u = false;
    let seen_y = false;
    for (c of modifiers) {
        if (c == 'g') {
            if (seen_g) return false;
            seen_g = true;
        } else if (c == 'i') {
            if (seen_i) return false;
            seen_i = true;
        } else if (c == 'm') {
            if (seen_m) return false;
            seen_m = true;
        } else if (c == 's') {
            if (seen_s) return false;
            seen_s = true;
        } else if (c == 'u') {
            if (seen_u) return false;
            seen_u = true;
        } else if (c == 'y') {
            if (seen_y) return false;
            seen_y = true;
        } else {
            return false;
        }
    }
    return true;
}

pub fn constructJsRegExp(data: []const u8): !ParsedRegExp {
    if (!resolveJsRegExp(data)) return error.InvalidRegExp;
    if (data[0] != '/') {
        return ParsedRegExp{
            pattern: data,
            flags: "",
            has_g: false,
            has_i: false,
            has_m: false,
            has_s: false,
            has_u: false,
            has_y: false,
        };
    }
    const last_slash = std.mem.lastIndexOfScalar(u8, data, '/') orelse return error.InvalidRegExp;
    const pat = data[1..last_slash];
    const flags = data[(last_slash + 1)..data.len];
    return ParsedRegExp{
        pattern: pat,
        flags: flags,
        has_g: std.mem.indexOfScalar(u8, flags, 'g') != null,
        has_i: std.mem.indexOfScalar(u8, flags, 'i') != null,
        has_m: std.mem.indexOfScalar(u8, flags, 'm') != null,
        has_s: std.mem.indexOfScalar(u8, flags, 's') != null,
        has_u: std.mem.indexOfScalar(u8, flags, 'u') != null,
        has_y: std.mem.indexOfScalar(u8, flags, 'y') != null,
    };
}

pub fn resolveJsFunction(data: []const u8): bool {
    if (data.len < 8) return false;
    let i: usize = 0;
    while (i < data.len && (data[i] == ' ' || data[i] == '\t' || data[i] == '\n' || data[i] == '\r')) : (i += 1) {}
    const rest = data[i..data.len];
    if (std.mem.startsWith(u8, rest, "function")) {
        return std.mem.indexOfScalar(u8, rest, '(') != null &&
            std.mem.indexOfScalar(u8, rest, ')') != null &&
            std.mem.indexOfScalar(u8, rest, '{') != null &&
            std.mem.lastIndexOfScalar(u8, rest, '}') != null;
    }
    return false;
}

// --- Built-in Type Definitions ---
pub const TYPE_STR = YamlTypeDef{ tag: "tag:yaml.org,2002:str", kind: .scalar, tag_kind: .tag_str, default_style: "plain" };
pub const TYPE_SEQ = YamlTypeDef{ tag: "tag:yaml.org,2002:seq", kind: .sequence, tag_kind: .tag_seq, default_style: "block" };
pub const TYPE_MAP = YamlTypeDef{ tag: "tag:yaml.org,2002:map", kind: .mapping, tag_kind: .tag_map, default_style: "block" };
pub const TYPE_NULL = YamlTypeDef{ tag: "tag:yaml.org,2002:null", kind: .scalar, tag_kind: .tag_null, default_style: "canonical" };
pub const TYPE_BOOL = YamlTypeDef{ tag: "tag:yaml.org,2002:bool", kind: .scalar, tag_kind: .tag_bool, default_style: "lowercase" };
pub const TYPE_INT = YamlTypeDef{ tag: "tag:yaml.org,2002:int", kind: .scalar, tag_kind: .tag_int, default_style: "decimal" };
pub const TYPE_FLOAT = YamlTypeDef{ tag: "tag:yaml.org,2002:float", kind: .scalar, tag_kind: .tag_float, default_style: "lowercase" };
pub const TYPE_TIMESTAMP = YamlTypeDef{ tag: "tag:yaml.org,2002:timestamp", kind: .scalar, tag_kind: .tag_timestamp, default_style: "iso8601" };
pub const TYPE_MERGE = YamlTypeDef{ tag: "tag:yaml.org,2002:merge", kind: .scalar, tag_kind: .tag_merge, default_style: "plain" };
pub const TYPE_BINARY = YamlTypeDef{ tag: "tag:yaml.org,2002:binary", kind: .scalar, tag_kind: .tag_binary, default_style: "base64" };
pub const TYPE_OMAP = YamlTypeDef{ tag: "tag:yaml.org,2002:omap", kind: .sequence, tag_kind: .tag_omap, default_style: "block" };
pub const TYPE_PAIRS = YamlTypeDef{ tag: "tag:yaml.org,2002:pairs", kind: .sequence, tag_kind: .tag_pairs, default_style: "block" };
pub const TYPE_SET = YamlTypeDef{ tag: "tag:yaml.org,2002:set", kind: .mapping, tag_kind: .tag_set, default_style: "block" };

const EMPTY_DEFS: [0]YamlTypeDef = [];
const FAILSAFE_EXPLICIT: [3]YamlTypeDef = [TYPE_STR, TYPE_SEQ, TYPE_MAP];
const JSON_IMPLICIT: [4]YamlTypeDef = [TYPE_NULL, TYPE_BOOL, TYPE_INT, TYPE_FLOAT];
const DEFAULT_SAFE_IMPLICIT: [6]YamlTypeDef = [TYPE_NULL, TYPE_BOOL, TYPE_INT, TYPE_FLOAT, TYPE_TIMESTAMP, TYPE_MERGE];
const DEFAULT_SAFE_EXPLICIT: [7]YamlTypeDef = [TYPE_STR, TYPE_SEQ, TYPE_MAP, TYPE_BINARY, TYPE_OMAP, TYPE_PAIRS, TYPE_SET];

pub class Schema {
    kind: SchemaKind,
    implicit: []const YamlTypeDef,
    explicit: []const YamlTypeDef,

    pub static fn failsafe(): Schema {
        return Schema{ kind: .FAILSAFE, implicit: &EMPTY_DEFS, explicit: &FAILSAFE_EXPLICIT };
    }

    pub static fn json(): Schema {
        return Schema{ kind: .JSON, implicit: &JSON_IMPLICIT, explicit: &FAILSAFE_EXPLICIT };
    }

    pub static fn core(): Schema {
        return Schema{ kind: .CORE, implicit: &JSON_IMPLICIT, explicit: &FAILSAFE_EXPLICIT };
    }

    pub static fn defaultSafe(): Schema {
        return Schema{ kind: .DEFAULT_SAFE, implicit: &DEFAULT_SAFE_IMPLICIT, explicit: &DEFAULT_SAFE_EXPLICIT };
    }

    pub static fn defaultFull(): Schema {
        return Schema{ kind: .DEFAULT_FULL, implicit: &DEFAULT_SAFE_IMPLICIT, explicit: &DEFAULT_SAFE_EXPLICIT };
    }

    pub static fn forKind(k: SchemaKind): Schema {
        return switch (k) {
            .FAILSAFE => Schema.failsafe(),
            .JSON => Schema.json(),
            .CORE => Schema.core(),
            .DEFAULT_SAFE => Schema.defaultSafe(),
            .DEFAULT_FULL => Schema.defaultFull(),
        };
    }

    pub fn resolveImplicitScalar(data: []const u8): YamlTagKind {
        for (td of _.implicit) {
            if (td.kind != .scalar) continue;
            const matched = switch (td.tag_kind) {
                .tag_null => resolveYamlNull(data),
                .tag_bool => resolveYamlBool(data),
                .tag_int => resolveYamlInt(data),
                .tag_float => resolveYamlFloat(data),
                .tag_timestamp => resolveYamlTimestamp(data),
                .tag_merge => resolveYamlMerge(data),
                .tag_binary => resolveYamlBinary(data),
                else => false,
            };
            if (matched) return td.tag_kind;
        }
        return .tag_str;
    }

    pub fn findExplicitByTag(tag: []const u8): YamlTypeDef? {
        for (td of _.explicit) {
            if (std.mem.eql(u8, td.tag, tag)) return td;
        }
        for (td of _.implicit) {
            if (std.mem.eql(u8, td.tag, tag)) return td;
        }
        return null;
    }

    pub fn validateTaggedNode(node: &YAMLNode): bool {
        const tag = node.tag orelse return true;
        if (std.mem.eql(u8, tag, "!!omap") || std.mem.eql(u8, tag, "tag:yaml.org,2002:omap")) {
            return validateOmap(node);
        }
        if (std.mem.eql(u8, tag, "!!pairs") || std.mem.eql(u8, tag, "tag:yaml.org,2002:pairs")) {
            return validatePairs(node);
        }
        if (std.mem.eql(u8, tag, "!!set") || std.mem.eql(u8, tag, "tag:yaml.org,2002:set")) {
            return validateSet(node);
        }
        if (std.mem.eql(u8, tag, "!!binary") || std.mem.eql(u8, tag, "tag:yaml.org,2002:binary")) {
            return node.kind == .SCALAR && resolveYamlBinary(node.value);
        }
        if (std.mem.eql(u8, tag, "!!timestamp") || std.mem.eql(u8, tag, "tag:yaml.org,2002:timestamp")) {
            return node.kind == .SCALAR && resolveYamlTimestamp(node.value);
        }
        if (std.mem.eql(u8, tag, "!!int") || std.mem.eql(u8, tag, "tag:yaml.org,2002:int")) {
            return node.kind == .SCALAR && resolveYamlInt(node.value);
        }
        if (std.mem.eql(u8, tag, "!!float") || std.mem.eql(u8, tag, "tag:yaml.org,2002:float")) {
            return node.kind == .SCALAR && resolveYamlFloat(node.value);
        }
        if (std.mem.eql(u8, tag, "!!bool") || std.mem.eql(u8, tag, "tag:yaml.org,2002:bool")) {
            return node.kind == .SCALAR && resolveYamlBool(node.value);
        }
        if (std.mem.eql(u8, tag, "!!null") || std.mem.eql(u8, tag, "tag:yaml.org,2002:null")) {
            return node.kind == .SCALAR && (node.value.len == 0 || resolveYamlNull(node.value));
        }
        if (std.mem.eql(u8, tag, "!!js/regexp")) {
            return _.kind == .DEFAULT_FULL && node.kind == .SCALAR && resolveJsRegExp(node.value);
        }
        if (std.mem.eql(u8, tag, "!!js/undefined")) {
            return _.kind == .DEFAULT_FULL && node.kind == .SCALAR && resolveJsUndefined(node.value);
        }
        if (std.mem.eql(u8, tag, "!!js/function")) {
            return _.kind == .DEFAULT_FULL && node.kind == .SCALAR && resolveJsFunction(node.value);
        }
        return true;
    }
}
