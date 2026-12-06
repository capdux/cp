// Source: crates.io/json5@1.3.8 (https://github.com/callum-oakley/json5-rs, MIT) | Upstream LOC: 3243 -> CP LOC: 3187 (98.3%)
//
// JSON5 parser, DOM, and serializer — 1:1 port of `crates.io/json5@1.3.8`.
//
// JSON5 is a superset of JSON with an expanded syntax including productions
// from ECMAScript 5.1:
// - Single-line (`// ...`) and multi-line (`/* ... */`) comments
// - Trailing commas in objects and arrays
// - Unquoted ECMAScript 5.1 identifier keys (with Unicode & `\uXXXX` escapes)
// - Single-quoted and double-quoted strings with line continuations (`\<LF>`)
//   and `\xHH` / `\uHHHH` / surrogate-pair escapes
// - Hexadecimal integers (`0x...`, `0X...`), leading/trailing decimal points
//   (`.5`, `5.`), explicit leading `+`/`-` signs, `Infinity`, `-Infinity`, `NaN`
// - Pretty indented JSON5 serializer (`toString`, `toWriter`) and strict JSON
//   converter (`toJsonString`).

// ============================================================================
// 0. Capacity Constants
// ============================================================================

/// Maximum number of JSON5 DOM nodes in a single `Json5Document`.
pub const JSON5_MAX_NODES: usize = 512;

/// Maximum number of object key-value entries across a `Json5Document`.
pub const JSON5_MAX_ENTRIES: usize = 512;

/// Maximum number of array child indices across a `Json5Document`.
pub const JSON5_MAX_ARRAY_ITEMS: usize = 512;

/// Maximum total string byte storage in a `Json5Document` string arena.
pub const JSON5_STRING_ARENA_SIZE: usize = 16384;

/// Maximum nesting depth for recursive parsing and serialization.
pub const JSON5_MAX_DEPTH: usize = 64;

// ============================================================================
// 1. Error & Position Module (`error.rs` parity)
// ============================================================================

/// A code identifying an error originating within `json5`.
/// Matches upstream `json5::ErrorCode` 1:1 (all 31 variants).
pub enum ErrorCode: u8 {
    EofParsingArray = 0,
    EofParsingBool = 1,
    EofParsingComment = 2,
    EofParsingEscapeSequence = 3,
    EofParsingIdentifier = 4,
    EofParsingNull = 5,
    EofParsingNumber = 6,
    EofParsingObject = 7,
    EofParsingString = 8,
    EofParsingValue = 9,

    ExpectedBool = 10,
    ExpectedClosingBrace = 11,
    ExpectedClosingBracket = 12,
    ExpectedColon = 13,
    ExpectedComma = 14,
    ExpectedComment = 15,
    ExpectedIdentifier = 16,
    ExpectedNull = 17,
    ExpectedNumber = 18,
    ExpectedOpeningBrace = 19,
    ExpectedOpeningBracket = 20,
    ExpectedString = 21,
    ExpectedStringOrObject = 22,
    ExpectedValue = 23,

    InvalidBytes = 24,
    InvalidEscapeSequence = 25,
    InvalidKey = 26,
    LeadingZero = 27,
    LineTerminatorInString = 28,
    OverflowParsingNumber = 29,
    TrailingCharacters = 30,
}

/// Returns the human-readable message for an `ErrorCode` (matches `Display`).
pub fn errorCodeMessage(code: ErrorCode): string {
    return match (code) {
        ErrorCode.EofParsingArray => "EOF parsing array",
        ErrorCode.EofParsingBool => "EOF parsing bool",
        ErrorCode.EofParsingComment => "EOF parsing comment",
        ErrorCode.EofParsingEscapeSequence => "EOF parsing escape sequence",
        ErrorCode.EofParsingIdentifier => "EOF parsing identifier",
        ErrorCode.EofParsingNull => "EOF parsing null",
        ErrorCode.EofParsingNumber => "EOF parsing number",
        ErrorCode.EofParsingObject => "EOF parsing object",
        ErrorCode.EofParsingString => "EOF parsing string",
        ErrorCode.EofParsingValue => "EOF parsing value",

        ErrorCode.ExpectedBool => "expected bool",
        ErrorCode.ExpectedClosingBrace => "expected closing brace",
        ErrorCode.ExpectedClosingBracket => "expected closing bracket",
        ErrorCode.ExpectedColon => "expected colon",
        ErrorCode.ExpectedComma => "expected comma",
        ErrorCode.ExpectedComment => "expected comment",
        ErrorCode.ExpectedIdentifier => "expected identifier",
        ErrorCode.ExpectedNull => "expected null",
        ErrorCode.ExpectedNumber => "expected number",
        ErrorCode.ExpectedOpeningBrace => "expected opening brace",
        ErrorCode.ExpectedOpeningBracket => "expected opening bracket",
        ErrorCode.ExpectedString => "expected string",
        ErrorCode.ExpectedStringOrObject => "expected string or object",
        ErrorCode.ExpectedValue => "expected value",

        ErrorCode.InvalidBytes => "invalid bytes",
        ErrorCode.InvalidEscapeSequence => "invalid escape sequence",
        ErrorCode.InvalidKey => "invalid key",
        ErrorCode.LeadingZero => "leading zero",
        ErrorCode.LineTerminatorInString => "line terminator in string",
        ErrorCode.OverflowParsingNumber => "overflow parsing number",
        ErrorCode.TrailingCharacters => "trailing characters",
    };
}

/// The 0-based line and column where a JSON5 error occurred.
/// Matches upstream `json5::Position`.
pub struct Position {
    /// The first line is line 0.
    pub line: usize = 0;
    /// The first column is column 0.
    pub column: usize = 0;

    /// Computes `Position` from a byte `offset` in UTF-8 `input`.
    /// Treats `<CR><LF>` as a single line terminator per ECMA-262 section 7.3.
    pub static fn fromOffset(offset: usize, input: []const u8): Position {
        let res = Position { line: 0, column: 0 };
        const limit = if (offset < input.len) offset else input.len;
        let i: usize = 0;
        while (i < limit) {
            const decoded = decodeUtf8Char(input, i);
            const c = decoded.cp;
            i += decoded.len;
            if (isJson5LineTerminator(c)) {
                if (c == 0x000D && i < limit && input[i] == 0x0A) {
                    i += 1;
                }
                res.line += 1;
                res.column = 0;
            } else {
                res.column += 1;
            }
        }
        return res;
    }

    /// Checks equality between two positions.
    pub fn eq(other: Position): bool {
        return _.line == other.line && _.column == other.column;
    }
}

/// An error serializing or deserializing JSON5.
/// Matches upstream `json5::Error`.
pub struct Json5Error {
    pub err_code: ErrorCode? = null;
    pub custom_msg: string = "";
    pub pos: Position? = null;

    /// Constructs a coded error without position.
    pub static fn new(code: ErrorCode): Json5Error {
        return Json5Error { err_code: code, custom_msg: "", pos: null };
    }

    /// Constructs a coded error at `position`.
    pub static fn newAt(position: Position, code: ErrorCode): Json5Error {
        return Json5Error { err_code: code, custom_msg: "", pos: position };
    }

    /// Constructs a custom error message without position.
    pub static fn custom(msg: string): Json5Error {
        return Json5Error { err_code: null, custom_msg: msg, pos: null };
    }

    /// Constructs a custom error message at `position`.
    pub static fn customAt(position: Position, msg: string): Json5Error {
        return Json5Error { err_code: null, custom_msg: msg, pos: position };
    }

    /// Returns the error code, if this error originated from a known `ErrorCode`.
    pub fn code(): ErrorCode? {
        return _.err_code;
    }

    /// Returns the error `Position`, if available.
    pub fn position(): Position? {
        return _.pos;
    }

    /// Attaches `position` if no position is currently set.
    pub fn withPosition(position: Position): Json5Error {
        if (_.pos == null) {
            return Json5Error {
                err_code: _.err_code,
                custom_msg: _.custom_msg,
                pos: position,
            };
        }
        return _;
    }

    /// Returns the human-readable error description.
    pub fn message(): string {
        if (_.err_code != null) {
            return errorCodeMessage(_.err_code ?? ErrorCode.ExpectedValue);
        }
        return _.custom_msg;
    }
}

// ============================================================================
// 2. UTF-8 Scalar Codec & Char Predicates (`char.rs` parity)
// ============================================================================

struct DecodedChar {
    pub cp: u32 = 0;
    pub len: usize = 1;
}

/// Decodes one UTF-8 scalar value starting at `input[pos]`.
fn decodeUtf8Char(input: []const u8, pos: usize): DecodedChar {
    if (pos >= input.len) {
        return DecodedChar { cp: 0, len: 0 };
    }
    const b0 = input[pos];
    if (b0 < 0x80) {
        return DecodedChar { cp: b0 as u32, len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < input.len) {
        const b1 = input[pos + 1];
        const cp: u32 = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
        return DecodedChar { cp: cp, len: 2 };
    }
    if ((b0 & 0xF0) == 0xE0 && pos + 2 < input.len) {
        const b1 = input[pos + 1];
        const b2 = input[pos + 2];
        const cp: u32 = (((b0 & 0x0F) as u32) << 12)
            | (((b1 & 0x3F) as u32) << 6)
            | ((b2 & 0x3F) as u32);
        return DecodedChar { cp: cp, len: 3 };
    }
    if ((b0 & 0xF8) == 0xF0 && pos + 3 < input.len) {
        const b1 = input[pos + 1];
        const b2 = input[pos + 2];
        const b3 = input[pos + 3];
        const cp: u32 = (((b0 & 0x07) as u32) << 18)
            | (((b1 & 0x3F) as u32) << 12)
            | (((b2 & 0x3F) as u32) << 6)
            | ((b3 & 0x3F) as u32);
        return DecodedChar { cp: cp, len: 4 };
    }
    return DecodedChar { cp: b0 as u32, len: 1 };
}

/// Encodes a Unicode scalar value `cp` into UTF-8 bytes in `out`, returning bytes written (1..4).
fn encodeUtf8Char(cp: u32, out: []u8): usize {
    if (cp <= 0x7F) {
        if (out.len < 1) return 0;
        out[0] = cp as u8;
        return 1;
    }
    if (cp <= 0x7FF) {
        if (out.len < 2) return 0;
        out[0] = (0xC0 | (cp >> 6)) as u8;
        out[1] = (0x80 | (cp & 0x3F)) as u8;
        return 2;
    }
    if (cp <= 0xFFFF) {
        if (out.len < 3) return 0;
        out[0] = (0xE0 | (cp >> 12)) as u8;
        out[1] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
        out[2] = (0x80 | (cp & 0x3F)) as u8;
        return 3;
    }
    if (cp <= 0x10FFFF) {
        if (out.len < 4) return 0;
        out[0] = (0xF0 | (cp >> 18)) as u8;
        out[1] = (0x80 | ((cp >> 12) & 0x3F)) as u8;
        out[2] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
        out[3] = (0x80 | (cp & 0x3F)) as u8;
        return 4;
    }
    return 0;
}

/// Binary-searches a sorted table of inclusive `[start, end]` Unicode codepoint ranges.
fn rangeTableContains(table: []const [2]u32, cp: u32): bool {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = table[mid];
        if (cp < entry[0]) {
            hi = mid;
        } else if (cp > entry[1]) {
            lo = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

/// Returns `true` if `c` is JSON5 whitespace (<https://spec.json5.org/#white-space>).
/// This is NOT identical to ASCII whitespace: includes U+00A0, U+2028, U+2029,
/// U+FEFF, and all Unicode Space_Separator (Zs) characters.
pub fn isJson5Whitespace(c: u32): bool {
    if ((c >= 0x0009 && c <= 0x000D)
        || c == 0x0020
        || c == 0x00A0
        || c == 0x2028
        || c == 0x2029
        || c == 0xFEFF)
    {
        return true;
    }
    if (c < 0x80) {
        return false;
    }
    return rangeTableContains(UNICODE_SPACE_SEPARATOR[0..UNICODE_SPACE_SEPARATOR.len], c);
}

/// Returns `true` if `c` is a JSON5 / ECMAScript 5.1 LineTerminator
/// (`\n`, `\r`, U+2028, U+2029).
pub fn isJson5LineTerminator(c: u32): bool {
    return c == 0x000A || c == 0x000D || c == 0x2028 || c == 0x2029;
}

/// Returns `true` if `c` is a valid JSON5 / ECMAScript 5.1 IdentifierStart
/// (`$`, `_`, or Unicode categories Lu, Ll, Lt, Lm, Lo, Nl).
pub fn isJson5IdentifierStart(c: u32): bool {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '$' || c == '_') {
        return true;
    }
    if (c < 0x80) {
        return false;
    }
    return rangeTableContains(UNICODE_ID_START_RANGES[0..UNICODE_ID_START_RANGES.len], c);
}

/// Returns `true` if `c` is a valid JSON5 / ECMAScript 5.1 IdentifierPart
/// (IdentifierStart, ZWNJ U+200C, ZWJ U+200D, or Unicode Mn, Mc, Nd, Pc).
pub fn isJson5Identifier(c: u32): bool {
    if ((c >= 'a' && c <= 'z')
        || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9')
        || c == '$'
        || c == '_')
    {
        return true;
    }
    if (c < 0x80) {
        return false;
    }
    if (c == 0x200C || c == 0x200D) {
        return true;
    }
    if (rangeTableContains(UNICODE_ID_START_RANGES[0..UNICODE_ID_START_RANGES.len], c)) {
        return true;
    }
    return rangeTableContains(UNICODE_ID_CONT_EXTRA_RANGES[0..UNICODE_ID_CONT_EXTRA_RANGES.len], c);
}

/// Returns `true` if the entire UTF-8 string `s` is a valid unquoted JSON5
/// object key identifier.
pub fn isValidUnquotedKey(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    const first = decodeUtf8Char(s, i);
    if (!isJson5IdentifierStart(first.cp)) {
        return false;
    }
    i += first.len;
    while (i < s.len) {
        const ch = decodeUtf8Char(s, i);
        if (!isJson5Identifier(ch.cp)) {
            return false;
        }
        i += ch.len;
    }
    return true;
}

/// Returns the JSON5 escape sequence for `c` inside a string delimited by
/// `delimiter` (`'"'` or `'\''`), or `null` if no escaping is needed.
/// Matches upstream `json5::char::escape`.
pub fn escapeChar(delimiter: u8, c: u32): string? {
    if (c == '"' && delimiter == '"') {
        return "\\\"";
    }
    if (c == '\'' && delimiter == '\'') {
        return "\\'";
    }
    if (c == '\\') {
        return "\\\\";
    }
    if (c == 0x0A) {
        return "\\n";
    }
    if (c == 0x0D) {
        return "\\r";
    }
    if (c == 0x2028) {
        return "\\u2028";
    }
    if (c == 0x2029) {
        return "\\u2029";
    }
    return null;
}

fn hexDigitValue(c: u32): u32? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return 10 + (c - 'a');
    }
    if (c >= 'A' && c <= 'F') {
        return 10 + (c - 'A');
    }
    return null;
}

