// Source: crates.io/mime v0.3.17 (https://github.com/hyperium/mime)
// 1:1 CP port of hyperium/mime v0.3.17 macros (`byte_map!`, `names!`, `mimes!`,
// `mime_constant!`, `mime_constant_test!`), `@cfg(...)` gates, `MimeName`, `MimeConst`,
// `MimeFromStrError`, RFC 7230 token lookup table, and standard MIME constants.

/// # Mime
///
/// Mime is now Media Type, technically, but `Mime` is more immediately
/// understandable, so the main constant representation here is `MimeConst`.
///
/// ## What is Mime?
///
/// Example mime string: `text/plain`
///
/// ## Migrated Rust `macro_rules!` Definitions (5/5)
///
/// 1. `byte_map!` (`parse.rs`) -> `buildTokenByteMap` / `MIME_TOKEN_MAP` (256-byte RFC 7230 tchar table)
/// 2. `names!` (`lib.rs`) -> `makeMimeName` + 38 standard `MIME_*` `MimeName` constants
/// 3. `mimes!` (`lib.rs`) -> `MimeAtom` enum + 32 standard `MIME_*` `MimeConst` constants
/// 4. `mime_constant!` (`lib.rs`) -> `defineMimeConstant` / `defineMimeConstantWithPlus` / `defineMimeConstantUtf8`
/// 5. `mime_constant_test!` (`lib.rs`) -> `@cfg(FEATURE_MIME_TEST) validateMimeConstant`

// ============================================================================
// Compile-Time Feature Gates (Mirroring Rust `#[cfg(test)]` in mime-0.3.17)
// ============================================================================

/// Compile-time feature flag mirroring `#[cfg(test)]` in `mime-0.3.17/src/lib.rs`
/// (gates `hasParams`, `validateMimeConstant`, and `verifyAllMimeConstants`).
pub const FEATURE_MIME_TEST: bool = true;

// ============================================================================
// Migrated Rust `macro_rules! byte_map!` (`mime-0.3.17/src/parse.rs`)
// ============================================================================

/// Converts a 256-entry `u8` flag array into a `[256]bool` lookup table at
/// compile time.
///
/// Migrated from Rust `macro_rules! byte_map!` in `mime-0.3.17/src/parse.rs`:
/// `token = 1*tchar` where
/// `tchar = "!" / "#" / "$" / "%" / "&" / "'" / "*" / "+" / "-" / "." /`
/// `        "^" / "_" / "`" / "|" / "~" / DIGIT / ALPHA`.
pub fn buildTokenByteMap(flags: [256]u8): [256]bool {
    let out: [256]bool = @splat(false);
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        out[i] = flags[i] != 0;
    }
    return out;
}

/// 256-byte RFC 7230/2045 HTTP token character (`tchar`) lookup table.
///
/// Generated via `buildTokenByteMap` (1:1 port of `byte_map!` + `TOKEN_MAP`
/// in `mime-0.3.17/src/parse.rs`).
pub const MIME_TOKEN_MAP: [256]bool = buildTokenByteMap([
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 0, 1, 1, 1, 1, 1, 0, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0,
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
]);

/// Returns `true` if `c` is a valid RFC 7230 token character (`tchar`).
pub fn isTokenByte(c: u8): bool {
    return MIME_TOKEN_MAP[c as usize];
}

/// Returns `true` if `c` is a valid restricted quoted-string byte (`c > 31 && c != 127`).
pub fn isRestrictedQuotedChar(c: u8): bool {
    return c > 31 && c != 127;
}

/// ASCII case-insensitive byte slice equality helper (`eq_ascii` from `mime-0.3.17/src/lib.rs`).
pub fn eqAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

// ============================================================================
// Core Types (`MimeName`, `MimeFromStrError`, `MimeAtom`, `MimeParamSource`, `MimeConst`)
// ============================================================================

/// Error kind returned when parsing a `Mime` from a string (`parse::ParseError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MimeParseErrorKind {
    MissingSlash,
    MissingEqual,
    MissingQuote,
    InvalidToken,
    InvalidRange,
}

