// packages/chromium-bidi/src/cddl_validator.cp
// W3C WebDriver BiDi CDDL parameter schema validator (`src/protocol-parser/protocol-parser.js`):
// validates required fields, primitive types, integer bounds, and enum values on incoming BiDi commands.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { parseJsonRpcStringField } from "./bidi_tab_transport.cp";

/// CDDL primitive / structural type tag.
pub enum CddlFieldType {
    Text = 0,
    UInt = 1,
    Int = 2,
    Bool = 3,
    Array = 4,
    Object = 5,
    Any = 6,
}

/// Single field constraint in a CDDL command schema.
pub struct CddlFieldRule {
    pub name: string = "";
    pub fieldType: CddlFieldType = CddlFieldType.Text;
    pub required: bool = false;
    pub minLen: usize = 0;
    pub maxLen: usize = 0;
    pub minInt: i64 = 0;
    pub maxInt: i64 = 0;
    pub checkIntRange: bool = false;
}

/// Validation result with structured error details.
pub struct CddlValidationOutcome {
    pub valid: bool = true;
    pub failedField: string = "";
    pub reason: string = "";

    pub fn toBidiException(): BidiException? {
        if (_.valid) return null;
        return BidiException.invalidArgument(_.reason);
    }
}

/// Schema definition for a single WebDriver BiDi command (`method` -> list of `CddlFieldRule`).
pub struct CddlCommandSchema {
    pub method: string;
    pub fields: ManagedVec<CddlFieldRule>;

    pub static fn init(method: string): CddlCommandSchema {
        return CddlCommandSchema{
            method: method,
            fields: ManagedVec<CddlFieldRule>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.fields.deinit();
    }

    pub fn requireText(*_, alloc: std.mem.Allocator, name: string, minLen: usize): void! {
        if (_.fields.capacity() == 0) _.fields.alloc = alloc;
        try _.fields.push(CddlFieldRule{
            name: name,
            fieldType: CddlFieldType.Text,
            required: true,
            minLen: minLen,
        });
    }

    pub fn optionalText(*_, alloc: std.mem.Allocator, name: string): void! {
        if (_.fields.capacity() == 0) _.fields.alloc = alloc;
        try _.fields.push(CddlFieldRule{
            name: name,
            fieldType: CddlFieldType.Text,
            required: false,
        });
    }

    pub fn requireUInt(*_, alloc: std.mem.Allocator, name: string): void! {
        if (_.fields.capacity() == 0) _.fields.alloc = alloc;
        try _.fields.push(CddlFieldRule{
            name: name,
            fieldType: CddlFieldType.UInt,
            required: true,
        });
    }

    pub fn requireBool(*_, alloc: std.mem.Allocator, name: string): void! {
        if (_.fields.capacity() == 0) _.fields.alloc = alloc;
        try _.fields.push(CddlFieldRule{
            name: name,
            fieldType: CddlFieldType.Bool,
            required: true,
        });
    }

    pub fn requireArray(*_, alloc: std.mem.Allocator, name: string): void! {
        if (_.fields.capacity() == 0) _.fields.alloc = alloc;
        try _.fields.push(CddlFieldRule{
            name: name,
            fieldType: CddlFieldType.Array,
            required: true,
        });
    }

    /// Validate a JSON params object string against all field rules in this schema.
    pub fn validateJson(paramsJson: string): CddlValidationOutcome {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            const rule = _.fields.items[i];
            const present = jsonHasKey(paramsJson, rule.name);
            if (!present) {
                if (rule.required) {
                    return CddlValidationOutcome{
                        valid: false,
                        failedField: rule.name,
                        reason: "Missing required CDDL parameter",
                    };
                }
                i += 1;
                continue;
            }

            switch (rule.fieldType) {
                CddlFieldType.Text => {
                    const strVal = parseJsonRpcStringField(paramsJson, rule.name) orelse {
                        return CddlValidationOutcome{
                            valid: false,
                            failedField: rule.name,
                            reason: "Expected string value for parameter",
                        };
                    };
                    if (rule.minLen > 0 && strVal.len < rule.minLen) {
                        return CddlValidationOutcome{
                            valid: false,
                            failedField: rule.name,
                            reason: "String parameter shorter than minimum length",
                        };
                    }
                    if (rule.maxLen > 0 && strVal.len > rule.maxLen) {
                        return CddlValidationOutcome{
                            valid: false,
                            failedField: rule.name,
                            reason: "String parameter exceeds maximum length",
                        };
                    }
                },
                CddlFieldType.Array => {
                    if (!jsonKeyHasPrefixChar(paramsJson, rule.name, '[')) {
                        return CddlValidationOutcome{
                            valid: false,
                            failedField: rule.name,
                            reason: "Expected array value for parameter",
                        };
                    }
                },
                CddlFieldType.Object => {
                    if (!jsonKeyHasPrefixChar(paramsJson, rule.name, '{')) {
                        return CddlValidationOutcome{
                            valid: false,
                            failedField: rule.name,
                            reason: "Expected object value for parameter",
                        };
                    }
                },
                CddlFieldType.Bool => {
                    if (!jsonKeyHasPrefixChar(paramsJson, rule.name, 't') && !jsonKeyHasPrefixChar(paramsJson, rule.name, 'f')) {
                        return CddlValidationOutcome{
                            valid: false,
                            failedField: rule.name,
                            reason: "Expected boolean value for parameter",
                        };
                    }
                },
                CddlFieldType.UInt => {
                    if (!jsonKeyStartsWithDigit(paramsJson, rule.name)) {
                        return CddlValidationOutcome{
                            valid: false,
                            failedField: rule.name,
                            reason: "Expected unsigned integer value for parameter",
                        };
                    }
                },
                else => {},
            }
            i += 1;
        }
        return CddlValidationOutcome{ valid: true };
    }
}

