// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_writer` (`TomlWrite`, `ToTomlKey`, `WriteTomlKey`, `ToTomlValue`, `WriteTomlValue`, string/integer/float encoders).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { Datetime } from "./datetime.cp";

/// Compile-time feature gate for `toml_writer` formatting primitives.
const FEATURE_TOML_WRITER: bool = true;

/// Compile-time feature gate for TOML 1.1 escape sequences (`\e`, `\xHH`).
const FEATURE_TOML_1_1_WRITER: bool = true;

/// Core low-level TOML writer trait mirroring `toml_writer::TomlWrite`.
pub trait TomlWrite {
    /// Writes a raw UTF-8 slice to the underlying sink.
    fn writeStr(s: []const u8): !void;

    /// Writes a single ASCII byte to the underlying sink.
    fn writeByte(b: u8): !void;

    /// Writes `[` to open a standard table header.
    fn openTableHeader(): !void;

    /// Writes `]` to close a standard table header.
    fn closeTableHeader(): !void;

    /// Writes `[[` to open an array-of-tables header.
    fn openArrayOfTablesHeader(): !void;

    /// Writes `]]` to close an array-of-tables header.
    fn closeArrayOfTablesHeader(): !void;

    /// Writes `{` to open an inline table.
    fn openInlineTable(): !void;

    /// Writes `}` to close an inline table.
    fn closeInlineTable(): !void;

    /// Writes `[` to open an array.
    fn openArray(): !void;

    /// Writes `]` to close an array.
    fn closeArray(): !void;

    /// Writes `.` as a dotted key separator.
    fn keySep(): !void;

    /// Writes `=` as a key-value separator.
    fn keyvalSep(): !void;

    /// Writes `,` as a value separator.
    fn valSep(): !void;

    /// Writes a single ASCII space.
    fn space(): !void;

    /// Writes `#` to start a comment.
    fn openComment(): !void;

    /// Writes `\n` newline.
    fn newline(): !void;
}

/// Trait for types that can be encoded into an owned TOML key string (`toml_writer::ToTomlKey`).
pub trait ToTomlKey {
    /// Encodes this value as a valid TOML key.
    fn toTomlKey(allocator: std.mem.Allocator): ![]u8;
}

/// Trait for types that can write themselves as a TOML key into a `BufferTomlWriter` (`toml_writer::WriteTomlKey`).
pub trait WriteTomlKey {
    /// Writes this value as a valid TOML key into `writer`.
    fn writeTomlKey(writer: *BufferTomlWriter): !void;
}

/// Trait for types that can be encoded into an owned TOML scalar value string (`toml_writer::ToTomlValue`).
pub trait ToTomlValue {
    /// Encodes this value as a valid TOML scalar value.
    fn toTomlValue(allocator: std.mem.Allocator): ![]u8;
}

/// Trait for types that can write themselves as a TOML scalar value into a `BufferTomlWriter` (`toml_writer::WriteTomlValue`).
pub trait WriteTomlValue {
    /// Writes this value as a valid TOML scalar value into `writer`.
    fn writeTomlValue(writer: *BufferTomlWriter): !void;
}

/// Concrete in-memory `TomlWrite` sink backed by `OwnedBytes`.
pub struct BufferTomlWriter {
    /// Allocator used for growing the output buffer.
    pub allocator: std.mem.Allocator,
    /// Accumulated UTF-8 TOML output bytes.
    pub buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    /// Creates a new empty `BufferTomlWriter`.
    pub static fn init(allocator: std.mem.Allocator): BufferTomlWriter {
        return BufferTomlWriter{
            allocator: allocator,
            buf: OwnedBytes.init(allocator),
        };
    }

