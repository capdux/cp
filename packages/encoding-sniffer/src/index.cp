// Source: npm/encoding-sniffer@1.0.2 (https://github.com/fb55/encoding-sniffer, MIT) | Upstream LOC: 1237 -> CP LOC: 1397 (112.9%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

// https://html.spec.whatwg.org/multipage/syntax.html#prescan-a-byte-stream-to-determine-its-encoding

/// Internal state machine states for the incremental HTML encoding sniffer.
const State = enum {
    // Before anything starts; can be any of BOM, UTF-16 XML declarations or meta tags
    Begin,
    // Inside of a BOM
    BOM16BE,
    BOM16LE,
    BOM8,
    // XML prefix
    UTF16LE_XML_PREFIX,
    BeginLT,
    UTF16BE_XML_PREFIX,
    // Waiting for opening `<`
    BeforeTag,
    // After the opening `<`
    BeforeTagName,
    // After `</`
    BeforeCloseTagName,
    // Beginning of a comment
    CommentStart,
    // End of a comment
    CommentEnd,
    // A tag name that could be `meta`
    TagNameMeta,
    // A tag name that is not `meta`
    TagNameOther,
    // XML declaration
    XMLDeclaration,
    XMLDeclarationBeforeEncoding,
    XMLDeclarationAfterEncoding,
    XMLDeclarationBeforeValue,
    XMLDeclarationValue,
    // Anything that looks like a tag, but doesn't fit in the above categories
    WeirdTag,

    BeforeAttribute,

    // Attributes in meta tag — we care about: http-equiv, content-type, content, charset
    MetaAttribHttpEquiv,
    // The value has to be `content-type`
    MetaAttribHttpEquivValue,
    MetaAttribC,
    MetaAttribContent,
    MetaAttribCharset,
    // Waiting for whitespace
    MetaAttribAfterName,
    MetaContentValueQuotedBeforeEncoding,
    MetaContentValueQuotedAfterEncoding,
    MetaContentValueQuotedBeforeValue,
    MetaContentValueQuotedValueQuoted,
    MetaContentValueQuotedValueUnquoted,
    MetaContentValueUnquotedBeforeEncoding,
    MetaContentValueUnquotedBeforeValue,
    MetaContentValueUnquotedValueQuoted,
    MetaContentValueUnquotedValueUnquoted,

    AnyAttribName,
    // After the name of an attribute, before the equals sign
    AfterAttributeName,
    // After `=`
    BeforeAttributeValue,
    AttributeValueQuoted,
    AttributeValueUnquoted,
};

/// Source used to determine the final sniffed encoding.
/// Mirrors `ResultType` from `encoding-sniffer@1.0.2`.
pub const ResultType = enum(u8) {
    // Byte order mark
    BOM = 0,
    // User- or transport layer-defined
    PASSED = 1,
    // XML prefixes
    XML_PREFIX = 2,
    // Meta tag
    META_TAG = 3,
    // XML encoding
    XML_ENCODING = 4,
    // Default
    DEFAULT = 5,
};

const AttribType = enum {
    None,
    HttpEquiv,
    Content,
    Charset,
};

/// ASCII byte constants used by the sniffer state machine.
pub const Chars = struct {
    pub const NIL: u8 = 0x00;
    pub const TAB: u8 = 0x09;
    pub const LF: u8 = 0x0a;
    pub const CR: u8 = 0x0d;
    pub const SPACE: u8 = 0x20;
    pub const EXCLAMATION: u8 = 0x21;
    pub const DQUOTE: u8 = 0x22;
    pub const SQUOTE: u8 = 0x27;
    pub const DASH: u8 = 0x2d;
    pub const SLASH: u8 = 0x2f;
    pub const SEMICOLON: u8 = 0x3b;
    pub const LT: u8 = 0x3c;
    pub const EQUALS: u8 = 0x3d;
    pub const GT: u8 = 0x3e;
    pub const QUESTION: u8 = 0x3f;
    pub const UpperA: u8 = 0x41;
    pub const UpperZ: u8 = 0x5a;
    pub const LowerA: u8 = 0x61;
    pub const LowerZ: u8 = 0x7a;
};

/// Byte sequences used while sniffing and parsing metadata.
/// Mirrors `STRINGS` from `encoding-sniffer@1.0.2`.
pub const STRINGS = struct {
    pub const UTF8_BOM: [3]u8 = [3]u8{ 0xef, 0xbb, 0xbf };
    pub const UTF16LE_BOM: [2]u8 = [2]u8{ 0xff, 0xfe };
    pub const UTF16BE_BOM: [2]u8 = [2]u8{ 0xfe, 0xff };
    pub const UTF16LE_XML_PREFIX: [6]u8 = [6]u8{ 0x3c, 0x00, 0x3f, 0x00, 0x78, 0x00 };
    pub const UTF16BE_XML_PREFIX: [6]u8 = [6]u8{ 0x00, 0x3c, 0x00, 0x3f, 0x00, 0x78 };
    pub const XML_DECLARATION: []const u8 = "<?xml";
    pub const ENCODING: []const u8 = "encoding";
    pub const META: []const u8 = "meta";
    pub const HTTP_EQUIV: []const u8 = "http-equiv";
    pub const CONTENT: []const u8 = "content";
    pub const CONTENT_TYPE: []const u8 = "content-type";
    pub const CHARSET: []const u8 = "charset";
    pub const COMMENT_START: []const u8 = "<!--";
    pub const COMMENT_END: []const u8 = "-->";
};

fn isSpaceCharacter(c: u8): bool {
    return c == Chars.SPACE || c == Chars.LF || c == Chars.CR || c == Chars.TAB;
}

fn isEndOfUnquotedAttributeValue(c: u8): bool {
    return c == Chars.SPACE || c == Chars.LF || c == Chars.CR || c == Chars.TAB || c == Chars.GT;
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= Chars.UpperA && c <= Chars.UpperZ) || (c >= Chars.LowerA && c <= Chars.LowerZ);
}

fn isQuote(c: u8): bool {
    return c == Chars.DQUOTE || c == Chars.SQUOTE;
}

fn toLowerAsciiByte(c: u8): u8 {
    return if (c >= 0x41 && c <= 0x5a) (c | 0x20) else c;
}

const LabelEntry = struct {
    label: []const u8,
    name: []const u8,
};

