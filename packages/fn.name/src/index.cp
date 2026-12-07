// Source: npm/fn.name@1.1.0 (https://github.com/3rd-Eden/fn.name, MIT) | Upstream LOC: 42 -> CP LOC: 196 (466.7%)
//
// Extract names from functions, constructed instances, and values.
// Ported 1:1 from `fn.name@1.1.0`.

const std = @import("std");

/// Runtime value category modeled after JavaScript `typeof` / `Object.prototype.toString`.
pub enum ValueKind {
    Function,
    Object,
    String,
    Number,
    Boolean,
    Array,
    Null,
    Undefined,
    Symbol,
    Custom,
}

/// Metadata descriptor representing a JS function, object instance, or value
/// passed into `name(...)`.
pub struct FnMeta {
    pub kind: ValueKind = ValueKind.Function,
    pub displayName: ([]const u8)? = null,
    pub fnName: ([]const u8)? = null,
    pub constructorName: ([]const u8)? = null,
    pub source: ([]const u8)? = null,
    pub typeTag: ([]const u8)? = null,

    /// Construct metadata for a named or anonymous function.
    pub static fn fromFunction(fn_name: ([]const u8)?, display_name: ([]const u8)?, source: ([]const u8)?): FnMeta {
        return FnMeta{
            .kind = ValueKind.Function,
            .displayName = display_name,
            .fnName = fn_name,
            .constructorName = "Function",
            .source = source,
            .typeTag = "[object Function]",
        };
    }

    /// Construct metadata for an anonymous function with optional source text.
    pub static fn anonymous(source: ([]const u8)?): FnMeta {
        return FnMeta{
            .kind = ValueKind.Function,
            .displayName = null,
            .fnName = "",
            .constructorName = "Function",
            .source = source,
            .typeTag = "[object Function]",
        };
    }

    /// Construct metadata for a constructed object instance (e.g. `new Bar()`).
    pub static fn fromObject(constructor_name: ([]const u8)?, display_name: ([]const u8)?): FnMeta {
        return FnMeta{
            .kind = ValueKind.Object,
            .displayName = display_name,
            .fnName = null,
            .constructorName = constructor_name,
            .source = "[object Object]",
            .typeTag = "[object Object]",
        };
    }

    /// Construct metadata for a non-function primitive or built-in value.
    pub static fn fromValue(kind: ValueKind, type_tag: ([]const u8)?): FnMeta {
        return FnMeta{
            .kind = kind,
            .displayName = null,
            .fnName = null,
            .constructorName = null,
            .source = null,
            .typeTag = type_tag,
        };
    }
}

/// Default `Object.prototype.toString` class name for a `ValueKind`.
pub fn defaultTypeName(kind: ValueKind): []const u8 {
    switch (kind) {
        .Function => return "Function",
        .Object => return "Object",
        .String => return "String",
        .Number => return "Number",
        .Boolean => return "Boolean",
        .Array => return "Array",
        .Null => return "Null",
        .Undefined => return "Undefined",
        .Symbol => return "Symbol",
        .Custom => return "Object",
    }
}

/// Equivalent of `Object.prototype.toString.call(fn).slice(8, -1)`.
/// If `raw_tag` is formatted like `"[object String]"`, extracts `"String"`.
/// Otherwise returns `raw_tag` as-is.
pub fn extractTypeTag(raw_tag: []const u8): []const u8 {
    if (raw_tag.len >= 9 and std.mem.startsWith(u8, raw_tag, "[object ") and raw_tag[raw_tag.len - 1] == ']') {
        return raw_tag[8 .. raw_tag.len - 1];
    }
    return raw_tag;
}

/// Extract a function name from JavaScript function source text
/// (supports `function foo()`, `async function hello()`, `function* gen()`, etc.).
/// Falls back to `"anonymous"` if no name is present.
pub fn extractNameFromSource(source: []const u8): []const u8 {
    const trimmed = std.mem.trim(u8, source, " \t\r\n");
    if (trimmed.len == 0) {
        return "anonymous";
    }

    // Locate `function` keyword if present.
    if (fn_idx := std.mem.indexOf(u8, trimmed, "function")) {
        let pos: usize = fn_idx + 8;
        // Skip optional whitespace and generator `*`.
        while (pos < trimmed.len and (trimmed[pos] == ' ' or trimmed[pos] == '\t' or trimmed[pos] == '\n' or trimmed[pos] == '\r' or trimmed[pos] == '*')) {
            pos += 1;
        }
        const name_start = pos;
        while (pos < trimmed.len and trimmed[pos] != '(' and trimmed[pos] != ' ' and trimmed[pos] != '\t' and trimmed[pos] != '\n' and trimmed[pos] != '\r') {
            pos += 1;
        }
        if (pos > name_start) {
            return trimmed[name_start..pos];
        }
        return "anonymous";
    }

    return "anonymous";
}

/// Extract names from functions.
///
/// Mirrors `fn.name` 1:1:
/// 1. If `displayName` is set and `constructorName` is truthy, returns `displayName`.
/// 2. Else if `fnName` is non-empty, returns `fnName`.
/// 3. If `kind` is `Object` and `constructorName` is present, returns `constructorName`.
/// 4. Otherwise inspects `typeTag` (`Object.prototype.toString.call(fn).slice(8, -1)`):
///    - If `"Function"`, parses `source` (between `(` and `)` per upstream, or fallback to `"anonymous"`).
///    - Otherwise returns the class/type name.
/// 5. Falls back to `"anonymous"` when the resolved string is empty.
pub fn name(fn_meta: FnMeta): []const u8 {
    if (dn := fn_meta.displayName) {
        if (cn := fn_meta.constructorName) {
            if (cn.len > 0) {
                return dn;
            }
        }
    }

    if (n := fn_meta.fnName) {
        if (n.len > 0) {
            return n;
        }
    }

    // Check to see if the constructor has a name.
    if (fn_meta.kind == ValueKind.Object) {
        if (cn := fn_meta.constructorName) {
            return cn;
        }
    }

    // Determine the class via type tag (Object.prototype.toString.call(fn).slice(8, -1)).
    const type_name: []const u8 = if (tag := fn_meta.typeTag)
        extractTypeTag(tag)
    else
        defaultTypeName(fn_meta.kind);

    if (std.mem.eql(u8, type_name, "Function")) {
        if (fn_meta.source != null) {
            const open_idx = std.mem.indexOfScalar(u8, fn_meta.source.?, '(');
            const close_idx = std.mem.indexOfScalar(u8, fn_meta.source.?, ')');
            if (open_idx != null and close_idx != null and close_idx.? > open_idx.? + 1) {
                return fn_meta.source.?[open_idx.? + 1 .. close_idx.?];
            } else {
                const parsed = extractNameFromSource(fn_meta.source.?);
                if (!std.mem.eql(u8, parsed, "anonymous") and parsed.len > 0) {
                    return parsed;
                }
            }
        }
        return "anonymous";
    }
    if (type_name.len == 0) {
        return "anonymous";
    }
    return type_name;
}
