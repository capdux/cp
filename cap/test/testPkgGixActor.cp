// cap/test/testPkgGixActor.cp — Tests for gix-actor package
import { test, expect } from "cap:test";
import { Vec } from "cap:collections";
import {
    ActorErrorKind,
    Time,
    TimeBuf,
    Identity,
    IdentityRef,
    Signature,
    SignatureRef,
    decode,
    decodeIdentity,
    validatedToken,
    isTimeByte,
} from "gix-actor";

const std = @import("std");

test("gix-actor: IdentityRef parsing, trimming, and serialization", () => {
    const id_res = IdentityRef.fromBytes(" Taylor Example < taylor@example.com >");
    expect(id_res.ok).toBe(true);
    const trimmed = id_res.value.trim();
    expect(std.mem.eql(u8, trimmed.name, "Taylor Example")).toBe(true);
    expect(std.mem.eql(u8, trimmed.email, "taylor@example.com")).toBe(true);

    let out = Vec<u8>.new();
    defer out.deinit();
    const werr = trimmed.writeTo(&out);
    expect(werr.isOk()).toBe(true);
    expect(std.mem.eql(u8, out.asSlice(), "Taylor Example <taylor@example.com>")).toBe(true);
    expect(trimmed.size() == out.len).toBe(true);

    let owned = trimmed.toOwned();
    defer owned.deinit();
    expect(owned.toRef().eql(trimmed)).toBe(true);
});

test("gix-actor: SignatureRef parsing, timezone offsets, and roundtrip", () => {
    const sig_res = SignatureRef.fromBytes("Sebastian Thiel <byronimo@gmail.com> 1528473343 -0230");
    expect(sig_res.ok).toBe(true);
    const sig = sig_res.value;
    expect(std.mem.eql(u8, sig.name, "Sebastian Thiel")).toBe(true);
    expect(std.mem.eql(u8, sig.email, "byronimo@gmail.com")).toBe(true);
    expect(std.mem.eql(u8, sig.time, "1528473343 -0230")).toBe(true);
    expect(sig.seconds() == 1528473343).toBe(true);

    const t_res = sig.parseTime();
    expect(t_res.ok).toBe(true);
    expect(t_res.value.seconds == 1528473343).toBe(true);
    expect(t_res.value.offset == -9000).toBe(true);

    let owned_res = sig.toOwned();
    expect(owned_res.ok).toBe(true);
    defer owned_res.value.deinit();

    let out = Vec<u8>.new();
    defer out.deinit();
    const err = owned_res.value.writeTo(&out);
    expect(err.isOk()).toBe(true);
    expect(std.mem.eql(u8, out.asSlice(), "Sebastian Thiel <byronimo@gmail.com> 1528473343 -0230")).toBe(true);
    expect(owned_res.value.size() == out.len).toBe(true);
});

test("gix-actor: consuming decode, extra angle brackets, and validation errors", () => {
    let input: []const u8 = "Taylor Example <<taylor@example.com>> 1711398853 +0800\nnext line";
    const res = decode(&input);
    expect(res.ok).toBe(true);
    expect(std.mem.eql(u8, res.value.name, "Taylor Example")).toBe(true);
    expect(std.mem.eql(u8, res.value.email, "taylor@example.com")).toBe(true);
    expect(std.mem.eql(u8, input, "\nnext line")).toBe(true);

    const bad_tok = validatedToken("bad<name");
    expect(!bad_tok.ok && bad_tok.err.kind == ActorErrorKind.InvalidTokenBytes).toBe(true);

    const missing_gt = IdentityRef.fromBytes("Name <email");
    expect(!missing_gt.ok && missing_gt.err.kind == ActorErrorKind.MissingClosingBracket).toBe(true);

    const missing_lt = IdentityRef.fromBytes("Name email>");
    expect(!missing_lt.ok && missing_lt.err.kind == ActorErrorKind.MissingOpeningBracket).toBe(true);

    expect(isTimeByte('+')).toBe(true);
    expect(isTimeByte('9')).toBe(true);
    expect(isTimeByte('a')).toBe(false);
});
