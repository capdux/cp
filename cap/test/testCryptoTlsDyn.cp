import std from "std";
import { test, expect } from "cap:test";
import {
    TlsDynError,
    TlsDynOptions,
    TlsDynSession,
    TlsDynClient,
    tlsDynIsAvailable,
    tlsDynExchange,
} from "cap:crypto/tlsDyn";

test("1. Default TlsDynOptions enforces strict peer & hostname verification", () => {
    const opts = TlsDynOptions{};
    expect(opts.verify_peer).toBe(true);
    expect(opts.verify_hostname).toBe(true);
});

test("2. Runtime dlopen availability probe (libssl.so.3 / libssl)", () => {
    const avail = tlsDynIsAvailable();
    const avail2 = TlsDynClient.isAvailable();
    expect(avail).toBe(avail2);
    expect(avail).toBe(true);
});

test("3. Rejects oversized SNI hostname with InvalidHost", () => {
    let big_host: [600]u8 = undefined;
    @memset(&big_host, 'a');
    let got_invalid_host = false;
    * = TlsDynSession.connect(0, &big_host, TlsDynOptions{}) catch |e| {
        if (switch (e) { TlsDynError.InvalidHost => true, else => false }) {
            got_invalid_host = true;
        }
    };
    expect(got_invalid_host).toBe(true);
});

test("4. Handshake fails cleanly on invalid socket fd without leaking or crashing", () => {
    let out_buf: [256]u8 = undefined;
    let got_err = false;
    * = tlsDynExchange(-1, "example.com", "GET / HTTP/1.1\r\nHost: example.com\r\n\r\n", &out_buf, TlsDynOptions{}) catch |e| {
        if (switch (e) {
            TlsDynError.SessionInitFailed, TlsDynError.HandshakeFailed => true,
            else => false,
        }) {
            got_err = true;
        }
    };
    expect(got_err).toBe(true);
});
