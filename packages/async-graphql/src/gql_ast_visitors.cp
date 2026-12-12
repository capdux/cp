// GraphQL AST Visitor Context, Token/Span/BlockString, and Type System Extension DTOs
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

pub struct LexerTokenMeta {
    pub kind: string = "Name";
    pub lexeme: string = "";
    pub line: usize = 1;
    pub column: usize = 1;
    pub byte_start: usize = 0;
    pub byte_end: usize = 0;

    pub static fn init(): LexerTokenMeta { return LexerTokenMeta{}; }

    pub fn withKind(*_, val: string): *LexerTokenMeta {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn withLexeme(*_, val: string): *LexerTokenMeta {
        _.lexeme = val;
        return _;
    }

    pub fn getLexeme(): string {
        return _.lexeme;
    }

    pub fn withLine(*_, val: usize): *LexerTokenMeta {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *LexerTokenMeta {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn withByteStart(*_, val: usize): *LexerTokenMeta {
        _.byte_start = val;
        return _;
    }

    pub fn getByteStart(): usize {
        return _.byte_start;
    }

    pub fn withByteEnd(*_, val: usize): *LexerTokenMeta {
        _.byte_end = val;
        return _;
    }

    pub fn getByteEnd(): usize {
        return _.byte_end;
    }

    pub fn reset(*_) {
        _.kind = "Name";
        _.lexeme = "";
        _.line = 1;
        _.column = 1;
        _.byte_start = 0;
        _.byte_end = 0;
    }

    pub fn eql(other: LexerTokenMeta): bool {
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (!std.mem.eql(u8, _.lexeme, other.lexeme)) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        if (_.byte_start != other.byte_start) { return false; }
        if (_.byte_end != other.byte_end) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"kind\":")?;
        appendEscapedJsonString(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lexeme\":")?;
        appendEscapedJsonString(alloc, &out, _.lexeme)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"column\":")?;
        pushGqlU64(alloc, &out, _.column as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"byte_start\":")?;
        pushGqlU64(alloc, &out, _.byte_start as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"byte_end\":")?;
        pushGqlU64(alloc, &out, _.byte_end as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AstSpanMeta {
    pub start_line: usize = 1;
    pub start_col: usize = 1;
    pub end_line: usize = 1;
    pub end_col: usize = 1;
    pub byte_len: usize = 0;

    pub static fn init(): AstSpanMeta { return AstSpanMeta{}; }

    pub fn withStartLine(*_, val: usize): *AstSpanMeta {
        _.start_line = val;
        return _;
    }

    pub fn getStartLine(): usize {
        return _.start_line;
    }

    pub fn withStartCol(*_, val: usize): *AstSpanMeta {
        _.start_col = val;
        return _;
    }

    pub fn getStartCol(): usize {
        return _.start_col;
    }

    pub fn withEndLine(*_, val: usize): *AstSpanMeta {
        _.end_line = val;
        return _;
    }

    pub fn getEndLine(): usize {
        return _.end_line;
    }

    pub fn withEndCol(*_, val: usize): *AstSpanMeta {
        _.end_col = val;
        return _;
    }

    pub fn getEndCol(): usize {
        return _.end_col;
    }

    pub fn withByteLen(*_, val: usize): *AstSpanMeta {
        _.byte_len = val;
        return _;
    }

    pub fn getByteLen(): usize {
        return _.byte_len;
    }

    pub fn reset(*_) {
        _.start_line = 1;
        _.start_col = 1;
        _.end_line = 1;
        _.end_col = 1;
        _.byte_len = 0;
    }

    pub fn eql(other: AstSpanMeta): bool {
        if (_.start_line != other.start_line) { return false; }
        if (_.start_col != other.start_col) { return false; }
        if (_.end_line != other.end_line) { return false; }
        if (_.end_col != other.end_col) { return false; }
        if (_.byte_len != other.byte_len) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"start_line\":")?;
        pushGqlU64(alloc, &out, _.start_line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_col\":")?;
        pushGqlU64(alloc, &out, _.start_col as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"end_line\":")?;
        pushGqlU64(alloc, &out, _.end_line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"end_col\":")?;
        pushGqlU64(alloc, &out, _.end_col as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"byte_len\":")?;
        pushGqlU64(alloc, &out, _.byte_len as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct BlockStringMeta {
    pub raw_len: usize = 0;
    pub common_indent: usize = 0;
    pub line_count: usize = 1;
    pub trimmed_len: usize = 0;

    pub static fn init(): BlockStringMeta { return BlockStringMeta{}; }

    pub fn withRawLen(*_, val: usize): *BlockStringMeta {
        _.raw_len = val;
        return _;
    }

    pub fn getRawLen(): usize {
        return _.raw_len;
    }

    pub fn withCommonIndent(*_, val: usize): *BlockStringMeta {
        _.common_indent = val;
        return _;
    }

    pub fn getCommonIndent(): usize {
        return _.common_indent;
    }

    pub fn withLineCount(*_, val: usize): *BlockStringMeta {
        _.line_count = val;
        return _;
    }

    pub fn getLineCount(): usize {
        return _.line_count;
    }

    pub fn withTrimmedLen(*_, val: usize): *BlockStringMeta {
        _.trimmed_len = val;
        return _;
    }

    pub fn getTrimmedLen(): usize {
        return _.trimmed_len;
    }

    pub fn reset(*_) {
        _.raw_len = 0;
        _.common_indent = 0;
        _.line_count = 1;
        _.trimmed_len = 0;
    }

    pub fn eql(other: BlockStringMeta): bool {
        if (_.raw_len != other.raw_len) { return false; }
        if (_.common_indent != other.common_indent) { return false; }
        if (_.line_count != other.line_count) { return false; }
        if (_.trimmed_len != other.trimmed_len) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"raw_len\":")?;
        pushGqlU64(alloc, &out, _.raw_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"common_indent\":")?;
        pushGqlU64(alloc, &out, _.common_indent as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line_count\":")?;
        pushGqlU64(alloc, &out, _.line_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"trimmed_len\":")?;
        pushGqlU64(alloc, &out, _.trimmed_len as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct VisitorWalkStats {
    pub nodes_visited: usize = 0;
    pub fields_visited: usize = 0;
    pub fragments_visited: usize = 0;
    pub directives_visited: usize = 0;
    pub max_depth: usize = 0;
    pub errors_found: usize = 0;

    pub static fn init(): VisitorWalkStats { return VisitorWalkStats{}; }

    pub fn withNodesVisited(*_, val: usize): *VisitorWalkStats {
        _.nodes_visited = val;
        return _;
    }

    pub fn getNodesVisited(): usize {
        return _.nodes_visited;
    }

    pub fn withFieldsVisited(*_, val: usize): *VisitorWalkStats {
        _.fields_visited = val;
        return _;
    }

    pub fn getFieldsVisited(): usize {
        return _.fields_visited;
    }

    pub fn withFragmentsVisited(*_, val: usize): *VisitorWalkStats {
        _.fragments_visited = val;
        return _;
    }

    pub fn getFragmentsVisited(): usize {
        return _.fragments_visited;
    }

    pub fn withDirectivesVisited(*_, val: usize): *VisitorWalkStats {
        _.directives_visited = val;
        return _;
    }

    pub fn getDirectivesVisited(): usize {
        return _.directives_visited;
    }

    pub fn withMaxDepth(*_, val: usize): *VisitorWalkStats {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn withErrorsFound(*_, val: usize): *VisitorWalkStats {
        _.errors_found = val;
        return _;
    }

    pub fn getErrorsFound(): usize {
        return _.errors_found;
    }

    pub fn reset(*_) {
        _.nodes_visited = 0;
        _.fields_visited = 0;
        _.fragments_visited = 0;
        _.directives_visited = 0;
        _.max_depth = 0;
        _.errors_found = 0;
    }

    pub fn eql(other: VisitorWalkStats): bool {
        if (_.nodes_visited != other.nodes_visited) { return false; }
        if (_.fields_visited != other.fields_visited) { return false; }
        if (_.fragments_visited != other.fragments_visited) { return false; }
        if (_.directives_visited != other.directives_visited) { return false; }
        if (_.max_depth != other.max_depth) { return false; }
        if (_.errors_found != other.errors_found) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"nodes_visited\":")?;
        pushGqlU64(alloc, &out, _.nodes_visited as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fields_visited\":")?;
        pushGqlU64(alloc, &out, _.fields_visited as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fragments_visited\":")?;
        pushGqlU64(alloc, &out, _.fragments_visited as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directives_visited\":")?;
        pushGqlU64(alloc, &out, _.directives_visited as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_depth\":")?;
        pushGqlU64(alloc, &out, _.max_depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"errors_found\":")?;
        pushGqlU64(alloc, &out, _.errors_found as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TypeSystemExtensionMeta {
    pub kind: string = "ObjectExtension";
    pub target_name: string = "";
    pub added_fields: usize = 0;
    pub added_directives: usize = 0;
    pub added_interfaces: usize = 0;

    pub static fn init(): TypeSystemExtensionMeta { return TypeSystemExtensionMeta{}; }

    pub fn withKind(*_, val: string): *TypeSystemExtensionMeta {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn withTargetName(*_, val: string): *TypeSystemExtensionMeta {
        _.target_name = val;
        return _;
    }

    pub fn getTargetName(): string {
        return _.target_name;
    }

    pub fn withAddedFields(*_, val: usize): *TypeSystemExtensionMeta {
        _.added_fields = val;
        return _;
    }

    pub fn getAddedFields(): usize {
        return _.added_fields;
    }

    pub fn withAddedDirectives(*_, val: usize): *TypeSystemExtensionMeta {
        _.added_directives = val;
        return _;
    }

    pub fn getAddedDirectives(): usize {
        return _.added_directives;
    }

    pub fn withAddedInterfaces(*_, val: usize): *TypeSystemExtensionMeta {
        _.added_interfaces = val;
        return _;
    }

    pub fn getAddedInterfaces(): usize {
        return _.added_interfaces;
    }

    pub fn reset(*_) {
        _.kind = "ObjectExtension";
        _.target_name = "";
        _.added_fields = 0;
        _.added_directives = 0;
        _.added_interfaces = 0;
    }

    pub fn eql(other: TypeSystemExtensionMeta): bool {
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (!std.mem.eql(u8, _.target_name, other.target_name)) { return false; }
        if (_.added_fields != other.added_fields) { return false; }
        if (_.added_directives != other.added_directives) { return false; }
        if (_.added_interfaces != other.added_interfaces) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"kind\":")?;
        appendEscapedJsonString(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"target_name\":")?;
        appendEscapedJsonString(alloc, &out, _.target_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"added_fields\":")?;
        pushGqlU64(alloc, &out, _.added_fields as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"added_directives\":")?;
        pushGqlU64(alloc, &out, _.added_directives as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"added_interfaces\":")?;
        pushGqlU64(alloc, &out, _.added_interfaces as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SchemaExtensionMeta {
    pub added_query: string = "";
    pub added_mutation: string = "";
    pub added_subscription: string = "";
    pub directive_count: usize = 0;

    pub static fn init(): SchemaExtensionMeta { return SchemaExtensionMeta{}; }

    pub fn withAddedQuery(*_, val: string): *SchemaExtensionMeta {
        _.added_query = val;
        return _;
    }

    pub fn getAddedQuery(): string {
        return _.added_query;
    }

    pub fn withAddedMutation(*_, val: string): *SchemaExtensionMeta {
        _.added_mutation = val;
        return _;
    }

    pub fn getAddedMutation(): string {
        return _.added_mutation;
    }

    pub fn withAddedSubscription(*_, val: string): *SchemaExtensionMeta {
        _.added_subscription = val;
        return _;
    }

    pub fn getAddedSubscription(): string {
        return _.added_subscription;
    }

    pub fn withDirectiveCount(*_, val: usize): *SchemaExtensionMeta {
        _.directive_count = val;
        return _;
    }

    pub fn getDirectiveCount(): usize {
        return _.directive_count;
    }

    pub fn reset(*_) {
        _.added_query = "";
        _.added_mutation = "";
        _.added_subscription = "";
        _.directive_count = 0;
    }

    pub fn eql(other: SchemaExtensionMeta): bool {
        if (!std.mem.eql(u8, _.added_query, other.added_query)) { return false; }
        if (!std.mem.eql(u8, _.added_mutation, other.added_mutation)) { return false; }
        if (!std.mem.eql(u8, _.added_subscription, other.added_subscription)) { return false; }
        if (_.directive_count != other.directive_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"added_query\":")?;
        appendEscapedJsonString(alloc, &out, _.added_query)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"added_mutation\":")?;
        appendEscapedJsonString(alloc, &out, _.added_mutation)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"added_subscription\":")?;
        appendEscapedJsonString(alloc, &out, _.added_subscription)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directive_count\":")?;
        pushGqlU64(alloc, &out, _.directive_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FieldAliasBinding {
    pub alias: string = "";
    pub field_name: string = "";
    pub parent_type: string = "";
    pub return_type: string = "";
    pub arg_hash: u64 = 0;

    pub static fn init(): FieldAliasBinding { return FieldAliasBinding{}; }

    pub fn withAlias(*_, val: string): *FieldAliasBinding {
        _.alias = val;
        return _;
    }

    pub fn getAlias(): string {
        return _.alias;
    }

    pub fn withFieldName(*_, val: string): *FieldAliasBinding {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withParentType(*_, val: string): *FieldAliasBinding {
        _.parent_type = val;
        return _;
    }

    pub fn getParentType(): string {
        return _.parent_type;
    }

    pub fn withReturnType(*_, val: string): *FieldAliasBinding {
        _.return_type = val;
        return _;
    }

    pub fn getReturnType(): string {
        return _.return_type;
    }

    pub fn withArgHash(*_, val: u64): *FieldAliasBinding {
        _.arg_hash = val;
        return _;
    }

    pub fn getArgHash(): u64 {
        return _.arg_hash;
    }

    pub fn reset(*_) {
        _.alias = "";
        _.field_name = "";
        _.parent_type = "";
        _.return_type = "";
        _.arg_hash = 0;
    }

    pub fn eql(other: FieldAliasBinding): bool {
        if (!std.mem.eql(u8, _.alias, other.alias)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.parent_type, other.parent_type)) { return false; }
        if (!std.mem.eql(u8, _.return_type, other.return_type)) { return false; }
        if (_.arg_hash != other.arg_hash) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"alias\":")?;
        appendEscapedJsonString(alloc, &out, _.alias)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parent_type\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"return_type\":")?;
        appendEscapedJsonString(alloc, &out, _.return_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"arg_hash\":")?;
        pushGqlU64(alloc, &out, _.arg_hash as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FragmentSpreadEdge {
    pub caller_name: string = "";
    pub target_fragment: string = "";
    pub type_condition: string = "";
    pub depth: usize = 0;

    pub static fn init(): FragmentSpreadEdge { return FragmentSpreadEdge{}; }

    pub fn withCallerName(*_, val: string): *FragmentSpreadEdge {
        _.caller_name = val;
        return _;
    }

    pub fn getCallerName(): string {
        return _.caller_name;
    }

    pub fn withTargetFragment(*_, val: string): *FragmentSpreadEdge {
        _.target_fragment = val;
        return _;
    }

    pub fn getTargetFragment(): string {
        return _.target_fragment;
    }

    pub fn withTypeCondition(*_, val: string): *FragmentSpreadEdge {
        _.type_condition = val;
        return _;
    }

    pub fn getTypeCondition(): string {
        return _.type_condition;
    }

    pub fn withDepth(*_, val: usize): *FragmentSpreadEdge {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn reset(*_) {
        _.caller_name = "";
        _.target_fragment = "";
        _.type_condition = "";
        _.depth = 0;
    }

    pub fn eql(other: FragmentSpreadEdge): bool {
        if (!std.mem.eql(u8, _.caller_name, other.caller_name)) { return false; }
        if (!std.mem.eql(u8, _.target_fragment, other.target_fragment)) { return false; }
        if (!std.mem.eql(u8, _.type_condition, other.type_condition)) { return false; }
        if (_.depth != other.depth) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"caller_name\":")?;
        appendEscapedJsonString(alloc, &out, _.caller_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"target_fragment\":")?;
        appendEscapedJsonString(alloc, &out, _.target_fragment)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"type_condition\":")?;
        appendEscapedJsonString(alloc, &out, _.type_condition)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct VariableUsageRecord {
    pub var_name: string = "";
    pub declared_type: string = "";
    pub expected_type: string = "";
    pub has_default: bool = false;
    pub compatible: bool = true;

    pub static fn init(): VariableUsageRecord { return VariableUsageRecord{}; }

    pub fn withVarName(*_, val: string): *VariableUsageRecord {
        _.var_name = val;
        return _;
    }

    pub fn getVarName(): string {
        return _.var_name;
    }

    pub fn withDeclaredType(*_, val: string): *VariableUsageRecord {
        _.declared_type = val;
        return _;
    }

    pub fn getDeclaredType(): string {
        return _.declared_type;
    }

    pub fn withExpectedType(*_, val: string): *VariableUsageRecord {
        _.expected_type = val;
        return _;
    }

    pub fn getExpectedType(): string {
        return _.expected_type;
    }

    pub fn withHasDefault(*_, val: bool): *VariableUsageRecord {
        _.has_default = val;
        return _;
    }

    pub fn getHasDefault(): bool {
        return _.has_default;
    }

    pub fn withCompatible(*_, val: bool): *VariableUsageRecord {
        _.compatible = val;
        return _;
    }

    pub fn getCompatible(): bool {
        return _.compatible;
    }

    pub fn reset(*_) {
        _.var_name = "";
        _.declared_type = "";
        _.expected_type = "";
        _.has_default = false;
        _.compatible = true;
    }

    pub fn eql(other: VariableUsageRecord): bool {
        if (!std.mem.eql(u8, _.var_name, other.var_name)) { return false; }
        if (!std.mem.eql(u8, _.declared_type, other.declared_type)) { return false; }
        if (!std.mem.eql(u8, _.expected_type, other.expected_type)) { return false; }
        if (_.has_default != other.has_default) { return false; }
        if (_.compatible != other.compatible) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"var_name\":")?;
        appendEscapedJsonString(alloc, &out, _.var_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"declared_type\":")?;
        appendEscapedJsonString(alloc, &out, _.declared_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expected_type\":")?;
        appendEscapedJsonString(alloc, &out, _.expected_type)?;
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

pub struct SelectionMergePair {
    pub response_key: string = "";
    pub field_a: string = "";
    pub field_b: string = "";
    pub same_parent: bool = true;
    pub mergeable: bool = true;

    pub static fn init(): SelectionMergePair { return SelectionMergePair{}; }

    pub fn withResponseKey(*_, val: string): *SelectionMergePair {
        _.response_key = val;
        return _;
    }

    pub fn getResponseKey(): string {
        return _.response_key;
    }

    pub fn withFieldA(*_, val: string): *SelectionMergePair {
        _.field_a = val;
        return _;
    }

    pub fn getFieldA(): string {
        return _.field_a;
    }

    pub fn withFieldB(*_, val: string): *SelectionMergePair {
        _.field_b = val;
        return _;
    }

    pub fn getFieldB(): string {
        return _.field_b;
    }

    pub fn withSameParent(*_, val: bool): *SelectionMergePair {
        _.same_parent = val;
        return _;
    }

    pub fn getSameParent(): bool {
        return _.same_parent;
    }

    pub fn withMergeable(*_, val: bool): *SelectionMergePair {
        _.mergeable = val;
        return _;
    }

    pub fn getMergeable(): bool {
        return _.mergeable;
    }

    pub fn reset(*_) {
        _.response_key = "";
        _.field_a = "";
        _.field_b = "";
        _.same_parent = true;
        _.mergeable = true;
    }

    pub fn eql(other: SelectionMergePair): bool {
        if (!std.mem.eql(u8, _.response_key, other.response_key)) { return false; }
        if (!std.mem.eql(u8, _.field_a, other.field_a)) { return false; }
        if (!std.mem.eql(u8, _.field_b, other.field_b)) { return false; }
        if (_.same_parent != other.same_parent) { return false; }
        if (_.mergeable != other.mergeable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"response_key\":")?;
        appendEscapedJsonString(alloc, &out, _.response_key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_a\":")?;
        appendEscapedJsonString(alloc, &out, _.field_a)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_b\":")?;
        appendEscapedJsonString(alloc, &out, _.field_b)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"same_parent\":")?;
        out.appendSlice(alloc, if (_.same_parent) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"mergeable\":")?;
        out.appendSlice(alloc, if (_.mergeable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CommentTriviaMeta {
    pub text: string = "";
    pub line: usize = 1;
    pub column: usize = 1;
    pub attached_to: string = "";

    pub static fn init(): CommentTriviaMeta { return CommentTriviaMeta{}; }

    pub fn withText(*_, val: string): *CommentTriviaMeta {
        _.text = val;
        return _;
    }

    pub fn getText(): string {
        return _.text;
    }

    pub fn withLine(*_, val: usize): *CommentTriviaMeta {
        _.line = val;
        return _;
    }

    pub fn getLine(): usize {
        return _.line;
    }

    pub fn withColumn(*_, val: usize): *CommentTriviaMeta {
        _.column = val;
        return _;
    }

    pub fn getColumn(): usize {
        return _.column;
    }

    pub fn withAttachedTo(*_, val: string): *CommentTriviaMeta {
        _.attached_to = val;
        return _;
    }

    pub fn getAttachedTo(): string {
        return _.attached_to;
    }

    pub fn reset(*_) {
        _.text = "";
        _.line = 1;
        _.column = 1;
        _.attached_to = "";
    }

    pub fn eql(other: CommentTriviaMeta): bool {
        if (!std.mem.eql(u8, _.text, other.text)) { return false; }
        if (_.line != other.line) { return false; }
        if (_.column != other.column) { return false; }
        if (!std.mem.eql(u8, _.attached_to, other.attached_to)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"text\":")?;
        appendEscapedJsonString(alloc, &out, _.text)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"line\":")?;
        pushGqlU64(alloc, &out, _.line as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"column\":")?;
        pushGqlU64(alloc, &out, _.column as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"attached_to\":")?;
        appendEscapedJsonString(alloc, &out, _.attached_to)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DocumentParseProfile {
    pub source_bytes: usize = 0;
    pub tokens_lexed: usize = 0;
    pub ast_nodes: usize = 0;
    pub parse_us: u64 = 0;
    pub valid: bool = true;

    pub static fn init(): DocumentParseProfile { return DocumentParseProfile{}; }

    pub fn withSourceBytes(*_, val: usize): *DocumentParseProfile {
        _.source_bytes = val;
        return _;
    }

    pub fn getSourceBytes(): usize {
        return _.source_bytes;
    }

    pub fn withTokensLexed(*_, val: usize): *DocumentParseProfile {
        _.tokens_lexed = val;
        return _;
    }

    pub fn getTokensLexed(): usize {
        return _.tokens_lexed;
    }

    pub fn withAstNodes(*_, val: usize): *DocumentParseProfile {
        _.ast_nodes = val;
        return _;
    }

    pub fn getAstNodes(): usize {
        return _.ast_nodes;
    }

    pub fn withParseUs(*_, val: u64): *DocumentParseProfile {
        _.parse_us = val;
        return _;
    }

    pub fn getParseUs(): u64 {
        return _.parse_us;
    }

    pub fn withValid(*_, val: bool): *DocumentParseProfile {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn reset(*_) {
        _.source_bytes = 0;
        _.tokens_lexed = 0;
        _.ast_nodes = 0;
        _.parse_us = 0;
        _.valid = true;
    }

    pub fn eql(other: DocumentParseProfile): bool {
        if (_.source_bytes != other.source_bytes) { return false; }
        if (_.tokens_lexed != other.tokens_lexed) { return false; }
        if (_.ast_nodes != other.ast_nodes) { return false; }
        if (_.parse_us != other.parse_us) { return false; }
        if (_.valid != other.valid) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"source_bytes\":")?;
        pushGqlU64(alloc, &out, _.source_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tokens_lexed\":")?;
        pushGqlU64(alloc, &out, _.tokens_lexed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ast_nodes\":")?;
        pushGqlU64(alloc, &out, _.ast_nodes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parse_us\":")?;
        pushGqlU64(alloc, &out, _.parse_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"valid\":")?;
        out.appendSlice(alloc, if (_.valid) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OperationSelectionMeta {
    pub requested_name: string = "";
    pub selected_name: string = "";
    pub op_count: usize = 1;
    pub is_anonymous: bool = false;

    pub static fn init(): OperationSelectionMeta { return OperationSelectionMeta{}; }

    pub fn withRequestedName(*_, val: string): *OperationSelectionMeta {
        _.requested_name = val;
        return _;
    }

    pub fn getRequestedName(): string {
        return _.requested_name;
    }

    pub fn withSelectedName(*_, val: string): *OperationSelectionMeta {
        _.selected_name = val;
        return _;
    }

    pub fn getSelectedName(): string {
        return _.selected_name;
    }

    pub fn withOpCount(*_, val: usize): *OperationSelectionMeta {
        _.op_count = val;
        return _;
    }

    pub fn getOpCount(): usize {
        return _.op_count;
    }

    pub fn withIsAnonymous(*_, val: bool): *OperationSelectionMeta {
        _.is_anonymous = val;
        return _;
    }

    pub fn getIsAnonymous(): bool {
        return _.is_anonymous;
    }

    pub fn reset(*_) {
        _.requested_name = "";
        _.selected_name = "";
        _.op_count = 1;
        _.is_anonymous = false;
    }

    pub fn eql(other: OperationSelectionMeta): bool {
        if (!std.mem.eql(u8, _.requested_name, other.requested_name)) { return false; }
        if (!std.mem.eql(u8, _.selected_name, other.selected_name)) { return false; }
        if (_.op_count != other.op_count) { return false; }
        if (_.is_anonymous != other.is_anonymous) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"requested_name\":")?;
        appendEscapedJsonString(alloc, &out, _.requested_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"selected_name\":")?;
        appendEscapedJsonString(alloc, &out, _.selected_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"op_count\":")?;
        pushGqlU64(alloc, &out, _.op_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_anonymous\":")?;
        out.appendSlice(alloc, if (_.is_anonymous) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct DirectiveArgBinding {
    pub directive_name: string = "";
    pub arg_name: string = "";
    pub value_kind: string = "Boolean";
    pub is_variable: bool = false;

    pub static fn init(): DirectiveArgBinding { return DirectiveArgBinding{}; }

    pub fn withDirectiveName(*_, val: string): *DirectiveArgBinding {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withArgName(*_, val: string): *DirectiveArgBinding {
        _.arg_name = val;
        return _;
    }

    pub fn getArgName(): string {
        return _.arg_name;
    }

    pub fn withValueKind(*_, val: string): *DirectiveArgBinding {
        _.value_kind = val;
        return _;
    }

    pub fn getValueKind(): string {
        return _.value_kind;
    }

    pub fn withIsVariable(*_, val: bool): *DirectiveArgBinding {
        _.is_variable = val;
        return _;
    }

    pub fn getIsVariable(): bool {
        return _.is_variable;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.arg_name = "";
        _.value_kind = "Boolean";
        _.is_variable = false;
    }

    pub fn eql(other: DirectiveArgBinding): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (!std.mem.eql(u8, _.arg_name, other.arg_name)) { return false; }
        if (!std.mem.eql(u8, _.value_kind, other.value_kind)) { return false; }
        if (_.is_variable != other.is_variable) { return false; }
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
        out.appendSlice(alloc, "\"value_kind\":")?;
        appendEscapedJsonString(alloc, &out, _.value_kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_variable\":")?;
        out.appendSlice(alloc, if (_.is_variable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct InlineFragmentMeta {
    pub type_condition: string = "";
    pub has_type_condition: bool = false;
    pub selection_count: usize = 0;
    pub directive_count: usize = 0;

    pub static fn init(): InlineFragmentMeta { return InlineFragmentMeta{}; }

    pub fn withTypeCondition(*_, val: string): *InlineFragmentMeta {
        _.type_condition = val;
        return _;
    }

    pub fn getTypeCondition(): string {
        return _.type_condition;
    }

    pub fn withHasTypeCondition(*_, val: bool): *InlineFragmentMeta {
        _.has_type_condition = val;
        return _;
    }

    pub fn getHasTypeCondition(): bool {
        return _.has_type_condition;
    }

    pub fn withSelectionCount(*_, val: usize): *InlineFragmentMeta {
        _.selection_count = val;
        return _;
    }

    pub fn getSelectionCount(): usize {
        return _.selection_count;
    }

    pub fn withDirectiveCount(*_, val: usize): *InlineFragmentMeta {
        _.directive_count = val;
        return _;
    }

    pub fn getDirectiveCount(): usize {
        return _.directive_count;
    }

    pub fn reset(*_) {
        _.type_condition = "";
        _.has_type_condition = false;
        _.selection_count = 0;
        _.directive_count = 0;
    }

    pub fn eql(other: InlineFragmentMeta): bool {
        if (!std.mem.eql(u8, _.type_condition, other.type_condition)) { return false; }
        if (_.has_type_condition != other.has_type_condition) { return false; }
        if (_.selection_count != other.selection_count) { return false; }
        if (_.directive_count != other.directive_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_condition\":")?;
        appendEscapedJsonString(alloc, &out, _.type_condition)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_type_condition\":")?;
        out.appendSlice(alloc, if (_.has_type_condition) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"selection_count\":")?;
        pushGqlU64(alloc, &out, _.selection_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directive_count\":")?;
        pushGqlU64(alloc, &out, _.directive_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct TypeRefAstMeta {
    pub named_type: string = "String";
    pub list_depth: usize = 0;
    pub outer_non_null: bool = false;
    pub inner_non_null: bool = false;

    pub static fn init(): TypeRefAstMeta { return TypeRefAstMeta{}; }

    pub fn withNamedType(*_, val: string): *TypeRefAstMeta {
        _.named_type = val;
        return _;
    }

    pub fn getNamedType(): string {
        return _.named_type;
    }

    pub fn withListDepth(*_, val: usize): *TypeRefAstMeta {
        _.list_depth = val;
        return _;
    }

    pub fn getListDepth(): usize {
        return _.list_depth;
    }

    pub fn withOuterNonNull(*_, val: bool): *TypeRefAstMeta {
        _.outer_non_null = val;
        return _;
    }

    pub fn getOuterNonNull(): bool {
        return _.outer_non_null;
    }

    pub fn withInnerNonNull(*_, val: bool): *TypeRefAstMeta {
        _.inner_non_null = val;
        return _;
    }

    pub fn getInnerNonNull(): bool {
        return _.inner_non_null;
    }

    pub fn reset(*_) {
        _.named_type = "String";
        _.list_depth = 0;
        _.outer_non_null = false;
        _.inner_non_null = false;
    }

    pub fn eql(other: TypeRefAstMeta): bool {
        if (!std.mem.eql(u8, _.named_type, other.named_type)) { return false; }
        if (_.list_depth != other.list_depth) { return false; }
        if (_.outer_non_null != other.outer_non_null) { return false; }
        if (_.inner_non_null != other.inner_non_null) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"named_type\":")?;
        appendEscapedJsonString(alloc, &out, _.named_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"list_depth\":")?;
        pushGqlU64(alloc, &out, _.list_depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"outer_non_null\":")?;
        out.appendSlice(alloc, if (_.outer_non_null) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inner_non_null\":")?;
        out.appendSlice(alloc, if (_.inner_non_null) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