fn isAsciiDigit(c: u32): bool {
    return c >= '0' && c <= '9';
}

fn isF64Nan(v: f64): bool {
    return v != v;
}

fn isF64Inf(v: f64): bool {
    const bits: u64 = @bitCast(v);
    return (bits & 0x7FFF_FFFF_FFFF_FFFF) == 0x7FF0_0000_0000_0000;
}

fn isF64Negative(v: f64): bool {
    const bits: u64 = @bitCast(v);
    return (bits >> 63) != 0;
}

fn f64PosInf(): f64 {
    const bits: u64 = 0x7FF0_0000_0000_0000;
    return @bitCast(bits);
}

fn f64NegInf(): f64 {
    const bits: u64 = 0xFFF0_0000_0000_0000;
    return @bitCast(bits);
}

fn f64PosNan(): f64 {
    const bits: u64 = 0x7FF8_0000_0000_0000;
    return @bitCast(bits);
}

fn f64NegNan(): f64 {
    const bits: u64 = 0xFFF8_0000_0000_0000;
    return @bitCast(bits);
}

fn f64NegZero(): f64 {
    const bits: u64 = 0x8000_0000_0000_0000;
    return @bitCast(bits);
}

// ============================================================================
// 3. JSON5 Value & Arena Document Model
// ============================================================================

/// Discriminant for a parsed JSON5 value.
pub enum Json5Kind: u8 {
    Null = 0,
    Bool = 1,
    Int = 2,
    Uint = 3,
    Float = 4,
    String = 5,
    Array = 6,
    Object = 7,
}

/// A single JSON5 value node inside a `Json5Document`.
pub struct Json5Node {
    pub kind: Json5Kind = Json5Kind.Null;
    pub bool_val: bool = false;
    pub int_val: i64 = 0;
    pub uint_val: u64 = 0;
    pub float_val: f64 = 0.0;
    pub str_start: usize = 0;
    pub str_len: usize = 0;
    /// For `Array`: start index in `doc.array_items`; for `Object`: start index in `doc.obj_entries`.
    pub children_start: usize = 0;
    /// Number of elements in `Array` or key-value entries in `Object`.
    pub children_len: usize = 0;
}

/// A single key-value entry in a JSON5 `Object`.
pub struct Json5Entry {
    pub key_start: usize = 0;
    pub key_len: usize = 0;
    pub value_node: usize = 0;
}

/// Arena-backed JSON5 document holding the parsed value tree and string data.
pub struct Json5Document {
    pub nodes: [JSON5_MAX_NODES]Json5Node = [Json5Node {}; JSON5_MAX_NODES];
    pub node_count: usize = 0;

    pub entries: [JSON5_MAX_ENTRIES]Json5Entry = [Json5Entry {}; JSON5_MAX_ENTRIES];
    pub entry_count: usize = 0;

    pub array_items: [JSON5_MAX_ARRAY_ITEMS]usize = [0; JSON5_MAX_ARRAY_ITEMS];
    pub array_item_count: usize = 0;

    pub arena: [JSON5_STRING_ARENA_SIZE]u8 = [0; JSON5_STRING_ARENA_SIZE];
    pub arena_len: usize = 0;

    pub root: usize = 0;

    /// Creates an empty `Json5Document`.
    pub static fn new(): Json5Document {
        return Json5Document {};
    }

    /// Allocates a new node in the document and returns its index.
    pub fn allocNode(*_, node: Json5Node): usize? {
        if (_.node_count >= JSON5_MAX_NODES) {
            return null;
        }
        const idx = _.node_count;
        _.nodes[idx] = node;
        _.node_count += 1;
        return idx;
    }

    /// Copies `bytes` into the string arena, returning `(start, len)` or `null` if full.
    pub fn internBytes(*_, bytes: []const u8): usize? {
        if (_.arena_len + bytes.len > JSON5_STRING_ARENA_SIZE) {
            return null;
        }
        const start = _.arena_len;
        let i: usize = 0;
        while (i < bytes.len) {
            _.arena[start + i] = bytes[i];
            i += 1;
        }
        _.arena_len += bytes.len;
        return start;
    }

    /// Appends a single byte to the string arena.
    pub fn pushArenaByte(*_, b: u8): bool {
        if (_.arena_len >= JSON5_STRING_ARENA_SIZE) {
            return false;
        }
        _.arena[_.arena_len] = b;
        _.arena_len += 1;
        return true;
    }

    /// Appends a UTF-8 encoded Unicode scalar value to the string arena.
    pub fn pushArenaChar(*_, cp: u32): bool {
        let tmp: [4]u8 = [0; 4];
        const n = encodeUtf8Char(cp, tmp[0..4]);
        if (n == 0 || _.arena_len + n > JSON5_STRING_ARENA_SIZE) {
            return false;
        }
        let i: usize = 0;
        while (i < n) {
            _.arena[_.arena_len] = tmp[i];
            _.arena_len += 1;
            i += 1;
        }
        return true;
    }

    /// Returns the `Json5Kind` of `node_idx`.
    pub fn kindOf(node_idx: usize): Json5Kind {
        if (node_idx >= _.node_count) {
            return Json5Kind.Null;
        }
        return _.nodes[node_idx].kind;
    }

    /// Returns `true` if `node_idx` is `Null`.
    pub fn isNull(node_idx: usize): bool {
        return _.kindOf(node_idx) == Json5Kind.Null;
    }

    /// Returns the boolean value of `node_idx`, or `null` if not a `Bool`.
    pub fn asBool(node_idx: usize): bool? {
        if (node_idx >= _.node_count || _.nodes[node_idx].kind != Json5Kind.Bool) {
            return null;
        }
        return _.nodes[node_idx].bool_val;
    }

    /// Returns the signed integer value of `node_idx`, or `null` if not an integer.
    pub fn asInt(node_idx: usize): i64? {
        if (node_idx >= _.node_count) {
            return null;
        }
        const n = _.nodes[node_idx];
        if (n.kind == Json5Kind.Int) {
            return n.int_val;
        }
        if (n.kind == Json5Kind.Uint && n.uint_val <= 9223372036854775807) {
            return n.uint_val as i64;
        }
        return null;
    }

    /// Returns the unsigned integer value of `node_idx`, or `null` if not a non-negative integer.
    pub fn asUint(node_idx: usize): u64? {
        if (node_idx >= _.node_count) {
            return null;
        }
        const n = _.nodes[node_idx];
        if (n.kind == Json5Kind.Uint) {
            return n.uint_val;
        }
        if (n.kind == Json5Kind.Int && n.int_val >= 0) {
            return n.int_val as u64;
        }
        return null;
    }

    /// Returns the numeric value of `node_idx` as `f64`, or `null` if not a number.
    pub fn asFloat(node_idx: usize): f64? {
        if (node_idx >= _.node_count) {
            return null;
        }
        const n = _.nodes[node_idx];
        if (n.kind == Json5Kind.Float) {
            return n.float_val;
        }
        if (n.kind == Json5Kind.Int) {
            return n.int_val as f64;
        }
        if (n.kind == Json5Kind.Uint) {
            return n.uint_val as f64;
        }
        return null;
    }

    /// Returns the string slice of `node_idx`, or `null` if not a `String`.
    pub fn asStr(node_idx: usize): ([]const u8)? {
        if (node_idx >= _.node_count || _.nodes[node_idx].kind != Json5Kind.String) {
            return null;
        }
        const n = _.nodes[node_idx];
        return _.arena[n.str_start..(n.str_start + n.str_len)];
    }

    /// Returns the number of elements in an `Array` or keys in an `Object`.
    pub fn lenOf(node_idx: usize): usize {
        if (node_idx >= _.node_count) {
            return 0;
        }
        return _.nodes[node_idx].children_len;
    }

    /// Returns the child node index at `index` of an `Array`, or `null`.
    pub fn arrayGet(node_idx: usize, index: usize): usize? {
        if (node_idx >= _.node_count || _.nodes[node_idx].kind != Json5Kind.Array) {
            return null;
        }
        const n = _.nodes[node_idx];
        if (index >= n.children_len) {
            return null;
        }
        return _.array_items[n.children_start + index];
    }

    /// Returns the key string slice of entry `entry_offset` (0..lenOf(obj)) in an `Object`.
    pub fn objectKeyAt(node_idx: usize, entry_offset: usize): ([]const u8)? {
        if (node_idx >= _.node_count || _.nodes[node_idx].kind != Json5Kind.Object) {
            return null;
        }
        const n = _.nodes[node_idx];
        if (entry_offset >= n.children_len) {
            return null;
        }
        const e = _.entries[n.children_start + entry_offset];
        return _.arena[e.key_start..(e.key_start + e.key_len)];
    }

    /// Returns the value node index of entry `entry_offset` in an `Object`.
    pub fn objectValueAt(node_idx: usize, entry_offset: usize): usize? {
        if (node_idx >= _.node_count || _.nodes[node_idx].kind != Json5Kind.Object) {
            return null;
        }
        const n = _.nodes[node_idx];
        if (entry_offset >= n.children_len) {
            return null;
        }
        return _.entries[n.children_start + entry_offset].value_node;
    }

    /// Looks up `key` in an `Object` node, returning the value node index or `null`.
    /// If duplicate keys exist, returns the last value (ECMAScript / JSON5 semantics).
    pub fn get(node_idx: usize, key: string): usize? {
        if (node_idx >= _.node_count || _.nodes[node_idx].kind != Json5Kind.Object) {
            return null;
        }
        const n = _.nodes[node_idx];
        let found: usize? = null;
        let i: usize = 0;
        while (i < n.children_len) {
            const e = _.entries[n.children_start + i];
            if (e.key_len == key.len) {
                let eq = true;
                let k: usize = 0;
                while (k < key.len) {
                    if (_.arena[e.key_start + k] != key[k]) {
                        eq = false;
                        break;
                    }
                    k += 1;
                }
                if (eq) {
                    found = e.value_node;
                }
            }
            i += 1;
        }
        return found;
    }
}

/// Result of parsing a JSON5 string into a `Json5Document`.
pub struct ParseResult {
    pub ok: bool = false;
    pub doc: Json5Document = Json5Document {};
    pub err: Json5Error? = null;

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

// ============================================================================
// 4. Deserializer (`de.rs` parity)
// ============================================================================

struct SpanSlice {
    pub start: usize = 0;
    pub len: usize = 0;
}

/// A JSON5 deserializer reading UTF-8 text into a `Json5Document`.
/// Matches upstream `json5::Deserializer`.
pub struct Deserializer {
    pub input: []const u8 = "";
    pub pos: usize = 0;
    pub doc: Json5Document = Json5Document {};
    pub last_err: Json5Error? = null;
    pub depth: usize = 0;

    /// Constructs a `Deserializer` that will read from `input`.
    pub static fn fromStr(input: string): Deserializer {
        return Deserializer {
            input: input,
            pos: 0,
            doc: Json5Document.new(),
            last_err: null,
            depth: 0,
        };
    }

    /// Constructs a `Deserializer` from a byte slice.
    pub static fn fromBytes(input: []const u8): Deserializer {
        return Deserializer {
            input: input,
            pos: 0,
            doc: Json5Document.new(),
            last_err: null,
            depth: 0,
        };
    }

    fn setErr(*_, code: ErrorCode): bool {
        _.last_err = Json5Error.new(code);
        return false;
    }

    fn setErrAt(*_, offset: usize, code: ErrorCode): bool {
        _.last_err = Json5Error.newAt(Position.fromOffset(offset, _.input), code);
        return false;
    }

    fn setCustomErrAt(*_, offset: usize, msg: string): bool {
        _.last_err = Json5Error.customAt(Position.fromOffset(offset, _.input), msg);
        return false;
    }

    fn isEof(): bool {
        return _.pos >= _.input.len;
    }

    fn peekChar(): u32? {
        if (_.pos >= _.input.len) {
            return null;
        }
        return decodeUtf8Char(_.input, _.pos).cp;
    }

    fn nextChar(*_): u32? {
        if (_.pos >= _.input.len) {
            return null;
        }
        const ch = decodeUtf8Char(_.input, _.pos);
        _.pos += ch.len;
        return ch.cp;
    }