    /// Creates a `BufferTomlWriter` with pre-allocated capacity.
    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): !BufferTomlWriter {
        let b = OwnedBytes.init(allocator);
        b.reserve(cap) catch return error.OutOfMemory;
        return BufferTomlWriter{
            allocator: allocator,
            buf: b,
        };
    }

    /// Releases the internal buffer.
    pub fn deinit(*_) {
        _.buf.deinit();
    }

    /// Clears the buffer without freeing capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Returns the currently written slice.
    pub fn items(): []const u8 {
        return _.buf.items;
    }

    /// Returns the number of bytes written so far.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Detaches and returns the owned slice.
    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice() catch return error.OutOfMemory;
    }

    /// Appends a raw string slice.
    pub fn writeStr(*_, s: []const u8): !void {
        _.buf.appendSlice(s) catch return error.OutOfMemory;
    }

    /// Appends a single byte.
    pub fn writeByte(*_, b: u8): !void {
        _.buf.appendByte(b) catch return error.OutOfMemory;
    }

    /// Writes `[`.
    pub fn openTableHeader(*_): !void {
        try _.writeByte('[');
    }

    /// Writes `]`.
    pub fn closeTableHeader(*_): !void {
        try _.writeByte(']');
    }

    /// Writes `[[`.
    pub fn openArrayOfTablesHeader(*_): !void {
        try _.writeStr("[[");
    }

    /// Writes `]]`.
    pub fn closeArrayOfTablesHeader(*_): !void {
        try _.writeStr("]]");
    }

    /// Writes `{`.
    pub fn openInlineTable(*_): !void {
        try _.writeByte('{');
    }

    /// Writes `}`.
    pub fn closeInlineTable(*_): !void {
        try _.writeByte('}');
    }

    /// Writes `[`.
    pub fn openArray(*_): !void {
        try _.writeByte('[');
    }

    /// Writes `]`.
    pub fn closeArray(*_): !void {
        try _.writeByte(']');
    }

    /// Writes `.`.
    pub fn keySep(*_): !void {
        try _.writeByte('.');
    }

    /// Writes `=`.
    pub fn keyvalSep(*_): !void {
        try _.writeByte('=');
    }

    /// Writes `,`.
    pub fn valSep(*_): !void {
        try _.writeByte(',');
    }

    /// Writes ` `.
    pub fn space(*_): !void {
        try _.writeByte(' ');
    }

    /// Writes `#`.
    pub fn openComment(*_): !void {
        try _.writeByte('#');
    }

    /// Writes `\n`.
    pub fn newline(*_): !void {
        try _.writeByte('\n');
    }

    /// Writes an encoded TOML key using minimal quoting (bare if valid, otherwise quoted).
    pub fn writeKey(*_, raw_key: []const u8): !void {
        try writeTomlKeyStr(_, raw_key);
    }

    /// Writes an encoded TOML string value (choosing the cleanest valid encoding).
    pub fn writeString(*_, raw_val: []const u8): !void {
        try writeTomlStringAuto(_, raw_val);
    }

    /// Writes a TOML boolean (`true` or `false`).
    pub fn writeBool(*_, value: bool): !void {
        if (value) {
            try _.writeStr("true");
        } else {
            try _.writeStr("false");
        }
    }

    /// Writes a signed 64-bit integer in base 10.
    pub fn writeI64(*_, value: i64): !void {
        let tmp: [32]u8 = undefined;
        let rendered = std.fmt.bufPrint(&tmp, "{d}", .{value}) catch return error.OutOfMemory;
        try _.writeStr(rendered);
    }

    /// Writes an unsigned 64-bit integer in base 10.
    pub fn writeU64(*_, value: u64): !void {
        let tmp: [32]u8 = undefined;
        let rendered = std.fmt.bufPrint(&tmp, "{d}", .{value}) catch return error.OutOfMemory;
        try _.writeStr(rendered);
    }

    /// Writes a TOML 64-bit float preserving `inf`, `-inf`, `nan`, `-nan`, `-0.0`, and `.0`.
    pub fn writeF64(*_, value: f64): !void {
        try writeTomlFloat64(_, value);
    }

    /// Writes a TOML `Datetime`.
    pub fn writeDatetime(*_, dt: Datetime): !void {
        try dt.writeTo(_.allocator, &_.buf);
    }
}

/// Returns `true` if `b` is a valid ASCII bare key character (`A-Z`, `a-z`, `0-9`, `_`, `-`).
pub fn isBareKeyByte(b: u8): bool {
    if (b >= 'A' and b <= 'Z') {
        return true;
    }
    if (b >= 'a' and b <= 'z') {
        return true;
    }
    if (b >= '0' and b <= '9') {
        return true;
    }
    return b == '_' or b == '-';
}

