// Source: Absorbed from /data/dev/capsurf/src/net/public_suffix.cp & /data/dev/capsurf/_ref/moli/moli-site
// Pure-CP zero-allocation Public Suffix List (PSL), eTLD+1, Schemeful Site & SameSite boundary engine.
// Supports common ICANN & private multi-level public suffixes, wildcard (`*.`) rules, and exception (`!`) rules.

pub const MULTI_SUFFIXES: [390][]const u8 = [
    "ab.ca", "ac.at", "ac.cn", "ac.il", "ac.in", "ac.jp",
    "ac.kr", "ac.nz", "ac.uk", "ac.vn", "ac.za", "act.edu.au",
    "agro.pl", "ah.cn", "aid.pl", "amplifyapp.com", "app.br", "appspot.com",
    "art.br", "asn.au", "asso.fr", "atm.pl", "auto.pl", "av.tr",
    "azurestaticapps.net", "azurewebsites.net", "b-cdn.net", "bc.ca", "bel.tr", "biz.id",
    "biz.pl", "biz.tr", "biz.vn", "bj.cn", "blog.br", "blogspot.com",
    "brand.se", "busan.kr", "chungbuk.kr", "chungnam.kr", "cloudflare-ipfs.com", "cloudfront.net",
    "club.tw", "co.at", "co.cl", "co.de", "co.id", "co.il",
    "co.in", "co.jp", "co.kr", "co.nl", "co.nz", "co.uk",
    "co.za", "com.ar", "com.au", "com.br", "com.cn", "com.co",
    "com.de", "com.es", "com.fr", "com.hk", "com.mx", "com.my",
    "com.ph", "com.pl", "com.ru", "com.sg", "com.tr", "com.tw",
    "com.vn", "cq.cn", "daegu.kr", "daejeon.kr", "dev.br", "dr.tr",
    "ebiz.tw", "eco.br", "ed.jp", "edu.ar", "edu.au", "edu.br",
    "edu.cn", "edu.co", "edu.es", "edu.hk", "edu.it", "edu.mx",
    "edu.my", "edu.ph", "edu.pl", "edu.ru", "edu.sg", "edu.tr",
    "edu.tw", "edu.vn", "elasticbeanstalk.com", "emp.br", "es.kr", "esp.br",
    "etc.br", "europa.eu", "far.br", "fastly.net", "firebaseapp.com", "firm.in",
    "fj.cn", "fly.dev", "fly.io", "fot.br", "game.tw", "gangwon.kr",
    "gc.ca", "gd.cn", "geek.nz", "gen.in", "gen.tr", "geo.jp",
    "ghost.io", "github.io", "gitlab.io", "gmina.pl", "go.id", "go.jp",
    "go.kr", "gob.ar", "gob.es", "gob.mx", "gov.ar", "gov.au",
    "gov.br", "gov.cn", "gov.co", "gov.hk", "gov.ie", "gov.il",
    "gov.in", "gov.it", "gov.my", "gov.ph", "gov.pl", "gov.ru",
    "gov.sg", "gov.tr", "gov.tw", "gov.uk", "gov.vn", "gov.za",
    "govt.nz", "gs.cn", "gsm.pl", "gv.at", "gwangju.kr", "gx.cn",
    "gyeongbuk.kr", "gyeonggi.kr", "gyeongnam.kr", "gz.cn", "ha.cn", "hb.cn",
    "he.cn", "health.vn", "herokuapp.com", "hi.cn", "hl.cn", "hn.cn",
    "hs.kr", "id.au", "idf.il", "idv.hk", "idv.tw", "imb.br",
    "incheon.kr", "ind.br", "ind.in", "inf.br", "info.pl", "info.tr",
    "info.vn", "int.ar", "int.vn", "iwi.nz", "jeju.kr", "jeonbuk.kr",
    "jeonnam.kr", "jl.cn", "js.cn", "jus.br", "jx.cn", "k12.il",
    "k12.tr", "kg.kr", "klub.pl", "law.za", "leg.br", "lg.jp",
    "ln.cn", "loca.lt", "log.br", "ltd.uk", "mail.pl", "mb.ca",
    "me.uk", "med.br", "media.pl", "miasta.pl", "mil.ar", "mil.cn",
    "mil.co", "mil.in", "mil.kr", "mil.my", "mil.nz", "mil.ph",
    "mil.pl", "mp.br", "ms.kr", "msk.ru", "muni.il", "mus.br",
    "musica.ar", "my.id", "myshopify.com", "name.my", "name.tr", "name.vn",
    "nb.ca", "ne.jp", "ne.kr", "net.ar", "net.au", "net.br",
    "net.cn", "net.co", "net.hk", "net.id", "net.il", "net.in",
    "net.my", "net.nz", "net.ph", "net.pl", "net.ru", "net.sg",
    "net.tr", "net.tw", "net.uk", "net.vn", "net.za", "netlify.app",
    "nf.ca", "ngo.ph", "ngrok-free.app", "ngrok.io", "nieruchomosci.pl", "nl.ca",
    "nm.cn", "nom.br", "nom.co", "nom.es", "nom.fr", "nom.pl",
    "not.br", "nsw.edu.au", "nt.ca", "nt.edu.au", "ntr.br", "nu.ca",
    "nx.cn", "odo.br", "on.ca", "onrender.com", "or.at", "or.id",
    "or.jp", "or.kr", "org.ar", "org.au", "org.br", "org.cn",
    "org.co", "org.es", "org.hk", "org.il", "org.in", "org.my",
    "org.nz", "org.ph", "org.pl", "org.ru", "org.se", "org.sg",
    "org.tr", "org.tw", "org.uk", "org.vn", "org.za", "pages.dev",
    "parti.se", "pc.pl", "pe.ca", "pe.kr", "per.sg", "plc.uk",
    "pol.tr", "police.uk", "powiat.pl", "pp.ru", "pp.se", "ppg.br",
    "prd.fr", "press.se", "presse.fr", "priv.at", "priv.pl", "pro.br",
    "pro.vn", "psc.br", "psi.br", "qc.ca", "qh.cn", "qld.edu.au",
    "radio.br", "railway.app", "re.kr", "realestate.pl", "rec.br", "rel.pl",
    "render.com", "res.in", "s3.amazonaws.com", "sa.edu.au", "sc.cn", "sc.kr",
    "sch.id", "sch.uk", "school.nz", "school.za", "sd.cn", "seoul.kr",
    "sh.cn", "shop.pl", "sk.ca", "sklep.pl", "sn.cn", "sos.pl",
    "spb.ru", "srv.br", "supabase.co", "surge.sh", "sx.cn", "szkola.pl",
    "targi.pl", "tas.edu.au", "taxi.br", "teo.br", "tj.cn", "tm.fr",
    "tm.pl", "tm.se", "tmp.br", "tourism.pl", "travel.pl", "trd.br",
    "tur.ar", "tur.br", "turystyka.pl", "tv.br", "tv.tr", "ulsan.kr",
    "vercel.app", "vet.br", "vic.edu.au", "vlog.br", "wa.edu.au", "web.app",
    "web.id", "web.tr", "web.za", "wiki.br", "wordpress.com", "workers.dev",
    "xj.cn", "xz.cn", "yk.ca", "yn.cn", "zj.cn", "zlg.br",
];

