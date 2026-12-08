import { isAlpha, isDigit } from "cap:ascii";
const std = @import("std");

/// Sorted canonical IANA TLD list (ccTLDs + gTLDs + new gTLDs) for O(log n) binary search validation.
pub const IANA_TLDS: [340][]const u8 = [
    "ac", "academy", "accountant", "accountants", "actor", "ad", "ads", "ae", "aero", "af",
    "ag", "agency", "ai", "airforce", "al", "am", "an", "analytics", "ao", "app",
    "aq", "ar", "archi", "army", "art", "as", "asia", "associates", "at", "attorney",
    "au", "auction", "audio", "auto", "autos", "aw", "ax", "az", "ba", "band",
    "bank", "bar", "bargains", "bb", "bd", "be", "beer", "berlin", "best", "bet",
    "bf", "bg", "bh", "bi", "bid", "bike", "bingo", "bio", "biz", "bj",
    "black", "blog", "blue", "bm", "bn", "bo", "bot", "boutique", "box", "br",
    "bs", "bt", "build", "builders", "business", "buy", "buzz", "bv", "bw", "by",
    "bz", "ca", "cab", "cafe", "call", "cam", "camera", "camp", "capital", "car",
    "cards", "care", "career", "careers", "cars", "casa", "case", "cash", "casino", "cat",
    "catering", "cc", "cd", "center", "ceo", "cf", "cg", "ch", "channel", "charity",
    "chat", "cheap", "christmas", "church", "ci", "city", "ck", "cl", "claims", "cleaning",
    "click", "clinic", "clothing", "cloud", "club", "cm", "cn", "co", "coach", "codes",
    "coffee", "college", "com", "community", "company", "computer", "condos", "construction", "consulting", "contact",
    "contractors", "cooking", "cool", "coop", "country", "coupons", "courses", "cr", "credit", "creditcard",
    "cricket", "cruises", "cu", "cv", "cw", "cx", "cy", "cz", "dad", "dance",
    "data", "date", "dating", "day", "de", "deal", "deals", "degree", "delivery", "democrat",
    "dental", "dentist", "design", "dev", "diamonds", "diet", "digital", "direct", "directory", "discount",
    "dj", "dk", "dm", "do", "docs", "doctor", "dog", "domains", "download", "dz",
    "earth", "ec", "eco", "edu", "education", "ee", "eg", "email", "energy", "engineer",
    "engineering", "enterprises", "equipment", "er", "es", "estate", "et", "eu", "events", "exchange",
    "expert", "exposed", "express", "fail", "faith", "family", "fan", "fans", "farm", "fashion",
    "fast", "feedback", "fi", "film", "finance", "financial", "fish", "fishing", "fit", "fitness",
    "fj", "fk", "flights", "florist", "flowers", "fly", "fm", "fo", "foo", "food",
    "football", "forsale", "forum", "foundation", "fr", "free", "fun", "fund", "furniture", "futbol",
    "fyi", "ga", "gallery", "game", "games", "garden", "gay", "gb", "gd", "ge",
    "gf", "gg", "gh", "gi", "gift", "gifts", "gives", "gl", "glass", "global",
    "gm", "gn", "gold", "golf", "google", "gop", "gov", "gp", "gq", "gr",
    "graphics", "gratis", "green", "gripe", "group", "gs", "gt", "gu", "guide", "guitars",
    "guru", "gw", "gy", "haus", "health", "healthcare", "help", "here", "hiphop", "hk",
    "hm", "hn", "hockey", "holdings", "holiday", "home", "homes", "horse", "hospital", "host",
    "hosting", "hot", "house", "how", "hr", "ht", "hu", "id", "ie", "il",
    "im", "immo", "immobilien", "in", "inc", "industries", "info", "ing", "ink", "institute",
    "insure", "int", "international", "investments", "io", "iq", "ir", "irish", "is", "it",
];

