// Source: crates.io/icu_locale@2.4.0 (https://github.com/unicode-org/icu4x, Unicode-3.0) | Class B Native Rust cdylib
const std = @import("std");
import {
    cp_icu_locale_version,
    cp_icu_locale_canonicalize,
    cp_icu_locale_maximize,
    cp_icu_locale_minimize,
    cp_icu_locale_free,
} from "./_icu_locale.cp";

pub err IcuLocaleError {
    InvalidLocale,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_icu_locale_version(&ptr, &len); }
    if (p := ptr) return p[0..len];
    return "icu_locale";
}

pub fn canonicalize(alloc: std.mem.Allocator, tag: []const u8): ![]u8 {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_icu_locale_canonicalize(tag.ptr, tag.len, &out_ptr, &out_len) };
    if (rc != 0) return IcuLocaleError.InvalidLocale;
    if (p := out_ptr) {
        defer unsafe { cp_icu_locale_free(p, out_len); }
        return try unsafe { alloc.dupe(u8, p[0..out_len]) };
    }
    return IcuLocaleError.InvalidLocale;
}

pub fn maximize(alloc: std.mem.Allocator, tag: []const u8): ![]u8 {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_icu_locale_maximize(tag.ptr, tag.len, &out_ptr, &out_len) };
    if (rc != 0) return IcuLocaleError.InvalidLocale;
    if (p := out_ptr) {
        defer unsafe { cp_icu_locale_free(p, out_len); }
        return try unsafe { alloc.dupe(u8, p[0..out_len]) };
    }
    return IcuLocaleError.InvalidLocale;
}

pub fn minimize(alloc: std.mem.Allocator, tag: []const u8): ![]u8 {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_icu_locale_minimize(tag.ptr, tag.len, &out_ptr, &out_len) };
    if (rc != 0) return IcuLocaleError.InvalidLocale;
    if (p := out_ptr) {
        defer unsafe { cp_icu_locale_free(p, out_len); }
        return try unsafe { alloc.dupe(u8, p[0..out_len]) };
    }
    return IcuLocaleError.InvalidLocale;
}
