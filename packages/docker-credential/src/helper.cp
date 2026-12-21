// External Docker credential helper invocation and JSON response parsing.
// Mirrors crates.io/docker_credential/src/helper.rs.

const std = @import("std");

/// Parsed JSON response from a `docker-credential-<helper> get` invocation.
pub struct HelperResponse {
    username: []u8,
    secret: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.username); }
        unsafe { alloc.free(_.secret); }
    }
}

/// Parse the PascalCase JSON output (`{"Username": "...", "Secret": "..."}`) of a credential helper.
pub fn parseHelperResponse(alloc: std.mem.Allocator, stdout_bytes: []const u8): !HelperResponse {
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, stdout_bytes, .{}) catch {
        return error.MalformedHelperResponse;
    };
    defer parsed.deinit();

    if (parsed.value != .object) return error.MalformedHelperResponse;
    const obj = parsed.value.object;
    const user_val = obj.get("Username") orelse return error.MalformedHelperResponse;
    const sec_val = obj.get("Secret") orelse return error.MalformedHelperResponse;
    if (user_val != .string || sec_val != .string) return error.MalformedHelperResponse;

    const u_dup = try unsafe { alloc.dupe(u8, user_val.string) };
    errdefer { unsafe { alloc.free(u_dup); } }
    const s_dup = try unsafe { alloc.dupe(u8, sec_val.string) };
    return HelperResponse { username: u_dup, secret: s_dup };
}

/// Build the full executable name `docker-credential-<helper>`.
pub fn fullHelperName(alloc: std.mem.Allocator, helper: []const u8): ![]u8 {
    return std.fmt.allocPrint(alloc, "docker-credential-{s}", .{helper});
}

/// Convert a parsed `HelperResponse` into either an identity token (when username is `<token>`)
/// or a username/password pair. Returns true if it is an identity token.
pub fn isIdentityTokenUsername(username: []const u8): bool {
    return std.mem.eql(u8, username, "<token>");
}