/// WHATWG Encoding Standard label-to-canonical-name mapping table.
/// https://encoding.spec.whatwg.org/#names-and-labels
const LABEL_TABLE: []const LabelEntry = &[
    // UTF-8
    LabelEntry { label: "unicode-1-1-utf-8", name: "UTF-8" },
    LabelEntry { label: "unicode11utf8", name: "UTF-8" },
    LabelEntry { label: "unicode20utf8", name: "UTF-8" },
    LabelEntry { label: "utf-8", name: "UTF-8" },
    LabelEntry { label: "utf8", name: "UTF-8" },
    LabelEntry { label: "x-unicode20utf8", name: "UTF-8" },
    // IBM866
    LabelEntry { label: "866", name: "IBM866" },
    LabelEntry { label: "cp866", name: "IBM866" },
    LabelEntry { label: "csibm866", name: "IBM866" },
    LabelEntry { label: "ibm866", name: "IBM866" },
    // ISO-8859-2
    LabelEntry { label: "csisolatin2", name: "ISO-8859-2" },
    LabelEntry { label: "iso-8859-2", name: "ISO-8859-2" },
    LabelEntry { label: "iso-ir-101", name: "ISO-8859-2" },
    LabelEntry { label: "iso8859-2", name: "ISO-8859-2" },
    LabelEntry { label: "iso88592", name: "ISO-8859-2" },
    LabelEntry { label: "iso_8859-2", name: "ISO-8859-2" },
    LabelEntry { label: "iso_8859-2:1987", name: "ISO-8859-2" },
    LabelEntry { label: "l2", name: "ISO-8859-2" },
    LabelEntry { label: "latin2", name: "ISO-8859-2" },
    // ISO-8859-3
    LabelEntry { label: "csisolatin3", name: "ISO-8859-3" },
    LabelEntry { label: "iso-8859-3", name: "ISO-8859-3" },
    LabelEntry { label: "iso-ir-109", name: "ISO-8859-3" },
    LabelEntry { label: "iso8859-3", name: "ISO-8859-3" },
    LabelEntry { label: "iso88593", name: "ISO-8859-3" },
    LabelEntry { label: "iso_8859-3", name: "ISO-8859-3" },
    LabelEntry { label: "iso_8859-3:1988", name: "ISO-8859-3" },
    LabelEntry { label: "l3", name: "ISO-8859-3" },
    LabelEntry { label: "latin3", name: "ISO-8859-3" },
    // ISO-8859-4
    LabelEntry { label: "csisolatin4", name: "ISO-8859-4" },
    LabelEntry { label: "iso-8859-4", name: "ISO-8859-4" },
    LabelEntry { label: "iso-ir-110", name: "ISO-8859-4" },
    LabelEntry { label: "iso8859-4", name: "ISO-8859-4" },
    LabelEntry { label: "iso88594", name: "ISO-8859-4" },
    LabelEntry { label: "iso_8859-4", name: "ISO-8859-4" },
    LabelEntry { label: "iso_8859-4:1988", name: "ISO-8859-4" },
    LabelEntry { label: "l4", name: "ISO-8859-4" },
    LabelEntry { label: "latin4", name: "ISO-8859-4" },
    // ISO-8859-5
    LabelEntry { label: "csisolatincyrillic", name: "ISO-8859-5" },
    LabelEntry { label: "cyrillic", name: "ISO-8859-5" },
    LabelEntry { label: "iso-8859-5", name: "ISO-8859-5" },
    LabelEntry { label: "iso-ir-144", name: "ISO-8859-5" },
    LabelEntry { label: "iso8859-5", name: "ISO-8859-5" },
    LabelEntry { label: "iso88595", name: "ISO-8859-5" },
    LabelEntry { label: "iso_8859-5", name: "ISO-8859-5" },
    LabelEntry { label: "iso_8859-5:1988", name: "ISO-8859-5" },
    // ISO-8859-6
    LabelEntry { label: "arabic", name: "ISO-8859-6" },
    LabelEntry { label: "asmo-708", name: "ISO-8859-6" },
    LabelEntry { label: "csiso88596e", name: "ISO-8859-6" },
    LabelEntry { label: "csiso88596i", name: "ISO-8859-6" },
    LabelEntry { label: "csisolatinarabic", name: "ISO-8859-6" },
    LabelEntry { label: "ecma-114", name: "ISO-8859-6" },
    LabelEntry { label: "iso-8859-6", name: "ISO-8859-6" },
    LabelEntry { label: "iso-8859-6-e", name: "ISO-8859-6" },
    LabelEntry { label: "iso-8859-6-i", name: "ISO-8859-6" },
    LabelEntry { label: "iso-ir-127", name: "ISO-8859-6" },
    LabelEntry { label: "iso8859-6", name: "ISO-8859-6" },
    LabelEntry { label: "iso88596", name: "ISO-8859-6" },
    LabelEntry { label: "iso_8859-6", name: "ISO-8859-6" },
    LabelEntry { label: "iso_8859-6:1987", name: "ISO-8859-6" },
    // ISO-8859-7
    LabelEntry { label: "csisolatingreek", name: "ISO-8859-7" },
    LabelEntry { label: "ecma-118", name: "ISO-8859-7" },
    LabelEntry { label: "elot_928", name: "ISO-8859-7" },
    LabelEntry { label: "greek", name: "ISO-8859-7" },
    LabelEntry { label: "greek8", name: "ISO-8859-7" },
    LabelEntry { label: "iso-8859-7", name: "ISO-8859-7" },
    LabelEntry { label: "iso-ir-126", name: "ISO-8859-7" },
    LabelEntry { label: "iso8859-7", name: "ISO-8859-7" },
    LabelEntry { label: "iso88597", name: "ISO-8859-7" },
    LabelEntry { label: "iso_8859-7", name: "ISO-8859-7" },
    LabelEntry { label: "iso_8859-7:1987", name: "ISO-8859-7" },
    LabelEntry { label: "sun_eu_greek", name: "ISO-8859-7" },
    // ISO-8859-8
    LabelEntry { label: "csiso88598e", name: "ISO-8859-8" },
    LabelEntry { label: "csisolatinhebrew", name: "ISO-8859-8" },
    LabelEntry { label: "hebrew", name: "ISO-8859-8" },
    LabelEntry { label: "iso-8859-8", name: "ISO-8859-8" },
    LabelEntry { label: "iso-8859-8-e", name: "ISO-8859-8" },
    LabelEntry { label: "iso-ir-138", name: "ISO-8859-8" },
    LabelEntry { label: "iso8859-8", name: "ISO-8859-8" },
    LabelEntry { label: "iso88598", name: "ISO-8859-8" },
    LabelEntry { label: "iso_8859-8", name: "ISO-8859-8" },
    LabelEntry { label: "iso_8859-8:1988", name: "ISO-8859-8" },
    LabelEntry { label: "visual", name: "ISO-8859-8" },
    // ISO-8859-8-I
    LabelEntry { label: "csiso88598i", name: "ISO-8859-8-I" },
    LabelEntry { label: "iso-8859-8-i", name: "ISO-8859-8-I" },
    LabelEntry { label: "logical", name: "ISO-8859-8-I" },
    // ISO-8859-10
    LabelEntry { label: "csisolatin6", name: "ISO-8859-10" },
    LabelEntry { label: "iso-8859-10", name: "ISO-8859-10" },
    LabelEntry { label: "iso-ir-157", name: "ISO-8859-10" },
    LabelEntry { label: "iso8859-10", name: "ISO-8859-10" },
    LabelEntry { label: "iso885910", name: "ISO-8859-10" },
    LabelEntry { label: "l6", name: "ISO-8859-10" },
    LabelEntry { label: "latin6", name: "ISO-8859-10" },
    // ISO-8859-13
    LabelEntry { label: "iso-8859-13", name: "ISO-8859-13" },
    LabelEntry { label: "iso8859-13", name: "ISO-8859-13" },
    LabelEntry { label: "iso885913", name: "ISO-8859-13" },
    // ISO-8859-14
    LabelEntry { label: "iso-8859-14", name: "ISO-8859-14" },
    LabelEntry { label: "iso8859-14", name: "ISO-8859-14" },
    LabelEntry { label: "iso885914", name: "ISO-8859-14" },
    // ISO-8859-15
    LabelEntry { label: "csisolatin9", name: "ISO-8859-15" },
    LabelEntry { label: "iso-8859-15", name: "ISO-8859-15" },
    LabelEntry { label: "iso8859-15", name: "ISO-8859-15" },
    LabelEntry { label: "iso885915", name: "ISO-8859-15" },
    LabelEntry { label: "iso_8859-15", name: "ISO-8859-15" },
    LabelEntry { label: "l9", name: "ISO-8859-15" },
    // ISO-8859-16
    LabelEntry { label: "iso-8859-16", name: "ISO-8859-16" },
    // KOI8-R
    LabelEntry { label: "cskoi8r", name: "KOI8-R" },
    LabelEntry { label: "koi", name: "KOI8-R" },
    LabelEntry { label: "koi8", name: "KOI8-R" },
    LabelEntry { label: "koi8-r", name: "KOI8-R" },
    LabelEntry { label: "koi8_r", name: "KOI8-R" },
    // KOI8-U
    LabelEntry { label: "koi8-ru", name: "KOI8-U" },
    LabelEntry { label: "koi8-u", name: "KOI8-U" },
    // macintosh
    LabelEntry { label: "csmacintosh", name: "macintosh" },
    LabelEntry { label: "mac", name: "macintosh" },
    LabelEntry { label: "macintosh", name: "macintosh" },
    LabelEntry { label: "x-mac-roman", name: "macintosh" },
    // windows-874
    LabelEntry { label: "dos-874", name: "windows-874" },
    LabelEntry { label: "iso-8859-11", name: "windows-874" },
    LabelEntry { label: "iso8859-11", name: "windows-874" },
    LabelEntry { label: "iso885911", name: "windows-874" },
    LabelEntry { label: "tis-620", name: "windows-874" },
    LabelEntry { label: "windows-874", name: "windows-874" },
    // windows-1250
    LabelEntry { label: "cp1250", name: "windows-1250" },
    LabelEntry { label: "windows-1250", name: "windows-1250" },
    LabelEntry { label: "x-cp1250", name: "windows-1250" },
    // windows-1251
    LabelEntry { label: "cp1251", name: "windows-1251" },
    LabelEntry { label: "windows-1251", name: "windows-1251" },
    LabelEntry { label: "x-cp1251", name: "windows-1251" },
    // windows-1252
    LabelEntry { label: "ansi_x3.4-1968", name: "windows-1252" },
    LabelEntry { label: "ascii", name: "windows-1252" },
    LabelEntry { label: "cp1252", name: "windows-1252" },
    LabelEntry { label: "cp819", name: "windows-1252" },
    LabelEntry { label: "csisolatin1", name: "windows-1252" },
    LabelEntry { label: "ibm819", name: "windows-1252" },
    LabelEntry { label: "iso-8859-1", name: "windows-1252" },
    LabelEntry { label: "iso-ir-100", name: "windows-1252" },
    LabelEntry { label: "iso8859-1", name: "windows-1252" },
    LabelEntry { label: "iso88591", name: "windows-1252" },
    LabelEntry { label: "iso_8859-1", name: "windows-1252" },
    LabelEntry { label: "iso_8859-1:1987", name: "windows-1252" },
    LabelEntry { label: "l1", name: "windows-1252" },
    LabelEntry { label: "latin1", name: "windows-1252" },
    LabelEntry { label: "us-ascii", name: "windows-1252" },
    LabelEntry { label: "windows-1252", name: "windows-1252" },
    LabelEntry { label: "x-cp1252", name: "windows-1252" },
    // windows-1253
    LabelEntry { label: "cp1253", name: "windows-1253" },
    LabelEntry { label: "windows-1253", name: "windows-1253" },
    LabelEntry { label: "x-cp1253", name: "windows-1253" },
    // windows-1254
    LabelEntry { label: "cp1254", name: "windows-1254" },
    LabelEntry { label: "csisolatin5", name: "windows-1254" },
    LabelEntry { label: "iso-8859-9", name: "windows-1254" },
    LabelEntry { label: "iso-ir-148", name: "windows-1254" },
    LabelEntry { label: "iso8859-9", name: "windows-1254" },
    LabelEntry { label: "iso88599", name: "windows-1254" },
    LabelEntry { label: "iso_8859-9", name: "windows-1254" },
    LabelEntry { label: "iso_8859-9:1989", name: "windows-1254" },
    LabelEntry { label: "l5", name: "windows-1254" },
    LabelEntry { label: "latin5", name: "windows-1254" },
    LabelEntry { label: "windows-1254", name: "windows-1254" },
    LabelEntry { label: "x-cp1254", name: "windows-1254" },
    // windows-1255
    LabelEntry { label: "cp1255", name: "windows-1255" },
    LabelEntry { label: "windows-1255", name: "windows-1255" },
    LabelEntry { label: "x-cp1255", name: "windows-1255" },
    // windows-1256
    LabelEntry { label: "cp1256", name: "windows-1256" },
    LabelEntry { label: "windows-1256", name: "windows-1256" },
    LabelEntry { label: "x-cp1256", name: "windows-1256" },
    // windows-1257
    LabelEntry { label: "cp1257", name: "windows-1257" },
    LabelEntry { label: "windows-1257", name: "windows-1257" },
    LabelEntry { label: "x-cp1257", name: "windows-1257" },
    // windows-1258
    LabelEntry { label: "cp1258", name: "windows-1258" },
    LabelEntry { label: "windows-1258", name: "windows-1258" },
    LabelEntry { label: "x-cp1258", name: "windows-1258" },
    // x-mac-cyrillic
    LabelEntry { label: "x-mac-cyrillic", name: "x-mac-cyrillic" },
    LabelEntry { label: "x-mac-ukrainian", name: "x-mac-cyrillic" },
    // GBK
    LabelEntry { label: "chinese", name: "GBK" },
    LabelEntry { label: "csgb2312", name: "GBK" },
    LabelEntry { label: "csiso58gb231280", name: "GBK" },
    LabelEntry { label: "gb2312", name: "GBK" },
    LabelEntry { label: "gb_2312", name: "GBK" },
    LabelEntry { label: "gb_2312-80", name: "GBK" },
    LabelEntry { label: "gbk", name: "GBK" },
    LabelEntry { label: "iso-ir-58", name: "GBK" },
    LabelEntry { label: "x-gbk", name: "GBK" },
    // gb18030
    LabelEntry { label: "gb18030", name: "gb18030" },
    // Big5
    LabelEntry { label: "big5", name: "Big5" },
    LabelEntry { label: "big5-hkscs", name: "Big5" },
    LabelEntry { label: "cn-big5", name: "Big5" },
    LabelEntry { label: "csbig5", name: "Big5" },
    LabelEntry { label: "x-x-big5", name: "Big5" },
    // EUC-JP
    LabelEntry { label: "cseucpkdfmtjapanese", name: "EUC-JP" },
    LabelEntry { label: "euc-jp", name: "EUC-JP" },
    LabelEntry { label: "x-euc-jp", name: "EUC-JP" },
    // ISO-2022-JP
    LabelEntry { label: "csiso2022jp", name: "ISO-2022-JP" },
    LabelEntry { label: "iso-2022-jp", name: "ISO-2022-JP" },
    // Shift_JIS
    LabelEntry { label: "csshiftjis", name: "Shift_JIS" },
    LabelEntry { label: "ms932", name: "Shift_JIS" },
    LabelEntry { label: "ms_kanji", name: "Shift_JIS" },
    LabelEntry { label: "shift-jis", name: "Shift_JIS" },
    LabelEntry { label: "shift_jis", name: "Shift_JIS" },
    LabelEntry { label: "sjis", name: "Shift_JIS" },
    LabelEntry { label: "windows-31j", name: "Shift_JIS" },
    LabelEntry { label: "x-sjis", name: "Shift_JIS" },
    // EUC-KR
    LabelEntry { label: "cseuckr", name: "EUC-KR" },
    LabelEntry { label: "csksc56011987", name: "EUC-KR" },
    LabelEntry { label: "euc-kr", name: "EUC-KR" },
    LabelEntry { label: "iso-ir-149", name: "EUC-KR" },
    LabelEntry { label: "korean", name: "EUC-KR" },
    LabelEntry { label: "ks_c_5601-1987", name: "EUC-KR" },
    LabelEntry { label: "ks_c_5601-1989", name: "EUC-KR" },
    LabelEntry { label: "ksc5601", name: "EUC-KR" },
    LabelEntry { label: "ksc_5601", name: "EUC-KR" },
    LabelEntry { label: "windows-949", name: "EUC-KR" },
    // UTF-16BE
    LabelEntry { label: "unicodefffe", name: "UTF-16BE" },
    LabelEntry { label: "utf-16be", name: "UTF-16BE" },
    // UTF-16LE
    LabelEntry { label: "csunicode", name: "UTF-16LE" },
    LabelEntry { label: "iso-10646-ucs-2", name: "UTF-16LE" },
    LabelEntry { label: "ucs-2", name: "UTF-16LE" },
    LabelEntry { label: "unicode", name: "UTF-16LE" },
    LabelEntry { label: "unicodefeff", name: "UTF-16LE" },
    LabelEntry { label: "utf-16", name: "UTF-16LE" },
    LabelEntry { label: "utf-16le", name: "UTF-16LE" },
    // x-user-defined
    LabelEntry { label: "x-user-defined", name: "x-user-defined" },
];

