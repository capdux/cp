// Source: npm/fn.name@1.1.0 (https://github.com/3rd-Eden/fn.name, MIT) | Upstream LOC: 42 -> CP LOC: 50 (119.0%)
// Extract names from functions, constructed instances, and values.
const std = @import("std");

pub struct FnMeta {
    pub displayName: ([]const u8)? = null,
    pub fnName: ([]const u8)? = null,
    pub constructorName: ([]const u8)? = null,
    pub source: ([]const u8)? = null,
    pub typeTag: ([]const u8)? = null,
}

/// Equivalent of `Object.prototype.toString.call(fn).slice(8, -1)`.
pub fn extractTypeTag(raw_tag: []const u8): []const u8 {
    if (raw_tag.len >= 9 and std.mem.startsWith(u8, raw_tag, "[object ") and raw_tag[raw_tag.len - 1] == ']') {
        return raw_tag[8 .. raw_tag.len - 1];
    }
    return raw_tag;
}

/// Extract function name from JS source text (supports `function foo()`, `async function`, `function*`).
pub fn extractNameFromSource(source: []const u8): []const u8 {
    const trimmed = std.mem.trim(u8, source, " \t\r\n");
    if (fn_idx := std.mem.indexOf(u8, trimmed, "function")) {
        let pos: usize = fn_idx + 8;
        while (pos < trimmed.len and std.mem.indexOfScalar(u8, " \t\n\r*", trimmed[pos]) != null) pos += 1;
        const start = pos;
        while (pos < trimmed.len and std.mem.indexOfScalar(u8, "( \t\n\r", trimmed[pos]) == null) pos += 1;
        if (pos > start) return trimmed[start..pos];
    }
    return "anonymous";
}

/// Extract the name from a function, constructed object, or typed value.
pub fn name(fn_meta: FnMeta): []const u8 {
    if (fn_meta.displayName != null and fn_meta.constructorName != null and fn_meta.constructorName.?.len > 0) return fn_meta.displayName.?;
    if (fn_meta.fnName != null and fn_meta.fnName.?.len > 0) return fn_meta.fnName.?;
    const type_name: []const u8 = if (fn_meta.typeTag != null) extractTypeTag(fn_meta.typeTag.?) else "Function";
    if (std.mem.eql(u8, type_name, "Object") and fn_meta.constructorName != null) return fn_meta.constructorName.?;
    if (std.mem.eql(u8, type_name, "Function")) {
        if (fn_meta.source != null) {
            const open = std.mem.indexOfScalar(u8, fn_meta.source.?, '(');
            const close = std.mem.indexOfScalar(u8, fn_meta.source.?, ')');
            if (open != null and close != null and close.? > open.? + 1) return fn_meta.source.?[open.? + 1 .. close.?];
            return extractNameFromSource(fn_meta.source.?);
        }
        return "anonymous";
    }
    return if (type_name.len > 0) type_name else "anonymous";
}