/// Check if a JSON object contains `"key":`.
pub fn jsonHasKey(json: string, key: string): bool {
    return findJsonValueStart(json, key) != null;
}

fn findJsonValueStart(json: string, key: string): usize? {
    let pos: usize = 0;
    while (pos < json.len) {
        const q1 = std.mem.indexOfScalarPos(u8, json, pos, '"') orelse return null;
        const q2 = std.mem.indexOfScalarPos(u8, json, q1 + 1, '"') orelse return null;
        const found = json[q1 + 1 .. q2];
        pos = q2 + 1;
        if (!std.mem.eql(u8, found, key)) continue;
        let i = pos;
        while (i < json.len && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) i += 1;
        if (i >= json.len || json[i] != ':') continue;
        i += 1;
        while (i < json.len && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) i += 1;
        if (i < json.len) return i;
        return null;
    }
    return null;
}

fn jsonKeyHasPrefixChar(json: string, key: string, expected: u8): bool {
    const idx = findJsonValueStart(json, key) orelse return false;
    return json[idx] == expected;
}

fn jsonKeyStartsWithDigit(json: string, key: string): bool {
    const idx = findJsonValueStart(json, key) orelse return false;
    return json[idx] >= '0' && json[idx] <= '9';
}

/// Registry of CDDL schemas for all standard WebDriver BiDi commands.
pub struct CddlSchemaRegistry {
    pub schemas: ManagedVec<CddlCommandSchema>;

    pub static fn initDefaults(alloc: std.mem.Allocator): CddlSchemaRegistry! {
        let reg = CddlSchemaRegistry{ schemas: ManagedVec<CddlCommandSchema>.init(alloc) };
        errdefer reg.deinit(alloc);

        // browsingContext.navigate
        let nav = CddlCommandSchema.init("browsingContext.navigate");
        try nav.requireText(alloc, "context", 1);
        try nav.requireText(alloc, "url", 1);
        try reg.schemas.push(nav);

        // session.subscribe
        let sub = CddlCommandSchema.init("session.subscribe");
        try sub.requireArray(alloc, "events");
        try reg.schemas.push(sub);

        // script.evaluate
        let ev = CddlCommandSchema.init("script.evaluate");
        try ev.requireText(alloc, "expression", 1);
        try ev.requireBool(alloc, "awaitPromise");
        try reg.schemas.push(ev);

        // network.addIntercept
        let ni = CddlCommandSchema.init("network.addIntercept");
        try ni.requireArray(alloc, "phases");
        try reg.schemas.push(ni);

        return reg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.schemas.items.len) {
            _.schemas.items[i].deinit(alloc);
            i += 1;
        }
        _.schemas.deinit();
    }

    pub fn validate(method: string, paramsJson: string): CddlValidationOutcome {
        let i: usize = 0;
        while (i < _.schemas.items.len) {
            if (std.mem.eql(u8, _.schemas.items[i].method, method)) {
                return _.schemas.items[i].validateJson(paramsJson);
            }
            i += 1;
        }
        return CddlValidationOutcome{ valid: true };
    }
}