/// Map a WHATWG encoding label (case-insensitive, trimmed of ASCII whitespace)
/// to its canonical WHATWG encoding name, or `null` if unknown.
pub fn labelToName(raw_label: []const u8): ([]const u8)? {
    const trimmed = std.mem.trim(u8, raw_label, " \t\n\r\x0c");
    if (trimmed.len == 0 || trimmed.len > 64) return null;

    let lower_buf: [64]u8 = std.mem.zeroes([64]u8);
    let idx: usize = 0;
    while (idx < trimmed.len) {
        lower_buf[idx] = toLowerAsciiByte(trimmed[idx]);
        idx += 1;
    }
    const lower = lower_buf[0..trimmed.len];

    for (entry of LABEL_TABLE) {
        if (std.mem.eql(u8, entry.label, lower)) {
            return entry.name;
        }
    }
    return null;
}

/// Configuration for the incremental encoding sniffer.
/// Mirrors `SnifferOptions` from `encoding-sniffer@1.0.2`.
pub struct SnifferOptions {
    /// The maximum number of bytes to sniff. Defaults to `1024`.
    pub max_bytes: usize = 1024,
    /// The encoding specified by the user.
    pub user_encoding: ([]const u8)? = null,
    /// The encoding specified by the transport layer.
    pub transport_layer_encoding_label: ([]const u8)? = null,
    /// The default encoding to use. Defaults to `"windows-1252"`.
    pub default_encoding: ([]const u8)? = null,
}

