// Source: crates.io/sys-locale@0.3.2 (https://github.com/1Password/sys-locale, MIT OR Apache-2.0) | Upstream LOC: 593 -> CP LOC: 507 (85.5%)
//
// Safely obtain the current BCP 47 locale(s) on the system or for an application.
// 1:1 port of `crates.io/sys-locale@0.3.2`.

const builtin = @import("builtin");

import {
    LANGUAGE,
    LC_ALL,
    LC_MESSAGES,
    LANG,
    LocaleString,
    LocaleList,
    UnixEnv,
    posixToBcp47,
    getFromUnixEnv,
    getUnixLocales,
} from "./unix.cp";

export {
    LANGUAGE,
    LC_ALL,
    LC_MESSAGES,
    LANG,
    LocaleString,
    LocaleList,
    UnixEnv,
    posixToBcp47,
    getFromUnixEnv,
    getUnixLocales,
} from "./unix.cp";

export {
    MUI_LANGUAGE_NAME,
    WIN_TRUE,
    parseWindowsLanguageBuffer,
    encodeWindowsLanguageBuffer,
} from "./windows.cp";

export {
    LOCALE_KEY,
    PRODUCT_LOCALE_KEY,
    PRODUCT_LANGUAGE_KEY,
    PRODUCT_REGION_KEY,
    LANG_KEY,
    COUNTRY_KEY,
    LOCALEVAR_KEY,
    AndroidProps,
    readAndroidLocale,
    getAndroidLocales,
} from "./android.cp";

export {
    kCFStringEncodingUTF8,
    CFRange,
    normalizeLanguageTags,
    parseBrowserLanguages,
} from "./apple.cp";

/// Returns the preferred locales for the system or application, in descending order of preference.
/// Mirrors `sys_locale::get_locales`.
pub fn getLocales(): LocaleList {
    return getUnixLocales();
}

/// Returns the most preferred locale for the system or application.
/// Equivalent to the first entry of `getLocales()`. Mirrors `sys_locale::get_locale`.
pub fn getLocale(): LocaleString? {
    let locales = getLocales();
    defer locales.deinit();
    if (first := locales.get(0)) {
        return LocaleString.fromSlice(first);
    }
    return null;
}

/// Returns the most preferred locale, or `fallback` if none could be obtained.
pub fn getLocaleOr(fallback: []const u8): LocaleString {
    if (loc := getLocale()) {
        return loc;
    }
    return LocaleString.fromSlice(fallback);
}
