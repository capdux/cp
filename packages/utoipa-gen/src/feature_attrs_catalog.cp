// packages/utoipa-gen/src/feature_attrs_catalog.cp — Complete catalog of 40 utoipa #[schema(...)] / #[param(...)] feature structs
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/component/features/attributes.rs)

import { TextBuf, trimAscii, unquote, strEq, parseI64, parseUsize } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";

/// Feature attribute `#[schema(example = ...)]`: JSON or literal example value for the schema.
pub struct ExampleAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): ExampleAttr {
        return ExampleAttr { value: "", present: false };
    }

    pub static fn of(val: string): ExampleAttr {
        return ExampleAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "example";
    }

    pub fn jsonKey(): string {
        return "example";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".example(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("example", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(examples = ...)]`: Array of example values for OpenAPI 3.1.
pub struct ExamplesAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): ExamplesAttr {
        return ExamplesAttr { value: "", present: false };
    }

    pub static fn of(val: string): ExamplesAttr {
        return ExamplesAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "examples";
    }

    pub fn jsonKey(): string {
        return "examples";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".examples(");
        out.pushStr(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        if (has_prev.* == true) { out.pushStr(", "); }
        out.pushJsonString("examples");
        out.pushStr(": ");
        out.pushStr(_.value);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(default = ...)]`: Default value for the schema property.
pub struct DefaultAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): DefaultAttr {
        return DefaultAttr { value: "", present: false };
    }

    pub static fn of(val: string): DefaultAttr {
        return DefaultAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "default";
    }

    pub fn jsonKey(): string {
        return "default";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".default(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("default", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(inline = ...)]`: Inlines the schema instead of emitting a $ref.