/// Returns `true` if `s` is a non-empty valid TOML bare key.
pub fn isBareKey(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < s.len) {
        if (!isBareKeyByte(s[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if `b` is a TOML non-printable control byte that must be escaped in basic strings.
pub fn isControlChar(b: u8): bool {
    return (b <= 0x08) or (b >= 0x0A and b <= 0x1F) or b == 0x7F;
}

/// Returns `true` if `s` can be represented as a single-line TOML literal string (`'...'`).
pub fn canUseLiteralString(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        let b = s[i];
        if (b == '\'' or isControlChar(b)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if `s` can be represented as a multi-line TOML literal string (`'''...'''`).
pub fn canUseMlLiteralString(s: []const u8): bool {
    let consecutive_quotes: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        let b = s[i];
        if (b == '\'') {
            consecutive_quotes += 1;
            if (consecutive_quotes >= 3) {
                return false;
            }
        } else {
            consecutive_quotes = 0;
            if (b != '\n' and b != '\r' and b != '\t' and isControlChar(b)) {
                return false;
            }
        }
        i += 1;
    }
    if (s.len > 0 and s[s.len - 1] == '\'') {
        return false;
    }
    return true;
}

/// String quoting style selector mirroring `toml_writer::TomlStringBuilder`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlStringStyle: u8 {
    /// Basic single-line string (`"..."`).
    Basic = 0,
    /// Multi-line basic string (`"""..."""`).
    MlBasic = 1,
    /// Literal single-line string (`'...'`).
    Literal = 2,
    /// Multi-line literal string (`'''...'''`).
    MlLiteral = 3,
}

/// Configurable TOML string encoder mirroring `toml_writer::TomlStringBuilder`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlStringBuilder {
    /// Raw UTF-8 string content to encode.
    pub value: []const u8 = "",
    /// Preferred quoting style (if `null`, automatically chooses optimal style).
    pub style: TomlStringStyle? = null,
    /// Whether to prefer literal strings when single-line and containing backslashes or quotes.
    pub prefer_literal: bool = true,
    /// Whether to allow multi-line encoding when newlines are present.
    pub allow_multiline: bool = false,

    /// Creates a new `TomlStringBuilder` for `value`.
    pub static fn new(value: []const u8): TomlStringBuilder {
        return TomlStringBuilder{ value: value };
    }

    /// Forces basic single-line string encoding (`"..."`).
    pub fn asBasic(): TomlStringBuilder {
        return TomlStringBuilder{
            value: _.value,
            style: TomlStringStyle.Basic,
            prefer_literal: _.prefer_literal,
            allow_multiline: _.allow_multiline,
        };
    }

    /// Forces multi-line basic string encoding (`"""..."""`).
    pub fn asMlBasic(): TomlStringBuilder {
        return TomlStringBuilder{
            value: _.value,
            style: TomlStringStyle.MlBasic,
            prefer_literal: _.prefer_literal,
            allow_multiline: true,
        };
    }

    /// Forces literal single-line string encoding (`'...'`) when valid.
    pub fn asLiteral(): TomlStringBuilder {
        return TomlStringBuilder{
            value: _.value,
            style: TomlStringStyle.Literal,
            prefer_literal: true,
            allow_multiline: _.allow_multiline,
        };
    }

    /// Forces multi-line literal string encoding (`'''...'''`) when valid.
    pub fn asMlLiteral(): TomlStringBuilder {
        return TomlStringBuilder{
            value: _.value,
            style: TomlStringStyle.MlLiteral,
            prefer_literal: true,
            allow_multiline: true,
        };
    }

    /// Selects the concrete `TomlStringStyle` for this builder's value.
    pub fn resolveStyle(): TomlStringStyle {
        if (s := _.style) {
            if (s == TomlStringStyle.Literal and !canUseLiteralString(_.value)) {
                return TomlStringStyle.Basic;
            }
            if (s == TomlStringStyle.MlLiteral and !canUseMlLiteralString(_.value)) {
                return TomlStringStyle.MlBasic;
            }
            return s;
        }
        let has_newline = false;
        let has_quote_or_backslash = false;
        let i: usize = 0;
        while (i < _.value.len) {
            let b = _.value[i];
            if (b == '\n') {
                has_newline = true;
            } else if (b == '"' or b == '\\') {
                has_quote_or_backslash = true;
            }
            i += 1;
        }
        if (_.allow_multiline and has_newline) {
            if (_.prefer_literal and canUseMlLiteralString(_.value)) {
                return TomlStringStyle.MlLiteral;
            }
            return TomlStringStyle.MlBasic;
        }
        if (_.prefer_literal and has_quote_or_backslash and canUseLiteralString(_.value)) {
            return TomlStringStyle.Literal;
        }
        return TomlStringStyle.Basic;
    }

    /// Writes the encoded TOML string to `writer`.
    pub fn writeTo(writer: *BufferTomlWriter): !void {
        let style = _.resolveStyle();
        if (style == TomlStringStyle.Literal) {
            try writeLiteralString(writer, _.value);
        } else if (style == TomlStringStyle.MlLiteral) {
            try writeMlLiteralString(writer, _.value);
        } else if (style == TomlStringStyle.MlBasic) {
            try writeMlBasicString(writer, _.value);
        } else {
            try writeBasicString(writer, _.value);
        }
    }
}

impl WriteTomlValue for TomlStringBuilder {
    pub fn writeTomlValue(writer: *BufferTomlWriter): !void {
        try _.writeTo(writer);
    }
}

impl ToTomlValue for TomlStringBuilder {
    pub fn toTomlValue(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try _.writeTo(&w);
        return try w.toOwnedSlice();
    }
}

/// Writes a single-line escaped TOML basic string (`"..."`).
pub fn writeBasicString(writer: *BufferTomlWriter, value: []const u8): !void {
    try writer.writeByte('"');
    let i: usize = 0;
    while (i < value.len) {
        let b = value[i];
        if (b == '"') {
            try writer.writeStr("\\\"");
        } else if (b == '\\') {
            try writer.writeStr("\\\\");
        } else if (b == 0x08) {
            try writer.writeStr("\\b");
        } else if (b == '\t') {
            try writer.writeStr("\\t");
        } else if (b == '\n') {
            try writer.writeStr("\\n");
        } else if (b == 0x0C) {
            try writer.writeStr("\\f");
        } else if (b == '\r') {
            try writer.writeStr("\\r");
        } else if (FEATURE_TOML_1_1_WRITER and b == 0x1B) {
            try writer.writeStr("\\e");
        } else if (isControlChar(b)) {
            let hex: [6]u8 = [
                '\\', 'u', '0', '0',
                hexDigitUpper(b >> 4),
                hexDigitUpper(b & 0x0F),
            ];
            try writer.writeStr(hex[0..6]);
        } else {
            try writer.writeByte(b);
        }
        i += 1;
    }
    try writer.writeByte('"');
}

/// Writes a multi-line escaped TOML basic string (`"""..."""`).
pub fn writeMlBasicString(writer: *BufferTomlWriter, value: []const u8): !void {
    try writer.writeStr("\"\"\"");
    if (value.len > 0 and value[0] == '\n') {
        try writer.writeByte('\n');
    }
    let consecutive_quotes: usize = 0;
    let i: usize = 0;
    while (i < value.len) {
        let b = value[i];
        if (b == '"') {
            consecutive_quotes += 1;
            if (consecutive_quotes >= 3 or i + 1 == value.len) {
                try writer.writeStr("\\\"");
                consecutive_quotes = 0;
            } else {
                try writer.writeByte('"');
            }
        } else {
            consecutive_quotes = 0;
            if (b == '\\') {
                try writer.writeStr("\\\\");
            } else if (b == 0x08) {
                try writer.writeStr("\\b");
            } else if (b == '\t' or b == '\n') {
                try writer.writeByte(b);
            } else if (b == 0x0C) {
                try writer.writeStr("\\f");
            } else if (b == '\r') {
                if (i + 1 < value.len and value[i + 1] == '\n') {
                    try writer.writeByte('\r');
                } else {
                    try writer.writeStr("\\r");
                }
            } else if (isControlChar(b)) {
                let hex: [6]u8 = [
                    '\\', 'u', '0', '0',
                    hexDigitUpper(b >> 4),
                    hexDigitUpper(b & 0x0F),
                ];
                try writer.writeStr(hex[0..6]);
            } else {
                try writer.writeByte(b);
            }
        }
        i += 1;
    }
    try writer.writeStr("\"\"\"");
}

/// Writes a single-line TOML literal string (`'...'`).
pub fn writeLiteralString(writer: *BufferTomlWriter, value: []const u8): !void {
    try writer.writeByte('\'');
    try writer.writeStr(value);
    try writer.writeByte('\'');
}

/// Writes a multi-line TOML literal string (`'''...'''`).
pub fn writeMlLiteralString(writer: *BufferTomlWriter, value: []const u8): !void {
    try writer.writeStr("'''");
    if (value.len > 0 and value[0] == '\n') {
        try writer.writeByte('\n');
    }
    try writer.writeStr(value);
    try writer.writeStr("'''");
}

/// Writes a TOML string choosing basic vs literal automatically.
pub fn writeTomlStringAuto(writer: *BufferTomlWriter, value: []const u8): !void {
    let builder = TomlStringBuilder.new(value);
    try builder.writeTo(writer);
}

/// Writes a TOML key using bare format when possible, otherwise literal or basic quotes.
pub fn writeTomlKeyStr(writer: *BufferTomlWriter, raw_key: []const u8): !void {
    if (isBareKey(raw_key)) {
        try writer.writeStr(raw_key);
        return;
    }
    if (raw_key.len > 0 and canUseLiteralString(raw_key)) {
        let has_backslash_or_quote = false;
        let i: usize = 0;
        while (i < raw_key.len) {
            if (raw_key[i] == '"' or raw_key[i] == '\\') {
                has_backslash_or_quote = true;
                break;
            }
            i += 1;
        }
        if (has_backslash_or_quote) {
            try writeLiteralString(writer, raw_key);
            return;
        }
    }
    try writeBasicString(writer, raw_key);
}

/// Integer radix formatting options mirroring `toml_writer::TomlIntegerFormat`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlIntegerRadix: u8 {
    /// Decimal (`1234`).
    Dec = 0,
    /// Hexadecimal (`0xdead_beef`).
    Hex = 1,
    /// Octal (`0o755`).
    Oct = 2,
    /// Binary (`0b1010_0101`).
    Bin = 3,
}

/// Formatter for TOML integers with configurable radix, prefix, uppercase hex, and digit grouping.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlIntegerFormat {
    /// Target numeric radix.
    pub radix: TomlIntegerRadix = TomlIntegerRadix.Dec,
    /// Group separator interval (`0` disables underscores).
    pub group_size: u8 = 0,
    /// Use uppercase hex digits (`A-F`) instead of lowercase (`a-f`).
    pub uppercase: bool = false,

    /// Default decimal integer format.
    pub static fn dec(): TomlIntegerFormat {
        return TomlIntegerFormat{ radix: TomlIntegerRadix.Dec };
    }

    /// Lowercase hexadecimal format (`0x...`).
    pub static fn hex(): TomlIntegerFormat {
        return TomlIntegerFormat{ radix: TomlIntegerRadix.Hex };
    }

    /// Uppercase hexadecimal format (`0x...`).
    pub static fn hexUpper(): TomlIntegerFormat {
        return TomlIntegerFormat{ radix: TomlIntegerRadix.Hex, uppercase: true };
    }

    /// Octal format (`0o...`).
    pub static fn oct(): TomlIntegerFormat {
        return TomlIntegerFormat{ radix: TomlIntegerRadix.Oct };
    }

    /// Binary format (`0b...`).
    pub static fn bin(): TomlIntegerFormat {
        return TomlIntegerFormat{ radix: TomlIntegerRadix.Bin };
    }

    /// Enables underscore grouping every `size` digits.
    pub fn withGrouping(size: u8): TomlIntegerFormat {
        return TomlIntegerFormat{
            radix: _.radix,
            group_size: size,
            uppercase: _.uppercase,
        };
    }

    /// Formats `value` (unsigned 64-bit) into `writer`.
    pub fn writeU64(writer: *BufferTomlWriter, value: u64): !void {
        let base: u64 = 10;
        if (_.radix == TomlIntegerRadix.Hex) {
            try writer.writeStr("0x");
            base = 16;
        } else if (_.radix == TomlIntegerRadix.Oct) {
            try writer.writeStr("0o");
            base = 8;
        } else if (_.radix == TomlIntegerRadix.Bin) {
            try writer.writeStr("0b");
            base = 2;
        }
        if (value == 0) {
            try writer.writeByte('0');
            return;
        }
        let rev: [64]u8 = undefined;
        let len: usize = 0;
        let v = value;
        while (v > 0) {
            let d = (v % base) as u8;
            if (d < 10) {
                rev[len] = '0' + d;
            } else if (_.uppercase) {
                rev[len] = 'A' + (d - 10);
            } else {
                rev[len] = 'a' + (d - 10);
            }
            len += 1;
            v = v / base;
        }
        let idx = len;
        while (idx > 0) {
            idx -= 1;
            try writer.writeByte(rev[idx]);
            if (_.group_size > 0 and idx > 0 and (idx % (_.group_size as usize)) == 0) {
                try writer.writeByte('_');
            }
        }
    }

    /// Formats `value` (signed 64-bit) into `writer` (non-decimal radices format magnitude as unsigned).
    pub fn writeI64(writer: *BufferTomlWriter, value: i64): !void {
        if (_.radix == TomlIntegerRadix.Dec and value < 0) {
            try writer.writeByte('-');
            if (value == std.math.minInt(i64)) {
                try _.writeU64(writer, 9223372036854775808);
                return;
            }
            try _.writeU64(writer, (-value) as u64);
            return;
        }
        try _.writeU64(writer, @bitCast(value));
    }
}

/// Wrapper struct implementing `WriteTomlKey` / `ToTomlKey` for a raw key string.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlKeyRef {
    pub raw: []const u8 = "",

    pub static fn new(raw: []const u8): TomlKeyRef {
        return TomlKeyRef{ raw: raw };
    }
}

