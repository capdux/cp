// Structured Output Specification (Output.text, Output.object, Output.array, Output.choice, Output.json)
// (1:1 port of ai@7.1.1 src/generate-text/output.ts & src/generate-object/inject-json-instruction.ts).

import { strEq } from "cap:ascii";
import { AIError, noObjectGeneratedError, jsonParseError, typeValidationError } from "./errors.cp";
import { JSONValue, JSONEntry, ModelResponseFormat, ResponseFormatKind, parseJson, stringifyJson } from "./types.cp";
import { Schema, JsonSchema, safeParseJSON, parsePartialJson, PartialJsonState, enumSchema, arraySchema } from "./schema.cp";
import { trimWhitespace, stripMarkdownCodeFence } from "./util.cp";
const std = @import("std");

pub enum OutputSpecKind {
    Text,
    Object,
    Array,
    Choice,
    Json,
}

pub struct OutputSpec {
    kind: OutputSpecKind = .Text,
    schema: Schema? = null,
    element_schema: (*const JsonSchema)? = null,
    choice_options: []const string = [],
    name: string = "",
    description: string = "",
    strict: bool = true,

    pub static fn text(): OutputSpec {
        return OutputSpec{ kind: .Text };
    }

    pub static fn object(schema: Schema, name: string, description: string): OutputSpec {
        return OutputSpec{
            kind: .Object,
            schema: schema,
            name: name,
            description: description,
        };
    }

    pub static fn array(element_schema: *const JsonSchema, name: string, description: string): OutputSpec {
        return OutputSpec{
            kind: .Array,
            element_schema: element_schema,
            name: name,
            description: description,
        };
    }

    pub static fn choice(options: []const string, name: string, description: string): OutputSpec {
        return OutputSpec{
            kind: .Choice,
            choice_options: options,
            name: name,
            description: description,
        };
    }

    pub static fn json(name: string, description: string): OutputSpec {
        return OutputSpec{
            kind: .Json,
            name: name,
            description: description,
        };
    }

    pub fn toResponseFormat(allocator: std.mem.Allocator): !ModelResponseFormat {
        switch (_.kind) {
            .Text => return ModelResponseFormat{ kind: .Text },
            .Json => return ModelResponseFormat{
                kind: .Json,
                name: _.name,
                description: _.description,
            },
            .Object => {
                let s_json: string = "";
                if (s := _.schema) {
                    s_json = try s.toJsonString(allocator);
                }
                return ModelResponseFormat{
                    kind: .Json,
                    schema_json: s_json,
                    name: _.name,
                    description: _.description,
                };
            },
            .Array => {
                let s_json: string = "{\"type\":\"object\",\"properties\":{\"elements\":{\"type\":\"array\"}},\"required\":[\"elements\"]}";
                if (es := _.element_schema) {
                    let arr_s = arraySchema(es, "Array of elements");
                    s_json = try arr_s.toJsonString(allocator);
                }
                return ModelResponseFormat{
                    kind: .Json,
                    schema_json: s_json,
                    name: _.name,
                    description: _.description,
                };
            },
            .Choice => {
                let es = enumSchema(_.choice_options, _.description);
                let s_json = try es.toJsonString(allocator);
                return ModelResponseFormat{
                    kind: .Json,
                    schema_json: s_json,
                    name: _.name,
                    description: _.description,
                };
            },
        }
    }
}

pub struct OutputParseResult {
    success: bool = false,
    value: JSONValue = JSONValue.nil(),
    text_value: string = "",
    err_info: AIError? = null,
}

