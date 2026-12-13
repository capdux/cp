// Type definitions for CP

import { cp_icu_locale_version, cp_icu_locale_canonicalize, cp_icu_locale_maximize, cp_icu_locale_minimize, cp_icu_locale_free } from "./_icu_locale.cp";
export error IcuLocaleError { InvalidLocale, OutOfMemory }

export fn version(): &[]u8;
export fn canonicalize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;
export fn maximize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;
export fn minimize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;
