// Source: npm/server-only@0.0.1 (https://github.com/facebook/react, MIT) | Upstream LOC: 4 -> CP LOC: 4 (100.0%)
pub const SERVER_ONLY_ERROR: []const u8 = "This module cannot be imported from a Client Component module. It should only be used from a Server Component.";
pub fn assertServerOnly(is_server: bool): !void { if (!is_server) return error.ClientComponentImportNotAllowed; }
pub fn isServerOnlyGuard(): bool { return true; }