pub const EXTRA_IANA_TLDS: [260][]const u8 = [
    "je", "jetzt", "jewelry", "jm", "jo", "jobs", "jp", "juegos", "kaufen", "ke",
    "kg", "kh", "ki", "kim", "kitchen", "kiwi", "km", "kn", "kp", "kr",
    "kw", "ky", "kz", "la", "land", "lat", "law", "lawyer", "lb", "lc",
    "lease", "legal", "lgbt", "li", "life", "lighting", "limited", "limo", "link", "live",
    "lk", "llc", "llp", "loan", "loans", "lol", "london", "love", "lr", "ls",
    "lt", "ltd", "lu", "luxe", "luxury", "lv", "ly", "ma", "maison", "management",
    "map", "market", "marketing", "markets", "mba", "mc", "md", "me", "media", "meet",
    "melbourne", "meme", "memorial", "men", "menu", "mg", "mh", "miami", "mil", "mini",
    "mk", "ml", "mm", "mn", "mo", "mobi", "mobile", "moda", "moe", "mom",
    "money", "monster", "mortgage", "moscow", "motorcycles", "mov", "movie", "mp", "mq", "mr",
    "ms", "mt", "mu", "museum", "music", "mv", "mw", "mx", "my", "mz",
    "na", "name", "navy", "nc", "ne", "net", "network", "new", "news", "nexus",
    "nf", "ng", "ngo", "ni", "ninja", "nl", "no", "np", "nr", "nu",
    "nyc", "nz", "observer", "office", "om", "one", "ong", "onl", "online", "ooo",
    "open", "org", "organic", "osaka", "pa", "page", "paris", "partners", "parts", "party",
    "pay", "pe", "pet", "pf", "pg", "ph", "pharmacy", "phd", "phone", "photo",
    "photography", "photos", "physio", "pics", "pictures", "pid", "pin", "pink", "pizza", "pk",
    "pl", "place", "play", "plumbing", "plus", "pm", "pn", "poker", "porn", "post",
    "pr", "press", "pro", "prod", "productions", "prof", "promo", "properties", "property", "protection",
    "ps", "pt", "pub", "pw", "py", "qa", "qpon", "quebec", "quest", "racing",
    "radio", "re", "read", "realty", "recipes", "red", "rehab", "reise", "reisen", "rent",
    "rentals", "repair", "report", "republican", "rest", "restaurant", "review", "reviews", "rich", "rip",
    "ro", "rocks", "rodeo", "room", "rs", "ru", "rugby", "run", "rw", "sa",
    "safe", "sale", "salon", "sarl", "save", "sb", "sc", "school", "schule", "science",
    "scot", "sd", "se", "search", "security", "services", "sex", "sexy", "sg", "sh",
    "shiksha", "shoes", "shop", "shopping", "show", "si", "singles", "site", "sj", "sk",
];

pub const TAIL_IANA_TLDS: [140][]const u8 = [
    "ski", "skin", "sky", "sl", "sm", "sn", "so", "soccer", "social", "software",
    "solar", "solutions", "soy", "spa", "space", "sport", "spot", "sr", "ss", "st",
    "storage", "store", "stream", "studio", "study", "style", "su", "sucks", "supplies", "supply",
    "support", "surf", "surgery", "sv", "swiss", "sx", "sy", "sydney", "systems", "sz",
    "talk", "tattoo", "tax", "taxi", "tc", "td", "team", "tech", "technology", "tel",
    "tennis", "tf", "tg", "th", "theater", "theatre", "tickets", "tienda", "tips", "tires",
    "tj", "tk", "tl", "tm", "tn", "to", "today", "tokyo", "tools", "top",
    "tours", "town", "toys", "tr", "trade", "trading", "training", "travel", "trust", "tt",
    "tube", "tv", "tw", "tz", "ua", "ug", "uk", "university", "uno", "us",
    "uy", "uz", "va", "vacations", "vc", "ve", "vegas", "ventures", "vet", "vg",
    "vi", "viajes", "video", "villas", "vin", "vip", "vision", "vn", "vodka", "vote",
    "voting", "voto", "voyage", "vu", "wales", "watch", "webcam", "website", "wed", "wedding",
    "wf", "whoswho", "wien", "wiki", "win", "wine", "work", "works", "world", "ws",
    "wtf", "xxx", "xyz", "ye", "yoga", "yokohama", "you", "yt", "za", "zip",
];

