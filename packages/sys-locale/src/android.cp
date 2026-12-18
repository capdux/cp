// Android system property locale provider.
// 1:1 port of `sys-locale/src/android.rs`.

import { CpVec } from "cap:col";
import { LocaleString, LocaleList } from "./unix.cp";

pub const LOCALE_KEY: []const u8 = "persist.sys.locale";
pub const PRODUCT_LOCALE_KEY: []const u8 = "ro.product.locale";
pub const PRODUCT_LANGUAGE_KEY: []const u8 = "ro.product.locale.language";
pub const PRODUCT_REGION_KEY: []const u8 = "ro.product.locale.region";

// Android 4.0 and below
pub const LANG_KEY: []const u8 = "persist.sys.language";
pub const COUNTRY_KEY: []const u8 = "persist.sys.country";
pub const LOCALEVAR_KEY: []const u8 = "persist.sys.localevar";

/// Snapshot of Android system properties used to resolve the device locale.
pub struct AndroidProps {
    pub persist_sys_locale: ([]const u8)? = null;
    pub persist_sys_language: ([]const u8)? = null;
    pub persist_sys_country: ([]const u8)? = null;
    pub persist_sys_localevar: ([]const u8)? = null;
    pub ro_product_locale: ([]const u8)? = null;
    pub ro_product_language: ([]const u8)? = null;
    pub ro_product_region: ([]const u8)? = null;
}

fn nonEmpty(v: ([]const u8)?): ([]const u8)? {
    if (s := v) {
        if (s.len > 0) return s;
    }
    return null;
}

fn joinDash(a: []const u8, b: []const u8): LocaleString {
    let out: CpVec<u8> = CpVec<u8>.new();
    for (i of 0..a.len) out.push(a[i]);
    out.push('-');
    for (j of 0..b.len) out.push(b[j]);
    return LocaleString { bytes: out };
}

/// Resolves the Android system locale following `AndroidRuntime.cpp` precedence:
/// 1. `persist.sys.locale`
/// 2. `persist.sys.language` + optional `-` + `persist.sys.country` (or `persist.sys.localevar`)
/// 3. `ro.product.locale`
/// 4. `ro.product.locale.language` + `-` + `ro.product.locale.region`
pub fn readAndroidLocale(props: AndroidProps): LocaleString? {
    if (locale := nonEmpty(props.persist_sys_locale)) {
        return LocaleString.fromSlice(locale);
    }

    if (lang := nonEmpty(props.persist_sys_language)) {
        if (country := nonEmpty(props.persist_sys_country)) {
            return joinDash(lang, country);
        }
        if (variant := nonEmpty(props.persist_sys_localevar)) {
            return joinDash(lang, variant);
        }
        return LocaleString.fromSlice(lang);
    }

    if (prod := nonEmpty(props.ro_product_locale)) {
        return LocaleString.fromSlice(prod);
    }

    if (plang := nonEmpty(props.ro_product_language)) {
        if (pregion := nonEmpty(props.ro_product_region)) {
            return joinDash(plang, pregion);
        }
    }

    return null;
}

/// Converts resolved Android properties into a `LocaleList`.
pub fn getAndroidLocales(props: AndroidProps): LocaleList {
    let list = LocaleList.new();
    if (loc := readAndroidLocale(props)) {
        let owned = loc;
        list.pushUniqueSlice(owned.asSlice());
        owned.deinit();
    }
    return list;
}
