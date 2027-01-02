// Internationalization (`gettext`, `ngettext`, `pgettext`, `LocaleCatalog`, plural rules,
// and named parameter interpolation) for MiniJinja templates.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "./error.cp";
import { Value } from "./value/value_core.cp";
import { coerceToStringAlloc } from "./value/value_ops.cp";

/// Plural rule family matching CLDR / gettext conventions.
pub enum PluralRule {
    /// Germanic / English: `n != 1` is plural (2 forms: singular, plural).
    English,
    /// Romance / French: `n > 1` is plural (0 and 1 are singular).
    French,
    /// East Asian (Chinese, Japanese, Korean): 1 form (no plural distinction).
    EastAsian,
    /// Slavic (Russian, Polish, Ukrainian): 3 forms (one, few, many).
    Slavic,

    /// Evaluates the plural form index (`0`, `1`, or `2`) for count `n`.
    pub fn selectForm(n: i64): usize {
        const abs_n: u64 = if (n < 0) ((-n) as u64) else (n as u64);
        switch (_) {
            .English => return if (abs_n == 1) 0 else 1,
            .French => return if (abs_n <= 1) 0 else 1,
            .EastAsian => return 0,
            .Slavic => {
                const mod10 = abs_n % 10;
                const mod100 = abs_n % 100;
                if (mod10 == 1 && mod100 != 11) return 0;
                if (mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14)) return 1;
                return 2;
            },
        }
    }
}

/// A single translation message entry in a `LocaleCatalog`.
pub struct TranslationEntry {
    context: []u8,
    msgid: []u8,
    msgstr_singular: []u8,
    msgstr_plural: []u8,
    msgstr_many: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.context); }
        unsafe { alloc.free(_.msgid); }
        unsafe { alloc.free(_.msgstr_singular); }
        unsafe { alloc.free(_.msgstr_plural); }
        unsafe { alloc.free(_.msgstr_many); }
    }
}

/// Translation catalog for a single locale (e.g. `"en"`, `"zh-CN"`, `"fr"`, `"ru"`).
pub struct LocaleCatalog {
    locale: []u8,
    plural_rule: PluralRule = PluralRule.English,
    entries: ManagedVec<TranslationEntry>,

    pub static fn init(alloc: std.mem.Allocator, loc: []const u8, rule: PluralRule): LocaleCatalog! {
        return LocaleCatalog{
            locale: unsafe { alloc.dupe(u8, loc) }?,
            plural_rule: rule,
            entries: ManagedVec<TranslationEntry>.init(alloc),
        };
    }

    /// Registers a simple singular translation (`msgid` -> `msgstr`).
    pub fn add(*_, alloc: std.mem.Allocator, msgid: []const u8, msgstr: []const u8)! {
        _.addPlural(alloc, "", msgid, msgstr, msgstr, msgstr)?;
    }

    /// Registers a context-scoped translation (`pgettext(ctx, msgid)`).
    pub fn addContext(*_, alloc: std.mem.Allocator, ctx: []const u8, msgid: []const u8, msgstr: []const u8)! {
        _.addPlural(alloc, ctx, msgid, msgstr, msgstr, msgstr)?;
    }

    /// Registers a translation with singular, plural, and optional Slavic "many" forms.
    pub fn addPlural(
        *_,
        alloc: std.mem.Allocator,
        ctx: []const u8,
        msgid: []const u8,
        singular: []const u8,
        plural: []const u8,
        many: []const u8,
    )! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].context, ctx) && bytesEq(_.entries.items[i].msgid, msgid)) {
                unsafe { alloc.free(_.entries.items[i].msgstr_singular); }
                unsafe { alloc.free(_.entries.items[i].msgstr_plural); }
                unsafe { alloc.free(_.entries.items[i].msgstr_many); }
                _.entries.items[i].msgstr_singular = unsafe { alloc.dupe(u8, singular) }?;
                _.entries.items[i].msgstr_plural = unsafe { alloc.dupe(u8, plural) }?;
                _.entries.items[i].msgstr_many = unsafe { alloc.dupe(u8, many) }?;
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(TranslationEntry{
            context: unsafe { alloc.dupe(u8, ctx) }?,
            msgid: unsafe { alloc.dupe(u8, msgid) }?,
            msgstr_singular: unsafe { alloc.dupe(u8, singular) }?,
            msgstr_plural: unsafe { alloc.dupe(u8, plural) }?,
            msgstr_many: unsafe { alloc.dupe(u8, many) }?,
        })?;
    }

    /// Looks up a singular message (`gettext`). Falls back to `msgid` if missing.
    pub fn gettext(msgid: []const u8): []const u8 {
        return _.pgettext("", msgid);
    }

    /// Looks up a context-scoped message (`pgettext`). Falls back to `msgid` if missing.
    pub fn pgettext(ctx: []const u8, msgid: []const u8): []const u8 {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].context, ctx) && bytesEq(_.entries.items[i].msgid, msgid)) {
                return _.entries.items[i].msgstr_singular;
            }
        }
        return msgid;
    }

    /// Looks up a pluralized message (`ngettext`). Falls back to `singular`/`plural` if missing.
    pub fn ngettext(singular: []const u8, plural: []const u8, count: i64): []const u8 {
        const form = PluralRule.selectForm(_.plural_rule, count);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].context, "") && bytesEq(_.entries.items[i].msgid, singular)) {
                if (form == 0) return _.entries.items[i].msgstr_singular;
                if (form == 1) return _.entries.items[i].msgstr_plural;
                return _.entries.items[i].msgstr_many;
            }
        }
        return if (count == 1) singular else plural;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.locale); }
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit();
    }
}