/// An error when parsing a `Mime` from a string (`mime::FromStrError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MimeFromStrError {
    /// Underlying parse error classification.
    pub kind: MimeParseErrorKind;
    /// Byte offset where parsing failed.
    pub pos: usize;

    /// Returns the human-readable error description (`Error::description`).
    pub fn description(): []const u8 {
        return "mime parse error";
    }
}

/// A section of a `Mime`.
///
/// For instance, for the Mime `image/svg+xml`, it contains 3 `MimeName`s:
/// `image`, `svg`, and `xml`.
///
/// In most cases, `MimeName`s are compared ignoring ASCII case.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MimeName {
    /// Underlying string slice for this name segment.
    pub source: []const u8;
    /// Whether comparisons ignore ASCII case (`true` for standard names).
    pub insensitive: bool;

    /// Get the value of this `MimeName` as a string slice (`Name::as_str`).
    pub fn asStr(): []const u8 {
        return _.source;
    }

    /// Compare this `MimeName` against a string slice, respecting case sensitivity.
    pub fn eqStr(other: []const u8): bool {
        if (_.insensitive) {
            return eqAsciiIgnoreCase(_.source, other);
        }
        return eqBytes(_.source, other);
    }

    /// Compare two `MimeName` values, respecting case sensitivity.
    pub fn eqName(other: MimeName): bool {
        if (_.insensitive && other.insensitive) {
            return eqAsciiIgnoreCase(_.source, other.source);
        }
        return eqBytes(_.source, other.source);
    }
}

fn eqBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

/// Internal parameter source tag for compile-time `MimeConst` values.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MimeParamSource {
    /// No parameters attached.
    None,
    /// Standard `; charset=utf-8` parameter starting at `semicolon_pos`.
    Utf8,
}

/// Atom identifier enum generated by `mimes!` (`mime-0.3.17/src/lib.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MimeAtom {
    Dynamic,
    StarStar,
    TextStar,
    TextPlain,
    TextPlainUtf8,
    TextHtml,
    TextHtmlUtf8,
    TextCss,
    TextCssUtf8,
    TextJavascript,
    TextXml,
    TextEventStream,
    TextCsv,
    TextCsvUtf8,
    TextTabSeparatedValues,
    TextTabSeparatedValuesUtf8,
    TextVcard,
    ImageStar,
    ImageJpeg,
    ImageGif,
    ImagePng,
    ImageBmp,
    ImageSvg,
    FontWoff,
    FontWoff2,
    ApplicationJson,
    ApplicationJavascript,
    ApplicationJavascriptUtf8,
    ApplicationWwwFormUrlencoded,
    ApplicationOctetStream,
    ApplicationMsgpack,
    ApplicationPdf,
    MultipartFormData,
}

/// Trait providing WHATWG MIME essence and structured component inspection.
pub trait MimeEssence {
    /// Return the Mime's ["essence"](https://mimesniff.spec.whatwg.org/#mime-type-essence)
    /// (`type/subtype` without parameters).
    fn essenceStr(): []const u8;
    /// Return the full canonical string representation (`AsRef<str>`).
    fn asStr(): []const u8;
}

