import * as keyring from "../../packages/keyring/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. v1 storeStatus & Entry lifecycle
    try keyring.Entry.storeStatus();
    const entry = try keyring.Entry.init("my-service", "alice");
    try entry.setPassword("s3cr3t!");
    const pw = try entry.getPassword(alloc);
    defer alloc.free(pw);
    if (!std.mem.eql(u8, pw, "s3cr3t!")) return error.PasswordMismatch;

    // 2. Binary secret round-trip
    const raw_secret: []const u8 = "\x00\xFF\x42\x10";
    try entry.setSecret(raw_secret);
    const got = try entry.getSecret(alloc);
    defer alloc.free(got);
    if (!std.mem.eql(u8, got, raw_secret)) return error.SecretMismatch;

    // 3. Bad UTF-8 rejected by getPassword
    let got_bad_utf8 = false;
    const bad_pw: ([]u8)? = entry.getPassword(alloc) catch null;
    if (p := bad_pw) {
        alloc.free(p);
    } else {
        got_bad_utf8 = true;
    }
    if (!got_bad_utf8) return error.ExpectedBadEncoding;

    // 4. Delete credential -> NoEntry
    try entry.deleteCredential();
    let got_no_entry = false;
    const no_sec: ([]u8)? = entry.getSecret(alloc) catch null;
    if (s := no_sec) {
        alloc.free(s);
    } else {
        got_no_entry = true;
    }
    if (!got_no_entry) return error.ExpectedNoEntry;

    // 5. CLI store switching & storeInfo
    try keyring.useNamedStore(alloc, "sample");
    const info1 = try keyring.storeInfo(alloc);
    defer alloc.free(info1);
    if (!std.mem.eql(u8, info1, "Store(sample)")) return error.StoreInfoMismatch;

    try keyring.useNativeStore(alloc, false);
    const info2 = try keyring.storeInfo(alloc);
    defer alloc.free(info2);
    if (!std.mem.eql(u8, info2, "Store(keyutils)")) return error.NativeStoreMismatch;

    // 6. Unknown store name -> Invalid
    let got_invalid = false;
    keyring.useNamedStore(alloc, "nonexistent") catch {
        got_invalid = true;
    };
    if (!got_invalid) return error.ExpectedInvalid;

    // 7. Unsupported OS store on Linux -> NotSupportedByStore
    let empty_mods = std.StringHashMap([]const u8).init(alloc);
    defer empty_mods.deinit();
    let got_unsupported = false;
    keyring.useWindowsNativeStore(alloc, &empty_mods) catch {
        got_unsupported = true;
    };
    if (!got_unsupported) return error.ExpectedNotSupported;

    // 8. internalize & releaseStore
    try empty_mods.put("persist", "true");
    let cloned = try keyring.internalize(alloc, &empty_mods);
    defer cloned.deinit();
    if (!std.mem.eql(u8, cloned.get("persist").?, "true")) return error.InternalizeMismatch;

    keyring.releaseStore();
    const info3 = try keyring.storeInfo(alloc);
    defer alloc.free(info3);
    if (!std.mem.eql(u8, info3, "None")) return error.ReleaseMismatch;

    print("testPkgKeyring: ALL PASSED\n");
}