/// Incremental HTML encoding sniffer following the WHATWG algorithm.
/// Mirrors `Sniffer` from `encoding-sniffer@1.0.2`.
pub struct Sniffer {
    alloc: std.mem.Allocator,
    max_bytes: usize,
    offset: usize,
    state: State,
    section_index: usize,
    attrib_type: AttribType,
    got_pragma: bool?,
    needs_pragma: ([]u8)?,
    in_meta_tag: bool,
    quote_character: u8,
    attribute_value: std.ArrayListUnmanaged(u8),

    /// The current sniffed encoding name (defaults to `"windows-1252"`).
    pub encoding: []const u8,
    /// The source that determined `encoding`.
    pub result_type: ResultType,

    /// Create a new `Sniffer` configured with `options`.
    pub static fn init(alloc: std.mem.Allocator, options: SnifferOptions): Sniffer {
        let self = Sniffer {
            alloc: alloc,
            max_bytes: options.max_bytes,
            offset: 0,
            state: .Begin,
            section_index: 0,
            attrib_type: .None,
            got_pragma: null,
            needs_pragma: null,
            in_meta_tag: false,
            quote_character: 0,
            attribute_value: std.ArrayListUnmanaged(u8).empty,
            encoding: "windows-1252",
            result_type: .DEFAULT,
        };

        if (ue := options.user_encoding) {
            self.setResult(ue, .PASSED);
        }
        if (tle := options.transport_layer_encoding_label) {
            self.setResult(tle, .PASSED);
        }
        if (de := options.default_encoding) {
            self.setResult(de, .DEFAULT);
        }

        return self;
    }

    /// Free internal buffers owned by this `Sniffer`.
    pub fn deinit(*_) {
        if (np := _.needs_pragma) {
            unsafe { _.alloc.free(np); }
            _.needs_pragma = null;
        }
        _.attribute_value.deinit(_.alloc);
    }

    fn clearNeedsPragma(*_) {
        if (np := _.needs_pragma) {
            unsafe { _.alloc.free(np); }
            _.needs_pragma = null;
        }
    }

    fn setResult(*_, label: []const u8, rtype: ResultType) {
        if (_.result_type == .DEFAULT || @intFromEnum(_.result_type) > @intFromEnum(rtype)) {
            if (enc := labelToName(label)) {
                if (rtype == .META_TAG && std.mem.eql(u8, enc, "x-user-defined")) {
                    _.encoding = "windows-1252";
                } else if (
                    (rtype == .META_TAG || rtype == .XML_ENCODING) &&
                    (std.mem.eql(u8, enc, "UTF-16LE") || std.mem.eql(u8, enc, "UTF-16BE"))
                ) {
                    _.encoding = "UTF-8";
                } else {
                    _.encoding = enc;
                }
                _.result_type = rtype;
            }
        }
    }

    fn stateBegin(*_, c: u8) {
        const bom16be = STRINGS.UTF16BE_BOM;
        const bom16le = STRINGS.UTF16LE_BOM;
        const bom8 = STRINGS.UTF8_BOM;
        if (c == bom16be[0]) {
            _.state = .BOM16BE;
        } else if (c == bom16le[0]) {
            _.state = .BOM16LE;
        } else if (c == bom8[0]) {
            _.section_index = 1;
            _.state = .BOM8;
        } else if (c == Chars.NIL) {
            _.state = .UTF16BE_XML_PREFIX;
            _.section_index = 1;
        } else if (c == Chars.LT) {
            _.state = .BeginLT;
        } else {
            _.state = .BeforeTag;
        }
    }

    fn stateBeginLT(*_, c: u8) {
        if (c == Chars.NIL) {
            _.state = .UTF16LE_XML_PREFIX;
            _.section_index = 2;
        } else if (c == Chars.QUESTION) {
            _.state = .XMLDeclaration;
            _.section_index = 2;
        } else {
            _.state = .BeforeTagName;
            _.stateBeforeTagName(c);
        }
    }

    fn stateUTF16BE_XML_PREFIX(*_, c: u8) {
        if (_.advanceSection(&STRINGS.UTF16BE_XML_PREFIX, c)) {
            if (_.section_index == STRINGS.UTF16BE_XML_PREFIX.len) {
                _.setResult("utf-16be", .XML_PREFIX);
            }
        } else {
            _.state = .BeforeTag;
            _.stateBeforeTag(c);
        }
    }