pub fn parseCompleteOutput(
    allocator: std.mem.Allocator,
    spec: OutputSpec,
    raw_text: string
): !OutputParseResult {
    switch (spec.kind) {
        .Text => {
            return OutputParseResult{
                success: true,
                value: JSONValue.fromString(raw_text),
                text_value: raw_text,
            };
        },
        .Json => {
            let cleaned = stripMarkdownCodeFence(raw_text);
            let res = try safeParseJSON(allocator, cleaned, null);
            if (!res.success) {
                return OutputParseResult{ success: false, err_info: res.err_info };
            }
            return OutputParseResult{ success: true, value: res.value, text_value: cleaned };
        },
        .Object => {
            let cleaned = stripMarkdownCodeFence(raw_text);
            let res = try safeParseJSON(allocator, cleaned, spec.schema);
            if (!res.success) {
                return OutputParseResult{ success: false, err_info: res.err_info };
            }
            return OutputParseResult{ success: true, value: res.value, text_value: cleaned };
        },
        .Array => {
            let cleaned = stripMarkdownCodeFence(raw_text);
            let parsed = parseJson(allocator, cleaned) catch {
                let pe = try jsonParseError(allocator, cleaned, "Failed to parse array JSON");
                return OutputParseResult{ success: false, err_info: pe };
            };
            // Accept either raw JSON array `[...]` or wrapped `{"elements": [...]}`
            let arr_val = parsed;
            if (parsed.kind == .Object) {
                if (els := parsed.getField("elements")) {
                    arr_val = els;
                }
            }
            if (arr_val.kind != .Array) {
                let ve = try typeValidationError(allocator, cleaned, "Expected JSON array output");
                return OutputParseResult{ success: false, err_info: ve };
            }
            if (es := spec.element_schema) {
                for (item of arr_val.arr_val) {
                    let vr = try es.validate(allocator, item);
                    if (!vr.valid) {
                        let msg = try vr.formatIssues(allocator);
                        let ve = try typeValidationError(allocator, cleaned, msg);
                        return OutputParseResult{ success: false, err_info: ve };
                    }
                }
            }
            return OutputParseResult{ success: true, value: arr_val, text_value: cleaned };
        },
        .Choice => {
            let cleaned = trimWhitespace(stripMarkdownCodeFence(raw_text));
            // Accept either raw string `"foo"`, plain `foo`, or `{"result": "foo"}`
            let candidate: string = cleaned;
            if (parsed := parseJson(allocator, cleaned) catch null) {
                if (s := parsed.asString()) {
                    candidate = s;
                } else if (parsed.kind == .Object) {
                    if (rv := parsed.getStringField("result")) {
                        candidate = rv;
                    } else if (cv := parsed.getStringField("choice")) {
                        candidate = cv;
                    }
                }
            }
            for (opt of spec.choice_options) {
                if (strEq(candidate, opt)) {
                    return OutputParseResult{
                        success: true,
                        value: JSONValue.fromString(opt),
                        text_value: opt,
                    };
                }
            }
            let ve = try typeValidationError(
                allocator,
                candidate,
                "Selected choice is not one of the allowed options"
            );
            return OutputParseResult{ success: false, err_info: ve };
        },
    }
}

pub struct PartialOutputParseResult {
    has_value: bool = false,
    value: JSONValue = JSONValue.nil(),
    state: PartialJsonState = .UndefinedInput,
}

pub fn parsePartialOutput(
    allocator: std.mem.Allocator,
    spec: OutputSpec,
    partial_text: string
): !PartialOutputParseResult {
    switch (spec.kind) {
        .Text => {
            return PartialOutputParseResult{
                has_value: true,
                value: JSONValue.fromString(partial_text),
                state: .SuccessfulParse,
            };
        },
        .Object, .Json, .Array, .Choice => {
            let pr = try parsePartialJson(allocator, partial_text);
            if (val := pr.value) {
                return PartialOutputParseResult{
                    has_value: true,
                    value: val,
                    state: pr.state,
                };
            }
            return PartialOutputParseResult{
                has_value: false,
                state: pr.state,
            };
        },
    }
}

pub fn injectJsonInstruction(
    allocator: std.mem.Allocator,
    system_prompt: string,
    schema_json: string,
    schema_prefix: string,
    schema_suffix: string
): !string {
    let prefix = if (schema_prefix.len > 0)
        schema_prefix
    else
        "JSON schema:";
    let suffix = if (schema_suffix.len > 0)
        schema_suffix
    else
        "You MUST answer with a JSON object that matches the JSON schema above.";

    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    if (system_prompt.len > 0) {
        try buf.appendSlice(allocator, system_prompt);
        try buf.appendSlice(allocator, "\n\n");
    }
    if (schema_json.len > 0) {
        try buf.appendSlice(allocator, prefix);
        try buf.append(allocator, '\n');
        try buf.appendSlice(allocator, schema_json);
        try buf.append(allocator, '\n');
        try buf.appendSlice(allocator, suffix);
    } else {
        try buf.appendSlice(allocator, "You MUST answer with valid JSON.");
    }
    return try buf.toOwnedSlice(allocator);
}
