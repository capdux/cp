// Comprehensive tests for packages/docker-credential (crates.io/docker_credential@1.4.0)
const std = @import("std");
import {
    DockerConfig,
    DockerCredential,
    CredentialRetrievalError,
    errorMessage,
    normalizeKeyToRegistry,
    normalizeRegistry,
    decodeAuth,
    readConfig,
    extractCredential,
    getCredentialFromBytes,
    getCredentialFromBytesWithHelper,
    credentialFromHelperStdout,
    fullHelperName,
} from "../../packages/docker-credential/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn mockHelper(alloc: std.mem.Allocator, server: []const u8, helper: []const u8): !DockerCredential {
    if (std.mem.eql(u8, helper, "tokenhelper")) {
        return credentialFromHelperStdout(alloc, "{\"Username\":\"<token>\",\"Secret\":\"tok-xyz\"}");
    }
    if (std.mem.eql(u8, helper, "osxkeychain") && std.mem.eql(u8, server, "gcr.io")) {
        return credentialFromHelperStdout(alloc, "{\"Username\":\"gcruser\",\"Secret\":\"gcrpass\"}");
    }
    return error.HelperCommunicationError;
}

fn testNormalizeRegistry(): !void {
    try assertEqStr(normalizeKeyToRegistry("https://index.docker.io/v1/"), "index.docker.io");
    try assertEqStr(normalizeKeyToRegistry("https://docker.io/v1/"), "index.docker.io");
    try assertEqStr(normalizeKeyToRegistry("http://registry-1.docker.io/v2/"), "index.docker.io");
    try assertEqStr(normalizeKeyToRegistry("quay.io"), "quay.io");
    try assertEqStr(normalizeRegistry("docker.io"), "index.docker.io");
}

fn testDecodeAuthPaddedAndUnpadded(alloc: std.mem.Allocator): !void {
    // "some_user:some_password" -> "c29tZV91c2VyOnNvbWVfcGFzc3dvcmQ=" (padded) and without "="
    let c1 = try decodeAuth(alloc, "c29tZV91c2VyOnNvbWVfcGFzc3dvcmQ=");
    defer c1.deinit(alloc);
    let c2 = try decodeAuth(alloc, "c29tZV91c2VyOnNvbWVfcGFzc3dvcmQ");
    defer c2.deinit(alloc);
    try assertTrue(c1.eql(c2));
    switch (c1) {
        .username_password => |up| {
            try assertEqStr(up.username, "some_user");
            try assertEqStr(up.password, "some_password");
        },
        .identity_token => return error.TestAssertionFailed,
    }
}

fn testConfigExtractionAndPriority(alloc: std.mem.Allocator): !void {
    const json_cfg =
        "{" ++
        "  \"auths\": {" ++
        "    \"https://index.docker.io/v1/\": { \"auth\": \"c29tZV91c2VyOnNvbWVfcGFzc3dvcmQ=\" }," ++
        "    \"id.example.com\": { \"identitytoken\": \"my-id-token\" }," ++
        "    \"plain.example.com\": { \"username\": \"alice\", \"password\": \"s3cr3t\" }," ++
        "    \"mismatch.example.com\": { \"auth\": \"c29tZV91c2VyOnNvbWVfcGFzc3dvcmQ=\", \"username\": \"wrong\", \"password\": \"wrong\" }" ++
        "  }," ++
        "  \"credHelpers\": {" ++
        "    \"gcr.io\": \"osxkeychain\"," ++
        "    \"tok.io\": \"tokenhelper\"" ++
        "  }," ++
        "  \"credsStore\": \"tokenhelper\"" ++
        "}";

    // Normalized docker.io lookup matches https://index.docker.io/v1/
    let c_docker = try getCredentialFromBytesWithHelper(alloc, json_cfg, "docker.io", mockHelper);
    defer c_docker.deinit(alloc);
    switch (c_docker) {
        .username_password => |up| {
            try assertEqStr(up.username, "some_user");
            try assertEqStr(up.password, "some_password");
        },
        .identity_token => return error.TestAssertionFailed,
    }

    // Identity token
    let c_id = try getCredentialFromBytesWithHelper(alloc, json_cfg, "id.example.com", mockHelper);
    defer c_id.deinit(alloc);
    switch (c_id) {
        .identity_token => |tok| try assertEqStr(tok, "my-id-token"),
        .username_password => return error.TestAssertionFailed,
    }

    // Plain username/password
    let c_plain = try getCredentialFromBytesWithHelper(alloc, json_cfg, "plain.example.com", mockHelper);
    defer c_plain.deinit(alloc);
    switch (c_plain) {
        .username_password => |up| {
            try assertEqStr(up.username, "alice");
            try assertEqStr(up.password, "s3cr3t");
        },
        .identity_token => return error.TestAssertionFailed,
    }

    // Mismatch error
    let got_mismatch = false;
    * = getCredentialFromBytesWithHelper(alloc, json_cfg, "mismatch.example.com", mockHelper) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "CredentialMismatchError")) got_mismatch = true;
    };
    try assertTrue(got_mismatch);

    // CredHelper username/password
    let c_gcr = try getCredentialFromBytesWithHelper(alloc, json_cfg, "gcr.io", mockHelper);
    defer c_gcr.deinit(alloc);
    switch (c_gcr) {
        .username_password => |up| {
            try assertEqStr(up.username, "gcruser");
            try assertEqStr(up.password, "gcrpass");
        },
        .identity_token => return error.TestAssertionFailed,
    }

    // CredsStore fallback -> tokenhelper -> IdentityToken
    let c_store = try getCredentialFromBytesWithHelper(alloc, json_cfg, "unlisted.registry.io", mockHelper);
    defer c_store.deinit(alloc);
    switch (c_store) {
        .identity_token => |tok| try assertEqStr(tok, "tok-xyz"),
        .username_password => return error.TestAssertionFailed,
    }

    // Empty config -> NoCredentialConfigured
    let got_none = false;
    * = getCredentialFromBytes(alloc, "{}", "anything") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "NoCredentialConfigured")) got_none = true;
    };
    try assertTrue(got_none);

    const hname = try fullHelperName(alloc, "desktop");
    defer alloc.free(hname);
    try assertEqStr(hname, "docker-credential-desktop");
    try assertTrue(std.mem.indexOf(u8, errorMessage(error.ConfigNotFound), "config") != null);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testNormalizeRegistry();
    try testDecodeAuthPaddedAndUnpadded(alloc);
    try testConfigExtractionAndPriority(alloc);
    std.debug.print("PASS: testPkgDockerCredential\n", .{});
}