/// A compile-time constant parsed MIME / Media Type (`mime::Mime` atom).
///
/// Mirrors `mime-0.3.17/src/lib.rs`'s `Mime` struct with precomputed `slash`,
/// optional `plus`, and optional `; charset=utf-8` `semicolon` offsets for
/// zero-allocation O(1) inspection.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MimeConst {
    /// Pre-assigned atom identifier for fast equality checks.
    pub atom: MimeAtom;
    /// Canonical MIME string literal (e.g. `"text/plain; charset=utf-8"`).
    pub source: []const u8;
    /// Byte index of the `/` delimiter separating type and subtype.
    pub slash: usize;
    /// Optional byte index of the `+` delimiter separating subtype and structured suffix.
    pub plus: usize?;
    /// Parameter classification (`None` or `Utf8`).
    pub param_kind: MimeParamSource;
    /// Byte index of `;` when `param_kind == .Utf8` (`null` otherwise).
    pub semicolon: usize?;

    /// Get the top-level media type for this `MimeConst` (`Mime::type_`).
    pub fn typeName(): MimeName {
        return MimeName{
            source: _.source[0.._.slash],
            insensitive: true,
        };
    }

    /// Get the subtype of this `MimeConst` (`Mime::subtype`).
    pub fn subtypeName(): MimeName {
        let end = _.source.len;
        if (p := _.plus) {
            end = p;
        } else if (sc := _.semicolon) {
            end = sc;
        }
        return MimeName{
            source: _.source[_.slash + 1..end],
            insensitive: true,
        };
    }

    /// Get an optional `+suffix` for this `MimeConst` (`Mime::suffix`).
    pub fn suffixName(): MimeName? {
        if (p := _.plus) {
            const end = _.semicolon ?? _.source.len;
            return MimeName{
                source: _.source[p + 1..end],
                insensitive: true,
            };
        }
        return null;
    }

    /// Look up a parameter by name (`Mime::get_param`).
    pub fn getParam(attr: []const u8): MimeName? {
        if (_.param_kind == .Utf8 && eqAsciiIgnoreCase(attr, "charset")) {
            return MIME_UTF_8;
        }
        return null;
    }

    /// Return the numeric atom discriminant (`Mime::atom`).
    pub fn atomId(): u8 {
        return @intFromEnum(_.atom);
    }

    /// Returns `true` if this `MimeConst` carries parameters.
    ///
    /// Mirrors `#[cfg(test)] fn has_params(&self) -> bool` in `mime-0.3.17/src/lib.rs:231`.
    @cfg(FEATURE_MIME_TEST)
    pub fn hasParams(): bool {
        return _.param_kind != .None;
    }
}

impl MimeEssence for MimeConst {
    /// Return a slice of the Mime's ["essence"](https://mimesniff.spec.whatwg.org/#mime-type-essence).
    pub fn essenceStr(): []const u8 {
        const end = _.semicolon ?? _.source.len;
        return _.source[0..end];
    }

    /// Return the full canonical string slice of this `MimeConst`.
    pub fn asStr(): []const u8 {
        return _.source;
    }
}

// ============================================================================
// Migrated Rust `macro_rules! names!` (`mime-0.3.17/src/lib.rs:575`)
// ============================================================================

/// Comptime builder replacing Rust `macro_rules! names!`.
pub fn makeMimeName(source: []const u8): MimeName {
    return MimeName{
        source: source,
        insensitive: true,
    };
}

/// `*`
pub const MIME_STAR: MimeName = makeMimeName("*");

/// `text`
pub const MIME_TEXT: MimeName = makeMimeName("text");
/// `image`
pub const MIME_IMAGE: MimeName = makeMimeName("image");
/// `audio`
pub const MIME_AUDIO: MimeName = makeMimeName("audio");
/// `video`
pub const MIME_VIDEO: MimeName = makeMimeName("video");
/// `application`
pub const MIME_APPLICATION: MimeName = makeMimeName("application");
/// `multipart`
pub const MIME_MULTIPART: MimeName = makeMimeName("multipart");
/// `message`
pub const MIME_MESSAGE: MimeName = makeMimeName("message");
/// `model`
pub const MIME_MODEL: MimeName = makeMimeName("model");
/// `font`
pub const MIME_FONT: MimeName = makeMimeName("font");

// common text/*
/// `plain`
pub const MIME_PLAIN: MimeName = makeMimeName("plain");
/// `html`
pub const MIME_HTML: MimeName = makeMimeName("html");
/// `xml`
pub const MIME_XML: MimeName = makeMimeName("xml");
/// `javascript`
pub const MIME_JAVASCRIPT: MimeName = makeMimeName("javascript");
/// `css`
pub const MIME_CSS: MimeName = makeMimeName("css");
/// `csv`
pub const MIME_CSV: MimeName = makeMimeName("csv");
/// `event-stream`
pub const MIME_EVENT_STREAM: MimeName = makeMimeName("event-stream");
/// `vcard`
pub const MIME_VCARD: MimeName = makeMimeName("vcard");