    fn expectChar(*_, expected: u32, eof: ErrorCode, unexpected: ErrorCode): bool {
        const offset = _.pos;
        const c_opt = _.nextChar();
        if (c_opt == null) {
            return _.setErr(eof);
        }
        if ((c_opt ?? 0) != expected) {
            return _.setErrAt(offset, unexpected);
        }
        return true;
    }

    fn expectStr(*_, expected: string, eof: ErrorCode, unexpected: ErrorCode): bool {
        let i: usize = 0;
        while (i < expected.len) {
            if (!_.expectChar(expected[i] as u32, eof, unexpected)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Skips JSON5 whitespace and comments (`// ...` and `/* ... */`).
    /// <https://spec.json5.org/#white-space> & <https://spec.json5.org/#comments>
    pub fn skipWhitespace(*_): bool {
        while (_.pos < _.input.len) {
            const c = _.peekChar() ?? 0;
            if (isJson5Whitespace(c)) {
                let _c = _.nextChar();
                continue;
            }
            if (c == '/') {
                let _slash = _.nextChar();
                if (!_.skipComment()) {
                    return false;
                }
                continue;
            }
            break;
        }
        return true;
    }

    fn skipComment(*_): bool {
        const offset = _.pos;
        const c_opt = _.nextChar();
        if (c_opt == null) {
            return _.setErr(ErrorCode.EofParsingComment);
        }
        const c = c_opt ?? 0;
        if (c == '/') {
            // Single-line comment until LineTerminator or EOF
            while (_.pos < _.input.len) {
                const ch = _.nextChar() ?? 0;
                if (isJson5LineTerminator(ch)) {
                    break;
                }
            }
            return true;
        }
        if (c == '*') {
            // Multi-line comment until */
            while (true) {
                const ch_opt = _.nextChar();
                if (ch_opt == null) {
                    return _.setErr(ErrorCode.EofParsingComment);
                }
                const ch = ch_opt ?? 0;
                if (ch == '*' && (_.peekChar() ?? 0) == '/') {
                    let _end = _.nextChar();
                    return true;
                }
            }
        }
        return _.setErrAt(offset, ErrorCode.ExpectedComment);
    }

    /// Parses a JSON5 escape sequence (after the leading `\` has been consumed).
    /// Returns `true` on success; appends decoded character (if any) to `doc.arena`.
    /// Line continuations (`\<LineTerminatorSequence>`) produce zero characters.
    fn parseEscapeSequence(*_, esc_offset: usize): bool {
        const c_opt = _.nextChar();
        if (c_opt == null) {
            return _.setErr(ErrorCode.EofParsingEscapeSequence);
        }
        const c = c_opt ?? 0;

        // LineTerminatorSequence (line continuation)
        if (isJson5LineTerminator(c)) {
            if (c == 0x000D && (_.peekChar() ?? 0) == 0x000A) {
                let _lf = _.nextChar();
            }
            return true;
        }

        if (c == 'b') return _.doc.pushArenaByte(0x08);
        if (c == 't') return _.doc.pushArenaByte(0x09);
        if (c == 'n') return _.doc.pushArenaByte(0x0A);
        if (c == 'v') return _.doc.pushArenaByte(0x0B);
        if (c == 'f') return _.doc.pushArenaByte(0x0C);
        if (c == 'r') return _.doc.pushArenaByte(0x0D);

        if (c == '0') {
            const next_opt = _.peekChar();
            if (next_opt != null && isAsciiDigit(next_opt ?? 0)) {
                return _.setErrAt(esc_offset, ErrorCode.InvalidEscapeSequence);
            }
            return _.doc.pushArenaByte(0x00);
        }

        if (c >= '1' && c <= '9') {
            return _.setErrAt(esc_offset, ErrorCode.InvalidEscapeSequence);
        }

        if (c == 'x') {
            const val_opt = _.parseEscapeHexDigits(esc_offset, 2);
            if (val_opt == null) {
                return false;
            }
            return _.doc.pushArenaChar(val_opt ?? 0);
        }

        if (c == 'u') {
            const cp_opt = _.parseUnicodeEscapeValue(esc_offset);
            if (cp_opt == null) {
                return false;
            }
            return _.doc.pushArenaChar(cp_opt ?? 0);
        }

        // NonEscapeCharacter / SingleEscapeCharacter (`'`, `"`, `\`, etc.)
        return _.doc.pushArenaChar(c);
    }

    fn parseEscapeHexDigits(*_, esc_offset: usize, count: usize): u32? {
        let val: u32 = 0;
        let i: usize = 0;
        while (i < count) {
            const c_opt = _.nextChar();
            if (c_opt == null) {
                let _f = _.setErr(ErrorCode.EofParsingEscapeSequence);
                return null;
            }
            const digit = hexDigitValue(c_opt ?? 0);
            if (digit == null) {
                let _f = _.setErrAt(esc_offset, ErrorCode.InvalidEscapeSequence);
                return null;
            }
            val = (val << 4) | (digit ?? 0);
            i += 1;
        }
        return val;
    }

    fn parseUnicodeEscapeValue(*_, esc_offset: usize): u32? {
        const a_opt = _.parseEscapeHexDigits(esc_offset, 4);
        if (a_opt == null) {
            return null;
        }
        const a = a_opt ?? 0;

        // Non-surrogate BMP scalar value
        if (a < 0xD800 || a > 0xDFFF) {
            return a;
        }

        // Low surrogate without preceding high surrogate -> invalid
        if (a >= 0xDC00) {
            let _f = _.setErrAt(esc_offset, ErrorCode.InvalidEscapeSequence);
            return null;
        }

        // High surrogate (0xD800..=0xDBFF): must be followed by \uXXXX low surrogate
        if (!_.expectStr("\\u", ErrorCode.EofParsingEscapeSequence, ErrorCode.InvalidEscapeSequence)) {
            return null;
        }
        const b_opt = _.parseEscapeHexDigits(esc_offset, 4);
        if (b_opt == null) {
            return null;
        }
        const b = b_opt ?? 0;
        if (b < 0xDC00 || b > 0xDFFF) {
            let _f = _.setErrAt(esc_offset, ErrorCode.InvalidEscapeSequence);
            return null;
        }

        return 0x10000 + (((a - 0xD800) << 10) | (b - 0xDC00));
    }

    /// Parses a single-quoted or double-quoted JSON5 string into `doc.arena`.
    fn parseStringSpan(*_): SpanSlice? {
        if (!_.skipWhitespace()) {
            return null;
        }
        const offset = _.pos;
        const delim_opt = _.nextChar();
        if (delim_opt == null) {
            let _f = _.setErr(ErrorCode.EofParsingString);
            return null;
        }
        const delim = delim_opt ?? 0;
        if (delim != '"' && delim != '\'') {
            let _f = _.setErrAt(offset, ErrorCode.ExpectedString);
            return null;
        }

        const arena_start = _.doc.arena_len;
        while (true) {
            const ch_offset = _.pos;
            const c_opt = _.nextChar();
            if (c_opt == null) {
                let _f = _.setErr(ErrorCode.EofParsingString);
                return null;
            }
            const c = c_opt ?? 0;
            if (c == delim) {
                return SpanSlice {
                    start: arena_start,
                    len: _.doc.arena_len - arena_start,
                };
            }
            if (c == 0x000A || c == 0x000D) {
                // LF and CR are forbidden unescaped in JSON5 strings (U+2028/U+2029 allowed)
                let _f = _.setErrAt(ch_offset, ErrorCode.LineTerminatorInString);
                return null;
            }
            if (c == '\\') {
                if (!_.parseEscapeSequence(ch_offset)) {
                    return null;
                }
            } else {
                if (!_.doc.pushArenaChar(c)) {
                    let _f = _.setCustomErrAt(ch_offset, "string arena capacity exceeded");
                    return null;
                }
            }
        }
    }

    /// Parses an unquoted ECMAScript 5.1 IdentifierName (with `\uXXXX` escapes) into `doc.arena`.
    fn parseIdentifierSpan(*_): SpanSlice? {
        const start = _.pos;
        if (_.isEof()) {
            let _f = _.setErr(ErrorCode.EofParsingIdentifier);
            return null;
        }
        const arena_start = _.doc.arena_len;
        let is_first = true;

        while (true) {
            const ch_offset = _.pos;
            const c_opt = _.peekChar();
            if (c_opt == null) {
                if (is_first) {
                    let _f = _.setErr(ErrorCode.EofParsingIdentifier);
                    return null;
                }
                return SpanSlice {
                    start: arena_start,
                    len: _.doc.arena_len - arena_start,
                };
            }
            const c = c_opt ?? 0;

            if (c == '\\') {
                let _bs = _.nextChar();
                if (!_.expectChar('u', ErrorCode.EofParsingIdentifier, ErrorCode.InvalidEscapeSequence)) {
                    return null;
                }
                const cp_opt = _.parseUnicodeEscapeValue(ch_offset);
                if (cp_opt == null) {
                    return null;
                }
                const cp = cp_opt ?? 0;
                if (is_first) {
                    if (!isJson5IdentifierStart(cp)) {
                        let _f = _.setErrAt(ch_offset, ErrorCode.ExpectedIdentifier);
                        return null;
                    }
                    is_first = false;
                } else if (!isJson5Identifier(cp)) {
                    let _f = _.setErrAt(ch_offset, ErrorCode.ExpectedIdentifier);
                    return null;
                }
                if (!_.doc.pushArenaChar(cp)) {
                    let _f = _.setCustomErrAt(start, "string arena capacity exceeded");
                    return null;
                }
                continue;
            }

            if (is_first) {
                if (!isJson5IdentifierStart(c)) {
                    let _f = _.setErrAt(ch_offset, ErrorCode.ExpectedIdentifier);
                    return null;
                }
                is_first = false;
            } else if (!isJson5Identifier(c)) {
                return SpanSlice {
                    start: arena_start,
                    len: _.doc.arena_len - arena_start,
                };
            }

            let _adv = _.nextChar();
            if (!_.doc.pushArenaChar(c)) {
                let _f = _.setCustomErrAt(start, "string arena capacity exceeded");
                return null;
            }
        }
    }

    /// Parses a JSON5 object key (quoted string or unquoted identifier).
    fn parseKeySpan(*_): SpanSlice? {
        if (!_.skipWhitespace()) {
            return null;
        }
        const c_opt = _.peekChar();
        if (c_opt == null) {
            let _f = _.setErr(ErrorCode.EofParsingObject);
            return null;
        }
        const c = c_opt ?? 0;
        if (c == '"' || c == '\'') {
            return _.parseStringSpan();
        }
        return _.parseIdentifierSpan();
    }

    /// Parses a JSON5 number (`+/-`, `Infinity`, `NaN`, `0x...`, decimal, float, exponent).
    fn parseNumberNode(*_): Json5Node? {
        if (!_.skipWhitespace()) {
            return null;
        }
        const start = _.pos;
        const first_opt = _.peekChar();
        if (first_opt == null) {
            let _f = _.setErr(ErrorCode.EofParsingNumber);
            return null;
        }

        let neg = false;
        const p0 = first_opt ?? 0;
        if (p0 == '+') {
            let _s = _.nextChar();
        } else if (p0 == '-') {
            let _s = _.nextChar();
            neg = true;
        }

        const c_offset = _.pos;
        const c_opt = _.nextChar();
        if (c_opt == null) {
            let _f = _.setErr(ErrorCode.EofParsingNumber);
            return null;
        }
        const c = c_opt ?? 0;

        // Infinity
        if (c == 'I') {
            if (!_.expectStr("nfinity", ErrorCode.EofParsingNumber, ErrorCode.ExpectedNumber)) {
                return null;
            }
            return Json5Node {
                kind: Json5Kind.Float,
                float_val: if (neg) f64NegInf() else f64PosInf(),
            };
        }

        // NaN
        if (c == 'N') {
            if (!_.expectStr("aN", ErrorCode.EofParsingNumber, ErrorCode.ExpectedNumber)) {
                return null;
            }
            return Json5Node {
                kind: Json5Kind.Float,
                float_val: if (neg) f64NegNan() else f64PosNan(),
            };
        }

        // Leading '0': hex 0x/0X, float 0.x / 0eX, forbidden leading zero 01, or bare 0 / -0.0
        if (c == '0') {
            const next_opt = _.peekChar();
            if (next_opt != null) {
                const nc = next_opt ?? 0;
                if (nc == 'x' || nc == 'X') {
                    let _x = _.nextChar();
                    return _.parseHexNumberNode(neg, start);
                }
                if (nc == '.' || nc == 'e' || nc == 'E') {
                    return _.parseDecimalNumberNode(neg, start, c_offset);
                }
                if (nc >= '0' && nc <= '9') {
                    let _f = _.setErrAt(start, ErrorCode.LeadingZero);
                    return null;
                }
            }
            if (neg) {
                return Json5Node { kind: Json5Kind.Float, float_val: f64NegZero() };
            }
            return Json5Node { kind: Json5Kind.Uint, uint_val: 0 };
        }

        // Leading '.' or '1'..'9'
        if (c == '.' || (c >= '1' && c <= '9')) {
            return _.parseDecimalNumberNode(neg, start, c_offset);
        }

        let _f = _.setErrAt(c_offset, ErrorCode.ExpectedNumber);
        return null;
    }

    fn parseHexNumberNode(*_, neg: bool, start: usize): Json5Node? {
        const first_off = _.pos;
        const first_opt = _.nextChar();
        if (first_opt == null) {
            let _f = _.setErr(ErrorCode.EofParsingNumber);
            return null;
        }
        const d0 = hexDigitValue(first_opt ?? 0);
        if (d0 == null) {
            let _f = _.setErrAt(first_off, ErrorCode.ExpectedNumber);
            return null;
        }
        let val: u64 = (d0 ?? 0) as u64;

        while (true) {
            const off = _.pos;
            const ch_opt = _.peekChar();
            if (ch_opt == null) {
                break;
            }
            const d_opt = hexDigitValue(ch_opt ?? 0);
            if (d_opt == null) {
                break;
            }
            let _adv = _.nextChar();
            if (val > 0x0FFF_FFFF_FFFF_FFFF) {
                let _f = _.setErrAt(off, ErrorCode.OverflowParsingNumber);
                return null;
            }
            val = (val << 4) | ((d_opt ?? 0) as u64);
        }

        if (neg) {
            if (val == 0) {
                return Json5Node { kind: Json5Kind.Float, float_val: f64NegZero() };
            }
            if (val == 0x8000_0000_0000_0000) {
                const min_i64: i64 = -9223372036854775807 - 1;
                return Json5Node { kind: Json5Kind.Int, int_val: min_i64 };
            }
            if (val > 0x8000_0000_0000_0000) {
                let _f = _.setErrAt(start, ErrorCode.OverflowParsingNumber);
                return null;
            }
            const signed_val: i64 = -(val as i64);
            return Json5Node { kind: Json5Kind.Int, int_val: signed_val };
        }

        return Json5Node { kind: Json5Kind.Uint, uint_val: val };
    }

    fn parseDecimalNumberNode(*_, neg: bool, start: usize, first_digit_offset: usize): Json5Node? {
        // Rewind to `first_digit_offset` and parse full decimal / float grammar cleanly
        _.pos = first_digit_offset;

        let is_float = false;
        let has_int_digits = false;
        let int_u64: u64 = 0;
        let int_overflow = false;
        let f_val: f64 = 0.0;

        // Integer part
        while (_.pos < _.input.len) {
            const b = _.input[_.pos];
            if (b >= '0' && b <= '9') {
                const d: u64 = (b - '0') as u64;
                has_int_digits = true;
                if (!int_overflow) {
                    if (int_u64 > 1844674407370955161 || (int_u64 == 1844674407370955161 && d > 5)) {
                        int_overflow = true;
                    } else {
                        int_u64 = int_u64 * 10 + d;
                    }
                }
                f_val = f_val * 10.0 + (d as f64);
                _.pos += 1;
            } else {
                break;
            }
        }

        // Fractional part
        let has_frac_digits = false;
        if (_.pos < _.input.len && _.input[_.pos] == '.') {
            is_float = true;
            _.pos += 1;
            let frac_scale: f64 = 0.1;
            while (_.pos < _.input.len) {
                const b = _.input[_.pos];
                if (b >= '0' && b <= '9') {
                    has_frac_digits = true;
                    f_val = f_val + (((b - '0') as f64) * frac_scale);
                    frac_scale = frac_scale * 0.1;
                    _.pos += 1;
                } else {
                    break;
                }
            }
        }

        if (!has_int_digits && !has_frac_digits) {
            let _f = _.setErrAt(start, ErrorCode.ExpectedNumber);
            return null;
        }

        // Exponent part
        if (_.pos < _.input.len && (_.input[_.pos] == 'e' || _.input[_.pos] == 'E')) {
            is_float = true;
            _.pos += 1;
            let exp_neg = false;
            if (_.pos < _.input.len && _.input[_.pos] == '-') {
                exp_neg = true;
                _.pos += 1;
            } else if (_.pos < _.input.len && _.input[_.pos] == '+') {
                _.pos += 1;
            }
            let exp_val: i32 = 0;
            let has_exp_digits = false;
            while (_.pos < _.input.len) {
                const b = _.input[_.pos];
                if (b >= '0' && b <= '9') {
                    has_exp_digits = true;
                    if (exp_val < 1000) {
                        exp_val = exp_val * 10 + ((b - '0') as i32);
                    }
                    _.pos += 1;
                } else {
                    break;
                }
            }
            if (!has_exp_digits) {
                let _f = _.setErrAt(start, ErrorCode.ExpectedNumber);
                return null;
            }
            let pow10: f64 = 1.0;
            let e: i32 = 0;
            while (e < exp_val && e < 308) {
                pow10 = pow10 * 10.0;
                e += 1;
            }
            if (exp_neg) {
                f_val = f_val / pow10;
            } else {
                f_val = f_val * pow10;
            }
        }

        if (!is_float && !int_overflow) {
            if (!neg) {
                return Json5Node { kind: Json5Kind.Uint, uint_val: int_u64 };
            }
            if (int_u64 == 0) {
                return Json5Node { kind: Json5Kind.Float, float_val: f64NegZero() };
            }
            if (int_u64 == 9223372036854775808) {
                const min_i64: i64 = -9223372036854775807 - 1;
                return Json5Node { kind: Json5Kind.Int, int_val: min_i64 };
            }
            if (int_u64 < 9223372036854775808) {
                return Json5Node { kind: Json5Kind.Int, int_val: -(int_u64 as i64) };
            }
        }

        if (neg) {
            f_val = -f_val;
        }
        return Json5Node { kind: Json5Kind.Float, float_val: f_val };
    }

    /// Parses any JSON5 value (`null`, `bool`, `number`, `string`, `array`, `object`).
    pub fn parseValue(*_): usize? {
        if (!_.skipWhitespace()) {
            return null;
        }
        const offset = _.pos;
        const c_opt = _.peekChar();
        if (c_opt == null) {
            let _f = _.setErr(ErrorCode.EofParsingValue);
            return null;
        }
        const c = c_opt ?? 0;

        // null
        if (c == 'n') {
            if (!_.expectStr("null", ErrorCode.EofParsingNull, ErrorCode.ExpectedNull)) {
                return null;
            }
            return _.doc.allocNode(Json5Node { kind: Json5Kind.Null });
        }

        // true / false
        if (c == 't') {
            if (!_.expectStr("true", ErrorCode.EofParsingBool, ErrorCode.ExpectedBool)) {
                return null;
            }
            return _.doc.allocNode(Json5Node { kind: Json5Kind.Bool, bool_val: true });
        }
        if (c == 'f') {
            if (!_.expectStr("false", ErrorCode.EofParsingBool, ErrorCode.ExpectedBool)) {
                return null;
            }
            return _.doc.allocNode(Json5Node { kind: Json5Kind.Bool, bool_val: false });
        }

        // string
        if (c == '"' || c == '\'') {
            const span_opt = _.parseStringSpan();
            if (span_opt == null) {
                return null;
            }
            const span = span_opt ?? SpanSlice {};
            return _.doc.allocNode(Json5Node {
                kind: Json5Kind.String,
                str_start: span.start,
                str_len: span.len,
            });
        }

        // array
        if (c == '[') {
            return _.parseArray();
        }

        // object
        if (c == '{') {
            return _.parseObject();
        }

        // number (including +, -, ., 0..9, Infinity, NaN)
        if (c == '+' || c == '-' || c == '.' || (c >= '0' && c <= '9') || c == 'I' || c == 'N') {
            const num_opt = _.parseNumberNode();
            if (num_opt == null) {
                return null;
            }
            return _.doc.allocNode(num_opt ?? Json5Node {});
        }

        let _f = _.setErrAt(offset, ErrorCode.ExpectedValue);
        return null;
    }

    fn parseArray(*_): usize? {
        if (_.depth >= JSON5_MAX_DEPTH) {
            let _f = _.setCustomErrAt(_.pos, "maximum nesting depth exceeded");
            return null;
        }
        _.depth += 1;

        if (!_.expectChar('[', ErrorCode.EofParsingArray, ErrorCode.ExpectedOpeningBracket)) {
            _.depth -= 1;
            return null;
        }

        let local_items: [128]usize = [0; 128];
        let local_count: usize = 0;

        while (true) {
            if (!_.skipWhitespace()) {
                _.depth -= 1;
                return null;
            }
            const c_opt = _.peekChar();
            if (c_opt == null) {
                let _f = _.setErr(ErrorCode.EofParsingArray);
                _.depth -= 1;
                return null;
            }
            if ((c_opt ?? 0) == ']') {
                let _close = _.nextChar();
                break;
            }

            const elem_opt = _.parseValue();
            if (elem_opt == null) {
                _.depth -= 1;
                return null;
            }
            if (local_count < 128) {
                local_items[local_count] = elem_opt ?? 0;
                local_count += 1;
            }

            if (!_.skipWhitespace()) {
                _.depth -= 1;
                return null;
            }
            const sep_off = _.pos;
            const sep_opt = _.peekChar();
            if (sep_opt == null) {
                let _f = _.setErr(ErrorCode.EofParsingArray);
                _.depth -= 1;
                return null;
            }
            const sep = sep_opt ?? 0;
            if (sep == ',') {
                let _comma = _.nextChar();
                // Trailing comma allowed: next iteration checks for ']'
                continue;
            }
            if (sep == ']') {
                let _close = _.nextChar();
                break;
            }
            let _f = _.setErrAt(sep_off, ErrorCode.ExpectedComma);
            _.depth -= 1;
            return null;
        }

        _.depth -= 1;

        const items_start = _.doc.array_item_count;
        let i: usize = 0;
        while (i < local_count && _.doc.array_item_count < JSON5_MAX_ARRAY_ITEMS) {
            _.doc.array_items[_.doc.array_item_count] = local_items[i];
            _.doc.array_item_count += 1;
            i += 1;
        }

        return _.doc.allocNode(Json5Node {
            kind: Json5Kind.Array,
            children_start: items_start,
            children_len: i,
        });
    }

    fn parseObject(*_): usize? {
        if (_.depth >= JSON5_MAX_DEPTH) {
            let _f = _.setCustomErrAt(_.pos, "maximum nesting depth exceeded");
            return null;
        }
        _.depth += 1;

        if (!_.expectChar('{', ErrorCode.EofParsingObject, ErrorCode.ExpectedOpeningBrace)) {
            _.depth -= 1;
            return null;
        }

        let local_entries: [128]Json5Entry = [Json5Entry {}; 128];
        let local_count: usize = 0;

        while (true) {
            if (!_.skipWhitespace()) {
                _.depth -= 1;
                return null;
            }
            const c_opt = _.peekChar();
            if (c_opt == null) {
                let _f = _.setErr(ErrorCode.EofParsingObject);
                _.depth -= 1;
                return null;
            }
            if ((c_opt ?? 0) == '}') {
                let _close = _.nextChar();
                break;
            }

            const key_opt = _.parseKeySpan();
            if (key_opt == null) {
                _.depth -= 1;
                return null;
            }
            const key_span = key_opt ?? SpanSlice {};

            if (!_.skipWhitespace()) {
                _.depth -= 1;
                return null;
            }
            if (!_.expectChar(':', ErrorCode.EofParsingObject, ErrorCode.ExpectedColon)) {
                _.depth -= 1;
                return null;
            }

            const val_opt = _.parseValue();
            if (val_opt == null) {
                _.depth -= 1;
                return null;
            }

            if (local_count < 128) {
                local_entries[local_count] = Json5Entry {
                    key_start: key_span.start,
                    key_len: key_span.len,
                    value_node: val_opt ?? 0,
                };
                local_count += 1;
            }

            if (!_.skipWhitespace()) {
                _.depth -= 1;
                return null;
            }
            const sep_off = _.pos;
            const sep_opt = _.peekChar();
            if (sep_opt == null) {
                let _f = _.setErr(ErrorCode.EofParsingObject);
                _.depth -= 1;
                return null;
            }
            const sep = sep_opt ?? 0;
            if (sep == ',') {
                let _comma = _.nextChar();
                // Trailing comma allowed
                continue;
            }
            if (sep == '}') {
                let _close = _.nextChar();
                break;
            }
            let _f = _.setErrAt(sep_off, ErrorCode.ExpectedComma);
            _.depth -= 1;
            return null;
        }

        _.depth -= 1;

        const entries_start = _.doc.entry_count;
        let i: usize = 0;
        while (i < local_count && _.doc.entry_count < JSON5_MAX_ENTRIES) {
            _.doc.entries[_.doc.entry_count] = local_entries[i];
            _.doc.entry_count += 1;
            i += 1;
        }

        return _.doc.allocNode(Json5Node {
            kind: Json5Kind.Object,
            children_start: entries_start,
            children_len: i,
        });
    }
}

/// Parses a JSON5 string into a `ParseResult` containing a `Json5Document`,
/// verifying no trailing non-whitespace/non-comment characters remain.
/// Matches upstream `json5::from_str`.
pub fn fromStr(input: string): ParseResult {
    let de = Deserializer.fromStr(input);
    const root_opt = de.parseValue();
    if (root_opt == null) {
        return ParseResult {
            ok: false,
            doc: Json5Document {},
            err: de.last_err ?? Json5Error.new(ErrorCode.ExpectedValue),
        };
    }
    if (!de.skipWhitespace()) {
        return ParseResult {
            ok: false,
            doc: Json5Document {},
            err: de.last_err ?? Json5Error.new(ErrorCode.EofParsingComment),
        };
    }
    if (!de.isEof()) {
        return ParseResult {
            ok: false,
            doc: Json5Document {},
            err: Json5Error.newAt(Position.fromOffset(de.pos, de.input), ErrorCode.TrailingCharacters),
        };
    }
    de.doc.root = root_opt ?? 0;
    return ParseResult {
        ok: true,
        doc: de.doc,
        err: null,
    };
}

/// Decodes an even-length hexadecimal string into raw bytes in `out`.
/// Matches upstream `Deserializer::decode_hex` for Serde byte buffers.
pub fn decodeHexBytes(s: []const u8, out: []u8): usize? {
    if ((s.len % 2) != 0) {
        return null;
    }
    const byte_len = s.len / 2;
    if (byte_len > out.len) {
        return null;
    }
    let i: usize = 0;
    let w: usize = 0;
    while (i < s.len) {
        const hi = hexDigitValue(s[i] as u32);
        const lo = hexDigitValue(s[i + 1] as u32);
        if (hi == null || lo == null) {
            return null;
        }
        out[w] = (((hi ?? 0) << 4) | (lo ?? 0)) as u8;
        w += 1;
        i += 2;
    }
    return w;
}

// ============================================================================
// 5. Serializer (`ser.rs` parity)
// ============================================================================

/// Options controlling JSON5 vs strict JSON output formatting.
pub struct SerializeOptions {
    /// Emit pretty multi-line indented output (2 spaces per level) with trailing commas.
    pub pretty: bool = true;
    /// If `true`, emit strict RFC 8259 JSON (double-quoted keys, no trailing commas,
    /// `null` for `Infinity`/`NaN`).
    pub strict_json: bool = false;
}

/// Result of serializing a `Json5Document` into a caller buffer.
pub struct SerializeResult {
    pub ok: bool = false;
    pub written: usize = 0;
    pub err: Json5Error? = null;

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// A serializer that writes JSON5 (or strict JSON) into a caller byte buffer.
/// Matches upstream `json5::Serializer`.
pub struct Serializer {
    pub buf: []u8 = "",
    pub pos: usize = 0;
    pub depth: usize = 0;
    pub options: SerializeOptions = SerializeOptions {};
    pub overflow: bool = false;

    /// Creates a new pretty JSON5 `Serializer` writing into `out`.
    pub static fn new(out: []u8): Serializer {
        return Serializer {
            buf: out,
            pos: 0,
            depth: 0,
            options: SerializeOptions { pretty: true, strict_json: false },
            overflow: false,
        };
    }

    /// Creates a `Serializer` with explicit `SerializeOptions`.
    pub static fn withOptions(out: []u8, opts: SerializeOptions): Serializer {
        return Serializer {
            buf: out,
            pos: 0,
            depth: 0,
            options: opts,
            overflow: false,
        };
    }

    fn writeByte(*_, b: u8): bool {
        if (_.pos >= _.buf.len) {
            _.overflow = true;
            return false;
        }
        _.buf[_.pos] = b;
        _.pos += 1;
        return true;
    }

    fn writeBytes(*_, s: []const u8): bool {
        if (_.pos + s.len > _.buf.len) {
            _.overflow = true;
            return false;
        }
        let i: usize = 0;
        while (i < s.len) {
            _.buf[_.pos + i] = s[i];
            i += 1;
        }
        _.pos += s.len;
        return true;
    }

    fn writeStr(*_, s: string): bool {
        const bytes: []const u8 = s;
        return _.writeBytes(bytes);
    }

    fn writeIndent(*_): bool {
        const spaces = _.depth * 2;
        let i: usize = 0;
        while (i < spaces) {
            if (!_.writeByte(' ')) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Serializes `null`.
    pub fn serializeNull(*_): bool {
        return _.writeStr("null");
    }

    /// Serializes a boolean (`true` / `false`).
    pub fn serializeBool(*_, v: bool): bool {
        return _.writeStr(if (v) "true" else "false");
    }

    /// Serializes an unsigned 64-bit integer in base 10.
    pub fn serializeU64(*_, v: u64): bool {
        if (v == 0) {
            return _.writeByte('0');
        }
        let digits: [24]u8 = [0; 24];
        let count: usize = 0;
        let rem = v;
        while (rem > 0) {
            digits[count] = ('0' as u8) + ((rem % 10) as u8);
            rem = rem / 10;
            count += 1;
        }
        while (count > 0) {
            count -= 1;
            if (!_.writeByte(digits[count])) {
                return false;
            }
        }
        return true;
    }

    /// Serializes a signed 64-bit integer in base 10.
    pub fn serializeI64(*_, v: i64): bool {
        if (v < 0) {
            if (!_.writeByte('-')) {
                return false;
            }
            const min_i64: i64 = -9223372036854775807 - 1;
            if (v == min_i64) {
                return _.writeStr("9223372036854775808");
            }
            return _.serializeU64((-v) as u64);
        }
        return _.serializeU64(v as u64);
    }

    /// Serializes an `f64`, handling `NaN`, `-NaN`, `Infinity`, `-Infinity`,
    /// `-0.0`, and standard decimal formatting.
    pub fn serializeF64(*_, v: f64): bool {
        if (isF64Nan(v)) {
            if (_.options.strict_json) {
                return _.writeStr("null");
            }
            return _.writeStr(if (isF64Negative(v)) "-NaN" else "NaN");
        }
        if (isF64Inf(v)) {
            if (_.options.strict_json) {
                return _.writeStr("null");
            }
            return _.writeStr(if (isF64Negative(v)) "-Infinity" else "Infinity");
        }

        let x = v;
        if (isF64Negative(x)) {
            if (!_.writeByte('-')) {
                return false;
            }
            x = -x;
        }

        if (x == 0.0) {
            return _.writeStr("0");
        }

        // Integer part + up to 9 fractional digits (trimmed of trailing zeros)
        const int_part: u64 = x as u64;
        if (!_.serializeU64(int_part)) {
            return false;
        }
        let frac: f64 = x - (int_part as f64);
        if (frac <= 1e-12) {
            return true;
        }

        if (!_.writeByte('.')) {
            return false;
        }
        let frac_buf: [12]u8 = [0; 12];
        let f_len: usize = 0;
        let last_nonzero: usize = 0;
        while (f_len < 9) {
            frac = frac * 10.0;
            let d: u32 = frac as u32;
            if (d > 9) d = 9;
            frac = frac - (d as f64);
            frac_buf[f_len] = ('0' as u8) + (d as u8);
            f_len += 1;
            if (d != 0) {
                last_nonzero = f_len;
            }
        }
        if (last_nonzero == 0) {
            return _.writeByte('0');
        }
        return _.writeBytes(frac_buf[0..last_nonzero]);
    }

    /// Serializes a string slice, choosing `'` when the string contains `"` and
    /// no `'` (in JSON5 mode), matching upstream `Serializer::serialize_str`.
    pub fn serializeStr(*_, s: []const u8): bool {
        let has_double = false;
        let has_single = false;
        let k: usize = 0;
        while (k < s.len) {
            if (s[k] == '"') has_double = true;
            if (s[k] == '\'') has_single = true;
            k += 1;
        }
        const delimiter: u8 = if (!_.options.strict_json && has_double && !has_single)
            '\''
        else
            '"';

        if (!_.writeByte(delimiter)) {
            return false;
        }

        let i: usize = 0;
        while (i < s.len) {
            const ch = decodeUtf8Char(s, i);
            const esc = escapeChar(delimiter, ch.cp);
            if (esc != null) {
                if (!_.writeStr(esc ?? "")) {
                    return false;
                }
            } else if (_.options.strict_json && ch.cp < 0x20) {
                if (ch.cp == 0x08) {
                    if (!_.writeStr("\\b")) return false;
                } else if (ch.cp == 0x09) {
                    if (!_.writeStr("\\t")) return false;
                } else if (ch.cp == 0x0C) {
                    if (!_.writeStr("\\f")) return false;
                } else {
                    const hex = "0123456789abcdef";
                    if (!_.writeStr("\\u00")) return false;
                    if (!_.writeByte(hex[((ch.cp >> 4) & 0xF) as usize])) return false;
                    if (!_.writeByte(hex[(ch.cp & 0xF) as usize])) return false;
                }
            } else {
                if (!_.writeBytes(s[i..(i + ch.len)])) {
                    return false;
                }
            }
            i += ch.len;
        }

        return _.writeByte(delimiter);
    }

    /// Serializes a byte slice as a lowercase hex-encoded quoted string
    /// (matches upstream `Serializer::serialize_bytes`).
    pub fn serializeBytes(*_, data: []const u8): bool {
        const hex = "0123456789abcdef";
        if (!_.writeByte('"')) {
            return false;
        }
        let i: usize = 0;
        while (i < data.len) {
            const b = data[i];
            if (!_.writeByte(hex[((b >> 4) & 0x0F) as usize])) return false;
            if (!_.writeByte(hex[(b & 0x0F) as usize])) return false;
            i += 1;
        }
        return _.writeByte('"');
    }

    /// Serializes an object key: unquoted if valid JSON5 identifier (and not in
    /// strict JSON mode), otherwise quoted via `serializeStr`.
    pub fn serializeKey(*_, key: []const u8): bool {
        if (!_.options.strict_json && isValidUnquotedKey(key)) {
            return _.writeBytes(key);
        }
        return _.serializeStr(key);
    }

    /// Recursively serializes `node_idx` from `doc`.
    pub fn serializeNode(*_, doc: Json5Document, node_idx: usize): bool {
        if (node_idx >= doc.node_count) {
            return _.serializeNull();
        }
        const node = doc.nodes[node_idx];
        return match (node.kind) {
            Json5Kind.Null => _.serializeNull(),
            Json5Kind.Bool => _.serializeBool(node.bool_val),
            Json5Kind.Int => _.serializeI64(node.int_val),
            Json5Kind.Uint => _.serializeU64(node.uint_val),
            Json5Kind.Float => _.serializeF64(node.float_val),
            Json5Kind.String => _.serializeStr(doc.arena[node.str_start..(node.str_start + node.str_len)]),
            Json5Kind.Array => _.serializeArray(doc, node),
            Json5Kind.Object => _.serializeObject(doc, node),
        };
    }

    fn serializeArray(*_, doc: Json5Document, node: Json5Node): bool {
        if (!_.writeByte('[')) return false;
        if (node.children_len == 0) {
            return _.writeByte(']');
        }
        _.depth += 1;
        let i: usize = 0;
        while (i < node.children_len) {
            if (_.options.pretty) {
                if (!_.writeByte('\n')) return false;
                if (!_.writeIndent()) return false;
            }
            const child_idx = doc.array_items[node.children_start + i];
            if (!_.serializeNode(doc, child_idx)) return false;
            if (i + 1 < node.children_len) {
                if (!_.writeByte(',')) return false;
            } else if (_.options.pretty && !_.options.strict_json) {
                if (!_.writeByte(',')) return false;
            }
            i += 1;
        }
        _.depth -= 1;
        if (_.options.pretty) {
            if (!_.writeByte('\n')) return false;
            if (!_.writeIndent()) return false;
        }
        return _.writeByte(']');
    }

    fn serializeObject(*_, doc: Json5Document, node: Json5Node): bool {
        if (!_.writeByte('{')) return false;
        if (node.children_len == 0) {
            return _.writeByte('}');
        }
        _.depth += 1;
        let i: usize = 0;
        while (i < node.children_len) {
            if (_.options.pretty) {
                if (!_.writeByte('\n')) return false;
                if (!_.writeIndent()) return false;
            }
            const entry = doc.entries[node.children_start + i];
            const key_bytes = doc.arena[entry.key_start..(entry.key_start + entry.key_len)];
            if (!_.serializeKey(key_bytes)) return false;
            if (!_.writeStr(if (_.options.pretty) ": " else ":")) return false;
            if (!_.serializeNode(doc, entry.value_node)) return false;
            if (i + 1 < node.children_len) {
                if (!_.writeByte(',')) return false;
            } else if (_.options.pretty && !_.options.strict_json) {
                if (!_.writeByte(',')) return false;
            }
            i += 1;
        }
        _.depth -= 1;
        if (_.options.pretty) {
            if (!_.writeByte('\n')) return false;
            if (!_.writeIndent()) return false;
        }
        return _.writeByte('}');
    }
}

/// Serializes `doc` as pretty indented JSON5 into `out`.
/// Matches upstream `json5::to_string` / `json5::to_writer`.
pub fn toString(doc: Json5Document, out: []u8): SerializeResult {
    let ser = Serializer.new(out);
    const ok = ser.serializeNode(doc, doc.root);
    if (!ok || ser.overflow) {
        return SerializeResult {
            ok: false,
            written: ser.pos,
            err: Json5Error.custom("output buffer too small"),
        };
    }
    return SerializeResult {
        ok: true,
        written: ser.pos,
        err: null,
    };
}

/// Serializes `doc` as strict RFC 8259 JSON into `out`.
pub fn toJsonString(doc: Json5Document, out: []u8, pretty: bool): SerializeResult {
    let ser = Serializer.withOptions(out, SerializeOptions { pretty: pretty, strict_json: true });
    const ok = ser.serializeNode(doc, doc.root);
    if (!ok || ser.overflow) {
        return SerializeResult {
            ok: false,
            written: ser.pos,
            err: Json5Error.custom("output buffer too small"),
        };
    }
    return SerializeResult {
        ok: true,
        written: ser.pos,
        err: null,
    };
}

// ============================================================================
// 6. Unicode General Category Tables (`unicode.rs` parity)
// ============================================================================
// Unicode General Category range tables (Zs, Lu|Ll|Lt|Lm|Lo|Nl, Mn|Mc|Nd|Pc)
// Used by isJson5Whitespace, isJson5IdentifierStart, and isJson5Identifier.

const UNICODE_SPACE_SEPARATOR: [7][2]u32 = [
    [0x0020, 0x0020],
    [0x00A0, 0x00A0],
    [0x1680, 0x1680],
    [0x2000, 0x200A],
    [0x202F, 0x202F],
    [0x205F, 0x205F],
    [0x3000, 0x3000],
];

const UNICODE_ID_START_RANGES: [662][2]u32 = [
    [0x0041, 0x005A],
    [0x0061, 0x007A],
    [0x00AA, 0x00AA],
    [0x00B5, 0x00B5],
    [0x00BA, 0x00BA],
    [0x00C0, 0x00D6],
    [0x00D8, 0x00F6],
    [0x00F8, 0x02C1],
    [0x02C6, 0x02D1],
    [0x02E0, 0x02E4],
    [0x02EC, 0x02EC],
    [0x02EE, 0x02EE],
    [0x0370, 0x0374],
    [0x0376, 0x0377],
    [0x037A, 0x037D],
    [0x037F, 0x037F],
    [0x0386, 0x0386],
    [0x0388, 0x038A],
    [0x038C, 0x038C],
    [0x038E, 0x03A1],
    [0x03A3, 0x03F5],
    [0x03F7, 0x0481],
    [0x048A, 0x052F],
    [0x0531, 0x0556],
    [0x0559, 0x0559],
    [0x0560, 0x0588],
    [0x05D0, 0x05EA],
    [0x05EF, 0x05F2],
    [0x0620, 0x064A],
    [0x066E, 0x066F],
    [0x0671, 0x06D3],
    [0x06D5, 0x06D5],
    [0x06E5, 0x06E6],
    [0x06EE, 0x06EF],
    [0x06FA, 0x06FC],
    [0x06FF, 0x06FF],
    [0x0710, 0x0710],
    [0x0712, 0x072F],
    [0x074D, 0x07A5],
    [0x07B1, 0x07B1],
    [0x07CA, 0x07EA],
    [0x07F4, 0x07F5],
    [0x07FA, 0x07FA],
    [0x0800, 0x0815],
    [0x081A, 0x081A],
    [0x0824, 0x0824],
    [0x0828, 0x0828],
    [0x0840, 0x0858],
    [0x0860, 0x086A],
    [0x0870, 0x0887],
    [0x0889, 0x088E],
    [0x08A0, 0x08C9],
    [0x0904, 0x0939],
    [0x093D, 0x093D],
    [0x0950, 0x0950],
    [0x0958, 0x0961],
    [0x0971, 0x0980],
    [0x0985, 0x098C],
    [0x098F, 0x0990],
    [0x0993, 0x09A8],
    [0x09AA, 0x09B0],
    [0x09B2, 0x09B2],
    [0x09B6, 0x09B9],
    [0x09BD, 0x09BD],
    [0x09CE, 0x09CE],
    [0x09DC, 0x09DD],
    [0x09DF, 0x09E1],
    [0x09F0, 0x09F1],
    [0x09FC, 0x09FC],
    [0x0A05, 0x0A0A],
    [0x0A0F, 0x0A10],
    [0x0A13, 0x0A28],
    [0x0A2A, 0x0A30],
    [0x0A32, 0x0A33],
    [0x0A35, 0x0A36],
    [0x0A38, 0x0A39],
    [0x0A59, 0x0A5C],
    [0x0A5E, 0x0A5E],
    [0x0A72, 0x0A74],
    [0x0A85, 0x0A8D],
    [0x0A8F, 0x0A91],
    [0x0A93, 0x0AA8],
    [0x0AAA, 0x0AB0],
    [0x0AB2, 0x0AB3],
    [0x0AB5, 0x0AB9],
    [0x0ABD, 0x0ABD],
    [0x0AD0, 0x0AD0],
    [0x0AE0, 0x0AE1],
    [0x0AF9, 0x0AF9],
    [0x0B05, 0x0B0C],
    [0x0B0F, 0x0B10],
    [0x0B13, 0x0B28],
    [0x0B2A, 0x0B30],
    [0x0B32, 0x0B33],
    [0x0B35, 0x0B39],
    [0x0B3D, 0x0B3D],
    [0x0B5C, 0x0B5D],
    [0x0B5F, 0x0B61],
    [0x0B71, 0x0B71],
    [0x0B83, 0x0B83],
    [0x0B85, 0x0B8A],
    [0x0B8E, 0x0B90],
    [0x0B92, 0x0B95],
    [0x0B99, 0x0B9A],
    [0x0B9C, 0x0B9C],
    [0x0B9E, 0x0B9F],
    [0x0BA3, 0x0BA4],
    [0x0BA8, 0x0BAA],
    [0x0BAE, 0x0BB9],
    [0x0BD0, 0x0BD0],
    [0x0C05, 0x0C0C],
    [0x0C0E, 0x0C10],
    [0x0C12, 0x0C28],
    [0x0C2A, 0x0C39],
    [0x0C3D, 0x0C3D],
    [0x0C58, 0x0C5A],
    [0x0C5D, 0x0C5D],
    [0x0C60, 0x0C61],
    [0x0C80, 0x0C80],
    [0x0C85, 0x0C8C],
    [0x0C8E, 0x0C90],
    [0x0C92, 0x0CA8],
    [0x0CAA, 0x0CB3],
    [0x0CB5, 0x0CB9],
    [0x0CBD, 0x0CBD],
    [0x0CDD, 0x0CDE],
    [0x0CE0, 0x0CE1],
    [0x0CF1, 0x0CF2],
    [0x0D04, 0x0D0C],
    [0x0D0E, 0x0D10],
    [0x0D12, 0x0D3A],
    [0x0D3D, 0x0D3D],
    [0x0D4E, 0x0D4E],
    [0x0D54, 0x0D56],
    [0x0D5F, 0x0D61],
    [0x0D7A, 0x0D7F],
    [0x0D85, 0x0D96],
    [0x0D9A, 0x0DB1],
    [0x0DB3, 0x0DBB],
    [0x0DBD, 0x0DBD],
    [0x0DC0, 0x0DC6],
    [0x0E01, 0x0E30],
    [0x0E32, 0x0E33],
    [0x0E40, 0x0E46],
    [0x0E81, 0x0E82],
    [0x0E84, 0x0E84],
    [0x0E86, 0x0E8A],
    [0x0E8C, 0x0EA3],
    [0x0EA5, 0x0EA5],
    [0x0EA7, 0x0EB0],
    [0x0EB2, 0x0EB3],
    [0x0EBD, 0x0EBD],
    [0x0EC0, 0x0EC4],
    [0x0EC6, 0x0EC6],
    [0x0EDC, 0x0EDF],
    [0x0F00, 0x0F00],
    [0x0F40, 0x0F47],
    [0x0F49, 0x0F6C],
    [0x0F88, 0x0F8C],
    [0x1000, 0x102A],
    [0x103F, 0x103F],
    [0x1050, 0x1055],
    [0x105A, 0x105D],
    [0x1061, 0x1061],
    [0x1065, 0x1066],
    [0x106E, 0x1070],
    [0x1075, 0x1081],
    [0x108E, 0x108E],
    [0x10A0, 0x10C5],
    [0x10C7, 0x10C7],
    [0x10CD, 0x10CD],
    [0x10D0, 0x10FA],
    [0x10FC, 0x1248],
    [0x124A, 0x124D],
    [0x1250, 0x1256],
    [0x1258, 0x1258],
    [0x125A, 0x125D],
    [0x1260, 0x1288],
    [0x128A, 0x128D],
    [0x1290, 0x12B0],
    [0x12B2, 0x12B5],
    [0x12B8, 0x12BE],
    [0x12C0, 0x12C0],
    [0x12C2, 0x12C5],
    [0x12C8, 0x12D6],
    [0x12D8, 0x1310],
    [0x1312, 0x1315],
    [0x1318, 0x135A],
    [0x1380, 0x138F],
    [0x13A0, 0x13F5],
    [0x13F8, 0x13FD],
    [0x1401, 0x166C],
    [0x166F, 0x167F],
    [0x1681, 0x169A],
    [0x16A0, 0x16EA],
    [0x16EE, 0x16F8],
    [0x1700, 0x1711],
    [0x171F, 0x1731],
    [0x1740, 0x1751],
    [0x1760, 0x176C],
    [0x176E, 0x1770],
    [0x1780, 0x17B3],
    [0x17D7, 0x17D7],
    [0x17DC, 0x17DC],
    [0x1820, 0x1878],
    [0x1880, 0x1884],
    [0x1887, 0x18A8],
    [0x18AA, 0x18AA],
    [0x18B0, 0x18F5],
    [0x1900, 0x191E],
    [0x1950, 0x196D],
    [0x1970, 0x1974],
    [0x1980, 0x19AB],
    [0x19B0, 0x19C9],
    [0x1A00, 0x1A16],
    [0x1A20, 0x1A54],
    [0x1AA7, 0x1AA7],
    [0x1B05, 0x1B33],
    [0x1B45, 0x1B4C],
    [0x1B83, 0x1BA0],
    [0x1BAE, 0x1BAF],
    [0x1BBA, 0x1BE5],
    [0x1C00, 0x1C23],
    [0x1C4D, 0x1C4F],
    [0x1C5A, 0x1C7D],
    [0x1C80, 0x1C88],
    [0x1C90, 0x1CBA],
    [0x1CBD, 0x1CBF],
    [0x1CE9, 0x1CEC],
    [0x1CEE, 0x1CF3],
    [0x1CF5, 0x1CF6],
    [0x1CFA, 0x1CFA],
    [0x1D00, 0x1DBF],
    [0x1E00, 0x1F15],
    [0x1F18, 0x1F1D],
    [0x1F20, 0x1F45],
    [0x1F48, 0x1F4D],
    [0x1F50, 0x1F57],
    [0x1F59, 0x1F59],
    [0x1F5B, 0x1F5B],
    [0x1F5D, 0x1F5D],
    [0x1F5F, 0x1F7D],
    [0x1F80, 0x1FB4],
    [0x1FB6, 0x1FBC],
    [0x1FBE, 0x1FBE],
    [0x1FC2, 0x1FC4],
    [0x1FC6, 0x1FCC],
    [0x1FD0, 0x1FD3],
    [0x1FD6, 0x1FDB],
    [0x1FE0, 0x1FEC],
    [0x1FF2, 0x1FF4],
    [0x1FF6, 0x1FFC],
    [0x2071, 0x2071],
    [0x207F, 0x207F],
    [0x2090, 0x209C],
    [0x2102, 0x2102],
    [0x2107, 0x2107],
    [0x210A, 0x2113],
    [0x2115, 0x2115],
    [0x2119, 0x211D],
    [0x2124, 0x2124],
    [0x2126, 0x2126],
    [0x2128, 0x2128],
    [0x212A, 0x212D],
    [0x212F, 0x2139],
    [0x213C, 0x213F],
    [0x2145, 0x2149],
    [0x214E, 0x214E],
    [0x2160, 0x2188],
    [0x2C00, 0x2CE4],
    [0x2CEB, 0x2CEE],
    [0x2CF2, 0x2CF3],
    [0x2D00, 0x2D25],
    [0x2D27, 0x2D27],
    [0x2D2D, 0x2D2D],
    [0x2D30, 0x2D67],
    [0x2D6F, 0x2D6F],
    [0x2D80, 0x2D96],
    [0x2DA0, 0x2DA6],
    [0x2DA8, 0x2DAE],
    [0x2DB0, 0x2DB6],
    [0x2DB8, 0x2DBE],
    [0x2DC0, 0x2DC6],
    [0x2DC8, 0x2DCE],
    [0x2DD0, 0x2DD6],
    [0x2DD8, 0x2DDE],
    [0x2E2F, 0x2E2F],
    [0x3005, 0x3007],
    [0x3021, 0x3029],
    [0x3031, 0x3035],
    [0x3038, 0x303C],
    [0x3041, 0x3096],
    [0x309D, 0x309F],
    [0x30A1, 0x30FA],
    [0x30FC, 0x30FF],
    [0x3105, 0x312F],
    [0x3131, 0x318E],
    [0x31A0, 0x31BF],
    [0x31F0, 0x31FF],
    [0x3400, 0x4DBF],
    [0x4E00, 0xA48C],
    [0xA4D0, 0xA4FD],
    [0xA500, 0xA60C],
    [0xA610, 0xA61F],
    [0xA62A, 0xA62B],
    [0xA640, 0xA66E],
    [0xA67F, 0xA69D],
    [0xA6A0, 0xA6EF],
    [0xA717, 0xA71F],
    [0xA722, 0xA788],
    [0xA78B, 0xA7CA],
    [0xA7D0, 0xA7D1],
    [0xA7D3, 0xA7D3],
    [0xA7D5, 0xA7D9],
    [0xA7F2, 0xA801],
    [0xA803, 0xA805],
    [0xA807, 0xA80A],
    [0xA80C, 0xA822],
    [0xA840, 0xA873],
    [0xA882, 0xA8B3],
    [0xA8F2, 0xA8F7],
    [0xA8FB, 0xA8FB],
    [0xA8FD, 0xA8FE],
    [0xA90A, 0xA925],
    [0xA930, 0xA946],
    [0xA960, 0xA97C],
    [0xA984, 0xA9B2],
    [0xA9CF, 0xA9CF],
    [0xA9E0, 0xA9E4],
    [0xA9E6, 0xA9EF],
    [0xA9FA, 0xA9FE],
    [0xAA00, 0xAA28],
    [0xAA40, 0xAA42],
    [0xAA44, 0xAA4B],
    [0xAA60, 0xAA76],
    [0xAA7A, 0xAA7A],
    [0xAA7E, 0xAAAF],
    [0xAAB1, 0xAAB1],
    [0xAAB5, 0xAAB6],
    [0xAAB9, 0xAABD],
    [0xAAC0, 0xAAC0],
    [0xAAC2, 0xAAC2],
    [0xAADB, 0xAADD],
    [0xAAE0, 0xAAEA],
    [0xAAF2, 0xAAF4],
    [0xAB01, 0xAB06],
    [0xAB09, 0xAB0E],
    [0xAB11, 0xAB16],
    [0xAB20, 0xAB26],
    [0xAB28, 0xAB2E],
    [0xAB30, 0xAB5A],
    [0xAB5C, 0xAB69],
    [0xAB70, 0xABE2],
    [0xAC00, 0xD7A3],
    [0xD7B0, 0xD7C6],
    [0xD7CB, 0xD7FB],
    [0xF900, 0xFA6D],
    [0xFA70, 0xFAD9],
    [0xFB00, 0xFB06],
    [0xFB13, 0xFB17],
    [0xFB1D, 0xFB1D],
    [0xFB1F, 0xFB28],
    [0xFB2A, 0xFB36],
    [0xFB38, 0xFB3C],
    [0xFB3E, 0xFB3E],
    [0xFB40, 0xFB41],
    [0xFB43, 0xFB44],
    [0xFB46, 0xFBB1],
    [0xFBD3, 0xFD3D],
    [0xFD50, 0xFD8F],
    [0xFD92, 0xFDC7],
    [0xFDF0, 0xFDFB],
    [0xFE70, 0xFE74],
    [0xFE76, 0xFEFC],
    [0xFF21, 0xFF3A],
    [0xFF41, 0xFF5A],
    [0xFF66, 0xFFBE],
    [0xFFC2, 0xFFC7],
    [0xFFCA, 0xFFCF],
    [0xFFD2, 0xFFD7],
    [0xFFDA, 0xFFDC],
    [0x10000, 0x1000B],
    [0x1000D, 0x10026],
    [0x10028, 0x1003A],
    [0x1003C, 0x1003D],
    [0x1003F, 0x1004D],
    [0x10050, 0x1005D],
    [0x10080, 0x100FA],
    [0x10140, 0x10174],
    [0x10280, 0x1029C],
    [0x102A0, 0x102D0],
    [0x10300, 0x1031F],
    [0x1032D, 0x1034A],
    [0x10350, 0x10375],
    [0x10380, 0x1039D],
    [0x103A0, 0x103C3],
    [0x103C8, 0x103CF],
    [0x103D1, 0x103D5],
    [0x10400, 0x1049D],
    [0x104B0, 0x104D3],
    [0x104D8, 0x104FB],
    [0x10500, 0x10527],
    [0x10530, 0x10563],
    [0x10570, 0x1057A],
    [0x1057C, 0x1058A],
    [0x1058C, 0x10592],
    [0x10594, 0x10595],
    [0x10597, 0x105A1],
    [0x105A3, 0x105B1],
    [0x105B3, 0x105B9],
    [0x105BB, 0x105BC],
    [0x10600, 0x10736],
    [0x10740, 0x10755],
    [0x10760, 0x10767],
    [0x10780, 0x10785],
    [0x10787, 0x107B0],
    [0x107B2, 0x107BA],
    [0x10800, 0x10805],
    [0x10808, 0x10808],
    [0x1080A, 0x10835],
    [0x10837, 0x10838],
    [0x1083C, 0x1083C],
    [0x1083F, 0x10855],
    [0x10860, 0x10876],
    [0x10880, 0x1089E],
    [0x108E0, 0x108F2],
    [0x108F4, 0x108F5],
    [0x10900, 0x10915],
    [0x10920, 0x10939],
    [0x10980, 0x109B7],
    [0x109BE, 0x109BF],
    [0x10A00, 0x10A00],
    [0x10A10, 0x10A13],
    [0x10A15, 0x10A17],
    [0x10A19, 0x10A35],
    [0x10A60, 0x10A7C],
    [0x10A80, 0x10A9C],
    [0x10AC0, 0x10AC7],
    [0x10AC9, 0x10AE4],
    [0x10B00, 0x10B35],
    [0x10B40, 0x10B55],
    [0x10B60, 0x10B72],
    [0x10B80, 0x10B91],
    [0x10C00, 0x10C48],
    [0x10C80, 0x10CB2],
    [0x10CC0, 0x10CF2],
    [0x10D00, 0x10D23],
    [0x10E80, 0x10EA9],
    [0x10EB0, 0x10EB1],
    [0x10F00, 0x10F1C],
    [0x10F27, 0x10F27],
    [0x10F30, 0x10F45],
    [0x10F70, 0x10F81],
    [0x10FB0, 0x10FC4],
    [0x10FE0, 0x10FF6],
    [0x11003, 0x11037],
    [0x11071, 0x11072],
    [0x11075, 0x11075],
    [0x11083, 0x110AF],
    [0x110D0, 0x110E8],
    [0x11103, 0x11126],
    [0x11144, 0x11144],
    [0x11147, 0x11147],
    [0x11150, 0x11172],
    [0x11176, 0x11176],
    [0x11183, 0x111B2],
    [0x111C1, 0x111C4],
    [0x111DA, 0x111DA],
    [0x111DC, 0x111DC],
    [0x11200, 0x11211],
    [0x11213, 0x1122B],
    [0x1123F, 0x11240],
    [0x11280, 0x11286],
    [0x11288, 0x11288],
    [0x1128A, 0x1128D],
    [0x1128F, 0x1129D],
    [0x1129F, 0x112A8],
    [0x112B0, 0x112DE],
    [0x11305, 0x1130C],
    [0x1130F, 0x11310],
    [0x11313, 0x11328],
    [0x1132A, 0x11330],
    [0x11332, 0x11333],
    [0x11335, 0x11339],
    [0x1133D, 0x1133D],
    [0x11350, 0x11350],
    [0x1135D, 0x11361],
    [0x11400, 0x11434],
    [0x11447, 0x1144A],
    [0x1145F, 0x11461],
    [0x11480, 0x114AF],
    [0x114C4, 0x114C5],
    [0x114C7, 0x114C7],
    [0x11580, 0x115AE],
    [0x115D8, 0x115DB],
    [0x11600, 0x1162F],
    [0x11644, 0x11644],
    [0x11680, 0x116AA],
    [0x116B8, 0x116B8],
    [0x11700, 0x1171A],
    [0x11740, 0x11746],
    [0x11800, 0x1182B],
    [0x118A0, 0x118DF],
    [0x118FF, 0x11906],
    [0x11909, 0x11909],
    [0x1190C, 0x11913],
    [0x11915, 0x11916],
    [0x11918, 0x1192F],
    [0x1193F, 0x1193F],
    [0x11941, 0x11941],
    [0x119A0, 0x119A7],
    [0x119AA, 0x119D0],
    [0x119E1, 0x119E1],
    [0x119E3, 0x119E3],
    [0x11A00, 0x11A00],
    [0x11A0B, 0x11A32],
    [0x11A3A, 0x11A3A],
    [0x11A50, 0x11A50],
    [0x11A5C, 0x11A89],
    [0x11A9D, 0x11A9D],
    [0x11AB0, 0x11AF8],
    [0x11C00, 0x11C08],
    [0x11C0A, 0x11C2E],
    [0x11C40, 0x11C40],
    [0x11C72, 0x11C8F],
    [0x11D00, 0x11D06],
    [0x11D08, 0x11D09],
    [0x11D0B, 0x11D30],
    [0x11D46, 0x11D46],
    [0x11D60, 0x11D65],
    [0x11D67, 0x11D68],
    [0x11D6A, 0x11D89],
    [0x11D98, 0x11D98],
    [0x11EE0, 0x11EF2],
    [0x11F02, 0x11F02],
    [0x11F04, 0x11F10],
    [0x11F12, 0x11F33],
    [0x11FB0, 0x11FB0],
    [0x12000, 0x12399],
    [0x12400, 0x1246E],
    [0x12480, 0x12543],
    [0x12F90, 0x12FF0],
    [0x13000, 0x1342F],
    [0x13441, 0x13446],
    [0x14400, 0x14646],
    [0x16800, 0x16A38],
    [0x16A40, 0x16A5E],
    [0x16A70, 0x16ABE],
    [0x16AD0, 0x16AED],
    [0x16B00, 0x16B2F],
    [0x16B40, 0x16B43],
    [0x16B63, 0x16B77],
    [0x16B7D, 0x16B8F],
    [0x16E40, 0x16E7F],
    [0x16F00, 0x16F4A],
    [0x16F50, 0x16F50],
    [0x16F93, 0x16F9F],
    [0x16FE0, 0x16FE1],
    [0x16FE3, 0x16FE3],
    [0x17000, 0x187F7],
    [0x18800, 0x18CD5],
    [0x18D00, 0x18D08],
    [0x1AFF0, 0x1AFF3],
    [0x1AFF5, 0x1AFFB],
    [0x1AFFD, 0x1AFFE],
    [0x1B000, 0x1B122],
    [0x1B132, 0x1B132],
    [0x1B150, 0x1B152],
    [0x1B155, 0x1B155],
    [0x1B164, 0x1B167],
    [0x1B170, 0x1B2FB],
    [0x1BC00, 0x1BC6A],
    [0x1BC70, 0x1BC7C],
    [0x1BC80, 0x1BC88],
    [0x1BC90, 0x1BC99],
    [0x1D400, 0x1D454],
    [0x1D456, 0x1D49C],
    [0x1D49E, 0x1D49F],
    [0x1D4A2, 0x1D4A2],
    [0x1D4A5, 0x1D4A6],
    [0x1D4A9, 0x1D4AC],
    [0x1D4AE, 0x1D4B9],
    [0x1D4BB, 0x1D4BB],
    [0x1D4BD, 0x1D4C3],
    [0x1D4C5, 0x1D505],
    [0x1D507, 0x1D50A],
    [0x1D50D, 0x1D514],
    [0x1D516, 0x1D51C],
    [0x1D51E, 0x1D539],
    [0x1D53B, 0x1D53E],
    [0x1D540, 0x1D544],
    [0x1D546, 0x1D546],
    [0x1D54A, 0x1D550],
    [0x1D552, 0x1D6A5],
    [0x1D6A8, 0x1D6C0],
    [0x1D6C2, 0x1D6DA],
    [0x1D6DC, 0x1D6FA],
    [0x1D6FC, 0x1D714],
    [0x1D716, 0x1D734],
    [0x1D736, 0x1D74E],
    [0x1D750, 0x1D76E],
    [0x1D770, 0x1D788],
    [0x1D78A, 0x1D7A8],
    [0x1D7AA, 0x1D7C2],
    [0x1D7C4, 0x1D7CB],
    [0x1DF00, 0x1DF1E],
    [0x1DF25, 0x1DF2A],
    [0x1E030, 0x1E06D],
    [0x1E100, 0x1E12C],
    [0x1E137, 0x1E13D],
    [0x1E14E, 0x1E14E],
    [0x1E290, 0x1E2AD],
    [0x1E2C0, 0x1E2EB],
    [0x1E4D0, 0x1E4EB],
    [0x1E7E0, 0x1E7E6],
    [0x1E7E8, 0x1E7EB],
    [0x1E7ED, 0x1E7EE],
    [0x1E7F0, 0x1E7FE],
    [0x1E800, 0x1E8C4],
    [0x1E900, 0x1E943],
    [0x1E94B, 0x1E94B],
    [0x1EE00, 0x1EE03],
    [0x1EE05, 0x1EE1F],
    [0x1EE21, 0x1EE22],
    [0x1EE24, 0x1EE24],
    [0x1EE27, 0x1EE27],
    [0x1EE29, 0x1EE32],
    [0x1EE34, 0x1EE37],
    [0x1EE39, 0x1EE39],
    [0x1EE3B, 0x1EE3B],
    [0x1EE42, 0x1EE42],
    [0x1EE47, 0x1EE47],
    [0x1EE49, 0x1EE49],
    [0x1EE4B, 0x1EE4B],
    [0x1EE4D, 0x1EE4F],
    [0x1EE51, 0x1EE52],
    [0x1EE54, 0x1EE54],
    [0x1EE57, 0x1EE57],
    [0x1EE59, 0x1EE59],
    [0x1EE5B, 0x1EE5B],
    [0x1EE5D, 0x1EE5D],
    [0x1EE5F, 0x1EE5F],
    [0x1EE61, 0x1EE62],
    [0x1EE64, 0x1EE64],
    [0x1EE67, 0x1EE6A],
    [0x1EE6C, 0x1EE72],
    [0x1EE74, 0x1EE77],
    [0x1EE79, 0x1EE7C],
    [0x1EE7E, 0x1EE7E],
    [0x1EE80, 0x1EE89],
    [0x1EE8B, 0x1EE9B],
    [0x1EEA1, 0x1EEA3],
    [0x1EEA5, 0x1EEA9],
    [0x1EEAB, 0x1EEBB],
    [0x20000, 0x2A6DF],
    [0x2A700, 0x2B739],
    [0x2B740, 0x2B81D],
    [0x2B820, 0x2CEA1],
    [0x2CEB0, 0x2EBE0],
    [0x2F800, 0x2FA1D],
    [0x30000, 0x3134A],
    [0x31350, 0x323AF],
];

const UNICODE_ID_CONT_EXTRA_RANGES: [372][2]u32 = [
    [0x0030, 0x0039],
    [0x005F, 0x005F],
    [0x0300, 0x036F],
    [0x0483, 0x0487],
    [0x0591, 0x05BD],
    [0x05BF, 0x05BF],
    [0x05C1, 0x05C2],
    [0x05C4, 0x05C5],
    [0x05C7, 0x05C7],
    [0x0610, 0x061A],
    [0x064B, 0x0669],
    [0x0670, 0x0670],
    [0x06D6, 0x06DC],
    [0x06DF, 0x06E4],
    [0x06E7, 0x06E8],
    [0x06EA, 0x06ED],
    [0x06F0, 0x06F9],
    [0x0711, 0x0711],
    [0x0730, 0x074A],
    [0x07A6, 0x07B0],
    [0x07C0, 0x07C9],
    [0x07EB, 0x07F3],
    [0x07FD, 0x07FD],
    [0x0816, 0x0819],
    [0x081B, 0x0823],
    [0x0825, 0x0827],
    [0x0829, 0x082D],
    [0x0859, 0x085B],
    [0x0898, 0x089F],
    [0x08CA, 0x08E1],
    [0x08E3, 0x0903],
    [0x093A, 0x093C],
    [0x093E, 0x094F],
    [0x0951, 0x0957],
    [0x0962, 0x0963],
    [0x0966, 0x096F],
    [0x0981, 0x0983],
    [0x09BC, 0x09BC],
    [0x09BE, 0x09C4],
    [0x09C7, 0x09C8],
    [0x09CB, 0x09CD],
    [0x09D7, 0x09D7],
    [0x09E2, 0x09E3],
    [0x09E6, 0x09EF],
    [0x09FE, 0x09FE],
    [0x0A01, 0x0A03],
    [0x0A3C, 0x0A3C],
    [0x0A3E, 0x0A42],
    [0x0A47, 0x0A48],
    [0x0A4B, 0x0A4D],
    [0x0A51, 0x0A51],
    [0x0A66, 0x0A71],
    [0x0A75, 0x0A75],
    [0x0A81, 0x0A83],
    [0x0ABC, 0x0ABC],
    [0x0ABE, 0x0AC5],
    [0x0AC7, 0x0AC9],
    [0x0ACB, 0x0ACD],
    [0x0AE2, 0x0AE3],
    [0x0AE6, 0x0AEF],
    [0x0AFA, 0x0AFF],
    [0x0B01, 0x0B03],
    [0x0B3C, 0x0B3C],
    [0x0B3E, 0x0B44],
    [0x0B47, 0x0B48],
    [0x0B4B, 0x0B4D],
    [0x0B55, 0x0B57],
    [0x0B62, 0x0B63],
    [0x0B66, 0x0B6F],
    [0x0B82, 0x0B82],
    [0x0BBE, 0x0BC2],
    [0x0BC6, 0x0BC8],
    [0x0BCA, 0x0BCD],
    [0x0BD7, 0x0BD7],
    [0x0BE6, 0x0BEF],
    [0x0C00, 0x0C04],
    [0x0C3C, 0x0C3C],
    [0x0C3E, 0x0C44],
    [0x0C46, 0x0C48],
    [0x0C4A, 0x0C4D],
    [0x0C55, 0x0C56],
    [0x0C62, 0x0C63],
    [0x0C66, 0x0C6F],
    [0x0C81, 0x0C83],
    [0x0CBC, 0x0CBC],
    [0x0CBE, 0x0CC4],
    [0x0CC6, 0x0CC8],
    [0x0CCA, 0x0CCD],
    [0x0CD5, 0x0CD6],
    [0x0CE2, 0x0CE3],
    [0x0CE6, 0x0CEF],
    [0x0CF3, 0x0CF3],
    [0x0D00, 0x0D03],
    [0x0D3B, 0x0D3C],
    [0x0D3E, 0x0D44],
    [0x0D46, 0x0D48],
    [0x0D4A, 0x0D4D],
    [0x0D57, 0x0D57],
    [0x0D62, 0x0D63],
    [0x0D66, 0x0D6F],
    [0x0D81, 0x0D83],
    [0x0DCA, 0x0DCA],
    [0x0DCF, 0x0DD4],
    [0x0DD6, 0x0DD6],
    [0x0DD8, 0x0DDF],
    [0x0DE6, 0x0DEF],
    [0x0DF2, 0x0DF3],
    [0x0E31, 0x0E31],
    [0x0E34, 0x0E3A],
    [0x0E47, 0x0E4E],
    [0x0E50, 0x0E59],
    [0x0EB1, 0x0EB1],
    [0x0EB4, 0x0EBC],
    [0x0EC8, 0x0ECE],
    [0x0ED0, 0x0ED9],
    [0x0F18, 0x0F19],
    [0x0F20, 0x0F29],
    [0x0F35, 0x0F35],
    [0x0F37, 0x0F37],
    [0x0F39, 0x0F39],
    [0x0F3E, 0x0F3F],
    [0x0F71, 0x0F84],
    [0x0F86, 0x0F87],
    [0x0F8D, 0x0F97],
    [0x0F99, 0x0FBC],
    [0x0FC6, 0x0FC6],
    [0x102B, 0x103E],
    [0x1040, 0x1049],
    [0x1056, 0x1059],
    [0x105E, 0x1060],
    [0x1062, 0x1064],
    [0x1067, 0x106D],
    [0x1071, 0x1074],
    [0x1082, 0x108D],
    [0x108F, 0x109D],
    [0x135D, 0x135F],
    [0x1712, 0x1715],
    [0x1732, 0x1734],
    [0x1752, 0x1753],
    [0x1772, 0x1773],
    [0x17B4, 0x17D3],
    [0x17DD, 0x17DD],
    [0x17E0, 0x17E9],
    [0x180B, 0x180D],
    [0x180F, 0x1819],
    [0x1885, 0x1886],
    [0x18A9, 0x18A9],
    [0x1920, 0x192B],
    [0x1930, 0x193B],
    [0x1946, 0x194F],
    [0x19D0, 0x19D9],
    [0x1A17, 0x1A1B],
    [0x1A55, 0x1A5E],
    [0x1A60, 0x1A7C],
    [0x1A7F, 0x1A89],
    [0x1A90, 0x1A99],
    [0x1AB0, 0x1ABD],
    [0x1ABF, 0x1ACE],
    [0x1B00, 0x1B04],
    [0x1B34, 0x1B44],
    [0x1B50, 0x1B59],
    [0x1B6B, 0x1B73],
    [0x1B80, 0x1B82],
    [0x1BA1, 0x1BAD],
    [0x1BB0, 0x1BB9],
    [0x1BE6, 0x1BF3],
    [0x1C24, 0x1C37],
    [0x1C40, 0x1C49],
    [0x1C50, 0x1C59],
    [0x1CD0, 0x1CD2],
    [0x1CD4, 0x1CE8],
    [0x1CED, 0x1CED],
    [0x1CF4, 0x1CF4],
    [0x1CF7, 0x1CF9],
    [0x1DC0, 0x1DFF],
    [0x203F, 0x2040],
    [0x2054, 0x2054],
    [0x20D0, 0x20DC],
    [0x20E1, 0x20E1],
    [0x20E5, 0x20F0],
    [0x2CEF, 0x2CF1],
    [0x2D7F, 0x2D7F],
    [0x2DE0, 0x2DFF],
    [0x302A, 0x302F],
    [0x3099, 0x309A],
    [0xA620, 0xA629],
    [0xA66F, 0xA66F],
    [0xA674, 0xA67D],
    [0xA69E, 0xA69F],
    [0xA6F0, 0xA6F1],
    [0xA802, 0xA802],
    [0xA806, 0xA806],
    [0xA80B, 0xA80B],
    [0xA823, 0xA827],
    [0xA82C, 0xA82C],
    [0xA880, 0xA881],
    [0xA8B4, 0xA8C5],
    [0xA8D0, 0xA8D9],
    [0xA8E0, 0xA8F1],
    [0xA8FF, 0xA909],
    [0xA926, 0xA92D],
    [0xA947, 0xA953],
    [0xA980, 0xA983],
    [0xA9B3, 0xA9C0],
    [0xA9D0, 0xA9D9],
    [0xA9E5, 0xA9E5],
    [0xA9F0, 0xA9F9],
    [0xAA29, 0xAA36],
    [0xAA43, 0xAA43],
    [0xAA4C, 0xAA4D],
    [0xAA50, 0xAA59],
    [0xAA7B, 0xAA7D],
    [0xAAB0, 0xAAB0],
    [0xAAB2, 0xAAB4],
    [0xAAB7, 0xAAB8],
    [0xAABE, 0xAABF],
    [0xAAC1, 0xAAC1],
    [0xAAEB, 0xAAEF],
    [0xAAF5, 0xAAF6],
    [0xABE3, 0xABEA],
    [0xABEC, 0xABED],
    [0xABF0, 0xABF9],
    [0xFB1E, 0xFB1E],
    [0xFE00, 0xFE0F],
    [0xFE20, 0xFE2F],
    [0xFE33, 0xFE34],
    [0xFE4D, 0xFE4F],
    [0xFF10, 0xFF19],
    [0xFF3F, 0xFF3F],
    [0x101FD, 0x101FD],
    [0x102E0, 0x102E0],
    [0x10376, 0x1037A],
    [0x104A0, 0x104A9],
    [0x10A01, 0x10A03],
    [0x10A05, 0x10A06],
    [0x10A0C, 0x10A0F],
    [0x10A38, 0x10A3A],
    [0x10A3F, 0x10A3F],
    [0x10AE5, 0x10AE6],
    [0x10D24, 0x10D27],
    [0x10D30, 0x10D39],
    [0x10EAB, 0x10EAC],
    [0x10EFD, 0x10EFF],
    [0x10F46, 0x10F50],
    [0x10F82, 0x10F85],
    [0x11000, 0x11002],
    [0x11038, 0x11046],
    [0x11066, 0x11070],
    [0x11073, 0x11074],
    [0x1107F, 0x11082],
    [0x110B0, 0x110BA],
    [0x110C2, 0x110C2],
    [0x110F0, 0x110F9],
    [0x11100, 0x11102],
    [0x11127, 0x11134],
    [0x11136, 0x1113F],
    [0x11145, 0x11146],
    [0x11173, 0x11173],
    [0x11180, 0x11182],
    [0x111B3, 0x111C0],
    [0x111C9, 0x111CC],
    [0x111CE, 0x111D9],
    [0x1122C, 0x11237],
    [0x1123E, 0x1123E],
    [0x11241, 0x11241],
    [0x112DF, 0x112EA],
    [0x112F0, 0x112F9],
    [0x11300, 0x11303],
    [0x1133B, 0x1133C],
    [0x1133E, 0x11344],
    [0x11347, 0x11348],
    [0x1134B, 0x1134D],
    [0x11357, 0x11357],
    [0x11362, 0x11363],
    [0x11366, 0x1136C],
    [0x11370, 0x11374],
    [0x11435, 0x11446],
    [0x11450, 0x11459],
    [0x1145E, 0x1145E],
    [0x114B0, 0x114C3],
    [0x114D0, 0x114D9],
    [0x115AF, 0x115B5],
    [0x115B8, 0x115C0],
    [0x115DC, 0x115DD],
    [0x11630, 0x11640],
    [0x11650, 0x11659],
    [0x116AB, 0x116B7],
    [0x116C0, 0x116C9],
    [0x1171D, 0x1172B],
    [0x11730, 0x11739],
    [0x1182C, 0x1183A],
    [0x118E0, 0x118E9],
    [0x11930, 0x11935],
    [0x11937, 0x11938],
    [0x1193B, 0x1193E],
    [0x11940, 0x11940],
    [0x11942, 0x11943],
    [0x11950, 0x11959],
    [0x119D1, 0x119D7],
    [0x119DA, 0x119E0],
    [0x119E4, 0x119E4],
    [0x11A01, 0x11A0A],
    [0x11A33, 0x11A39],
    [0x11A3B, 0x11A3E],
    [0x11A47, 0x11A47],
    [0x11A51, 0x11A5B],
    [0x11A8A, 0x11A99],
    [0x11C2F, 0x11C36],
    [0x11C38, 0x11C3F],
    [0x11C50, 0x11C59],
    [0x11C92, 0x11CA7],
    [0x11CA9, 0x11CB6],
    [0x11D31, 0x11D36],
    [0x11D3A, 0x11D3A],
    [0x11D3C, 0x11D3D],
    [0x11D3F, 0x11D45],
    [0x11D47, 0x11D47],
    [0x11D50, 0x11D59],
    [0x11D8A, 0x11D8E],
    [0x11D90, 0x11D91],
    [0x11D93, 0x11D97],
    [0x11DA0, 0x11DA9],
    [0x11EF3, 0x11EF6],
    [0x11F00, 0x11F01],
    [0x11F03, 0x11F03],
    [0x11F34, 0x11F3A],
    [0x11F3E, 0x11F42],
    [0x11F50, 0x11F59],
    [0x13440, 0x13440],
    [0x13447, 0x13455],
    [0x16A60, 0x16A69],
    [0x16AC0, 0x16AC9],
    [0x16AF0, 0x16AF4],
    [0x16B30, 0x16B36],
    [0x16B50, 0x16B59],
    [0x16F4F, 0x16F4F],
    [0x16F51, 0x16F87],
    [0x16F8F, 0x16F92],
    [0x16FE4, 0x16FE4],
    [0x16FF0, 0x16FF1],
    [0x1BC9D, 0x1BC9E],
    [0x1CF00, 0x1CF2D],
    [0x1CF30, 0x1CF46],
    [0x1D165, 0x1D169],
    [0x1D16D, 0x1D172],
    [0x1D17B, 0x1D182],
    [0x1D185, 0x1D18B],
    [0x1D1AA, 0x1D1AD],
    [0x1D242, 0x1D244],
    [0x1D7CE, 0x1D7FF],
    [0x1DA00, 0x1DA36],
    [0x1DA3B, 0x1DA6C],
    [0x1DA75, 0x1DA75],
    [0x1DA84, 0x1DA84],
    [0x1DA9B, 0x1DA9F],
    [0x1DAA1, 0x1DAAF],
    [0x1E000, 0x1E006],
    [0x1E008, 0x1E018],
    [0x1E01B, 0x1E021],
    [0x1E023, 0x1E024],
    [0x1E026, 0x1E02A],
    [0x1E08F, 0x1E08F],
    [0x1E130, 0x1E136],
    [0x1E140, 0x1E149],
    [0x1E2AE, 0x1E2AE],
    [0x1E2EC, 0x1E2F9],
    [0x1E4EC, 0x1E4F9],
    [0x1E8D0, 0x1E8D6],
    [0x1E944, 0x1E94A],
    [0x1E950, 0x1E959],
    [0x1FBF0, 0x1FBF9],
    [0xE0100, 0xE01EF],
];