    fn stateUTF16LE_XML_PREFIX(*_, c: u8) {
        if (_.advanceSection(&STRINGS.UTF16LE_XML_PREFIX, c)) {
            if (_.section_index == STRINGS.UTF16LE_XML_PREFIX.len) {
                _.setResult("utf-16le", .XML_PREFIX);
            }
        } else {
            _.state = .BeforeTag;
            _.stateBeforeTag(c);
        }
    }

    fn stateBOM16LE(*_, c: u8) {
        const bom16le = STRINGS.UTF16LE_BOM;
        if (c == bom16le[1]) {
            _.setResult("utf-16le", .BOM);
        } else {
            _.state = .BeforeTag;
            _.stateBeforeTag(c);
        }
    }

    fn stateBOM16BE(*_, c: u8) {
        const bom16be = STRINGS.UTF16BE_BOM;
        if (c == bom16be[1]) {
            _.setResult("utf-16be", .BOM);
        } else {
            _.state = .BeforeTag;
            _.stateBeforeTag(c);
        }
    }

    fn stateBOM8(*_, c: u8) {
        if (_.advanceSection(&STRINGS.UTF8_BOM, c) && _.section_index == STRINGS.UTF8_BOM.len) {
            _.setResult("utf-8", .BOM);
        }
    }

    fn stateBeforeTag(*_, c: u8) {
        if (c == Chars.LT) {
            _.state = .BeforeTagName;
            _.in_meta_tag = false;
        }
    }

    fn stateBeforeTagName(*_, c: u8) {
        if (isAsciiAlpha(c)) {
            const s_meta = STRINGS.META;
            if ((c | 0x20) == s_meta[0]) {
                _.section_index = 1;
                _.state = .TagNameMeta;
            } else {
                _.state = .TagNameOther;
            }
        } else if (c == Chars.SLASH) {
            _.state = .BeforeCloseTagName;
        } else if (c == Chars.EXCLAMATION) {
            _.state = .CommentStart;
            _.section_index = 2;
        } else if (c == Chars.QUESTION) {
            _.state = .WeirdTag;
        } else {
            _.state = .BeforeTag;
            _.stateBeforeTag(c);
        }
    }

    fn stateBeforeCloseTagName(*_, c: u8) {
        _.state = if (isAsciiAlpha(c)) .TagNameOther else .WeirdTag;
    }

    fn stateCommentStart(*_, c: u8) {
        if (_.advanceSection(STRINGS.COMMENT_START, c)) {
            if (_.section_index == STRINGS.COMMENT_START.len) {
                _.state = .CommentEnd;
                _.section_index = 2;
            }
        } else {
            _.state = .WeirdTag;
            _.stateWeirdTag(c);
        }
    }

    fn stateCommentEnd(*_, c: u8) {
        if (_.advanceSection(STRINGS.COMMENT_END, c)) {
            if (_.section_index == STRINGS.COMMENT_END.len) {
                _.state = .BeforeTag;
            }
        } else if (c == Chars.DASH) {
            _.section_index = 2;
        }
    }

    fn stateWeirdTag(*_, c: u8) {
        if (c == Chars.GT) {
            _.state = .BeforeTag;
        }
    }

    fn advanceSectionIC(*_, section: []const u8, c: u8): bool {
        return _.advanceSection(section, c | 0x20);
    }

    fn advanceSection(*_, section: []const u8, c: u8): bool {
        if (_.section_index < section.len && section[_.section_index] == c) {
            _.section_index += 1;
            return true;
        }
        _.section_index = 0;
        return false;
    }

    fn stateTagNameMeta(*_, c: u8) {
        if (_.section_index < STRINGS.META.len) {
            if (_.advanceSectionIC(STRINGS.META, c)) {
                return;
            }
        } else if (isSpaceCharacter(c)) {
            _.in_meta_tag = true;
            _.got_pragma = null;
            _.clearNeedsPragma();
            _.state = .BeforeAttribute;
            return;
        }

        _.state = .TagNameOther;
        _.stateTagNameOther(c);
    }

    fn stateTagNameOther(*_, c: u8) {
        if (isSpaceCharacter(c)) {
            _.state = .BeforeAttribute;
        } else if (c == Chars.GT) {
            _.state = .BeforeTag;
        }
    }

    fn stateBeforeAttribute(*_, c: u8) {
        if (isSpaceCharacter(c)) return;

        if (_.in_meta_tag) {
            const lower = c | 0x20;
            const s_http_equiv = STRINGS.HTTP_EQUIV;
            if (lower == s_http_equiv[0]) {
                _.section_index = 1;
                _.state = .MetaAttribHttpEquiv;
                return;
            }
            const s_charset = STRINGS.CHARSET;
            if (lower == s_charset[0]) {
                _.section_index = 1;
                _.state = .MetaAttribC;
                return;
            }
        }

        _.state = if (c == Chars.SLASH || c == Chars.GT) .BeforeTag else .AnyAttribName;
    }

    fn handleMetaAttrib(*_, c: u8, section: []const u8, atype: AttribType) {
        if (_.advanceSectionIC(section, c)) {
            if (_.section_index == section.len) {
                _.attrib_type = atype;
                _.state = .MetaAttribAfterName;
            }
        } else {
            _.state = .AnyAttribName;
            _.stateAnyAttribName(c);
        }
    }

    fn stateMetaAttribHttpEquiv(*_, c: u8) {
        _.handleMetaAttrib(c, STRINGS.HTTP_EQUIV, .HttpEquiv);
    }

    fn stateMetaAttribC(*_, c: u8) {
        const lower = c | 0x20;
        const s_charset = STRINGS.CHARSET;
        const s_content = STRINGS.CONTENT;
        if (lower == s_charset[1]) {
            _.section_index = 2;
            _.state = .MetaAttribCharset;
        } else if (lower == s_content[1]) {
            _.section_index = 2;
            _.state = .MetaAttribContent;
        } else {
            _.state = .AnyAttribName;
            _.stateAnyAttribName(c);
        }
    }

    fn stateMetaAttribCharset(*_, c: u8) {
        _.handleMetaAttrib(c, STRINGS.CHARSET, .Charset);
    }

    fn stateMetaAttribContent(*_, c: u8) {
        _.handleMetaAttrib(c, STRINGS.CONTENT, .Content);
    }

    fn stateMetaAttribAfterName(*_, c: u8) {
        if (isSpaceCharacter(c) || c == Chars.EQUALS) {
            _.state = .AfterAttributeName;
            _.stateAfterAttributeName(c);
        } else {
            _.state = .AnyAttribName;
            _.stateAnyAttribName(c);
        }
    }

    fn stateAnyAttribName(*_, c: u8) {
        if (isSpaceCharacter(c)) {
            _.attrib_type = .None;
            _.state = .AfterAttributeName;
        } else if (c == Chars.SLASH || c == Chars.GT) {
            _.state = .BeforeTag;
        } else if (c == Chars.EQUALS) {
            _.state = .BeforeAttributeValue;
        }
    }

    fn stateAfterAttributeName(*_, c: u8) {
        if (isSpaceCharacter(c)) return;

        if (c == Chars.EQUALS) {
            _.state = .BeforeAttributeValue;
        } else {
            _.state = .BeforeAttribute;
            _.stateBeforeAttribute(c);
        }
    }