// common application/*
/// `json`
pub const MIME_JSON: MimeName = makeMimeName("json");
/// `x-www-form-urlencoded`
pub const MIME_WWW_FORM_URLENCODED: MimeName = makeMimeName("x-www-form-urlencoded");
/// `msgpack`
pub const MIME_MSGPACK: MimeName = makeMimeName("msgpack");
/// `octet-stream`
pub const MIME_OCTET_STREAM: MimeName = makeMimeName("octet-stream");
/// `pdf`
pub const MIME_PDF: MimeName = makeMimeName("pdf");

// common font/*
/// `woff`
pub const MIME_WOFF: MimeName = makeMimeName("woff");
/// `woff2`
pub const MIME_WOFF2: MimeName = makeMimeName("woff2");

// multipart/*
/// `form-data`
pub const MIME_FORM_DATA: MimeName = makeMimeName("form-data");

// common image/*
/// `bmp`
pub const MIME_BMP: MimeName = makeMimeName("bmp");
/// `gif`
pub const MIME_GIF: MimeName = makeMimeName("gif");
/// `jpeg`
pub const MIME_JPEG: MimeName = makeMimeName("jpeg");
/// `png`
pub const MIME_PNG: MimeName = makeMimeName("png");
/// `svg`
pub const MIME_SVG: MimeName = makeMimeName("svg");

// audio/*
/// `basic`
pub const MIME_BASIC: MimeName = makeMimeName("basic");
/// `mpeg`
pub const MIME_MPEG: MimeName = makeMimeName("mpeg");
/// `mp4`
pub const MIME_MP4: MimeName = makeMimeName("mp4");
/// `ogg`
pub const MIME_OGG: MimeName = makeMimeName("ogg");

// parameters
/// `charset`
pub const MIME_CHARSET: MimeName = makeMimeName("charset");
/// `boundary`
pub const MIME_BOUNDARY: MimeName = makeMimeName("boundary");
/// `utf-8`
pub const MIME_UTF_8: MimeName = makeMimeName("utf-8");

// ============================================================================
// Migrated Rust `macro_rules! mime_constant!` & `mimes!` (`mime-0.3.17/src/lib.rs:652-707`)
// ============================================================================

/// Comptime builder replacing `mime_constant!($id, $src, $slash)` (no suffix, no params).
pub fn defineMimeConstant(atom: MimeAtom, source: []const u8, slash: usize): MimeConst {
    return MimeConst{
        atom: atom,
        source: source,
        slash: slash,
        plus: null,
        param_kind: .None,
        semicolon: null,
    };
}

/// Comptime builder replacing `mime_constant!($id, $src, $slash, Some($plus))`.
pub fn defineMimeConstantWithPlus(atom: MimeAtom, source: []const u8, slash: usize, plus: usize): MimeConst {
    return MimeConst{
        atom: atom,
        source: source,
        slash: slash,
        plus: plus,
        param_kind: .None,
        semicolon: null,
    };
}

/// Comptime builder replacing `mime_constant!($id, $src, $slash, None, $semicolon)` (UTF-8 charset).
pub fn defineMimeConstantUtf8(atom: MimeAtom, source: []const u8, slash: usize, semicolon: usize): MimeConst {
    return MimeConst{
        atom: atom,
        source: source,
        slash: slash,
        plus: null,
        param_kind: .Utf8,
        semicolon: semicolon,
    };
}

/// `*/*`
pub const MIME_STAR_STAR: MimeConst = defineMimeConstant(.StarStar, "*/*", 1);

