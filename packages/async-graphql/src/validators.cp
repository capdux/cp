// Built-in GraphQL Input Validators (email, url, min/max, min/maxLength, multipleOf, charsLength, ip)
const std = @import("std");
import { GqlErr, appendEscapedJsonString } from "./value.cp";

fn pushGqlU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushGqlI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct ValidationIssue {
    pub rule: string = "";
    pub field: string = "";
    pub message: string = "";
    pub line: usize = 1;
    pub column: usize = 1;
    pub severity: u8 = 1;

    pub static fn init(): ValidationIssue { return ValidationIssue{}; }

    pub fn withRule(*_, val: string): *ValidationIssue {
        _.rule = val;
        return _;
    }

    pub fn getRule(): string {
        return _.rule;
    }

    pub fn withField(*_, val: string): *ValidationIssue {
        _.field = val;
        return _;
    }

    pub fn getField(): string {
        return _.field;
    }

    pub fn withMessage(*_, val: string): *ValidationIssue {
        _.message = val;
        return _;
    }

    pub fn getMessage(): string {
        return _.message;
    }

    pub fn withLine(*_, val: usize): *ValidationIssue {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *ValidationIssue {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn withSeverity(*_, val: u8): *ValidationIssue {
        _.severity = val;
        return _;
    }

    pub fn getSeverity(): u8 {
        return _.severity;
    }

    pub fn reset(*_) {
        _.rule = "";
        _.field = "";
        _.message = "";
        _.line = 1;
        _.column = 1;
        _.severity = 1;
    }

    pub fn eql(other: ValidationIssue): bool {
        if (!std.mem.eql(u8, _.rule, other.rule)) { return false; }
        if (!std.mem.eql(u8, _.field, other.field)) { return false; }
        if (!std.mem.eql(u8, _.message, other.message)) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        if (_.severity != other.severity) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"rule\":")?;
        appendEscapedJsonString(alloc, &out, _.rule)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field\":")?;
        appendEscapedJsonString(alloc, &out, _.field)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"message\":")?;
        appendEscapedJsonString(alloc, &out, _.message)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"column\":")?;
        pushGqlU64(alloc, &out, _.column as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"severity\":")?;
        pushGqlU64(alloc, &out, _.severity as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct NumericRangeRule {
    pub min_val: i64 = 0;
    pub max_val: i64 = 100;
    pub exclusive_min: bool = false;
    pub exclusive_max: bool = false;
    pub multiple_of: i64 = 1;

    pub static fn init(): NumericRangeRule { return NumericRangeRule{}; }

    pub fn withMinVal(*_, val: i64): *NumericRangeRule {
        _.min_val = val;
        return _;
    }

    pub fn getMinVal(): i64 {
        return _.min_val;
    }

    pub fn withMaxVal(*_, val: i64): *NumericRangeRule {
        _.max_val = val;
        return _;
    }

    pub fn getMaxVal(): i64 {
        return _.max_val;
    }

    pub fn withExclusiveMin(*_, val: bool): *NumericRangeRule {
        _.exclusive_min = val;
        return _;
    }

    pub fn getExclusiveMin(): bool {
        return _.exclusive_min;
    }

    pub fn withExclusiveMax(*_, val: bool): *NumericRangeRule {
        _.exclusive_max = val;
        return _;
    }

    pub fn getExclusiveMax(): bool {
        return _.exclusive_max;
    }

    pub fn withMultipleOf(*_, val: i64): *NumericRangeRule {
        _.multiple_of = val;
        return _;
    }

    pub fn getMultipleOf(): i64 {
        return _.multiple_of;
    }

    pub fn reset(*_) {
        _.min_val = 0;
        _.max_val = 100;
        _.exclusive_min = false;
        _.exclusive_max = false;
        _.multiple_of = 1;
    }

    pub fn eql(other: NumericRangeRule): bool {
        if (_.min_val != other.min_val) { return false; }
        if (_.max_val != other.max_val) { return false; }
        if (_.exclusive_min != other.exclusive_min) { return false; }
        if (_.exclusive_max != other.exclusive_max) { return false; }
        if (_.multiple_of != other.multiple_of) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"min_val\":")?;
        pushGqlI64(alloc, &out, _.min_val as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_val\":")?;
        pushGqlI64(alloc, &out, _.max_val as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exclusive_min\":")?;
        out.appendSlice(alloc, if (_.exclusive_min) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exclusive_max\":")?;
        out.appendSlice(alloc, if (_.exclusive_max) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"multiple_of\":")?;
        pushGqlI64(alloc, &out, _.multiple_of as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StringLengthRule {
    pub min_bytes: usize = 0;
    pub max_bytes: usize = 65535;
    pub min_chars: usize = 0;
    pub max_chars: usize = 65535;
    pub require_email: bool = false;
    pub require_url: bool = false;

    pub static fn init(): StringLengthRule { return StringLengthRule{}; }

    pub fn withMinBytes(*_, val: usize): *StringLengthRule {
        _.min_bytes = val;
        return _;
    }

    pub fn getMinBytes(): usize {
        return _.min_bytes;
    }

    pub fn withMaxBytes(*_, val: usize): *StringLengthRule {
        _.max_bytes = val;
        return _;
    }

    pub fn getMaxBytes(): usize {
        return _.max_bytes;
    }

    pub fn withMinChars(*_, val: usize): *StringLengthRule {
        _.min_chars = val;
        return _;
    }

    pub fn getMinChars(): usize {
        return _.min_chars;
    }

    pub fn withMaxChars(*_, val: usize): *StringLengthRule {
        _.max_chars = val;
        return _;
    }

    pub fn getMaxChars(): usize {
        return _.max_chars;
    }

    pub fn withRequireEmail(*_, val: bool): *StringLengthRule {
        _.require_email = val;
        return _;
    }

    pub fn getRequireEmail(): bool {
        return _.require_email;
    }

    pub fn withRequireUrl(*_, val: bool): *StringLengthRule {
        _.require_url = val;
        return _;
    }

    pub fn getRequireUrl(): bool {
        return _.require_url;
    }

    pub fn reset(*_) {
        _.min_bytes = 0;
        _.max_bytes = 65535;
        _.min_chars = 0;
        _.max_chars = 65535;
        _.require_email = false;
        _.require_url = false;
    }

    pub fn eql(other: StringLengthRule): bool {
        if (_.min_bytes != other.min_bytes) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.min_chars != other.min_chars) { return false; }
        if (_.max_chars != other.max_chars) { return false; }
        if (_.require_email != other.require_email) { return false; }
        if (_.require_url != other.require_url) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"min_bytes\":")?;
        pushGqlU64(alloc, &out, _.min_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        pushGqlU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"min_chars\":")?;
        pushGqlU64(alloc, &out, _.min_chars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_chars\":")?;
        pushGqlU64(alloc, &out, _.max_chars as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"require_email\":")?;
        out.appendSlice(alloc, if (_.require_email) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"require_url\":")?;
        out.appendSlice(alloc, if (_.require_url) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ListLengthRule {
    pub min_items: usize = 0;
    pub max_items: usize = 1000;
    pub unique_items: bool = false;

    pub static fn init(): ListLengthRule { return ListLengthRule{}; }

    pub fn withMinItems(*_, val: usize): *ListLengthRule {
        _.min_items = val;
        return _;
    }

    pub fn getMinItems(): usize {
        return _.min_items;
    }

    pub fn withMaxItems(*_, val: usize): *ListLengthRule {
        _.max_items = val;
        return _;
    }

    pub fn getMaxItems(): usize {
        return _.max_items;
    }

    pub fn withUniqueItems(*_, val: bool): *ListLengthRule {
        _.unique_items = val;
        return _;
    }

    pub fn getUniqueItems(): bool {
        return _.unique_items;
    }

    pub fn reset(*_) {
        _.min_items = 0;
        _.max_items = 1000;
        _.unique_items = false;
    }

    pub fn eql(other: ListLengthRule): bool {
        if (_.min_items != other.min_items) { return false; }
        if (_.max_items != other.max_items) { return false; }
        if (_.unique_items != other.unique_items) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"min_items\":")?;
        pushGqlU64(alloc, &out, _.min_items as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_items\":")?;
        pushGqlU64(alloc, &out, _.max_items as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unique_items\":")?;
        out.appendSlice(alloc, if (_.unique_items) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub fn validateMinimum(val: i64, min_v: i64): bool { return val >= min_v; }
pub fn validateMaximum(val: i64, max_v: i64): bool { return val <= max_v; }
pub fn validateMultipleOf(val: i64, factor: i64): bool { return factor != 0 && @rem(val, factor) == 0; }
pub fn validateMinLength(s: string, min_len: usize): bool { return s.len >= min_len; }
pub fn validateMaxLength(s: string, max_len: usize): bool { return s.len <= max_len; }
pub fn validateEmail(s: string): bool {
    if (s.len < 5) { return false; }
    const at = std.mem.indexOfScalar(u8, s, '@') orelse return false;
    if (at == 0 || at + 3 >= s.len) { return false; }
    const domain = s[(at + 1)..];
    const dot = std.mem.indexOfScalar(u8, domain, '.') orelse return false;
    return dot > 0 && dot + 1 < domain.len;
}
pub fn validateUrl(s: string): bool {
    return std.mem.startsWith(u8, s, "http://") || std.mem.startsWith(u8, s, "https://");
}