    fn stateBeforeAttributeValue(*_, c: u8) {
        if (isSpaceCharacter(c)) return;

        _.attribute_value.clearRetainingCapacity();
        _.section_index = 0;

        if (isQuote(c)) {
            _.quote_character = c;
            _.state = if (_.attrib_type == .Content)
                .MetaContentValueQuotedBeforeEncoding
            else if (_.attrib_type == .HttpEquiv)
                .MetaAttribHttpEquivValue
            else
                .AttributeValueQuoted;
        } else if (_.attrib_type == .Content) {
            _.state = .MetaContentValueUnquotedBeforeEncoding;
            _.stateMetaContentValueUnquotedBeforeEncoding(c);
        } else if (_.attrib_type == .HttpEquiv) {
            _.quote_character = 0;
            _.section_index = 0;
            _.state = .MetaAttribHttpEquivValue;
            _.stateMetaAttribHttpEquivValue(c);
        } else {
            _.state = .AttributeValueUnquoted;
            _.stateAttributeValueUnquoted(c);
        }
    }

    fn stateMetaAttribHttpEquivValue(*_, c: u8) {
        if (_.section_index == STRINGS.CONTENT_TYPE.len) {
            const matched_end = if (_.quote_character == 0)
                isEndOfUnquotedAttributeValue(c)
            else
                c == _.quote_character;

            if (matched_end) {
                if (np := _.needs_pragma) {
                    _.setResult(np, .META_TAG);
                } else {
                    if (_.got_pragma == null) {
                        _.got_pragma = true;
                    }
                }
                _.state = .BeforeAttribute;
                return;
            }
        } else if (_.advanceSectionIC(STRINGS.CONTENT_TYPE, c)) {
            return;
        }

        _.got_pragma = false;

        if (_.quote_character == 0) {
            _.state = .AttributeValueUnquoted;
            _.stateAttributeValueUnquoted(c);
        } else {
            _.state = .AttributeValueQuoted;
            _.stateAttributeValueQuoted(c);
        }
    }

    fn handleMetaContentValue(*_) {
        if (_.attribute_value.items.len == 0) return;

        if (gp := _.got_pragma) {
            if (gp) {
                _.setResult(_.attribute_value.items, .META_TAG);
                _.attribute_value.clearRetainingCapacity();
                return;
            }
        }

        if (_.needs_pragma == null) {
            _.needs_pragma = unsafe { _.alloc.dupe(u8, _.attribute_value.items) } catch null;
        }

        _.attribute_value.clearRetainingCapacity();
    }

    fn handleAttributeValue(*_) {
        if (_.attrib_type == .Charset) {
            _.setResult(_.attribute_value.items, .META_TAG);
        }
    }

    fn pushLowerAttrByte(*_, c: u8) {
        const b = toLowerAsciiByte(c);
        _.attribute_value.append(_.alloc, b) catch {};
    }

    fn stateAttributeValueUnquoted(*_, c: u8) {
        if (isSpaceCharacter(c)) {
            _.handleAttributeValue();
            _.state = .BeforeAttribute;
        } else if (c == Chars.SLASH || c == Chars.GT) {
            _.handleAttributeValue();
            _.state = .BeforeTag;
        } else if (_.attrib_type == .Charset) {
            _.pushLowerAttrByte(c);
        }
    }

    fn findMetaContentEncoding(*_, c: u8): bool {
        if (_.advanceSectionIC(STRINGS.CHARSET, c)) {
            if (_.section_index == STRINGS.CHARSET.len) {
                return true;
            }
        } else {
            const s_charset = STRINGS.CHARSET;
            _.section_index = if (c == s_charset[0]) 1 else 0;
        }
        return false;
    }

    fn stateMetaContentValueUnquotedBeforeEncoding(*_, c: u8) {
        if (isEndOfUnquotedAttributeValue(c)) {
            _.stateAttributeValueUnquoted(c);
        } else if (_.section_index == STRINGS.CHARSET.len) {
            if (c == Chars.EQUALS) {
                _.state = .MetaContentValueUnquotedBeforeValue;
            }
        } else {
            * = _.findMetaContentEncoding(c);
        }
    }

    fn stateMetaContentValueUnquotedBeforeValue(*_, c: u8) {
        if (isQuote(c)) {
            _.quote_character = c;
            _.state = .MetaContentValueUnquotedValueQuoted;
        } else if (isEndOfUnquotedAttributeValue(c)) {
            _.stateAttributeValueUnquoted(c);
        } else {
            _.state = .MetaContentValueUnquotedValueUnquoted;
            _.stateMetaContentValueUnquotedValueUnquoted(c);
        }
    }

    fn stateMetaContentValueUnquotedValueQuoted(*_, c: u8) {
        if (isEndOfUnquotedAttributeValue(c)) {
            _.stateAttributeValueUnquoted(c);
        } else if (c == _.quote_character) {
            _.handleMetaContentValue();
            _.state = .AttributeValueUnquoted;
        } else {
            _.pushLowerAttrByte(c);
        }
    }

    fn stateMetaContentValueUnquotedValueUnquoted(*_, c: u8) {
        if (isEndOfUnquotedAttributeValue(c) || c == Chars.SEMICOLON) {
            _.handleMetaContentValue();
            _.state = .AttributeValueUnquoted;
            _.stateAttributeValueUnquoted(c);
        } else {
            _.pushLowerAttrByte(c);
        }
    }

    fn stateMetaContentValueQuotedValueUnquoted(*_, c: u8) {
        if (isQuote(c) || isSpaceCharacter(c) || c == Chars.SEMICOLON) {
            _.handleMetaContentValue();
            _.state = .AttributeValueQuoted;
            _.stateAttributeValueQuoted(c);
        } else {
            _.pushLowerAttrByte(c);
        }
    }

    fn stateMetaContentValueQuotedValueQuoted(*_, c: u8) {
        if (isQuote(c)) {
            if (c != _.quote_character) {
                _.handleMetaContentValue();
            }
            _.state = .AttributeValueQuoted;
            _.stateAttributeValueQuoted(c);
        } else {
            _.pushLowerAttrByte(c);
        }
    }

    fn stateMetaContentValueQuotedBeforeEncoding(*_, c: u8) {
        if (c == _.quote_character) {
            _.stateAttributeValueQuoted(c);
        } else if (_.findMetaContentEncoding(c)) {
            _.state = .MetaContentValueQuotedAfterEncoding;
        }
    }

    fn stateMetaContentValueQuotedAfterEncoding(*_, c: u8) {
        if (c == Chars.EQUALS) {
            _.state = .MetaContentValueQuotedBeforeValue;
        } else if (!isSpaceCharacter(c)) {
            _.state = .MetaContentValueQuotedBeforeEncoding;
            _.stateMetaContentValueQuotedBeforeEncoding(c);
        }
    }

    fn stateMetaContentValueQuotedBeforeValue(*_, c: u8) {
        if (c == _.quote_character) {
            _.stateAttributeValueQuoted(c);
        } else if (isQuote(c)) {
            _.state = .MetaContentValueQuotedValueQuoted;
        } else if (!isSpaceCharacter(c)) {
            _.state = .MetaContentValueQuotedValueUnquoted;
            _.stateMetaContentValueQuotedValueUnquoted(c);
        }
    }

    fn stateAttributeValueQuoted(*_, c: u8) {
        if (c == _.quote_character) {
            _.handleAttributeValue();
            _.state = .BeforeAttribute;
        } else if (_.attrib_type == .Charset) {
            _.pushLowerAttrByte(c);
        }
    }

    fn stateXMLDeclaration(*_, c: u8) {
        if (_.advanceSection(STRINGS.XML_DECLARATION, c)) {
            if (_.section_index == STRINGS.XML_DECLARATION.len) {
                _.section_index = 0;
                _.state = .XMLDeclarationBeforeEncoding;
            }
        } else {
            _.state = .WeirdTag;
        }
    }