/// `text/*`
pub const MIME_TEXT_STAR: MimeConst = defineMimeConstant(.TextStar, "text/*", 4);
/// `text/plain`
pub const MIME_TEXT_PLAIN: MimeConst = defineMimeConstant(.TextPlain, "text/plain", 4);
/// `text/plain; charset=utf-8`
pub const MIME_TEXT_PLAIN_UTF_8: MimeConst = defineMimeConstantUtf8(.TextPlainUtf8, "text/plain; charset=utf-8", 4, 10);
/// `text/html`
pub const MIME_TEXT_HTML: MimeConst = defineMimeConstant(.TextHtml, "text/html", 4);
/// `text/html; charset=utf-8`
pub const MIME_TEXT_HTML_UTF_8: MimeConst = defineMimeConstantUtf8(.TextHtmlUtf8, "text/html; charset=utf-8", 4, 9);
/// `text/css`
pub const MIME_TEXT_CSS: MimeConst = defineMimeConstant(.TextCss, "text/css", 4);
/// `text/css; charset=utf-8`
pub const MIME_TEXT_CSS_UTF_8: MimeConst = defineMimeConstantUtf8(.TextCssUtf8, "text/css; charset=utf-8", 4, 8);
/// `text/javascript`
pub const MIME_TEXT_JAVASCRIPT: MimeConst = defineMimeConstant(.TextJavascript, "text/javascript", 4);
/// `text/xml`
pub const MIME_TEXT_XML: MimeConst = defineMimeConstant(.TextXml, "text/xml", 4);
/// `text/event-stream`
pub const MIME_TEXT_EVENT_STREAM: MimeConst = defineMimeConstant(.TextEventStream, "text/event-stream", 4);
/// `text/csv`
pub const MIME_TEXT_CSV: MimeConst = defineMimeConstant(.TextCsv, "text/csv", 4);
/// `text/csv; charset=utf-8`
pub const MIME_TEXT_CSV_UTF_8: MimeConst = defineMimeConstantUtf8(.TextCsvUtf8, "text/csv; charset=utf-8", 4, 8);
/// `text/tab-separated-values`
pub const MIME_TEXT_TAB_SEPARATED_VALUES: MimeConst = defineMimeConstant(.TextTabSeparatedValues, "text/tab-separated-values", 4);
/// `text/tab-separated-values; charset=utf-8`
pub const MIME_TEXT_TAB_SEPARATED_VALUES_UTF_8: MimeConst = defineMimeConstantUtf8(.TextTabSeparatedValuesUtf8, "text/tab-separated-values; charset=utf-8", 4, 25);
/// `text/vcard`
pub const MIME_TEXT_VCARD: MimeConst = defineMimeConstant(.TextVcard, "text/vcard", 4);

/// `image/*`
pub const MIME_IMAGE_STAR: MimeConst = defineMimeConstant(.ImageStar, "image/*", 5);
/// `image/jpeg`
pub const MIME_IMAGE_JPEG: MimeConst = defineMimeConstant(.ImageJpeg, "image/jpeg", 5);
/// `image/gif`
pub const MIME_IMAGE_GIF: MimeConst = defineMimeConstant(.ImageGif, "image/gif", 5);
/// `image/png`
pub const MIME_IMAGE_PNG: MimeConst = defineMimeConstant(.ImagePng, "image/png", 5);
/// `image/bmp`
pub const MIME_IMAGE_BMP: MimeConst = defineMimeConstant(.ImageBmp, "image/bmp", 5);
/// `image/svg+xml`
pub const MIME_IMAGE_SVG: MimeConst = defineMimeConstantWithPlus(.ImageSvg, "image/svg+xml", 5, 9);

/// `font/woff`
pub const MIME_FONT_WOFF: MimeConst = defineMimeConstant(.FontWoff, "font/woff", 4);
/// `font/woff2`
pub const MIME_FONT_WOFF2: MimeConst = defineMimeConstant(.FontWoff2, "font/woff2", 4);

/// `application/json`
pub const MIME_APPLICATION_JSON: MimeConst = defineMimeConstant(.ApplicationJson, "application/json", 11);
/// `application/javascript`
pub const MIME_APPLICATION_JAVASCRIPT: MimeConst = defineMimeConstant(.ApplicationJavascript, "application/javascript", 11);
/// `application/javascript; charset=utf-8`
pub const MIME_APPLICATION_JAVASCRIPT_UTF_8: MimeConst = defineMimeConstantUtf8(.ApplicationJavascriptUtf8, "application/javascript; charset=utf-8", 11, 22);
/// `application/x-www-form-urlencoded`
pub const MIME_APPLICATION_WWW_FORM_URLENCODED: MimeConst = defineMimeConstant(.ApplicationWwwFormUrlencoded, "application/x-www-form-urlencoded", 11);
/// `application/octet-stream`
pub const MIME_APPLICATION_OCTET_STREAM: MimeConst = defineMimeConstant(.ApplicationOctetStream, "application/octet-stream", 11);
/// `application/msgpack`
pub const MIME_APPLICATION_MSGPACK: MimeConst = defineMimeConstant(.ApplicationMsgpack, "application/msgpack", 11);
/// `application/pdf`
pub const MIME_APPLICATION_PDF: MimeConst = defineMimeConstant(.ApplicationPdf, "application/pdf", 11);

