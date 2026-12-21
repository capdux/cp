// Source: npm/ajv-draft-04@1.0.0 (https://github.com/ajv-validator/ajv-draft-04, MIT) | Upstream LOC: 264 -> CP LOC: 257 (97.3%)
const std = @import("std");

pub const META_SCHEMA_ID: []const u8 = "http://json-schema.org/draft-04/schema";
pub const LEGACY_SCHEMA_ID: []const u8 = "http://json-schema.org/schema";

pub struct AjvOptions {
    pub schemaId: []const u8 = "id",
    pub meta: bool = true,
    pub discriminator: bool = false,
    pub allErrors: bool = false,
    pub defaultMeta: ([]const u8)? = null,
}

pub struct ValidationError {
    pub keyword: []const u8,
    pub instancePath: []const u8,
    pub message: []const u8,
    pub comparison: ([]const u8)? = null,
    pub limit: f64? = null,
}

pub struct LimitCheckResult {
    pub ok: bool,
    pub comparison: []const u8,
    pub limit: f64,
}

pub fn checkMaximum(value: f64, limit: f64, exclusive: bool): LimitCheckResult {
    if (std.math.isNan(value)) return LimitCheckResult { ok: false, comparison: if (exclusive) "<" else "<=", limit: limit };
    if (exclusive) {
        return LimitCheckResult { ok: value < limit, comparison: "<", limit: limit };
    }
    return LimitCheckResult { ok: value <= limit, comparison: "<=", limit: limit };
}

pub fn checkMinimum(value: f64, limit: f64, exclusive: bool): LimitCheckResult {
    if (std.math.isNan(value)) return LimitCheckResult { ok: false, comparison: if (exclusive) ">" else ">=", limit: limit };
    if (exclusive) {
        return LimitCheckResult { ok: value > limit, comparison: ">", limit: limit };
    }
    return LimitCheckResult { ok: value >= limit, comparison: ">=", limit: limit };
}

fn jsonNumber(v: std.json.Value): f64? {
    return switch (v) {
        .integer => |n| @floatFromInt(n),
        .float => |f| f,
        else => null,
    };
}

fn matchesJsonType(v: std.json.Value, expected: []const u8): bool {
    if (std.mem.eql(u8, expected, "null")) return v == .null;
    if (std.mem.eql(u8, expected, "boolean")) return v == .bool;
    if (std.mem.eql(u8, expected, "string")) return v == .string;
    if (std.mem.eql(u8, expected, "array")) return v == .array;
    if (std.mem.eql(u8, expected, "object")) return v == .object;
    if (std.mem.eql(u8, expected, "integer")) return v == .integer;
    if (std.mem.eql(u8, expected, "number")) return v == .integer || v == .float;
    return false;
}

pub struct AjvDraft04 {
    pub allocator: std.mem.Allocator,
    pub opts: AjvOptions,
    pub schemas: std.StringHashMap([]u8),
    pub refs: std.StringHashMap([]const u8),
    pub vocabularies: std.ArrayList([]const u8),
    pub errors: std.ArrayList(ValidationError),

    pub static fn init(allocator: std.mem.Allocator, opts: AjvOptions): !AjvDraft04 {
        let inst = AjvDraft04 {
            allocator: allocator,
            opts: opts,
            schemas: std.StringHashMap([]u8).init(allocator),
            refs: std.StringHashMap([]const u8).init(allocator),
            vocabularies: std.ArrayList([]const u8).empty,
            errors: std.ArrayList(ValidationError).empty,
        };
        try inst.addVocabularies();
        try inst.addDefaultMetaSchema();
        return inst;
    }

    pub fn deinit(*_) {
        let it = _.schemas.iterator();
        while (e := it.next()) {
            unsafe { _.allocator.free(e.key_ptr.*); }
            unsafe { _.allocator.free(e.value_ptr.*); }
        }
        _.schemas.deinit();
        _.refs.deinit();
        _.vocabularies.deinit(_.allocator);
        _.errors.deinit(_.allocator);
    }

    fn addVocabularies(*_): !void {
        try _.vocabularies.append(_.allocator, "core");
        try _.vocabularies.append(_.allocator, "validation");
        try _.vocabularies.append(_.allocator, "applicator");
        try _.vocabularies.append(_.allocator, "format");
        if (_.opts.discriminator) try _.vocabularies.append(_.allocator, "discriminator");
    }

    fn addDefaultMetaSchema(*_): !void {
        if (!_.opts.meta) return;
        const metaKey = try unsafe { _.allocator.dupe(u8, META_SCHEMA_ID) };
        const metaVal = try unsafe { _.allocator.dupe(u8, "{\"id\":\"http://json-schema.org/draft-04/schema#\",\"type\":\"object\"}") };
        try _.schemas.put(metaKey, metaVal);
        try _.refs.put(LEGACY_SCHEMA_ID, META_SCHEMA_ID);
    }

    pub fn defaultMeta(*_): ([]const u8)? {
        if (dm := _.opts.defaultMeta) return dm;
        if (_.schemas.contains(META_SCHEMA_ID)) {
            _.opts.defaultMeta = META_SCHEMA_ID;
            return META_SCHEMA_ID;
        }
        return null;
    }

