// Source: npm/is-module@1.0.0 (https://github.com/component/is-module, MIT) | Upstream LOC: 11 -> CP LOC: 13 (118.2%)
const std = @import("std");

/// Returns `true` if `source` contains ES6 module `import` / `export` syntax.
pub fn isModule(source: []const u8): bool {
    let i: usize = 0;
    while (i < source.len) : (i += 1) {
        if (i > 0 && std.mem.indexOfScalar(u8, "}{)(;,\n", source[i - 1]) == null) continue;
        while (i < source.len && std.ascii.isWhitespace(source[i])) i += 1;
        if (std.mem.startsWith(u8, source[i..], "import ") || std.mem.startsWith(u8, source[i..], "export ")) return true;
    }
    return false;
}