/// `multipart/form-data`
pub const MIME_MULTIPART_FORM_DATA: MimeConst = defineMimeConstant(.MultipartFormData, "multipart/form-data", 9);

// ============================================================================
// Migrated Rust `#[cfg(test)] macro_rules! mime_constant_test!` (`mime-0.3.17/src/lib.rs:710`)
// ============================================================================

/// Validates the internal offset invariants of a `MimeConst` (`slash`, `plus`,
/// and `; charset=utf-8` `semicolon`).
///
/// Migrated from `#[cfg(test)] macro_rules! mime_constant_test!` in
/// `mime-0.3.17/src/lib.rs:710-743`.
@cfg(FEATURE_MIME_TEST)
pub fn validateMimeConstant(m: MimeConst): bool {
    if (m.slash >= m.source.len) return false;
    if (m.source[m.slash] != '/') return false;

    if (p := m.plus) {
        if (p >= m.source.len || m.source[p] != '+') return false;
    } else {
        let i: usize = 0;
        while (i < m.source.len) : (i += 1) {
            if (m.source[i] == '+') return false;
        }
    }

    if (m.param_kind == .Utf8) {
        if (sc := m.semicolon) {
            if (sc >= m.source.len || m.source[sc] != ';') return false;
            if (!eqBytes(m.source[sc..], "; charset=utf-8")) return false;
        } else {
            return false;
        }
    } else {
        let i: usize = 0;
        while (i < m.source.len) : (i += 1) {
            if (m.source[i] == ';') return false;
        }
    }
    return true;
}

/// Verifies all 32 standard `MIME_*` constants against `validateMimeConstant`.
///
/// Mirrors `#[cfg(test)] mod tests` / `test_mimes_macro_consts` in `mime-0.3.17/src/lib.rs:791`.
@cfg(FEATURE_MIME_TEST)
pub fn verifyAllMimeConstants(): bool {
    const all: [32]MimeConst = [
        MIME_STAR_STAR,
        MIME_TEXT_STAR,
        MIME_TEXT_PLAIN,
        MIME_TEXT_PLAIN_UTF_8,
        MIME_TEXT_HTML,
        MIME_TEXT_HTML_UTF_8,
        MIME_TEXT_CSS,
        MIME_TEXT_CSS_UTF_8,
        MIME_TEXT_JAVASCRIPT,
        MIME_TEXT_XML,
        MIME_TEXT_EVENT_STREAM,
        MIME_TEXT_CSV,
        MIME_TEXT_CSV_UTF_8,
        MIME_TEXT_TAB_SEPARATED_VALUES,
        MIME_TEXT_TAB_SEPARATED_VALUES_UTF_8,
        MIME_TEXT_VCARD,
        MIME_IMAGE_STAR,
        MIME_IMAGE_JPEG,
        MIME_IMAGE_GIF,
        MIME_IMAGE_PNG,
        MIME_IMAGE_BMP,
        MIME_IMAGE_SVG,
        MIME_FONT_WOFF,
        MIME_FONT_WOFF2,
        MIME_APPLICATION_JSON,
        MIME_APPLICATION_JAVASCRIPT,
        MIME_APPLICATION_JAVASCRIPT_UTF_8,
        MIME_APPLICATION_WWW_FORM_URLENCODED,
        MIME_APPLICATION_OCTET_STREAM,
        MIME_APPLICATION_MSGPACK,
        MIME_APPLICATION_PDF,
        MIME_MULTIPART_FORM_DATA,
    ];
    let i: usize = 0;
    while (i < all.len) : (i += 1) {
        if (!validateMimeConstant(all[i])) return false;
        if ((all[i].atomId() as usize) != i + 1) return false;
    }
    return true;
}