    fn stateXMLDeclarationBeforeEncoding(*_, c: u8) {
        if (_.advanceSection(STRINGS.ENCODING, c)) {
            if (_.section_index == STRINGS.ENCODING.len) {
                _.state = .XMLDeclarationAfterEncoding;
            }
        } else if (c == Chars.GT) {
            _.state = .BeforeTag;
        } else {
            const s_encoding = STRINGS.ENCODING;
            _.section_index = if (c == s_encoding[0]) 1 else 0;
        }
    }

    fn stateXMLDeclarationAfterEncoding(*_, c: u8) {
        if (c == Chars.EQUALS) {
            _.state = .XMLDeclarationBeforeValue;
        } else if (c > Chars.SPACE) {
            _.state = .WeirdTag;
            _.stateWeirdTag(c);
        }
    }

    fn stateXMLDeclarationBeforeValue(*_, c: u8) {
        if (isQuote(c)) {
            _.attribute_value.clearRetainingCapacity();
            _.state = .XMLDeclarationValue;
        } else if (c > Chars.SPACE) {
            _.state = .WeirdTag;
            _.stateWeirdTag(c);
        }
    }

    fn stateXMLDeclarationValue(*_, c: u8) {
        if (isQuote(c)) {
            _.setResult(_.attribute_value.items, .XML_ENCODING);
            _.state = .WeirdTag;
        } else if (c == Chars.GT) {
            _.state = .BeforeTag;
        } else if (c <= Chars.SPACE) {
            _.state = .WeirdTag;
        } else {
            _.pushLowerAttrByte(c);
        }
    }

    /// Feed a chunk of bytes into the incremental sniffer.
    /// Stops inspecting once `max_bytes` total bytes have been processed.
    pub fn write(*_, buffer: []const u8) {
        let index: usize = 0;
        while (index < buffer.len && (_.offset + index) < _.max_bytes) {
            const c = buffer[index];

            switch (_.state) {
                .Begin => _.stateBegin(c),
                .BOM16BE => _.stateBOM16BE(c),
                .BOM16LE => _.stateBOM16LE(c),
                .BOM8 => _.stateBOM8(c),
                .UTF16LE_XML_PREFIX => _.stateUTF16LE_XML_PREFIX(c),
                .BeginLT => _.stateBeginLT(c),
                .UTF16BE_XML_PREFIX => _.stateUTF16BE_XML_PREFIX(c),
                .BeforeTag => {
                    if (next_idx := std.mem.indexOfScalarPos(u8, buffer, index, Chars.LT)) {
                        index = next_idx;
                        _.stateBeforeTag(Chars.LT);
                    } else {
                        index = buffer.len;
                        continue;
                    }
                },
                .BeforeTagName => _.stateBeforeTagName(c),
                .BeforeCloseTagName => _.stateBeforeCloseTagName(c),
                .CommentStart => _.stateCommentStart(c),
                .CommentEnd => _.stateCommentEnd(c),
                .TagNameMeta => _.stateTagNameMeta(c),
                .TagNameOther => _.stateTagNameOther(c),
                .XMLDeclaration => _.stateXMLDeclaration(c),
                .XMLDeclarationBeforeEncoding => _.stateXMLDeclarationBeforeEncoding(c),
                .XMLDeclarationAfterEncoding => _.stateXMLDeclarationAfterEncoding(c),
                .XMLDeclarationBeforeValue => _.stateXMLDeclarationBeforeValue(c),
                .XMLDeclarationValue => _.stateXMLDeclarationValue(c),
                .WeirdTag => _.stateWeirdTag(c),
                .BeforeAttribute => _.stateBeforeAttribute(c),
                .MetaAttribHttpEquiv => _.stateMetaAttribHttpEquiv(c),
                .MetaAttribHttpEquivValue => _.stateMetaAttribHttpEquivValue(c),
                .MetaAttribC => _.stateMetaAttribC(c),
                .MetaAttribContent => _.stateMetaAttribContent(c),
                .MetaAttribCharset => _.stateMetaAttribCharset(c),
                .MetaAttribAfterName => _.stateMetaAttribAfterName(c),
                .MetaContentValueQuotedBeforeEncoding => _.stateMetaContentValueQuotedBeforeEncoding(c),
                .MetaContentValueQuotedAfterEncoding => _.stateMetaContentValueQuotedAfterEncoding(c),
                .MetaContentValueQuotedBeforeValue => _.stateMetaContentValueQuotedBeforeValue(c),
                .MetaContentValueQuotedValueQuoted => _.stateMetaContentValueQuotedValueQuoted(c),
                .MetaContentValueQuotedValueUnquoted => _.stateMetaContentValueQuotedValueUnquoted(c),
                .MetaContentValueUnquotedBeforeEncoding => _.stateMetaContentValueUnquotedBeforeEncoding(c),
                .MetaContentValueUnquotedBeforeValue => _.stateMetaContentValueUnquotedBeforeValue(c),
                .MetaContentValueUnquotedValueQuoted => _.stateMetaContentValueUnquotedValueQuoted(c),
                .MetaContentValueUnquotedValueUnquoted => _.stateMetaContentValueUnquotedValueUnquoted(c),
                .AnyAttribName => _.stateAnyAttribName(c),
                .AfterAttributeName => _.stateAfterAttributeName(c),
                .BeforeAttributeValue => _.stateBeforeAttributeValue(c),
                .AttributeValueQuoted => _.stateAttributeValueQuoted(c),
                .AttributeValueUnquoted => _.stateAttributeValueUnquoted(c),
            }

            index += 1;
        }

        _.offset += index;
    }
}

/// Get the encoding for the passed buffer.
/// Mirrors `getEncoding(buffer, options)` from `encoding-sniffer@1.0.2`.
pub fn getEncoding(alloc: std.mem.Allocator, buffer: []const u8, options: SnifferOptions): []const u8 {
    let sniffer = Sniffer.init(alloc, options);
    defer sniffer.deinit();
    sniffer.write(buffer);
    return sniffer.encoding;
}

/// Windows-1252 C1-control range (0x80..0x9F) Unicode code point mapping.
const WIN1252_HIGH: [32]u21 = [
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
];

fn appendCodepointUtf8(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): !void {
    let buf: [4]u8 = std.mem.zeroes([4]u8);
    const n = std.unicode.utf8Encode(cp, &buf) catch {
        try out.appendSlice(alloc, "\xef\xbf\xbd");
        return;
    };
    try out.appendSlice(alloc, buf[0..n]);
}

/// Lightweight WHATWG-compatible `TextDecoder` supporting UTF-8, UTF-16LE,
/// UTF-16BE, windows-1252, and x-user-defined encodings with BOM stripping.
pub struct TextDecoder {
    pub encoding: []const u8,
    bom_seen: bool,
    pending_byte: u8?,

    /// Initialize a `TextDecoder` for the given encoding label or canonical name.
    pub static fn init(encoding_label: []const u8): TextDecoder {
        const canonical = labelToName(encoding_label) ?? "UTF-8";
        return TextDecoder {
            encoding: canonical,
            bom_seen: false,
            pending_byte: null,
        };
    }

