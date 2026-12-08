// Type definitions for CP

export class AjvOptions {
    schemaId: &[]u8,
    meta: bool,
    discriminator: bool,
    allErrors: bool,
    defaultMeta: (&[]u8)?,
}

export class ValidationError {
    keyword: &[]u8,
    instancePath: &[]u8,
    message: &[]u8,
    comparison: (&[]u8)?,
    limit: f64?,
}

export class LimitCheckResult {
    ok: bool,
    comparison: &[]u8,
    limit: f64,
}

export fn checkMaximum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;
export fn checkMinimum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;
export fn jsonNumber(v: std.json.Value): f64?;
export fn matchesJsonType(v: std.json.Value, expected: &[]u8): bool;
export class AjvDraft04 {
    allocator: std.mem.Allocator,
    opts: AjvOptions,
    schemas: std.StringHashMap([]u8),
    refs: std.StringHashMap([]const u8),
    vocabularies: std.ArrayList([]const u8),
    errors: std.ArrayList(ValidationError),
    fn init(allocator: std.mem.Allocator, opts: AjvOptions): !AjvDraft04;
    fn deinit(_: auto);
    fn addVocabularies(_: auto): !void;
    fn addDefaultMetaSchema(_: auto): !void;
    fn defaultMeta(_: auto): (&[]u8)?;
    fn addSchema(_: auto, key: &[]u8, schemaJson: &[]u8): !void;
    fn getSchema(key: &[]u8): (&[]u8)?;
    fn validate(_: auto, schemaJson: &[]u8, dataJson: &[]u8): !bool;
    fn recordErr(_: auto, kwd: &[]u8, path: &[]u8, msg: &[]u8, cmp: (&[]u8)?, lim: f64?): !void;
    fn validateValue(_: auto, schema: std.json.Value, data: std.json.Value, path: &[]u8): !bool;
}

