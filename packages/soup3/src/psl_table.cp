// packages/soup3/src/psl_table.cp — Public Suffix List (PSL) ICANN gTLDs, ccTLDs & Multi-Label Suffixes

const std = @import("std");
import { SoupErr } from "./enums_flags.cp";
import { isIpAddressHost } from "./uri_functions.cp";

pub const PSL_SINGLE_TLD_COUNT: usize = 592;
pub const PSL_MULTI_SUFFIX_COUNT: usize = 1340;

pub fn pslIsSingleTld(label: []const u8): bool {
    if (label.len == 0) { return false; }
    const c0 = std.ascii.toLower(label[0]);
    switch (c0) {
        'a' => {
            if (std.ascii.eqlIgnoreCase(label, "ac")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "academy")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "accountant")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ad")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "aero")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "af")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "africa")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ag")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "agency")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ai")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "al")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "alsace")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "am")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "amsterdam")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ao")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "app")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "aq")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "art")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "as")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "asia")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "at")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "attorney")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "au")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "audio")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "auto")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "autos")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "aw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ax")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "az")) { return true; }
            return false;
        },
        'b' => {
            if (std.ascii.eqlIgnoreCase(label, "ba")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bank")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bar")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bb")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "be")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "beauty")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "beer")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "berlin")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bh")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bi")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bike")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bio")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "biz")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bj")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "blog")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "boats")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "br")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bs")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bt")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "build")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "builders")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bv")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "by")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bz")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "bzh")) { return true; }
            return false;
        },
        'c' => {
            if (std.ascii.eqlIgnoreCase(label, "ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cafe")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "capital")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "car")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "care")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "career")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cars")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cat")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cd")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "center")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ch")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "chat")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "city")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ck")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "click")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "clinic")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cloud")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "club")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "co")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "codes")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "coffee")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "college")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "com")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "community")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "computer")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "construction")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "consulting")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cooking")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "coop")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "corsica")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "courses")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "credit")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cruises")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cv")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cx")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cymru")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "cz")) { return true; }
            return false;
        },
        'd' => {
            if (std.ascii.eqlIgnoreCase(label, "data")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "database")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "de")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "degree")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "dental")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "design")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "dev")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "digital")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "dj")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "dk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "dm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "do")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "doctor")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "domains")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "download")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "dz")) { return true; }
            return false;
        },
        'e' => {
            if (std.ascii.eqlIgnoreCase(label, "earth")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "edu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "email")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "engineer")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "engineering")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "er")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "es")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "estate")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "et")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "eu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "eus")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "exchange")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "expert")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "express")) { return true; }
            return false;
        },
        'f' => {
            if (std.ascii.eqlIgnoreCase(label, "fashion")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fast")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fi")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "film")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "finance")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fit")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fj")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "flights")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "food")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "forum")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "free")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fun")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fund")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "fyi")) { return true; }
            return false;
        },
        'g' => {
            if (std.ascii.eqlIgnoreCase(label, "ga")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gal")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gallery")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "game")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "games")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gb")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gd")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gh")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gi")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gift")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gifts")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "global")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gold")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gov")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gp")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gq")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "graphics")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "group")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gs")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "guide")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "guru")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "gy")) { return true; }
            return false;
        },
        'h' => {
            if (std.ascii.eqlIgnoreCase(label, "haus")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "health")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "help")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "holdings")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "holiday")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "home")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "homes")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hospital")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "host")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hosting")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hotel")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hotels")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "house")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ht")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "hu")) { return true; }
            return false;
        },
        'i' => {
            if (std.ascii.eqlIgnoreCase(label, "icu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "id")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ie")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "il")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "im")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "immo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "in")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "inc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "industries")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "info")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ink")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "institute")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "insurance")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "int")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "international")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "io")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "iq")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "is")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "it")) { return true; }
            return false;
        },
        'j' => {
            if (std.ascii.eqlIgnoreCase(label, "je")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "jm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "jobs")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "jp")) { return true; }
            return false;
        },
        'k' => {
            if (std.ascii.eqlIgnoreCase(label, "ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ki")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kitchen")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kiwi")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "km")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kp")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ky")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "kz")) { return true; }
            return false;
        },
        'l' => {
            if (std.ascii.eqlIgnoreCase(label, "la")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "land")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lat")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "law")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lawyer")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lb")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "legal")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "li")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "life")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "limited")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "link")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "live")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "llc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "llp")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "loans")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "london")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ls")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lt")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ltd")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "luxury")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ly")) { return true; }
            return false;
        },
        'm' => {
            if (std.ascii.eqlIgnoreCase(label, "ma")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "management")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "market")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "marketing")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mba")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "md")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "me")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "med")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "media")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "memorial")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "menu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mh")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mil")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ml")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mobi")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "moda")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "moe")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mom")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "money")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mortgage")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "motorcycles")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "movie")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mp")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mq")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ms")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mt")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "museum")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "music")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mv")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mx")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "my")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "mz")) { return true; }
            return false;
        },
        'n' => {
            if (std.ascii.eqlIgnoreCase(label, "na")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "name")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "nc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ne")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "net")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "network")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "news")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "nf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ngo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ni")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ninja")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "nl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "no")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "now")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "np")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "nr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "nu")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "nyc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "nz")) { return true; }
            return false;
        },
        'o' => {
            if (std.ascii.eqlIgnoreCase(label, "om")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "one")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ong")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "online")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ooo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "org")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "organic")) { return true; }
            return false;
        },
        'p' => {
            if (std.ascii.eqlIgnoreCase(label, "pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "page")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "paris")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "partners")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "parts")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "party")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pay")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pet")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pharmacy")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "photo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "photography")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "photos")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pics")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pictures")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pink")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pizza")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "place")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "play")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "plus")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "poker")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "porn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "post")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "press")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pro")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "productions")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "promo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "properties")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "property")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "protection")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ps")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pub")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "pw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "py")) { return true; }
            return false;
        },
        'q' => {
            if (std.ascii.eqlIgnoreCase(label, "qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "qpon")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "quest")) { return true; }
            return false;
        },
        'r' => {
            if (std.ascii.eqlIgnoreCase(label, "racing")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "radio")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "re")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "realty")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "recipes")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "red")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rehab")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "reise")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "reisen")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rent")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rentals")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "repair")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "report")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "republican")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rest")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "restaurant")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "review")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "reviews")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rich")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rip")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rocks")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rodeo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rs")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "run")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "rw")) { return true; }
            return false;
        },
        's' => {
            if (std.ascii.eqlIgnoreCase(label, "sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "safe")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sale")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "salon")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sarl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "save")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sb")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "school")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "schule")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "science")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "scot")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sd")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "se")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "search")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "secure")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "security")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "select")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "services")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sexy")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sh")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "shiksha")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "shoes")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "shop")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "shopping")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "show")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "si")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "singles")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "site")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sj")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ski")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "skin")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sky")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "so")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "soccer")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "social")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "software")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "solar")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "solutions")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "soy")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "space")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "spot")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "srl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ss")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "st")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "storage")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "store")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "stream")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "studio")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "study")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "style")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "su")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "supply")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "support")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "surf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "surgery")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sv")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sx")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sy")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "systems")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "sz")) { return true; }
            return false;
        },
        't' => {
            if (std.ascii.eqlIgnoreCase(label, "talk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tattoo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tax")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "taxi")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "td")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "team")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tech")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "technology")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tel")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tennis")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "th")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "theater")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "theatre")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tickets")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tienda")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tips")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tires")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tj")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tl")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "to")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "today")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tokyo")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tools")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "top")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tours")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "town")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "toys")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "trade")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "trading")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "training")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "travel")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "trust")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tube")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tv")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "tz")) { return true; }
            return false;
        },
        'u' => {
            if (std.ascii.eqlIgnoreCase(label, "ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "university")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "uno")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "us")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "uy")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "uz")) { return true; }
            return false;
        },
        'v' => {
            if (std.ascii.eqlIgnoreCase(label, "va")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vacations")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vc")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vegas")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ventures")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "verify")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vet")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vg")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vi")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "viajes")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "video")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "villas")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vin")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vip")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vision")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vodka")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vote")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "voting")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "voto")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "voyage")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "vu")) { return true; }
            return false;
        },
        'w' => {
            if (std.ascii.eqlIgnoreCase(label, "wales")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "watch")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "watches")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "webcam")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "website")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "wed")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "wedding")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "wf")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "whoswho")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "wien")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "wiki")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "win")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "wine")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "winners")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "work")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "works")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "world")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ws")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "wtf")) { return true; }
            return false;
        },
        'x' => {
            if (std.ascii.eqlIgnoreCase(label, "xxx")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "xyz")) { return true; }
            return false;
        },
        'y' => {
            if (std.ascii.eqlIgnoreCase(label, "yachts")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "ye")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "yoga")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "yokohama")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "yt")) { return true; }
            return false;
        },
        'z' => {
            if (std.ascii.eqlIgnoreCase(label, "za")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "zip")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "zm")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "zone")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "zuerich")) { return true; }
            if (std.ascii.eqlIgnoreCase(label, "zw")) { return true; }
            return false;
        },
        else => return false,
    }
}