/// Interpolates Python/gettext-style `%(name)s` placeholders in `msg` using a map `Value`.
pub fn interpolateGettextAlloc(alloc: std.mem.Allocator, msg: []const u8, params: Value): ([]u8)! {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < msg.len) {
        if (msg[i] == '%' && i + 1 < msg.len && msg[i + 1] == '(') {
            const key_start = i + 2;
            let key_end = key_start;
            while (key_end < msg.len && msg[key_end] != ')') : (key_end += 1) {}
            if (key_end + 1 < msg.len && msg[key_end] == ')' &&
                (msg[key_end + 1] == 's' || msg[key_end + 1] == 'd'))
            {
                const key = msg[key_start..key_end];
                let found_opt: Value? = null;
                if (params.map_ptr != null) {
                    unsafe {
                        found_opt = params.map_ptr.?.getStr(key);
                    }
                }
                if (fv := found_opt) {
                    const s = coerceToStringAlloc(alloc, fv)?;
                    defer { unsafe { alloc.free(s); } }
                    out.appendSlice(s)?;
                } else {
                    out.appendSlice(msg[i .. key_end + 2])?;
                }
                i = key_end + 2;
                continue;
            }
        }
        out.appendByte(msg[i])?;
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Multi-locale translation manager supporting fallback locale resolution.
pub struct I18nRegistry {
    catalogs: ManagedVec<LocaleCatalog>,
    default_locale: []const u8 = "en",

    pub static fn init(default_loc: []const u8): I18nRegistry {
        return I18nRegistry{
            catalogs: ManagedVec<LocaleCatalog>.init(std.heap.page_allocator),
            default_locale: default_loc,
        };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator, default_loc: []const u8): I18nRegistry {
        return I18nRegistry{
            catalogs: ManagedVec<LocaleCatalog>.init(alloc),
            default_locale: default_loc,
        };
    }

    pub fn addCatalog(*_, alloc: std.mem.Allocator, cat: LocaleCatalog)! {
        if (_.catalogs.buf.len == 0) _.catalogs.alloc = alloc;
        _.catalogs.push(cat)?;
    }

    pub fn translate(loc: []const u8, msgid: []const u8): []const u8 {
        if (idx := _.findLocale(loc)) {
            return _.catalogs.items[idx].gettext(msgid);
        }
        if (def_idx := _.findLocale(_.default_locale)) {
            return _.catalogs.items[def_idx].gettext(msgid);
        }
        return msgid;
    }

    pub fn translatePlural(loc: []const u8, singular: []const u8, plural: []const u8, count: i64): []const u8 {
        if (idx := _.findLocale(loc)) {
            return _.catalogs.items[idx].ngettext(singular, plural, count);
        }
        if (def_idx := _.findLocale(_.default_locale)) {
            return _.catalogs.items[def_idx].ngettext(singular, plural, count);
        }
        return if (count == 1) singular else plural;
    }

    fn findLocale(loc: []const u8): usize? {
        let i: usize = 0;
        while (i < _.catalogs.items.len) : (i += 1) {
            if (bytesEq(_.catalogs.items[i].locale, loc)) return i;
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.catalogs.items.len) : (i += 1) {
            _.catalogs.items[i].deinit(alloc);
        }
        _.catalogs.deinit();
    }
}
