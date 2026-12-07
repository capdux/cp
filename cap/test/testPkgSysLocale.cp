// cap/test/testPkgSysLocale.cp — Tests for sys-locale package
import { test, expect } from "cap:test";
import {
    LocaleString,
    LocaleList,
    UnixEnv,
    posixToBcp47,
    getFromUnixEnv,
    getLocale,
    getLocales,
    getLocaleOr,
    parseWindowsLanguageBuffer,
    encodeWindowsLanguageBuffer,
    AndroidProps,
    readAndroidLocale,
    getAndroidLocales,
    normalizeLanguageTags,
    parseBrowserLanguages,
} from "sys-locale";

const std = @import("std");

test("sys-locale: posixToBcp47 conversions", () => {
    let a = posixToBcp47("fr-FR");
    defer a.deinit();
    expect(a.eqlSlice("fr-FR")).toBe(true);

    let b = posixToBcp47("fr_FR");
    defer b.deinit();
    expect(b.eqlSlice("fr-FR")).toBe(true);

    let c = posixToBcp47("ru_RU.UTF-8");
    defer c.deinit();
    expect(c.eqlSlice("ru-RU")).toBe(true);

    let d = posixToBcp47("de_DE.UTF-8@euro");
    defer d.deinit();
    expect(d.eqlSlice("de-DE")).toBe(true);

    let e = posixToBcp47("fr_FR@dict");
    defer e.deinit();
    expect(e.eqlSlice("fr-FR")).toBe(true);
});

test("sys-locale: Unix env precedence and deduplication", () => {
    const env = UnixEnv {
        language: "en_US.UTF-8:fr_FR@euro:en_US",
        lc_all: "de_DE.UTF-8",
        lc_messages: "fr_FR",
        lang: "ja_JP.UTF-8",
    };
    let locales = getFromUnixEnv(env);
    defer locales.deinit();

    expect(locales.len() == 4).toBe(true);
    expect(std.mem.eql(u8, locales.next().?, "en-US")).toBe(true);
    expect(std.mem.eql(u8, locales.next().?, "fr-FR")).toBe(true);
    expect(std.mem.eql(u8, locales.next().?, "de-DE")).toBe(true);
    expect(std.mem.eql(u8, locales.next().?, "ja-JP")).toBe(true);
    expect(locales.next() == null).toBe(true);
});

test("sys-locale: Windows UTF-16 multi-sz language buffer", () => {
    const tags: [3][]const u8 = ["en-US", "zh-Hans-CN", "en-US"];
    let utf16 = encodeWindowsLanguageBuffer(&tags);
    defer utf16.deinit();

    let locales = parseWindowsLanguageBuffer(utf16.asSlice());
    defer locales.deinit();

    expect(locales.len() == 2).toBe(true);
    expect(std.mem.eql(u8, locales.get(0).?, "en-US")).toBe(true);
    expect(std.mem.eql(u8, locales.get(1).?, "zh-Hans-CN")).toBe(true);
});

test("sys-locale: Android property fallback chain", () => {
    const p1 = AndroidProps { persist_sys_locale: "es-MX" };
    let r1 = readAndroidLocale(p1).?;
    defer r1.deinit();
    expect(r1.eqlSlice("es-MX")).toBe(true);

    const p2 = AndroidProps { persist_sys_language: "pt", persist_sys_country: "BR" };
    let r2 = readAndroidLocale(p2).?;
    defer r2.deinit();
    expect(r2.eqlSlice("pt-BR")).toBe(true);

    const p3 = AndroidProps { ro_product_language: "ko", ro_product_region: "KR" };
    let list3 = getAndroidLocales(p3);
    defer list3.deinit();
    expect(list3.len() == 1).toBe(true);
    expect(std.mem.eql(u8, list3.get(0).?, "ko-KR")).toBe(true);
});

test("sys-locale: Apple/Browser language tag normalization and live getLocaleOr", () => {
    let browser = parseBrowserLanguages("en-US, en;q=0.9, zh-CN;q=0.8, *");
    defer browser.deinit();
    expect(browser.len() == 3).toBe(true);
    expect(std.mem.eql(u8, browser.get(0).?, "en-US")).toBe(true);
    expect(std.mem.eql(u8, browser.get(2).?, "zh-CN")).toBe(true);

    let fallback = getLocaleOr("en-US");
    defer fallback.deinit();
    expect(!fallback.isEmpty()).toBe(true);
});
