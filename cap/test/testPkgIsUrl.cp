// Tests for is-url (npm/is-url@1.2.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    isUrl,
    isUrlOpt,
    extractAfterProtocol,
    isLocalhostDomain,
    isNonLocalhostDomain,
} from "is-url";

test("is-url: valid URLs", () => {
    expect(isUrl("http://google.com")).toBe(true);
    expect(isUrl("https://google.com")).toBe(true);
    expect(isUrl("ftp://google.com")).toBe(true);
    expect(isUrl("http://www.google.com")).toBe(true);
    expect(isUrl("http://google.com/something?q=query#hash")).toBe(true);
    expect(isUrl("http://0.0.0.0")).toBe(true);
    expect(isUrl("http://localhost")).toBe(true);
    expect(isUrl("http://localhost:4000")).toBe(true);
    expect(isUrl("http://localhost:342/a/path")).toBe(true);
    expect(isUrl("postgres://u:p@example.com:5702/db")).toBe(true);
    expect(isUrl("ws://chat.example.com/games")).toBe(true);
    expect(isUrl("//google.com")).toBe(true);
});

test("is-url: invalid URLs and optional helper", () => {
    expect(isUrl("")).toBe(false);
    expect(isUrl("http://")).toBe(false);
    expect(isUrl("http://google")).toBe(false);
    expect(isUrl("http://google.c")).toBe(false);
    expect(isUrl("google.com")).toBe(false);
    expect(isUrl("http://google.com foo")).toBe(false);
    expect(isUrl("http://.com")).toBe(false);
    expect(isUrl("://google.com")).toBe(false);
    expect(isUrlOpt(null)).toBe(false);
    expect(isUrlOpt("https://example.org")).toBe(true);
});

test("is-url: sub-matchers", () => {
    const after = extractAfterProtocol("https://localhost:8080/api");
    expect(after != null).toBe(true);
    expect(isLocalhostDomain(after.?)).toBe(true);
    expect(isNonLocalhostDomain("example.com")).toBe(true);
    expect(isNonLocalhostDomain("example.a")).toBe(false);
});