pub const EXTRA_END_TLDS: [4][]const u8 = [ "zm", "zone", "zw", "localhost" ];

fn asciiCmpLower(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    for (i of 0..min_len) {
        const ca: u8 = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb: u8 = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn binarySearchTlds(table: []const []const u8, tld: []const u8): bool {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cmp = asciiCmpLower(tld, table[mid]);
        if (cmp == 0) return true;
        if (cmp < 0) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return false;
}

pub fn isPunycodeTld(tld: []const u8): bool {
    if (tld.len < 6) return false;
    const b0 = if (tld[0] >= 'A' && tld[0] <= 'Z') tld[0] + 32 else tld[0];
    const b1 = if (tld[1] >= 'A' && tld[1] <= 'Z') tld[1] + 32 else tld[1];
    if (b0 != 'x' || b1 != 'n' || tld[2] != '-' || tld[3] != '-') return false;
    for (i of 4..tld.len) {
        if (!(isAlpha(tld[i]) || isDigit(tld[i]) || tld[i] == '-')) return false;
    }
    return true;
}

/// Returns true if `tld` (case-insensitive) is a recognized IANA TLD or valid IDN punycode (`xn--...`).
pub fn isKnownTld(tld: []const u8): bool {
    if (tld.len < 2 || tld.len > 63) return false;
    if (isPunycodeTld(tld)) return true;
    if (binarySearchTlds(&IANA_TLDS, tld)) return true;
    if (binarySearchTlds(&EXTRA_IANA_TLDS, tld)) return true;
    if (binarySearchTlds(&TAIL_IANA_TLDS, tld)) return true;
    for (e of EXTRA_END_TLDS) {
        if (asciiCmpLower(tld, e) == 0) return true;
    }
    return false;
}

pub struct CustomScheme {
    name: []const u8,
    optional_slash_slash: bool,
}

pub const DEFAULT_SLASH_SCHEMES: [8][]const u8 = [
    "http", "https", "ftp", "ftps", "ws", "wss", "sftp", "ssh",
];

pub const DEFAULT_NO_SLASH_SCHEMES: [4][]const u8 = [
    "mailto", "tel", "urn", "data",
];

pub fn isValidSchemeName(s: []const u8): bool {
    if (s.len == 0) return false;
    if (!isAlpha(s[0])) return false;
    for (ch of s) {
        if (!(isAlpha(ch) || isDigit(ch) || ch == '+' || ch == '-' || ch == '.')) return false;
    }
    return true;
}

pub fn eqAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    return asciiCmpLower(a, b) == 0;
}

pub fn isKnownSlashScheme(scheme: []const u8, custom: []const CustomScheme): bool {
    for (s of DEFAULT_SLASH_SCHEMES) {
        if (eqAsciiIgnoreCase(s, scheme)) return true;
    }
    for (c of custom) {
        if (eqAsciiIgnoreCase(c.name, scheme)) return true;
    }
    return false;
}

pub fn isKnownNoSlashScheme(scheme: []const u8, custom: []const CustomScheme): bool {
    for (s of DEFAULT_NO_SLASH_SCHEMES) {
        if (eqAsciiIgnoreCase(s, scheme)) return true;
    }
    for (c of custom) {
        if (c.optional_slash_slash && eqAsciiIgnoreCase(c.name, scheme)) return true;
    }
    return false;
}