pub struct InlineAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): InlineAttr {
        return InlineAttr { value: false, present: false };
    }

    pub static fn of(val: bool): InlineAttr {
        return InlineAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "inline";
    }

    pub fn jsonKey(): string {
        return "inline";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".inline(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("inline", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(format = ...)]`: Explicit OpenAPI KnownFormat or Custom format.
pub struct FormatAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): FormatAttr {
        return FormatAttr { value: "", present: false };
    }

    pub static fn of(val: string): FormatAttr {
        return FormatAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "format";
    }

    pub fn jsonKey(): string {
        return "format";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".format(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("format", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(value_type = ...)]`: Overrides the Rust/CP type used for schema generation.
pub struct ValueTypeAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): ValueTypeAttr {
        return ValueTypeAttr { value: "", present: false };
    }

    pub static fn of(val: string): ValueTypeAttr {
        return ValueTypeAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "value_type";
    }

    pub fn jsonKey(): string {
        return "value_type";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".value_type(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("value_type", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(write_only = ...)]`: Marks property as writeOnly in OpenAPI schema.
pub struct WriteOnlyAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): WriteOnlyAttr {
        return WriteOnlyAttr { value: false, present: false };
    }

    pub static fn of(val: bool): WriteOnlyAttr {
        return WriteOnlyAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "write_only";
    }

    pub fn jsonKey(): string {
        return "writeOnly";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".write_only(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("writeOnly", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(read_only = ...)]`: Marks property as readOnly in OpenAPI schema.
pub struct ReadOnlyAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): ReadOnlyAttr {
        return ReadOnlyAttr { value: false, present: false };
    }

    pub static fn of(val: bool): ReadOnlyAttr {
        return ReadOnlyAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "read_only";
    }

    pub fn jsonKey(): string {
        return "readOnly";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".read_only(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("readOnly", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(title = ...)]`: Human-readable title for the JSON Schema.
pub struct TitleAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): TitleAttr {
        return TitleAttr { value: "", present: false };
    }

    pub static fn of(val: string): TitleAttr {
        return TitleAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "title";
    }

    pub fn jsonKey(): string {
        return "title";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".title(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("title", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(nullable = ...)]`: Allows null values in addition to the base schema type.
pub struct NullableAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): NullableAttr {
        return NullableAttr { value: false, present: false };
    }

    pub static fn of(val: bool): NullableAttr {
        return NullableAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "nullable";
    }

    pub fn jsonKey(): string {
        return "nullable";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".nullable(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("nullable", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(rename = ...)]`: Overrides the serialized property or variant name.
pub struct RenameAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): RenameAttr {
        return RenameAttr { value: "", present: false };
    }

    pub static fn of(val: string): RenameAttr {
        return RenameAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "rename";
    }

    pub fn jsonKey(): string {
        return "rename";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".rename(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("rename", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(rename_all = ...)]`: Applies a case-conversion rule to all fields/variants.
pub struct RenameAllAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): RenameAllAttr {
        return RenameAllAttr { value: "", present: false };
    }

    pub static fn of(val: string): RenameAllAttr {
        return RenameAllAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "rename_all";
    }

    pub fn jsonKey(): string {
        return "rename_all";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".rename_all(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("rename_all", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(style = ...)]`: OpenAPI parameter serialization style.
pub struct StyleAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): StyleAttr {
        return StyleAttr { value: "", present: false };
    }

    pub static fn of(val: string): StyleAttr {
        return StyleAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "style";
    }

    pub fn jsonKey(): string {
        return "style";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".style(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("style", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(allow_reserved = ...)]`: Permits reserved URI characters in query parameter.
pub struct AllowReservedAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): AllowReservedAttr {
        return AllowReservedAttr { value: false, present: false };
    }

    pub static fn of(val: bool): AllowReservedAttr {
        return AllowReservedAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "allow_reserved";
    }

    pub fn jsonKey(): string {
        return "allowReserved";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".allow_reserved(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("allowReserved", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(explode = ...)]`: Controls array/object parameter explosion.
pub struct ExplodeAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): ExplodeAttr {
        return ExplodeAttr { value: false, present: false };
    }

    pub static fn of(val: bool): ExplodeAttr {
        return ExplodeAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "explode";
    }

    pub fn jsonKey(): string {
        return "explode";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".explode(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("explode", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(deprecated = ...)]`: Marks schema, field, or parameter as deprecated.
pub struct DeprecatedAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): DeprecatedAttr {
        return DeprecatedAttr { value: false, present: false };
    }

    pub static fn of(val: bool): DeprecatedAttr {
        return DeprecatedAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "deprecated";
    }

    pub fn jsonKey(): string {
        return "deprecated";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".deprecated(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("deprecated", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(content_encoding = ...)]`: RFC 2045 content encoding for binary strings.
pub struct ContentEncodingAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): ContentEncodingAttr {
        return ContentEncodingAttr { value: "", present: false };
    }

    pub static fn of(val: string): ContentEncodingAttr {
        return ContentEncodingAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "content_encoding";
    }

    pub fn jsonKey(): string {
        return "contentEncoding";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".content_encoding(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("contentEncoding", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(content_media_type = ...)]`: MIME media type of encoded string content.
pub struct ContentMediaTypeAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): ContentMediaTypeAttr {
        return ContentMediaTypeAttr { value: "", present: false };
    }

    pub static fn of(val: string): ContentMediaTypeAttr {
        return ContentMediaTypeAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "content_media_type";
    }

    pub fn jsonKey(): string {
        return "contentMediaType";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".content_media_type(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("contentMediaType", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(discriminator = ...)]`: Property name used as OpenAPI discriminator.
pub struct DiscriminatorAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): DiscriminatorAttr {
        return DiscriminatorAttr { value: "", present: false };
    }

    pub static fn of(val: string): DiscriminatorAttr {
        return DiscriminatorAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "discriminator";
    }

    pub fn jsonKey(): string {
        return "discriminator";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".discriminator(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("discriminator", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(additional_properties = ...)]`: Whether undeclared object properties are allowed.
pub struct AdditionalPropertiesAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): AdditionalPropertiesAttr {
        return AdditionalPropertiesAttr { value: false, present: false };
    }

    pub static fn of(val: bool): AdditionalPropertiesAttr {
        return AdditionalPropertiesAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "additional_properties";
    }

    pub fn jsonKey(): string {
        return "additionalProperties";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".additional_properties(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("additionalProperties", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(ignore = ...)]`: Excludes field or parameter from generated OpenAPI schema.
pub struct IgnoreAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): IgnoreAttr {
        return IgnoreAttr { value: false, present: false };
    }

    pub static fn of(val: bool): IgnoreAttr {
        return IgnoreAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "ignore";
    }

    pub fn jsonKey(): string {
        return "ignore";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".ignore(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("ignore", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(no_recursion = ...)]`: Prevents infinite recursion in self-referential schemas.
pub struct NoRecursionAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): NoRecursionAttr {
        return NoRecursionAttr { value: false, present: false };
    }

    pub static fn of(val: bool): NoRecursionAttr {
        return NoRecursionAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "no_recursion";
    }

    pub fn jsonKey(): string {
        return "no_recursion";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".no_recursion(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("no_recursion", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(as = ...)]`: Custom schema name path override for ToSchema.
pub struct AsAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): AsAttr {
        return AsAttr { value: "", present: false };
    }

    pub static fn of(val: string): AsAttr {
        return AsAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "as";
    }

    pub fn jsonKey(): string {
        return "as";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".as(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("as", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(bound = ...)]`: Custom generic trait bound for ToSchema derive.
pub struct BoundAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): BoundAttr {
        return BoundAttr { value: "", present: false };
    }

    pub static fn of(val: string): BoundAttr {
        return BoundAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "bound";
    }

    pub fn jsonKey(): string {
        return "bound";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".bound(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("bound", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(schema_with = ...)]`: Custom function path returning RefOr<Schema>.
pub struct SchemaWithAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): SchemaWithAttr {
        return SchemaWithAttr { value: "", present: false };
    }

    pub static fn of(val: string): SchemaWithAttr {
        return SchemaWithAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "schema_with";
    }

    pub fn jsonKey(): string {
        return "schema_with";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".schema_with(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("schema_with", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(minimum = ...)]`: Inclusive minimum numeric constraint.
pub struct MinimumAttr {
    pub value: i64;
    pub present: bool;

    pub static fn empty(): MinimumAttr {
        return MinimumAttr { value: 0, present: false };
    }

    pub static fn of(val: i64): MinimumAttr {
        return MinimumAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "minimum";
    }

    pub fn jsonKey(): string {
        return "minimum";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".minimum(");
        out.pushI64(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvI64("minimum", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(maximum = ...)]`: Inclusive maximum numeric constraint.
pub struct MaximumAttr {
    pub value: i64;
    pub present: bool;

    pub static fn empty(): MaximumAttr {
        return MaximumAttr { value: 0, present: false };
    }

    pub static fn of(val: i64): MaximumAttr {
        return MaximumAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "maximum";
    }

    pub fn jsonKey(): string {
        return "maximum";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".maximum(");
        out.pushI64(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvI64("maximum", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(exclusive_minimum = ...)]`: Exclusive minimum numeric constraint.
pub struct ExclusiveMinimumAttr {
    pub value: i64;
    pub present: bool;

    pub static fn empty(): ExclusiveMinimumAttr {
        return ExclusiveMinimumAttr { value: 0, present: false };
    }

    pub static fn of(val: i64): ExclusiveMinimumAttr {
        return ExclusiveMinimumAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "exclusive_minimum";
    }

    pub fn jsonKey(): string {
        return "exclusiveMinimum";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".exclusive_minimum(");
        out.pushI64(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvI64("exclusiveMinimum", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(exclusive_maximum = ...)]`: Exclusive maximum numeric constraint.
pub struct ExclusiveMaximumAttr {
    pub value: i64;
    pub present: bool;

    pub static fn empty(): ExclusiveMaximumAttr {
        return ExclusiveMaximumAttr { value: 0, present: false };
    }

    pub static fn of(val: i64): ExclusiveMaximumAttr {
        return ExclusiveMaximumAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "exclusive_maximum";
    }

    pub fn jsonKey(): string {
        return "exclusiveMaximum";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".exclusive_maximum(");
        out.pushI64(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvI64("exclusiveMaximum", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(multiple_of = ...)]`: Numeric divisibility constraint (multipleOf).
pub struct MultipleOfAttr {
    pub value: i64;
    pub present: bool;

    pub static fn empty(): MultipleOfAttr {
        return MultipleOfAttr { value: 0, present: false };
    }

    pub static fn of(val: i64): MultipleOfAttr {
        return MultipleOfAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "multiple_of";
    }

    pub fn jsonKey(): string {
        return "multipleOf";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".multiple_of(");
        out.pushI64(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvI64("multipleOf", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(min_length = ...)]`: Minimum string length constraint.
pub struct MinLengthAttr {
    pub value: usize;
    pub present: bool;

    pub static fn empty(): MinLengthAttr {
        return MinLengthAttr { value: 0, present: false };
    }

    pub static fn of(val: usize): MinLengthAttr {
        return MinLengthAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "min_length";
    }

    pub fn jsonKey(): string {
        return "minLength";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".min_length(");
        out.pushUsize(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvUsize("minLength", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(max_length = ...)]`: Maximum string length constraint.
pub struct MaxLengthAttr {
    pub value: usize;
    pub present: bool;

    pub static fn empty(): MaxLengthAttr {
        return MaxLengthAttr { value: 0, present: false };
    }

    pub static fn of(val: usize): MaxLengthAttr {
        return MaxLengthAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "max_length";
    }

    pub fn jsonKey(): string {
        return "maxLength";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".max_length(");
        out.pushUsize(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvUsize("maxLength", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(pattern = ...)]`: ECMA-262 regular expression constraint.
pub struct PatternAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): PatternAttr {
        return PatternAttr { value: "", present: false };
    }

    pub static fn of(val: string): PatternAttr {
        return PatternAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "pattern";
    }

    pub fn jsonKey(): string {
        return "pattern";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".pattern(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("pattern", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(min_items = ...)]`: Minimum array item count constraint.
pub struct MinItemsAttr {
    pub value: usize;
    pub present: bool;

    pub static fn empty(): MinItemsAttr {
        return MinItemsAttr { value: 0, present: false };
    }

    pub static fn of(val: usize): MinItemsAttr {
        return MinItemsAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "min_items";
    }

    pub fn jsonKey(): string {
        return "minItems";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".min_items(");
        out.pushUsize(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvUsize("minItems", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(max_items = ...)]`: Maximum array item count constraint.
pub struct MaxItemsAttr {
    pub value: usize;
    pub present: bool;

    pub static fn empty(): MaxItemsAttr {
        return MaxItemsAttr { value: 0, present: false };
    }

    pub static fn of(val: usize): MaxItemsAttr {
        return MaxItemsAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "max_items";
    }

    pub fn jsonKey(): string {
        return "maxItems";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".max_items(");
        out.pushUsize(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvUsize("maxItems", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(unique_items = ...)]`: Requires all array elements to be distinct.
pub struct UniqueItemsAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): UniqueItemsAttr {
        return UniqueItemsAttr { value: false, present: false };
    }

    pub static fn of(val: bool): UniqueItemsAttr {
        return UniqueItemsAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "unique_items";
    }

    pub fn jsonKey(): string {
        return "uniqueItems";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".unique_items(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("uniqueItems", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(min_properties = ...)]`: Minimum object property count constraint.
pub struct MinPropertiesAttr {
    pub value: usize;
    pub present: bool;

    pub static fn empty(): MinPropertiesAttr {
        return MinPropertiesAttr { value: 0, present: false };
    }

    pub static fn of(val: usize): MinPropertiesAttr {
        return MinPropertiesAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "min_properties";
    }

    pub fn jsonKey(): string {
        return "minProperties";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".min_properties(");
        out.pushUsize(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvUsize("minProperties", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(max_properties = ...)]`: Maximum object property count constraint.
pub struct MaxPropertiesAttr {
    pub value: usize;
    pub present: bool;

    pub static fn empty(): MaxPropertiesAttr {
        return MaxPropertiesAttr { value: 0, present: false };
    }

    pub static fn of(val: usize): MaxPropertiesAttr {
        return MaxPropertiesAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "max_properties";
    }

    pub fn jsonKey(): string {
        return "maxProperties";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".max_properties(");
        out.pushUsize(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvUsize("maxProperties", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(required = ...)]`: Forces field or parameter requiredness.
pub struct RequiredAttr {
    pub value: bool;
    pub present: bool;

    pub static fn empty(): RequiredAttr {
        return RequiredAttr { value: false, present: false };
    }

    pub static fn of(val: bool): RequiredAttr {
        return RequiredAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "required";
    }

    pub fn jsonKey(): string {
        return "required";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".required(");
        out.pushBool(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvBool("required", _.value, has_prev.*);
        has_prev.* = true;
    }
}

/// Feature attribute `#[schema(description = ...)]`: Overrides doc-comment description on schema/field.
pub struct DescriptionAttr {
    pub value: string;
    pub present: bool;

    pub static fn empty(): DescriptionAttr {
        return DescriptionAttr { value: "", present: false };
    }

    pub static fn of(val: string): DescriptionAttr {
        return DescriptionAttr { value: val, present: true };
    }

    pub fn keyword(): string {
        return "description";
    }

    pub fn jsonKey(): string {
        return "description";
    }

    pub fn isPresent(): bool {
        return _.present;
    }

    pub fn emitBuilderCall(out: *TextBuf) {
        if (!_.present) { return; }
        out.pushStr(".description(");
        out.pushJsonString(_.value);
        out.pushStr(")");
    }

    pub fn emitJsonField(out: *TextBuf, has_prev: *bool) {
        if (!_.present) { return; }
        out.pushJsonKvStr("description", _.value, has_prev.*);
        has_prev.* = true;
    }
}