pub fn pslIsMultiLabelSuffix(suffix: []const u8): bool {
    const dot = std.mem.lastIndexOfScalar(u8, suffix, '.') orelse return false;
    if (dot + 1 >= suffix.len) { return false; }
    const tld_c0 = std.ascii.toLower(suffix[dot + 1]);
    switch (tld_c0) {
        'a' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.at")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "act.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "asn.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bet.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.am")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ao")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.at")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.am")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "commune.am")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "conf.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "coop.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ed.ao")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gv.ao")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gv.at")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "id.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "it.ao")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "musica.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mutual.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.am")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "netlify.app")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nsw.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nt.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "og.ao")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.at")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.am")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "oz.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pb.ao")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pp.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.az")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "qld.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "railway.app")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "run.app")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sa.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.ae")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "seg.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "senasa.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sth.at")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tas.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tur.ar")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vercel.app")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vic.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wa.au")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.app")) { return true; }
            return false;
        },
        'b' => {
            if (std.ascii.eqlIgnoreCase(suffix, "a.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.be")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "academia.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "agro.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "art.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "arte.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "b.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "blog.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "blog.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bolivia.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "c.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ciencia.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.bw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.bh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.by")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cooperativa.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "d.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "democracia.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "deporte.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "e.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "eco.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ecologia.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "economia.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.bh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "emp.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "empresa.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "eng.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "esp.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "etc.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "f.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "far.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fm.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "g.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.bh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.by")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "h.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "i.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ind.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "indigena.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "industria.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "inf.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "j.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jor.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jus.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "k.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "l.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "leg.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "m.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "med.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "medicina.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.by")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "movimiento.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mus.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "musica.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "n.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "natural.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.bh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nombre.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "not.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "noticias.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "o.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "odo.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "of.by")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.bd")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.bh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.bw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "p.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "patria.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "politica.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "profesional.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "psi.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pueblo.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "q.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "r.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rec.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "revista.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "s.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "salud.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "srv.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "t.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tecnologia.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tksat.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tmp.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "transporte.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tur.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tv.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tv.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "u.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "v.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vet.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vlog.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "w.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wiki.bo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wiki.br")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "x.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "y.bg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "z.bg")) { return true; }
            return false;
        },
        'c' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ab.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "aeroport.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ah.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "amazonaws.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "appspot.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "asso.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bc.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bj.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "blogspot.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "br.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "carrd.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cn.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ch")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.cl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.cm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.cz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.cm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "compute.amazonaws.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cq.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "de.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ed.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ed.cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ekloges.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fi.cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "firebaseapp.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fj.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gc.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gd.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "githubusercontent.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.cl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gouv.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.cl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.cm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gs.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gx.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gz.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ha.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hb.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "he.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "herokuapp.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "herokudns.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hi.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hk.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hl.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hn.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jl.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jpn.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "js.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jx.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ln.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ltd.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mb.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "md.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.cl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mo.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "myshopify.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nb.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.cm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nf.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nl.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nm.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ns.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nt.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nu.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nx.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "on.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "onrender.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pe.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "press.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "presse.ci")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "qc.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "qh.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "repl.co")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ru.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "s3.amazonaws.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sa.cr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sc.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sd.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "servehttp.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sh.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sk.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sn.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "squarespace.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "storage.googleapis.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sx.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tj.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tm.cy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tumblr.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tw.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "uk.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "us.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wixsite.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wordpress.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wpengine.com")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "xj.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "xz.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "yk.ca")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "yn.cn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "zj.cn")) { return true; }
            return false;
        },
        'd' => {
            if (std.ascii.eqlIgnoreCase(suffix, "art.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "art.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "asso.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.dk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.de")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "deno.dev")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fly.dev")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.de")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.de")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pages.dev")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pol.dz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "replit.dev")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sld.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.do")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "workers.dev")) { return true; }
            return false;
        },
        'e' => {
            if (std.ascii.eqlIgnoreCase(suffix, "aip.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.et")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.es")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.et")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.es")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.et")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "eun.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fie.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fin.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.es")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.et")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.et")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "k12.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lib.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "med.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "med.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.et")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.es")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.eg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.es")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.et")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pri.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.ec")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "riik.ee")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sci.eg")) { return true; }
            return false;
        },
        'f' => {
            if (std.ascii.eqlIgnoreCase(suffix, "aland.fi")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "asso.fr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.fr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gouv.fr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.fr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "prd.fr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "presse.fr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tm.fr")) { return true; }
            return false;
        },
        'g' => {
            if (std.ascii.eqlIgnoreCase(suffix, "com.ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.gh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.gh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.gh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ind.gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.gh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mod.gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.gh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.gr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.gt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pvt.ge")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.gr")) { return true; }
            return false;
        },
        'h' => {
            if (std.ascii.eqlIgnoreCase(suffix, "2000.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "agrar.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bolt.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "casino.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "city.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.hk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.hr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.hk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "erotica.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "erotika.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "film.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "forum.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "from.hr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "games.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.hk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hotel.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "idv.hk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ingatlan.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "iz.hr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jogasz.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "konyvelo.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lakas.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "media.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.hr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.hk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "news.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.hk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "priv.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "reklam.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sex.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "shop.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sport.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "suli.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "szex.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tm.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tozsde.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "utazas.hu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "video.hu")) { return true; }
            return false;
        },
        'i' => {
            if (std.ascii.eqlIgnoreCase(suffix, "5g.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "6g.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "abr.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ai.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "am.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bas.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bihar.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bitbucket.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bubbleapps.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "business.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ca.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cal.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cam.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cn.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.iq")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.is")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "coop.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cs.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "delhi.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "desa.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dr.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.iq")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.is")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "emr.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "er.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ernet.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "firm.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fvg.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gen.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gitbook.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "github.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gitlab.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ie")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.iq")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.is")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gujarat.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "id.ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "idf.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ind.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.is")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "internet.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "io.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "itch.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "k12.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "laz.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lig.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lom.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mar.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "me.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.iq")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mol.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "muni.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "my.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.iq")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.is")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nic.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.il")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.iq")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.is")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pantheonsite.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pg.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pmn.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ponpes.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "post.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pug.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "readthedocs.io")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "res.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sar.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.ir")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sic.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "taa.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tos.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "travel.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tv.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "uk.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "umb.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "up.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "us.in")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vao.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ven.it")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.id")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "webflow.io")) { return true; }
            return false;
        },
        'j' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ad.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "aichi.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "chiba.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.jm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ed.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.jm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fukuoka.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gifu.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.jm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gr.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gunma.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hiroshima.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hyogo.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ibaraki.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kagoshima.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kanagawa.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kobe.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kumamoto.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kyoto.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lg.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mie.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.jm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "miyagi.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nagano.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nagoya.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ne.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.jm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "niigata.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "okayama.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "okinawa.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.jm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "osaka.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "saitama.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sapporo.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.jo")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sendai.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "shizuoka.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tochigi.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tokyo.jp")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "yokohama.jp")) { return true; }
            return false;
        },
        'k' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "busan.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "chungbuk.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "chungnam.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.kz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "daegu.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "daejeon.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.kz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "emb.kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "es.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gangwon.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.kz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gwangju.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gyeongbuk.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gyeonggi.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gyeongnam.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hs.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "incheon.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ind.kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jeju.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jeonbuk.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jeonnam.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kg.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "me.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.kz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mobi.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ms.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ne.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ne.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.kz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.kw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.kz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pe.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "per.kh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "re.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sc.ke")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sc.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "seoul.kr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ulsan.kr")) { return true; }
            return false;
        },
        'l' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "asn.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "assn.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "c.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.lb")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "conf.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.lb")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.lb")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.lt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "grp.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hotel.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "id.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ltd.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.lb")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ngo.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.lb")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.lv")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "per.la")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "soc.lk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.lk")) { return true; }
            return false;
        },
        'm' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.ma")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "adv.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ma")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.md")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.mm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.mt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.mx")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.mm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.mn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.mt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.mx")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "glitch.me")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.mx")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ma")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.mm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.mn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ma")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.md")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.mm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.mt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.mx")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ma")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.md")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.mm")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.mn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.mt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.mu")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.mx")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.my")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.mz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "prd.mg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "press.ma")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tm.mg")) { return true; }
            return false;
        },
        'n' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "akamaized.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "azurewebsites.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "blob.core.windows.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ca.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cc.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cloudapp.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cloudfront.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.nl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.np")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cri.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ddns.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dep.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dr.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edgekey.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edgesuite.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.np")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fastly.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fhs.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "folkebibl.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fylkesbibl.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gb.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "geek.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gen.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.np")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "govt.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "health.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "herad.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "i.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "idrett.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "in.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "in.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "iwi.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kiwi.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kommune.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "maori.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.np")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mobi.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mobi.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "museum.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mx.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.np")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.np")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "parliament.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "priv.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.ng")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "school.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "school.nz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sourceforge.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "stat.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sytes.net")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tv.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "us.na")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vgs.no")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ws.na")) { return true; }
            return false;
        },
        'o' => {
            if (std.ascii.eqlIgnoreCase(suffix, "co.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "duckdns.org")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "eu.org")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hopto.org")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "med.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "museum.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "neocities.org")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "no-ip.org")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.om")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "zapto.org")) { return true; }
            return false;
        },
        'p' => {
            if (std.ascii.eqlIgnoreCase(suffix, "abo.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bialystok.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bydgoszcz.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "codeberg.page")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.py")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "coop.py")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.py")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "est.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fam.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gdansk.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gok.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gon.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gop.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gos.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.py")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "i.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ing.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "isla.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "katowice.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kielce.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "krakow.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lodz.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lublin.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "med.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.py")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.py")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ngo.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nome.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "olsztyn.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "opole.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.pe")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ph")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.py")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "poznan.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "prof.pr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "publ.pt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rzeszow.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sld.pa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "szczecin.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "torun.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "waw.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.pk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wroclaw.pl")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "zielona-gora.pl")) { return true; }
            return false;
        },
        'q' => {
            if (std.ascii.eqlIgnoreCase(suffix, "com.qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.qa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.qa")) { return true; }
            return false;
        },
        'r' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.rs")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.rw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "arts.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.rs")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.rw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "coop.rw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.rs")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "firm.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.rs")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.rw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "in.rs")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.rw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "msk.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.rw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nov.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nt.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.rs")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.rw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pp.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rec.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "spb.ru")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "store.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tm.ro")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "www.ro")) { return true; }
            return false;
        },
        's' => {
            if (std.ascii.eqlIgnoreCase(suffix, "a.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "art.sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "b.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bd.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "brand.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "c.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.sk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.sg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "d.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "e.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.sg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "f.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fh.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fhsk.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fhv.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "g.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gouv.sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.sg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "h.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "i.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "k.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "komforb.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kommunalforbund.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "komvux.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "l.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lanbib.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "m.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "med.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "n.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "naturbruksgymn.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.sg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "notion.site")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "o.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.sg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "p.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "parti.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "per.sg")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "perso.sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pp.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "press.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pub.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "r.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "s.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.sa")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "srht.site")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "surge.sh")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "t.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tm.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "u.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "univ.sn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "w.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "x.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "y.se")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "z.se")) { return true; }
            return false;
        },
        't' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.th")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "aero.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "agrinet.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "av.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bbs.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "bel.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "club.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.th")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "coop.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "defense.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dr.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ebiz.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edunet.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ens.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fin.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "game.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gen.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.th")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hotel.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "idv.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "in.th")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ind.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "intl.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "jobs.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "k12.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kep.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "me.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mi.th")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mincom.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mobi.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mobi.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "museum.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nat.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ne.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.th")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.th")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.tw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "perso.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pol.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rnrt.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rns.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rnu.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sc.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tel.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tourism.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "travel.tt")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tsk.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "turen.tn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tv.tr")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tv.tz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.tr")) { return true; }
            return false;
        },
        'u' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ak.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "al.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ar.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "az.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ca.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ck.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cn.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.uz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.uy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.uz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cr.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ct.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "cv.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dc.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "de.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dn.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dnipro.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "dp.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.uy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fed.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "fl.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ga.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "go.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gub.uy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "hi.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ia.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "id.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "if.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "il.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "in.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "in.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "isa.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kh.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kharkiv.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kids.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kiev.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "km.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kr.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ks.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ks.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kv.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ky.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "kyiv.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "la.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lg.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lt.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ltd.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lv.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "lviv.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ma.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "md.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "me.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "me.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mi.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.uy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mk.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mn.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mo.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mod.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ms.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mt.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nc.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nd.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ne.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ne.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.uy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.uz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nh.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nhs.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nj.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nm.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nsn.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nv.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ny.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "od.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "odessa.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "oh.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ok.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "or.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.uy")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.uz")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pa.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pl.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "plc.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "police.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ri.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rv.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sb.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sc.ug")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sc.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sch.uk")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sd.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "sm.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "te.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tn.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tx.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ut.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "uz.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "va.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vn.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "vt.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wa.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wi.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wv.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "wy.us")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "zp.ua")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "zt.ua")) { return true; }
            return false;
        },
        'v' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "arts.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "biz.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "com.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "e12.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "firm.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gob.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "health.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "info.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "int.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "name.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "pro.vn")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "rec.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "store.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tec.ve")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.ve")) { return true; }
            return false;
        },
        'z' => {
            if (std.ascii.eqlIgnoreCase(suffix, "ac.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ac.zw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "alt.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "co.zw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "edu.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "gov.zw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "law.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "mil.zw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "net.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "ngo.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nis.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "nom.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "org.zw")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "school.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "tm.za")) { return true; }
            if (std.ascii.eqlIgnoreCase(suffix, "web.za")) { return true; }
            return false;
        },
        else => return false,
    }
}