impl WriteTomlKey for TomlKeyRef {
    pub fn writeTomlKey(writer: *BufferTomlWriter): !void {
        try writeTomlKeyStr(writer, _.raw);
    }
}

impl ToTomlKey for TomlKeyRef {
    pub fn toTomlKey(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try writeTomlKeyStr(&w, _.raw);
        return try w.toOwnedSlice();
    }
}

/// Writes an `f64` in TOML syntax (`inf`, `-inf`, `nan`, `-nan`, `-0.0`, `0.0`, or decimal with `.0`).
pub fn writeTomlFloat64(writer: *BufferTomlWriter, value: f64): !void {
    if (std.math.isNan(value)) {
        if (std.math.signbit(value)) {
            try writer.writeStr("-nan");
        } else {
            try writer.writeStr("nan");
        }
        return;
    }
    if (std.math.isInf(value)) {
        if (std.math.signbit(value)) {
            try writer.writeStr("-inf");
        } else {
            try writer.writeStr("inf");
        }
        return;
    }
    if (value == 0.0) {
        if (std.math.signbit(value)) {
            try writer.writeStr("-0.0");
        } else {
            try writer.writeStr("0.0");
        }
        return;
    }
    let tmp: [64]u8 = undefined;
    let rendered = std.fmt.bufPrint(&tmp, "{d}", .{value}) catch return error.OutOfMemory;
    let has_dot_or_exp = false;
    let i: usize = 0;
    while (i < rendered.len) {
        let c = rendered[i];
        if (c == '.' or c == 'e' or c == 'E') {
            has_dot_or_exp = true;
            break;
        }
        i += 1;
    }
    try writer.writeStr(rendered);
    if (!has_dot_or_exp) {
        try writer.writeStr(".0");
    }
}

/// Returns uppercase ASCII hex digit for a nibble `0..=15`.
fn hexDigitUpper(nibble: u8): u8 {
    let n = nibble & 0x0F;
    if (n < 10) {
        return '0' + n;
    }
    return 'A' + (n - 10);
}
