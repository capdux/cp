// Classification & Routing API (decide, DecisionOption, confidence & rationale)
// (1:1 port of ai@7.1.1 src/decide/*).

import { strEq } from "cap:ascii";
import { AIError, invalidArgumentError } from "./errors.cp";
import {
    JSONValue,
    LanguageModelV2,
    LanguageModelUsage,
    CallWarning,
    CallSettings,
} from "./types.cp";
import { Schema, JsonSchema, SchemaProperty, stringSchema, numberSchema, objectSchema } from "./schema.cp";
import { generateObject, GenerateObjectOptions } from "./generate_object.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

pub struct DecisionOption {
    id: string,
    label: string = "",
    description: string = "",
}

pub struct DecideOptions {
    model: LanguageModelV2,
    input: string,
    options: []const DecisionOption = [],
    instructions: string = "",
    include_rationale: bool = true,
    min_confidence: f64 = 0.0,
    default_option_id: string? = null,
    settings: CallSettings = CallSettings{},
    abort_signal: AbortSignal? = null,
}

pub struct DecideResult {
    selected_id: string = "",
    confidence: f64 = 1.0,
    rationale: string = "",
    is_fallback: bool = false,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    err_info: AIError? = null,
}

pub fn decide(allocator: std.mem.Allocator, opts: DecideOptions): !DecideResult {
    if (opts.options.len == 0) {
        let e = try invalidArgumentError(allocator, "options", "[]", "decide requires at least one option");
        return DecideResult{ err_info: e };
    }

    let sys_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer sys_buf.deinit(allocator);
    try sys_buf.appendSlice(allocator, "Select the best matching option ID for the user input. Respond with JSON containing \"selectedId\", \"confidence\" (0.0 to 1.0), and \"rationale\".\nAvailable options:\n");
    for (opt of opts.options) {
        try sys_buf.appendSlice(allocator, "- ");
        try sys_buf.appendSlice(allocator, opt.id);
        if (opt.label.len > 0) {
            try sys_buf.appendSlice(allocator, " (");
            try sys_buf.appendSlice(allocator, opt.label);
            try sys_buf.append(allocator, ')');
        }
        if (opt.description.len > 0) {
            try sys_buf.appendSlice(allocator, ": ");
            try sys_buf.appendSlice(allocator, opt.description);
        }
        try sys_buf.append(allocator, '\n');
    }
    if (opts.instructions.len > 0) {
        try sys_buf.appendSlice(allocator, "\nAdditional instructions: ");
        try sys_buf.appendSlice(allocator, opts.instructions);
    }

    let id_schema = stringSchema("Selected option ID");
    let conf_schema = numberSchema("Confidence score between 0.0 and 1.0");
    let rat_schema = stringSchema("Brief explanation for the decision");
    const props: [3]SchemaProperty = .{
        SchemaProperty{ name: "selectedId", schema: &id_schema },
        SchemaProperty{ name: "confidence", schema: &conf_schema },
        SchemaProperty{ name: "rationale", schema: &rat_schema },
    };
    const req: [1]string = .{"selectedId"};
    let dec_schema = Schema.fromJsonSchema(objectSchema(&props, &req, "Decision result"));

    let obj_res = try generateObject(allocator, GenerateObjectOptions{
        model: opts.model,
        output: .Object,
        schema: dec_schema,
        schema_name: "decision",
        system: try sys_buf.toOwnedSlice(allocator),
        prompt: opts.input,
        settings: opts.settings,
        abort_signal: opts.abort_signal,
    });

    if (ei := obj_res.err_info) {
        if (def_id := opts.default_option_id) {
            return DecideResult{
                selected_id: def_id,
                confidence: 0.0,
                rationale: "Fallback due to error",
                is_fallback: true,
                usage: obj_res.usage,
                warnings: obj_res.warnings,
            };
        }
        return DecideResult{ err_info: ei, usage: obj_res.usage, warnings: obj_res.warnings };
    }

    let sel_id = obj_res.object.getStringField("selectedId") orelse "";
    let conf = obj_res.object.getFloatField("confidence") orelse 1.0;
    let rat = obj_res.object.getStringField("rationale") orelse "";

    // Verify selected ID is valid
    let valid_opt: bool = false;
    for (opt of opts.options) {
        if (strEq(opt.id, sel_id)) {
            valid_opt = true;
            break;
        }
    }

    if (!valid_opt || conf < opts.min_confidence) {
        if (def_id := opts.default_option_id) {
            return DecideResult{
                selected_id: def_id,
                confidence: conf,
                rationale: rat,
                is_fallback: true,
                usage: obj_res.usage,
                warnings: obj_res.warnings,
            };
        }
    }

    return DecideResult{
        selected_id: sel_id,
        confidence: conf,
        rationale: if (opts.include_rationale) rat else "",
        is_fallback: false,
        usage: obj_res.usage,
        warnings: obj_res.warnings,
    };
}