    /// Decode a chunk of bytes to UTF-8. Pass `stream = true` for incremental chunks.
    pub fn decode(*_, alloc: std.mem.Allocator, input_in: []const u8, stream: bool): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        if (std.mem.eql(u8, _.encoding, "UTF-8")) {
            let input = input_in;
            if (!_.bom_seen && input.len >= 3 &&
                input[0] == 0xef && input[1] == 0xbb && input[2] == 0xbf)
            {
                input = input[3..];
                _.bom_seen = true;
            } else if (input.len > 0) {
                _.bom_seen = true;
            }
            try out.appendSlice(alloc, input);
            return try out.toOwnedSlice(alloc);
        }

        if (std.mem.eql(u8, _.encoding, "UTF-16LE") || std.mem.eql(u8, _.encoding, "UTF-16BE")) {
            const is_be = std.mem.eql(u8, _.encoding, "UTF-16BE");
            let combined = OwnedBytes.init(alloc);

            if (pb := _.pending_byte) {
                try combined.appendByte(pb);
                _.pending_byte = null;
            }
            try combined.appendSlice(input_in);

            let slice = combined.items;
            if (!_.bom_seen && slice.len >= 2) {
                if ((is_be && slice[0] == 0xfe && slice[1] == 0xff) ||
                    (!is_be && slice[0] == 0xff && slice[1] == 0xfe))
                {
                    slice = slice[2..];
                }
                _.bom_seen = true;
            }

            let pos: usize = 0;
            while (pos + 1 < slice.len) {
                const unit: u16 = if (is_be)
                    (@as(u16, slice[pos]) << 8) | @as(u16, slice[pos + 1])
                else
                    @as(u16, slice[pos]) | (@as(u16, slice[pos + 1]) << 8);
                pos += 2;

                if (unit >= 0xD800 && unit <= 0xDBFF && pos + 1 < slice.len) {
                    const low: u16 = if (is_be)
                        (@as(u16, slice[pos]) << 8) | @as(u16, slice[pos + 1])
                    else
                        @as(u16, slice[pos]) | (@as(u16, slice[pos + 1]) << 8);
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        pos += 2;
                        const cp: u21 = 0x10000 + ((@as(u21, unit - 0xD800) << 10) | @as(u21, low - 0xDC00));
                        try appendCodepointUtf8(alloc, &out, cp);
                        continue;
                    }
                }
                try appendCodepointUtf8(alloc, &out, @as(u21, unit));
            }

            if (pos < slice.len) {
                if (stream) {
                    _.pending_byte = slice[pos];
                } else {
                    try out.appendSlice(alloc, "\xef\xbf\xbd");
                }
            }

            return try out.toOwnedSlice(alloc);
        }

        if (std.mem.eql(u8, _.encoding, "x-user-defined")) {
            for (b of input_in) {
                const cp: u21 = if (b < 0x80) @as(u21, b) else (0xF780 + @as(u21, b - 0x80));
                try appendCodepointUtf8(alloc, &out, cp);
            }
            return try out.toOwnedSlice(alloc);
        }

        // Default / windows-1252 / Latin-1 single-byte decoding
        for (b of input_in) {
            if (b < 0x80) {
                try out.append(alloc, b);
            } else if (b >= 0x80 && b <= 0x9f && std.mem.eql(u8, _.encoding, "windows-1252")) {
                const cp = WIN1252_HIGH[@as(usize, @intCast(b - 0x80))];
                try appendCodepointUtf8(alloc, &out, cp);
            } else {
                try appendCodepointUtf8(alloc, &out, @as(u21, b));
            }
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Sniff the encoding of a buffer, then decode it to UTF-8.
/// Mirrors `decodeBuffer(buffer, options)` from `encoding-sniffer@1.0.2`.
pub fn decodeBuffer(alloc: std.mem.Allocator, buffer: []const u8, options: SnifferOptions): ![]u8 {
    const enc = getEncoding(alloc, buffer, options);
    let decoder = TextDecoder.init(enc);
    return try decoder.decode(alloc, buffer, false);
}

/// Decodes a stream of byte chunks into a UTF-8 string buffer.
/// Reads the first `max_bytes` (default 1024) and passes them to the sniffer.
/// Once an encoding has been determined (or `flush()` is called), decodes all
/// buffered data and outputs the UTF-8 results.
/// Mirrors `DecodeStream` from `encoding-sniffer@1.0.2`.
pub struct DecodeStream {
    alloc: std.mem.Allocator,
    sniffer: Sniffer,
    buffers: std.ArrayListUnmanaged([]u8),
    decoder: TextDecoder?,
    max_bytes: usize,
    read_bytes: usize,
    output: std.ArrayListUnmanaged(u8),

    /// Create a new `DecodeStream` with the given `SnifferOptions`.
    pub static fn init(alloc: std.mem.Allocator, options: SnifferOptions): DecodeStream {
        return DecodeStream {
            alloc: alloc,
            sniffer: Sniffer.init(alloc, options),
            buffers: std.ArrayListUnmanaged([]u8).empty,
            decoder: null,
            max_bytes: options.max_bytes,
            read_bytes: 0,
            output: std.ArrayListUnmanaged(u8).empty,
        };
    }

    /// Release all internal buffers and sniffer resources.
    pub fn deinit(*_) {
        for (buf of _.buffers.items) {
            unsafe { _.alloc.free(buf); }
        }
        _.buffers.deinit(_.alloc);
        _.sniffer.deinit();
        _.output.deinit(_.alloc);
    }

    /// Feed a chunk of raw bytes into the decode stream.
    /// Mirrors `DecodeStream._transform(chunk, encoding, callback)`.
    pub fn write(*_, chunk: []const u8): !void {
        if (_.read_bytes < _.max_bytes) {
            _.sniffer.write(chunk);
            _.read_bytes += chunk.len;

            if (_.read_bytes < _.max_bytes) {
                const copy = try unsafe { _.alloc.dupe(u8, chunk) };
                try _.buffers.append(_.alloc, copy);
                return;
            }
        }

        try _.ensureDecoder();
        if (*decoder_ptr := _.decoder) {
            const decoded = try decoder_ptr.decode(_.alloc, chunk, true);
            defer { unsafe { _.alloc.free(decoded); } }
            if (decoded.len > 0) {
                try _.output.appendSlice(_.alloc, decoded);
            }
        }
    }

    fn ensureDecoder(*_): !void {
        if (_.decoder != null) return;

        _.decoder = TextDecoder.init(_.sniffer.encoding);
        if (*decoder_ptr := _.decoder) {
            for (buf of _.buffers.items) {
                const decoded = try decoder_ptr.decode(_.alloc, buf, true);
                defer { unsafe { _.alloc.free(decoded); } }
                if (decoded.len > 0) {
                    try _.output.appendSlice(_.alloc, decoded);
                }
                unsafe { _.alloc.free(buf); }
            }
            _.buffers.clearRetainingCapacity();
        }
    }

    /// Flush any buffered chunks and trailing decoder bytes, returning the
    /// complete decoded UTF-8 output as an owned slice.
    /// Mirrors `DecodeStream._flush(callback)`.
    pub fn flush(*_): ![]u8 {
        try _.ensureDecoder();
        if (*decoder_ptr := _.decoder) {
            const empty_slice: []const u8 = "";
            const decoded = try decoder_ptr.decode(_.alloc, empty_slice, false);
            defer { unsafe { _.alloc.free(decoded); } }
            if (decoded.len > 0) {
                try _.output.appendSlice(_.alloc, decoded);
            }
        }
        return try _.output.toOwnedSlice(_.alloc);
    }

    /// Return the currently sniffed encoding name.
    pub fn currentEncoding(): []const u8 {
        return _.sniffer.encoding;
    }
}
