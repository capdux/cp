// cap/test/testPkgGixSec.cp — Tests for gix-sec package
import { test, expect } from "cap:test";
import {
    Trust,
    TrustMap,
    Permission,
    PermissionCheck,
    PermissionError,
    ReadWrite,
    ReadOnly,
    Access,
    Credentials,
    OwnershipError,
    isPathOwnedByCurrentUser,
} from "gix-sec";

const std = @import("std");

test("gix-sec: Trust ordering, parsing, TrustMap, and path ownership", () => {
    expect(Trust.Reduced.isReduced()).toBe(true);
    expect(Trust.Full.isFull()).toBe(true);
    expect(Trust.Reduced.cmp(Trust.Full) < 0).toBe(true);
    expect(Trust.Full.min(Trust.Reduced) == Trust.Reduced).toBe(true);
    expect(Trust.Reduced.max(Trust.Full) == Trust.Full).toBe(true);
    expect(Trust.fromStr("FULL") == Trust.Full).toBe(true);
    expect(Trust.fromStr("reduced") == Trust.Reduced).toBe(true);
    expect(Trust.fromStr("unknown") == null).toBe(true);

    const tm = TrustMap<u32>.init(100, 10);
    expect(tm.byTrust(Trust.Full) == 100).toBe(true);
    expect(tm.byTrust(Trust.Reduced) == 10).toBe(true);

    const owned_res = isPathOwnedByCurrentUser("/tmp");
    expect(owned_res.ok).toBe(true);

    const missing = Trust.fromPathOwnership("/nonexistent_gix_sec_path_xyz");
    expect(!missing.ok && missing.err_kind == OwnershipError.NotFound).toBe(true);
    expect(missing.unwrapOr(Trust.Reduced) == Trust.Reduced).toBe(true);
});

test("gix-sec: Permission check, ReadWrite bitflags, Access, and ReadOnly", () => {
    expect(Permission.Allow.isAllowed()).toBe(true);
    expect(Permission.Deny.isDenied()).toBe(true);
    expect(Permission.Forbid.isForbidden()).toBe(true);
    expect(Permission.Forbid.cmp(Permission.Allow) < 0).toBe(true);
    expect(Permission.Allow.restrict(Permission.Deny) == Permission.Deny).toBe(true);

    const allow_res = PermissionCheck<u32>.evaluate(Permission.Allow, 7);
    expect(allow_res.isOk() && allow_res.value().? == 7).toBe(true);

    const deny_res = PermissionCheck<u32>.evaluate(Permission.Deny, 7);
    expect(deny_res.isOk() && deny_res.value() == null).toBe(true);

    const forbid_res = PermissionCheck<u32>.evaluate(Permission.Forbid, 7);
    expect(!forbid_res.isOk() && forbid_res.isForbidden()).toBe(true);

    const pe = PermissionError<u32>.init(42);
    let msg_buf: [128]u8 = undefined;
    expect(pe.formatMessage(&msg_buf).len > 0).toBe(true);

    let rw = ReadWrite.READ;
    expect(rw.canRead() && !rw.canWrite()).toBe(true);
    rw.insert(ReadWrite.WRITE);
    expect(rw.isAll() && rw.contains(ReadWrite.READ) && rw.contains(ReadWrite.WRITE)).toBe(true);
    rw.remove(ReadWrite.READ);
    expect(!rw.canRead() && rw.canWrite()).toBe(true);

    const ro = ReadOnly<i32>.init(55);
    expect(ro.get() == 55).toBe(true);

    expect(Access.readOnly().allowsRead() && !Access.readOnly().allowsWrite()).toBe(true);
    expect(Access.readWrite().allowsRead() && Access.readWrite().allowsWrite()).toBe(true);
    expect(!Access.denied().allowsRead() && !Access.forbidden().allowsWrite()).toBe(true);
});

test("gix-sec: Identity Credentials equality and accessors", () => {
    const c1 = Credentials.usernamePassword("alice", "s3cr3t", null);
    const c2 = Credentials.usernamePassword("alice", "s3cr3t", null);
    const c3 = Credentials.encoded("Bearer", "tok_123", "ref_456");

    expect(c1.isUsernamePassword()).toBe(true);
    expect(std.mem.eql(u8, c1.username().?, "alice")).toBe(true);
    expect(std.mem.eql(u8, c1.password().?, "s3cr3t")).toBe(true);
    expect(c1.authtype() == null).toBe(true);
    expect(c1.eql(c2)).toBe(true);
    expect(!c1.eql(c3)).toBe(true);

    expect(c3.isEncoded()).toBe(true);
    expect(std.mem.eql(u8, c3.authtype().?, "Bearer")).toBe(true);
    expect(std.mem.eql(u8, c3.credential().?, "tok_123")).toBe(true);
    expect(std.mem.eql(u8, c3.oauth_refresh_token.?, "ref_456")).toBe(true);
});