    pub fn addSchema(*_, key: []const u8, schemaJson: []const u8): !void {
        if (old := _.schemas.fetchRemove(key)) {
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.value); }
        }
        try _.schemas.put(try unsafe { _.allocator.dupe(u8, key) }, try unsafe { _.allocator.dupe(u8, schemaJson) });
    }

    pub fn getSchema(key: []const u8): ([]const u8)? {
        if (resolved := _.refs.get(key)) return _.schemas.get(resolved);
        return _.schemas.get(key);
    }

    pub fn validate(*_, schemaJson: []const u8, dataJson: []const u8): !bool {
        _.errors.clearRetainingCapacity();
        const schemaParsed = try std.json.parseFromSlice(std.json.Value, _.allocator, schemaJson, .{});
        defer schemaParsed.deinit();
        const dataParsed = try std.json.parseFromSlice(std.json.Value, _.allocator, dataJson, .{});
        defer dataParsed.deinit();
        return try _.validateValue(schemaParsed.value, dataParsed.value, "");
    }

    fn recordErr(*_, kwd: []const u8, path: []const u8, msg: []const u8, cmp: ([]const u8)?, lim: f64?): !void {
        try _.errors.append(_.allocator, ValidationError {
            keyword: kwd, instancePath: path, message: msg, comparison: cmp, limit: lim,
        });
    }

    fn validateValue(*_, schema: std.json.Value, data: std.json.Value, path: []const u8): !bool {
        if (schema != .object) return true;
        const obj = schema.object;
        let valid = true;

        if (tVal := obj.get("type")) {
            let typeOk = false;
            if (tVal == .string) {
                typeOk = matchesJsonType(data, tVal.string);
            } else if (tVal == .array) {
                for (item of tVal.array.items) {
                    if (item == .string && matchesJsonType(data, item.string)) { typeOk = true; break; }
                }
            }
            if (!typeOk) {
                try _.recordErr("type", path, "must match declared type", null, null);
                if (!_.opts.allErrors) return false;
                valid = false;
            }
        }

        if (num := jsonNumber(data)) {
            let exclMax = false;
            if (em := obj.get("exclusiveMaximum")) { exclMax = em == .bool && em.bool; }
            let exclMin = false;
            if (em := obj.get("exclusiveMinimum")) { exclMin = em == .bool && em.bool; }
            if (maxV := obj.get("maximum")) {
                if (lim := jsonNumber(maxV)) {
                    const r = checkMaximum(num, lim, exclMax);
                    if (!r.ok) {
                        try _.recordErr("maximum", path, "must satisfy maximum", r.comparison, r.limit);
                        if (!_.opts.allErrors) return false;
                        valid = false;
                    }
                }
            }
            if (minV := obj.get("minimum")) {
                if (lim := jsonNumber(minV)) {
                    const r = checkMinimum(num, lim, exclMin);
                    if (!r.ok) {
                        try _.recordErr("minimum", path, "must satisfy minimum", r.comparison, r.limit);
                        if (!_.opts.allErrors) return false;
                        valid = false;
                    }
                }
            }
            if (multV := obj.get("multipleOf")) {
                if (m := jsonNumber(multV)) {
                    if (m > 0.0) {
                        const rem = @mod(num, m);
                        if (@abs(rem) > 1e-9 && @abs(rem - m) > 1e-9) {
                            try _.recordErr("multipleOf", path, "must be multipleOf", null, m);
                            if (!_.opts.allErrors) return false;
                            valid = false;
                        }
                    }
                }
            }
        }

        if (data == .string) {
            if (minL := obj.get("minLength")) {
                if (minL == .integer && @as(i64, @intCast(data.string.len)) < minL.integer) {
                    try _.recordErr("minLength", path, "string too short", ">=", @floatFromInt(minL.integer));
                    if (!_.opts.allErrors) return false;
                    valid = false;
                }
            }
            if (maxL := obj.get("maxLength")) {
                if (maxL == .integer && @as(i64, @intCast(data.string.len)) > maxL.integer) {
                    try _.recordErr("maxLength", path, "string too long", "<=", @floatFromInt(maxL.integer));
                    if (!_.opts.allErrors) return false;
                    valid = false;
                }
            }
        }

        if (data == .object) {
            if (req := obj.get("required")) {
                if (req == .array) {
                    for (r of req.array.items) {
                        if (r == .string && !data.object.contains(r.string)) {
                            try _.recordErr("required", path, "missing required property", null, null);
                            if (!_.opts.allErrors) return false;
                            valid = false;
                        }
                    }
                }
            }
            if (props := obj.get("properties")) {
                if (props == .object) {
                    let it = props.object.iterator();
                    while (entry := it.next()) {
                        if (propData := data.object.get(entry.key_ptr.*)) {
                            if (!(try _.validateValue(entry.value_ptr.*, propData, entry.key_ptr.*))) {
                                if (!_.opts.allErrors) return false;
                                valid = false;
                            }
                        }
                    }
                }
            }
        }

        return valid;
    }
}
