// Default environment callbacks and built-in symbol metadata for MiniJinja.
// Ported from `minijinja@3.1.0/src/defaults.rs`.

const std = @import("std");
import { AutoEscape } from "./utils.cp";
import { isBuiltinFilterName } from "./filters_format.cp";
import { isBuiltinTestName } from "./tests.cp";
import { isBuiltinFunctionName } from "./functions.cp";

/// Callback signature for determining `AutoEscape` mode from a template name.
pub type AutoEscapeCallback = *const fn (name: []const u8) AutoEscape;

/// Invokes an `AutoEscapeCallback` on `tpl_name`.
pub fn callAutoEscape(cb: AutoEscapeCallback, tpl_name: []const u8): AutoEscape {
    return cb(tpl_name);
}

/// Default auto-escape callback matching MiniJinja 3.1.0:
/// - `.html`, `.htm`, `.xml` (and with `.j2`/`.jinja`/`.jinja2` suffix) -> `AutoEscape.html()`
/// - `.json` (and with `.j2`/`.jinja`/`.jinja2` suffix) -> `AutoEscape.json()`
/// - everything else -> `AutoEscape.none()`
pub fn defaultAutoEscapeCallback(name: []const u8): AutoEscape {
    return AutoEscape.forFilename(name);
}

/// Auto-escape callback that always disables escaping.
pub fn noAutoEscapeCallback(name: []const u8): AutoEscape {
    * = name;
    return AutoEscape.none();
}

/// Auto-escape callback that always enables HTML escaping.
pub fn alwaysHtmlAutoEscapeCallback(name: []const u8): AutoEscape {
    * = name;
    return AutoEscape.html();
}

/// Auto-escape callback that always enables JSON escaping.
pub fn alwaysJsonAutoEscapeCallback(name: []const u8): AutoEscape {
    * = name;
    return AutoEscape.json();
}

/// Returns `true` if `name` is a built-in MiniJinja filter.
pub fn hasDefaultFilter(name: []const u8): bool {
    return isBuiltinFilterName(name);
}

/// Returns `true` if `name` is a built-in MiniJinja test.
pub fn hasDefaultTest(name: []const u8): bool {
    return isBuiltinTestName(name);
}

/// Returns `true` if `name` is a built-in MiniJinja function.
pub fn hasDefaultFunction(name: []const u8): bool {
    return isBuiltinFunctionName(name);
}

/// Default recursion limit matching MiniJinja (`500`).
pub const DEFAULT_RECURSION_LIMIT: usize = 500;