/// Sorted PSL wildcard bases: an entry `x` represents the rule `*.x`.
pub const WILDCARD_SUFFIXES: [26][]const u8 = [
    "bd", "bn", "ck", "compute.amazonaws.com", "cy", "er",
    "fj", "fk", "gu", "jm", "kawasaki.jp", "kh",
    "kitakyushu.jp", "kobe.jp", "kw", "lb", "mm", "nagoya.jp",
    "ni", "np", "pg", "sapporo.jp", "sendai.jp", "ye",
    "yokohama.jp", "zw",
];

/// Sorted PSL exception rules: an entry `x` represents the rule `!x`.
pub const EXCEPTION_RULES: [8][]const u8 = [
    "city.kawasaki.jp",
    "city.kitakyushu.jp",
    "city.kobe.jp",
    "city.nagoya.jp",
    "city.sapporo.jp",
    "city.sendai.jp",
    "city.yokohama.jp",
    "www.ck",
];

fn siteToLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn siteCompareCI(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca = siteToLowerAscii(a[i]);
        const cb = siteToLowerAscii(b[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn siteEqCI(a: []const u8, b: []const u8): bool {
    return siteCompareCI(a, b) == 0;
}

fn siteStartsWithCI(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return siteEqCI(s[0..prefix.len], prefix);
}

fn binarySearchCI(table: []const []const u8, key: []const u8): bool {
    let low: usize = 0;
    let high: usize = table.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cmp = siteCompareCI(key, table[mid]);
        if (cmp == 0) return true;
        if (cmp < 0) {
            high = mid;
        } else {
            low = mid + 1;
        }
    }
    return false;
}

pub fn isMultiSuffix(suffix: []const u8): bool {
    return binarySearchCI(MULTI_SUFFIXES[0..], suffix);
}

pub fn isWildcardSuffix(suffix: []const u8): bool {
    return binarySearchCI(WILDCARD_SUFFIXES[0..], suffix);
}

pub fn isExceptionRule(domain: []const u8): bool {
    return binarySearchCI(EXCEPTION_RULES[0..], domain);
}

/// Returns true if `host` is an IPv4 or IPv6 literal (with or without `[...]`).
pub fn isIpHost(host: []const u8): bool {
    if (host.len == 0) return false;
    if (host.len >= 2 && host[0] == '[' && host[host.len - 1] == ']') {
        return true;
    }
    let has_dots: bool = false;
    let only_digits_dots: bool = true;
    let i: usize = 0;
    while (i < host.len) : (i += 1) {
        const ch = host[i];
        if (ch == ':') return true;
        if (ch == '.') {
            has_dots = true;
        } else if (ch < '0' || ch > '9') {
            only_digits_dots = false;
        }
    }
    return only_digits_dots && has_dots;
}

fn trimHostDots(host: []const u8): []const u8 {
    let h = host;
    while (h.len > 0 && (h[0] == ' ' || h[0] == '\t')) {
        h = h[1..];
    }
    while (h.len > 0 && (h[h.len - 1] == ' ' || h[h.len - 1] == '\t')) {
        h = h[0 .. h.len - 1];
    }
    while (h.len > 0 && h[0] == '.') {
        h = h[1..];
    }
    while (h.len > 0 && h[h.len - 1] == '.') {
        h = h[0 .. h.len - 1];
    }
    return h;
}

fn joinTailLabels(labels: []const []const u8, count: usize, out: []u8): []const u8 {
    let len: usize = 0;
    let k: usize = labels.len - count;
    let first: bool = true;
    while (k < labels.len) : (k += 1) {
        const lab = labels[k];
        if (!first) {
            if (len < out.len) {
                out[len] = '.';
                len += 1;
            }
        }
        first = false;
        let l: usize = 0;
        while (l < lab.len) : (l += 1) {
            if (len < out.len) {
                out[len] = lab[l];
                len += 1;
            }
        }
    }
    return out[0..len];
}

fn splitHostLabels(host: []const u8, out_starts: []usize, out_lens: []usize): usize {
    if (host.len == 0) return 0;
    let count: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= host.len) : (i += 1) {
        if (i == host.len || host[i] == '.') {
            if (i > start) {
                if (count < out_starts.len) {
                    out_starts[count] = start;
                    out_lens[count] = i - start;
                    count += 1;
                }
            }
            start = i + 1;
        }
    }
    return count;
}

/// Evaluate the PSL public suffix label count for `labels` (applying exact, wildcard, and exception rules).
pub fn publicSuffixLength(labels: []const []const u8): usize {
    if (labels.len == 0) return 0;

    // 1. Check exception rules (`!rule`) — highest priority per PSL spec.
    //    If trailing `k` labels match `!rule`, the public suffix length is `k - 1`.
    let exc_max = if (labels.len < 4) labels.len else 4;
    let ek: usize = exc_max;
    while (ek >= 2) : (ek -= 1) {
        let buf: [128]u8 = [0; 128];
        const cand = joinTailLabels(labels, ek, buf[0..]);
        if (isExceptionRule(cand)) {
            return ek - 1;
        }
    }

    // 2. Default implicit PSL rule `*` matches 1 label.
    let best: usize = 1;

    // 3. Check exact multi-level suffixes (2..4 labels).
    const limit = if (labels.len < 4) labels.len else 4;
    let count: usize = 2;
    while (count <= limit) : (count += 1) {
        let buf: [128]u8 = [0; 128];
        const cand = joinTailLabels(labels, count, buf[0..]);
        if (isMultiSuffix(cand)) {
            if (count > best) {
                best = count;
            }
        }
    }

    // 4. Check wildcard rules (`*.base`): if trailing `k` labels match `base` and `labels.len >= k + 1`,
    //    then the wildcard matches `k + 1` labels.
    const wc_limit = if (labels.len < 4) (labels.len - 1) else 3;
    let wk: usize = 1;
    while (wk <= wc_limit) : (wk += 1) {
        let buf: [128]u8 = [0; 128];
        const base = joinTailLabels(labels, wk, buf[0..]);
        if (isWildcardSuffix(base)) {
            if (wk + 1 > best) {
                best = wk + 1;
            }
        }
    }

    return best;
}

/// Returns true if `domain` is a public suffix (e.g. `"com"`, `"co.uk"`, `"github.io"`, `"foo.ck"`).
/// Returns false for IP literals, registrable domains, and exception-rule domains like `"www.ck"`.
pub fn isPublicSuffix(domain: []const u8): bool {
    const h = trimHostDots(domain);
    if (h.len == 0) return false;
    if (isIpHost(h)) return false;

    let starts: [64]usize = [0; 64];
    let lens: [64]usize = [0; 64];
    const count = splitHostLabels(h, starts[0..], lens[0..]);
    if (count == 0) return false;
    if (count == 1) return true;

    let labels: [64][]const u8 = [""; 64];
    let i: usize = 0;
    while (i < count) : (i += 1) {
        labels[i] = h[starts[i] .. starts[i] + lens[i]];
    }

    const suffix_len = publicSuffixLength(labels[0..count]);
    return suffix_len == count;
}

/// Returns the public suffix slice of `host` (e.g. `"co.uk"` for `"www.bbc.co.uk"`, `"ck"` for `"www.ck"`).
/// Returns null for empty hosts or IP literals.
pub fn publicSuffix(host: []const u8): ([]const u8)? {
    const h = trimHostDots(host);
    if (h.len == 0 || isIpHost(h)) return null;

    let starts: [64]usize = [0; 64];
    let lens: [64]usize = [0; 64];
    const count = splitHostLabels(h, starts[0..], lens[0..]);
    if (count == 0) return null;

    let labels: [64][]const u8 = [""; 64];
    let i: usize = 0;
    while (i < count) : (i += 1) {
        labels[i] = h[starts[i] .. starts[i] + lens[i]];
    }

    const suffix_len = publicSuffixLength(labels[0..count]);
    if (suffix_len == 0 || suffix_len > count) return null;
    const start_idx = starts[count - suffix_len];
    return h[start_idx..];
}

/// Returns the registrable domain (eTLD+1) for `host` (e.g. `"bbc.co.uk"` for `"www.bbc.co.uk"`,
/// `"user.github.io"` for `"a.user.github.io"`, `"www.ck"` for `"sub.www.ck"`).
/// Returns null for IP literals, single-label hosts (`"localhost"`), and bare public suffixes (`"co.uk"`).
pub fn registrableDomain(host: []const u8): ([]const u8)? {
    const h = trimHostDots(host);
    if (h.len == 0 || isIpHost(h)) return null;

    let starts: [64]usize = [0; 64];
    let lens: [64]usize = [0; 64];
    const count = splitHostLabels(h, starts[0..], lens[0..]);
    if (count <= 1) return null;

    let labels: [64][]const u8 = [""; 64];
    let i: usize = 0;
    while (i < count) : (i += 1) {
        labels[i] = h[starts[i] .. starts[i] + lens[i]];
    }

    const suffix_len = publicSuffixLength(labels[0..count]);
    if (count <= suffix_len) return null;
    const reg_labels = suffix_len + 1;
    const start_idx = starts[count - reg_labels];
    return h[start_idx..];
}

/// Returns the registrable-site key for `host`: eTLD+1 when available, otherwise `host` itself
/// (matching Chromium / WHATWG site semantics for IP literals, `localhost`, and bare public suffixes).
pub fn siteKey(host: []const u8): []const u8 {
    const h = trimHostDots(host);
    if (h.len == 0 || isIpHost(h)) return h;
    return registrableDomain(h) ?? h;
}

/// Compares two hostnames using registrable-domain (eTLD+1) site semantics (ASCII case-insensitive).
pub fn sameSiteHosts(host_a: []const u8, host_b: []const u8): bool {
    const a = trimHostDots(host_a);
    const b = trimHostDots(host_b);
    if (a.len == 0 || b.len == 0) return false;
    if (isIpHost(a) || isIpHost(b)) {
        return siteEqCI(a, b);
    }
    return siteEqCI(siteKey(a), siteKey(b));
}

struct ParsedSiteUrl {
    scheme: []const u8,
    host: []const u8,
    is_file: bool,
    ok: bool,
}

fn parseUrlForSite(url_str: []const u8): ParsedSiteUrl {
    let s = url_str;
    // Unwrap `blob:` up to 4 levels
    let depth: usize = 0;
    while (depth < 4 && siteStartsWithCI(s, "blob:")) : (depth += 1) {
        s = s[5..];
    }

    let scheme: []const u8 = "";
    let rest: []const u8 = "";
    let is_file: bool = false;

    if (siteStartsWithCI(s, "https://")) {
        scheme = "https";
        rest = s[8..];
    } else if (siteStartsWithCI(s, "http://")) {
        scheme = "http";
        rest = s[7..];
    } else if (siteStartsWithCI(s, "wss://")) {
        scheme = "https";
        rest = s[6..];
    } else if (siteStartsWithCI(s, "ws://")) {
        scheme = "http";
        rest = s[5..];
    } else if (siteStartsWithCI(s, "ftp://")) {
        scheme = "ftp";
        rest = s[6..];
    } else if (siteStartsWithCI(s, "file://")) {
        scheme = "file";
        rest = s[7..];
        is_file = true;
    } else {
        return ParsedSiteUrl{ scheme: "", host: "", is_file: false, ok: false };
    }

    // Extract authority up to '/', '?', '#'
    let auth_end: usize = 0;
    while (auth_end < rest.len) : (auth_end += 1) {
        const c = rest[auth_end];
        if (c == '/' || c == '?' || c == '#') break;
    }
    const authority = rest[0..auth_end];
    if (authority.len == 0) {
        if (is_file) {
            return ParsedSiteUrl{ scheme: "file", host: "", is_file: true, ok: true };
        }
        return ParsedSiteUrl{ scheme: "", host: "", is_file: false, ok: false };
    }

    // Strip userinfo (`user:pass@`)
    let host_part = authority;
    let last_at: usize? = null;
    let i: usize = 0;
    while (i < authority.len) : (i += 1) {
        if (authority[i] == '@') last_at = i;
    }
    if (last_at != null) {
        host_part = authority[last_at.? + 1 ..];
    }
    if (host_part.len == 0) {
        return ParsedSiteUrl{ scheme: "", host: "", is_file: false, ok: false };
    }

    // Strip port
    let hostname = host_part;
    if (host_part[0] == '[') {
        let j: usize = 1;
        while (j < host_part.len) : (j += 1) {
            if (host_part[j] == ']') {
                hostname = host_part[0 .. j + 1];
                break;
            }
        }
    } else {
        let j: usize = 0;
        while (j < host_part.len) : (j += 1) {
            if (host_part[j] == ':') {
                hostname = host_part[0..j];
                break;
            }
        }
    }
    if (hostname.len == 0) {
        return ParsedSiteUrl{ scheme: "", host: "", is_file: false, ok: false };
    }

    return ParsedSiteUrl{
        scheme: scheme,
        host: trimHostDots(hostname),
        is_file: is_file,
        ok: true,
    };
}

/// Computes the serialized schemeful site (e.g. `"https://example.com"`) into `out_buf`.
/// Normalizes `ws://` -> `http://`, `wss://` -> `https://`, unwraps `blob:`, and lowercases ASCII.
/// Returns null for opaque origins (e.g. `data:`, `about:`) or insufficient buffer capacity.
pub fn schemefulSite(url_str: []const u8, out_buf: []u8): ([]const u8)? {
    const parsed = parseUrlForSite(url_str);
    if (!parsed.ok) return null;

    const site = if (parsed.host.len > 0) siteKey(parsed.host) else "";
    const total_len = parsed.scheme.len + 3 + site.len;
    if (total_len > out_buf.len) return null;

    let p: usize = 0;
    let i: usize = 0;
    while (i < parsed.scheme.len) : (i += 1) {
        out_buf[p] = parsed.scheme[i];
        p += 1;
    }
    out_buf[p] = ':';
    out_buf[p + 1] = '/';
    out_buf[p + 2] = '/';
    p += 3;

    i = 0;
    while (i < site.len) : (i += 1) {
        out_buf[p] = siteToLowerAscii(site[i]);
        p += 1;
    }
    return out_buf[0..p];
}

/// Compares two URL strings using browser SameSite semantics.
/// When `schemeful` is true, both scheme (`ws`==`http`, `wss`==`https`) and registrable site must match.
/// When `schemeful` is false, only the registrable site must match.
pub fn sameSite(url_a: []const u8, url_b: []const u8, schemeful: bool): bool {
    const a = parseUrlForSite(url_a);
    if (!a.ok) return false;
    const b = parseUrlForSite(url_b);
    if (!b.ok) return false;

    if (schemeful && !siteEqCI(a.scheme, b.scheme)) {
        return false;
    }
    if (a.is_file && b.is_file) {
        return siteEqCI(a.host, b.host);
    }
    if (a.is_file || b.is_file) {
        return false;
    }
    return sameSiteHosts(a.host, b.host);
}

/// Schemeful SameSite check (modern browser default: scheme + eTLD+1 must match).
pub fn isSameSite(url_a: []const u8, url_b: []const u8): bool {
    return sameSite(url_a, url_b, true);
}

/// Schemeless SameSite check (eTLD+1 must match, ignoring http vs https).
pub fn isSameSiteSchemeless(url_a: []const u8, url_b: []const u8): bool {
    return sameSite(url_a, url_b, false);
}

/// Cross-site boundary check (`!isSameSite(url_a, url_b)`).
pub fn isCrossSite(url_a: []const u8, url_b: []const u8): bool {
    return !isSameSite(url_a, url_b);
}