pub fn pslIsPublicSuffix(domain_in: []const u8): bool {
    const domain = std.mem.trim(u8, domain_in, ".");
    if (domain.len == 0) { return false; }
    if (std.mem.indexOfScalar(u8, domain, '.') == null) {
        return pslIsSingleTld(domain);
    }
    return pslIsMultiLabelSuffix(domain);
}

pub fn pslLabelCount(hostname_in: []const u8): usize {
    const h = std.mem.trim(u8, hostname_in, ".");
    if (h.len == 0) { return 0; }
    let cnt: usize = 1;
    let i: usize = 0;
    while (i < h.len) {
        if (h[i] == '.') { cnt = cnt + 1; }
        i = i + 1;
    }
    return cnt;
}

pub fn pslGetBaseDomain(hostname_in: []const u8): ![]const u8 {
    const hostname = std.mem.trim(u8, hostname_in, ".");
    if (hostname.len == 0) { return SoupErr.TldInvalidHostname; }
    if (isIpAddressHost(hostname)) { return SoupErr.TldIsIpAddress; }
    const last_dot = std.mem.lastIndexOfScalar(u8, hostname, '.') orelse return SoupErr.TldNotEnoughDomains;
    if (last_dot == 0 || last_dot + 1 >= hostname.len) {
        return SoupErr.TldInvalidHostname;
    }
    if (prev_dot := std.mem.lastIndexOfScalar(u8, hostname[0..last_dot], '.')) {
        const two_label = hostname[(prev_dot + 1)..];
        if (pslIsMultiLabelSuffix(two_label)) {
            if (prev_prev := std.mem.lastIndexOfScalar(u8, hostname[0..prev_dot], '.')) {
                return hostname[(prev_prev + 1)..];
            }
            return hostname;
        }
        return two_label;
    }
    if (pslIsMultiLabelSuffix(hostname)) {
        return SoupErr.TldNotEnoughDomains;
    }
    return hostname;
}

pub fn pslIsSameSite(host_a: []const u8, host_b: []const u8): bool {
    const ba = pslGetBaseDomain(host_a) catch return std.ascii.eqlIgnoreCase(host_a, host_b);
    const bb = pslGetBaseDomain(host_b) catch return std.ascii.eqlIgnoreCase(host_a, host_b);
    return std.ascii.eqlIgnoreCase(ba, bb);
}

