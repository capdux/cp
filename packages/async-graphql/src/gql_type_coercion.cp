// GraphQL Input/Output Type Coercion Rules, Built-in Scalar Parsing, and Variable Coercion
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

pub struct IntCoercionResult {
    pub valid: bool = true;
    pub value: i32 = 0;
    pub overflow: bool = false;

    pub static fn init(): IntCoercionResult { return IntCoercionResult{}; }

    pub fn withValid(*_, val: bool): *IntCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withValue(*_, val: i32): *IntCoercionResult {
        _.value = val;
        return _;
    }

    pub fn getValue(): i32 {
        return _.value;
    }

    pub fn withOverflow(*_, val: bool): *IntCoercionResult {
        _.overflow = val;
        return _;
    }

    pub fn getOverflow(): bool {
        return _.overflow;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.value = 0;
        _.overflow = false;
    }

    pub fn eql(other: IntCoercionResult): bool {
        if (_.valid != other.valid) { return false; }
        if (_.value != other.value) { return false; }
        if (_.overflow != other.overflow) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value\":")?;
        pushGqlI64(alloc, &out, _.value as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"overflow\":")?;
        out.appendSlice(alloc, if (_.overflow) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FloatCoercionResult {
    pub valid: bool = true;
    pub is_nan: bool = false;
    pub is_inf: bool = false;
    pub from_int: bool = false;

    pub static fn init(): FloatCoercionResult { return FloatCoercionResult{}; }

    pub fn withValid(*_, val: bool): *FloatCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withIsNan(*_, val: bool): *FloatCoercionResult {
        _.is_nan = val;
        return _;
    }

    pub fn getIsNan(): bool {
        return _.is_nan;
    }

    pub fn withIsInf(*_, val: bool): *FloatCoercionResult {
        _.is_inf = val;
        return _;
    }

    pub fn getIsInf(): bool {
        return _.is_inf;
    }

    pub fn withFromInt(*_, val: bool): *FloatCoercionResult {
        _.from_int = val;
        return _;
    }

    pub fn getFromInt(): bool {
        return _.from_int;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.is_nan = false;
        _.is_inf = false;
        _.from_int = false;
    }

    pub fn eql(other: FloatCoercionResult): bool {
        if (_.valid != other.valid) { return false; }
        if (_.is_nan != other.is_nan) { return false; }
        if (_.is_inf != other.is_inf) { return false; }
        if (_.from_int != other.from_int) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_nan\":")?;
        out.appendSlice(alloc, if (_.is_nan) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_inf\":")?;
        out.appendSlice(alloc, if (_.is_inf) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"from_int\":")?;
        out.appendSlice(alloc, if (_.from_int) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BooleanCoercionResult {
    pub valid: bool = true;
    pub value: bool = false;

    pub static fn init(): BooleanCoercionResult { return BooleanCoercionResult{}; }

    pub fn withValid(*_, val: bool): *BooleanCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withValue(*_, val: bool): *BooleanCoercionResult {
        _.value = val;
        return _;
    }

    pub fn getValue(): bool {
        return _.value;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.value = false;
    }

    pub fn eql(other: BooleanCoercionResult): bool {
        if (_.valid != other.valid) { return false; }
        if (_.value != other.value) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value\":")?;
        out.appendSlice(alloc, if (_.value) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StringCoercionResult {
    pub valid: bool = true;
    pub byte_len: usize = 0;
    pub utf8_valid: bool = true;

    pub static fn init(): StringCoercionResult { return StringCoercionResult{}; }

    pub fn withValid(*_, val: bool): *StringCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withByteLen(*_, val: usize): *StringCoercionResult {
        _.byte_len = val;
        return _;
    }

    pub fn getByteLen(): usize {
        return _.byte_len;
    }

    pub fn withUtf8Valid(*_, val: bool): *StringCoercionResult {
        _.utf8_valid = val;
        return _;
    }

    pub fn getUtf8Valid(): bool {
        return _.utf8_valid;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.byte_len = 0;
        _.utf8_valid = true;
    }

    pub fn eql(other: StringCoercionResult): bool {
        if (_.valid != other.valid) { return false; }
        if (_.byte_len != other.byte_len) { return false; }
        if (_.utf8_valid != other.utf8_valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"byte_len\":")?;
        pushGqlU64(alloc, &out, _.byte_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"utf8_valid\":")?;
        out.appendSlice(alloc, if (_.utf8_valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdCoercionResult {
    pub valid: bool = true;
    pub raw: string = "";
    pub from_int: bool = false;

    pub static fn init(): IdCoercionResult { return IdCoercionResult{}; }

    pub fn withValid(*_, val: bool): *IdCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withRaw(*_, val: string): *IdCoercionResult {
        _.raw = val;
        return _;
    }

    pub fn getRaw(): string {
        return _.raw;
    }

    pub fn withFromInt(*_, val: bool): *IdCoercionResult {
        _.from_int = val;
        return _;
    }

    pub fn getFromInt(): bool {
        return _.from_int;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.raw = "";
        _.from_int = false;
    }

    pub fn eql(other: IdCoercionResult): bool {
        if (_.valid != other.valid) { return false; }
        if (!std.mem.eql(u8, _.raw, other.raw)) { return false; }
        if (_.from_int != other.from_int) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"raw\":")?;
        appendEscapedJsonString(alloc, &out, _.raw)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"from_int\":")?;
        out.appendSlice(alloc, if (_.from_int) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct EnumCoercionResult {
    pub valid: bool = true;
    pub enum_type: string = "";
    pub variant_name: string = "";

    pub static fn init(): EnumCoercionResult { return EnumCoercionResult{}; }

    pub fn withValid(*_, val: bool): *EnumCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withEnumType(*_, val: string): *EnumCoercionResult {
        _.enum_type = val;
        return _;
    }

    pub fn getEnumType(): string {
        return _.enum_type;
    }

    pub fn withVariantName(*_, val: string): *EnumCoercionResult {
        _.variant_name = val;
        return _;
    }

    pub fn getVariantName(): string {
        return _.variant_name;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.enum_type = "";
        _.variant_name = "";
    }

    pub fn eql(other: EnumCoercionResult): bool {
        if (_.valid != other.valid) { return false; }
        if (!std.mem.eql(u8, _.enum_type, other.enum_type)) { return false; }
        if (!std.mem.eql(u8, _.variant_name, other.variant_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enum_type\":")?;
        appendEscapedJsonString(alloc, &out, _.enum_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"variant_name\":")?;
        appendEscapedJsonString(alloc, &out, _.variant_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ListCoercionResult {
    pub valid: bool = true;
    pub wrapped_single: bool = false;
    pub item_count: usize = 0;
    pub null_items: usize = 0;

    pub static fn init(): ListCoercionResult { return ListCoercionResult{}; }

    pub fn withValid(*_, val: bool): *ListCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withWrappedSingle(*_, val: bool): *ListCoercionResult {
        _.wrapped_single = val;
        return _;
    }

    pub fn getWrappedSingle(): bool {
        return _.wrapped_single;
    }

    pub fn withItemCount(*_, val: usize): *ListCoercionResult {
        _.item_count = val;
        return _;
    }

    pub fn getItemCount(): usize {
        return _.item_count;
    }

    pub fn withNullItems(*_, val: usize): *ListCoercionResult {
        _.null_items = val;
        return _;
    }

    pub fn getNullItems(): usize {
        return _.null_items;
    }

    pub fn reset(*_) {
        _.valid = true;
        _.wrapped_single = false;
        _.item_count = 0;
        _.null_items = 0;
    }

    pub fn eql(other: ListCoercionResult): bool {
        if (_.valid != other.valid) { return false; }
        if (_.wrapped_single != other.wrapped_single) { return false; }
        if (_.item_count != other.item_count) { return false; }
        if (_.null_items != other.null_items) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"wrapped_single\":")?;
        out.appendSlice(alloc, if (_.wrapped_single) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"item_count\":")?;
        pushGqlU64(alloc, &out, _.item_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"null_items\":")?;
        pushGqlU64(alloc, &out, _.null_items as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct InputObjectCoercion {
    pub type_name: string = "";
    pub fields_provided: usize = 0;
    pub defaults_applied: usize = 0;
    pub missing_required: usize = 0;
    pub valid: bool = true;

    pub static fn init(): InputObjectCoercion { return InputObjectCoercion{}; }

    pub fn withTypeName(*_, val: string): *InputObjectCoercion {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFieldsProvided(*_, val: usize): *InputObjectCoercion {
        _.fields_provided = val;
        return _;
    }

    pub fn getFieldsProvided(): usize {
        return _.fields_provided;
    }

    pub fn withDefaultsApplied(*_, val: usize): *InputObjectCoercion {
        _.defaults_applied = val;
        return _;
    }

    pub fn getDefaultsApplied(): usize {
        return _.defaults_applied;
    }

    pub fn withMissingRequired(*_, val: usize): *InputObjectCoercion {
        _.missing_required = val;
        return _;
    }

    pub fn getMissingRequired(): usize {
        return _.missing_required;
    }

    pub fn withValid(*_, val: bool): *InputObjectCoercion {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.fields_provided = 0;
        _.defaults_applied = 0;
        _.missing_required = 0;
        _.valid = true;
    }

    pub fn eql(other: InputObjectCoercion): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.fields_provided != other.fields_provided) { return false; }
        if (_.defaults_applied != other.defaults_applied) { return false; }
        if (_.missing_required != other.missing_required) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fields_provided\":")?;
        pushGqlU64(alloc, &out, _.fields_provided as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"defaults_applied\":")?;
        pushGqlU64(alloc, &out, _.defaults_applied as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"missing_required\":")?;
        pushGqlU64(alloc, &out, _.missing_required as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OneOfCoercionResult {
    pub type_name: string = "";
    pub non_null_fields: usize = 1;
    pub selected_field: string = "";
    pub valid: bool = true;

    pub static fn init(): OneOfCoercionResult { return OneOfCoercionResult{}; }

    pub fn withTypeName(*_, val: string): *OneOfCoercionResult {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withNonNullFields(*_, val: usize): *OneOfCoercionResult {
        _.non_null_fields = val;
        return _;
    }

    pub fn getNonNullFields(): usize {
        return _.non_null_fields;
    }

    pub fn withSelectedField(*_, val: string): *OneOfCoercionResult {
        _.selected_field = val;
        return _;
    }

    pub fn getSelectedField(): string {
        return _.selected_field;
    }

    pub fn withValid(*_, val: bool): *OneOfCoercionResult {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.non_null_fields = 1;
        _.selected_field = "";
        _.valid = true;
    }

    pub fn eql(other: OneOfCoercionResult): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (_.non_null_fields != other.non_null_fields) { return false; }
        if (!std.mem.eql(u8, _.selected_field, other.selected_field)) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"non_null_fields\":")?;
        pushGqlU64(alloc, &out, _.non_null_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"selected_field\":")?;
        appendEscapedJsonString(alloc, &out, _.selected_field)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct VariableCoercionBatch {
    pub declared_count: usize = 0;
    pub provided_count: usize = 0;
    pub defaults_used: usize = 0;
    pub error_count: usize = 0;

    pub static fn init(): VariableCoercionBatch { return VariableCoercionBatch{}; }

    pub fn withDeclaredCount(*_, val: usize): *VariableCoercionBatch {
        _.declared_count = val;
        return _;
    }

    pub fn getDeclaredCount(): usize {
        return _.declared_count;
    }

    pub fn withProvidedCount(*_, val: usize): *VariableCoercionBatch {
        _.provided_count = val;
        return _;
    }

    pub fn getProvidedCount(): usize {
        return _.provided_count;
    }

    pub fn withDefaultsUsed(*_, val: usize): *VariableCoercionBatch {
        _.defaults_used = val;
        return _;
    }

    pub fn getDefaultsUsed(): usize {
        return _.defaults_used;
    }

    pub fn withErrorCount(*_, val: usize): *VariableCoercionBatch {
        _.error_count = val;
        return _;
    }

    pub fn getErrorCount(): usize {
        return _.error_count;
    }

    pub fn reset(*_) {
        _.declared_count = 0;
        _.provided_count = 0;
        _.defaults_used = 0;
        _.error_count = 0;
    }

    pub fn eql(other: VariableCoercionBatch): bool {
        if (_.declared_count != other.declared_count) { return false; }
        if (_.provided_count != other.provided_count) { return false; }
        if (_.defaults_used != other.defaults_used) { return false; }
        if (_.error_count != other.error_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"declared_count\":")?;
        pushGqlU64(alloc, &out, _.declared_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"provided_count\":")?;
        pushGqlU64(alloc, &out, _.provided_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"defaults_used\":")?;
        pushGqlU64(alloc, &out, _.defaults_used as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_count\":")?;
        pushGqlU64(alloc, &out, _.error_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OutputNullabilityCheck {
    pub field_name: string = "";
    pub is_non_null: bool = false;
    pub was_null: bool = false;
    pub violation: bool = false;

    pub static fn init(): OutputNullabilityCheck { return OutputNullabilityCheck{}; }

    pub fn withFieldName(*_, val: string): *OutputNullabilityCheck {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withIsNonNull(*_, val: bool): *OutputNullabilityCheck {
        _.is_non_null = val;
        return _;
    }

    pub fn getIsNonNull(): bool {
        return _.is_non_null;
    }

    pub fn withWasNull(*_, val: bool): *OutputNullabilityCheck {
        _.was_null = val;
        return _;
    }

    pub fn getWasNull(): bool {
        return _.was_null;
    }

    pub fn withViolation(*_, val: bool): *OutputNullabilityCheck {
        _.violation = val;
        return _;
    }

    pub fn getViolation(): bool {
        return _.violation;
    }

    pub fn reset(*_) {
        _.field_name = "";
        _.is_non_null = false;
        _.was_null = false;
        _.violation = false;
    }

    pub fn eql(other: OutputNullabilityCheck): bool {
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (_.is_non_null != other.is_non_null) { return false; }
        if (_.was_null != other.was_null) { return false; }
        if (_.violation != other.violation) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_non_null\":")?;
        out.appendSlice(alloc, if (_.is_non_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"was_null\":")?;
        out.appendSlice(alloc, if (_.was_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"violation\":")?;
        out.appendSlice(alloc, if (_.violation) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ScalarSpecifiedByMeta {
    pub scalar_name: string = "";
    pub spec_url: string = "";
    pub custom: bool = true;

    pub static fn init(): ScalarSpecifiedByMeta { return ScalarSpecifiedByMeta{}; }

    pub fn withScalarName(*_, val: string): *ScalarSpecifiedByMeta {
        _.scalar_name = val;
        return _;
    }

    pub fn getScalarName(): string {
        return _.scalar_name;
    }

    pub fn withSpecUrl(*_, val: string): *ScalarSpecifiedByMeta {
        _.spec_url = val;
        return _;
    }

    pub fn getSpecUrl(): string {
        return _.spec_url;
    }

    pub fn withCustom(*_, val: bool): *ScalarSpecifiedByMeta {
        _.custom = val;
        return _;
    }

    pub fn getCustom(): bool {
        return _.custom;
    }

    pub fn reset(*_) {
        _.scalar_name = "";
        _.spec_url = "";
        _.custom = true;
    }

    pub fn eql(other: ScalarSpecifiedByMeta): bool {
        if (!std.mem.eql(u8, _.scalar_name, other.scalar_name)) { return false; }
        if (!std.mem.eql(u8, _.spec_url, other.spec_url)) { return false; }
        if (_.custom != other.custom) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"scalar_name\":")?;
        appendEscapedJsonString(alloc, &out, _.scalar_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"spec_url\":")?;
        appendEscapedJsonString(alloc, &out, _.spec_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"custom\":")?;
        out.appendSlice(alloc, if (_.custom) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CustomScalarCodecMeta {
    pub scalar_name: string = "";
    pub parse_calls: u64 = 0;
    pub serialize_calls: u64 = 0;
    pub parse_errors: u64 = 0;

    pub static fn init(): CustomScalarCodecMeta { return CustomScalarCodecMeta{}; }

    pub fn withScalarName(*_, val: string): *CustomScalarCodecMeta {
        _.scalar_name = val;
        return _;
    }

    pub fn getScalarName(): string {
        return _.scalar_name;
    }

    pub fn withParseCalls(*_, val: u64): *CustomScalarCodecMeta {
        _.parse_calls = val;
        return _;
    }

    pub fn getParseCalls(): u64 {
        return _.parse_calls;
    }

    pub fn withSerializeCalls(*_, val: u64): *CustomScalarCodecMeta {
        _.serialize_calls = val;
        return _;
    }

    pub fn getSerializeCalls(): u64 {
        return _.serialize_calls;
    }

    pub fn withParseErrors(*_, val: u64): *CustomScalarCodecMeta {
        _.parse_errors = val;
        return _;
    }

    pub fn getParseErrors(): u64 {
        return _.parse_errors;
    }

    pub fn reset(*_) {
        _.scalar_name = "";
        _.parse_calls = 0;
        _.serialize_calls = 0;
        _.parse_errors = 0;
    }

    pub fn eql(other: CustomScalarCodecMeta): bool {
        if (!std.mem.eql(u8, _.scalar_name, other.scalar_name)) { return false; }
        if (_.parse_calls != other.parse_calls) { return false; }
        if (_.serialize_calls != other.serialize_calls) { return false; }
        if (_.parse_errors != other.parse_errors) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"scalar_name\":")?;
        appendEscapedJsonString(alloc, &out, _.scalar_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parse_calls\":")?;
        pushGqlU64(alloc, &out, _.parse_calls as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"serialize_calls\":")?;
        pushGqlU64(alloc, &out, _.serialize_calls as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parse_errors\":")?;
        pushGqlU64(alloc, &out, _.parse_errors as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DefaultValueAstMeta {
    pub target_name: string = "";
    pub type_ref: string = "";
    pub literal_text: string = "";
    pub evaluated: bool = true;

    pub static fn init(): DefaultValueAstMeta { return DefaultValueAstMeta{}; }

    pub fn withTargetName(*_, val: string): *DefaultValueAstMeta {
        _.target_name = val;
        return _;
    }

    pub fn getTargetName(): string {
        return _.target_name;
    }

    pub fn withTypeRef(*_, val: string): *DefaultValueAstMeta {
        _.type_ref = val;
        return _;
    }

    pub fn getTypeRef(): string {
        return _.type_ref;
    }

    pub fn withLiteralText(*_, val: string): *DefaultValueAstMeta {
        _.literal_text = val;
        return _;
    }

    pub fn getLiteralText(): string {
        return _.literal_text;
    }

    pub fn withEvaluated(*_, val: bool): *DefaultValueAstMeta {
        _.evaluated = val;
        return _;
    }

    pub fn getEvaluated(): bool {
        return _.evaluated;
    }

    pub fn reset(*_) {
        _.target_name = "";
        _.type_ref = "";
        _.literal_text = "";
        _.evaluated = true;
    }

    pub fn eql(other: DefaultValueAstMeta): bool {
        if (!std.mem.eql(u8, _.target_name, other.target_name)) { return false; }
        if (!std.mem.eql(u8, _.type_ref, other.type_ref)) { return false; }
        if (!std.mem.eql(u8, _.literal_text, other.literal_text)) { return false; }
        if (_.evaluated != other.evaluated) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"target_name\":")?;
        appendEscapedJsonString(alloc, &out, _.target_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_ref\":")?;
        appendEscapedJsonString(alloc, &out, _.type_ref)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"literal_text\":")?;
        appendEscapedJsonString(alloc, &out, _.literal_text)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"evaluated\":")?;
        out.appendSlice(alloc, if (_.evaluated) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveArgCoercion {
    pub directive_name: string = "";
    pub arg_name: string = "";
    pub valid: bool = true;
    pub used_default: bool = false;

    pub static fn init(): DirectiveArgCoercion { return DirectiveArgCoercion{}; }

    pub fn withDirectiveName(*_, val: string): *DirectiveArgCoercion {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withArgName(*_, val: string): *DirectiveArgCoercion {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn withValid(*_, val: bool): *DirectiveArgCoercion {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn withUsedDefault(*_, val: bool): *DirectiveArgCoercion {
        _.used_default = val;
        return _;
    }

    pub fn getUsedDefault(): bool {
        return _.used_default;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.arg_name = "";
        _.valid = true;
        _.used_default = false;
    }

    pub fn eql(other: DirectiveArgCoercion): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        if (_.valid != other.valid) { return false; }
        if (_.used_default != other.used_default) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"directive_name\":")?;
        appendEscapedJsonString(alloc, &out, _.directive_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_name\":")?;
        appendEscapedJsonString(alloc, &out, _.arg_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"used_default\":")?;
        out.appendSlice(alloc, if (_.used_default) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TypeCompatibilityCheck {
    pub var_type: string = "";
    pub loc_type: string = "";
    pub has_default: bool = false;
    pub compatible: bool = true;

    pub static fn init(): TypeCompatibilityCheck { return TypeCompatibilityCheck{}; }

    pub fn withVarType(*_, val: string): *TypeCompatibilityCheck {
        _.var_type = val;
        return _;
    }

    pub fn getVarType(): string {
        return _.var_type;
    }

    pub fn withLocType(*_, val: string): *TypeCompatibilityCheck {
        _.loc_type = val;
        return _;
    }

    pub fn getLocType(): string {
        return _.loc_type;
    }

    pub fn withHasDefault(*_, val: bool): *TypeCompatibilityCheck {
        _.has_default = val;
        return _;
    }

    pub fn getHasDefault(): bool {
        return _.has_default;
    }

    pub fn withCompatible(*_, val: bool): *TypeCompatibilityCheck {
        _.compatible = val;
        return _;
    }

    pub fn getCompatible(): bool {
        return _.compatible;
    }

    pub fn reset(*_) {
        _.var_type = "";
        _.loc_type = "";
        _.has_default = false;
        _.compatible = true;
    }

    pub fn eql(other: TypeCompatibilityCheck): bool {
        if (!std.mem.eql(u8, _.var_type, other.var_type)) { return false; }
        if (!std.mem.eql(u8, _.loc_type, other.loc_type)) { return false; }
        if (_.has_default != other.has_default) { return false; }
        if (_.compatible != other.compatible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"var_type\":")?;
        appendEscapedJsonString(alloc, &out, _.var_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"loc_type\":")?;
        appendEscapedJsonString(alloc, &out, _.loc_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_default\":")?;
        out.appendSlice(alloc, if (_.has_default) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"compatible\":")?;
        out.appendSlice(alloc, if (_.compatible) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

