// generateObject & streamObject (Structured JSON Generation with Schema Validation & Repair)
// (1:1 port of ai@7.1.1 src/generate-object/*).

import { AIError, noObjectGeneratedError, NoObjectGeneratedParams, ErrorUsageSummary, ErrorResponseSummary } from "./errors.cp";
import {
    JSONValue,
    FinishReason,
    LanguageModelUsage,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
    RequestMetadata,
    CallSettings,
    LanguageModelV2,
    LanguageModelV2CallOptions,
    ModelResponseFormat,
    ModelToolSpec,
    ModelToolChoice,
    jsonEqual,
    finishReasonName,
} from "./types.cp";
import {
    Schema,
    JsonSchema,
    RepairTextFn,
    defaultRepairJsonText,
    parsePartialJson,
} from "./schema.cp";
import { CoreMessage, PromptInput, standardizePrompt, convertToModelMessages } from "./prompt.cp";
import { OutputSpec, parseCompleteOutput, injectJsonInstruction } from "./output.cp";
import { AbortSignal } from "./retry.cp";
import { currentTimeMs } from "./util.cp";
const std = @import("std");

pub enum ObjectOutputStrategy {
    Object,
    Array,
    Enum,
    NoSchema,
}

pub enum GenerateObjectMode {
    Auto,
    Json,
    Tool,
}

pub struct GenerateObjectOptions {
    model: LanguageModelV2,
    output: ObjectOutputStrategy = .Object,
    mode: GenerateObjectMode = .Auto,
    schema: Schema? = null,
    element_schema: (*const JsonSchema)? = null,
    enum_values: []const string = [],
    schema_name: string = "response",
    schema_description: string = "",
    system: string? = null,
    prompt: string? = null,
    messages: []const CoreMessage = [],
    settings: CallSettings = CallSettings{},
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
    repair_text: RepairTextFn? = defaultRepairJsonText,
}

pub struct GenerateObjectResult {
    object: JSONValue = JSONValue.nil(),
    raw_text: string = "",
    finish_reason: FinishReason = .Stop,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    request: RequestMetadata = RequestMetadata{},
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    duration_ms: i64 = 0,
    repaired: bool = false,
    err_info: AIError? = null,
}

pub fn generateObject(allocator: std.mem.Allocator, opts: GenerateObjectOptions): !GenerateObjectResult {
    let start_ms = currentTimeMs();
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }

    let std_prompt = try standardizePrompt(allocator, PromptInput{
        system: opts.system,
        prompt: opts.prompt,
        messages: opts.messages,
    });

    let out_spec = buildOutputSpec(opts.output, opts.schema, opts.element_schema, opts.enum_values, opts.schema_name, opts.schema_description);
    let resp_fmt = try out_spec.toResponseFormat(allocator);
    let sys_with_schema = try injectJsonInstruction(allocator, std_prompt.system, resp_fmt.schema_json, "", "");
    let model_msgs = try convertToModelMessages(allocator, std_prompt.messages);

    let tools_arr: []const ModelToolSpec = [];
    let tool_choice = ModelToolChoice{ kind: .Auto };
    if (opts.mode == .Tool) {
        let t = try allocator.alloc(ModelToolSpec, 1);
        t[0] = ModelToolSpec{
            name: "json",
            description: if (opts.schema_description.len > 0) opts.schema_description else "Respond with a JSON object.",
            input_schema_json: if (resp_fmt.schema_json.len > 0) resp_fmt.schema_json else "{}",
            strict: true,
        };
        tools_arr = t;
        tool_choice = ModelToolChoice{ kind: .Tool, tool_name: "json" };
    }

    let call_opts = LanguageModelV2CallOptions{
        system: sys_with_schema,
        prompt_messages: model_msgs,
        max_output_tokens: opts.settings.max_output_tokens,
        temperature: opts.settings.temperature,
        top_p: opts.settings.top_p,
        top_k: opts.settings.top_k,
        presence_penalty: opts.settings.presence_penalty,
        frequency_penalty: opts.settings.frequency_penalty,
        stop_sequences: opts.settings.stop_sequences,
        seed: opts.settings.seed,
        tools: tools_arr,
        tool_choice: tool_choice,
        response_format: if (opts.mode == .Tool) ModelResponseFormat{ kind: .Text } else resp_fmt,
        headers: opts.settings.headers,
        provider_options: opts.provider_options,
    };

    let gen_res = try opts.model.generate(allocator, call_opts);
    if (err_val := gen_res.err_info) {
        return GenerateObjectResult{
            err_info: err_val,
            duration_ms: currentTimeMs() - start_ms,
        };
    }

    // Extract JSON text from either tool call or text content
    let raw_buf = std.ArrayListUnmanaged(u8).empty;
    for (part of gen_res.content) {
        if (opts.mode == .Tool && part.kind == .ToolCall) {
            try raw_buf.appendSlice(allocator, part.input_json);
            break;
        }
        if (part.kind == .Text) {
            try raw_buf.appendSlice(allocator, part.text);
        }
    }
    let raw_text = try raw_buf.toOwnedSlice(allocator);

    let parsed = try parseCompleteOutput(allocator, out_spec, raw_text);
    if (parsed.success) {
        return GenerateObjectResult{
            object: parsed.value,
            raw_text: raw_text,
            finish_reason: gen_res.finish_reason,
            usage: gen_res.usage,
            warnings: gen_res.warnings,
            request: gen_res.request,
            response: gen_res.response,
            provider_metadata: gen_res.provider_metadata,
            duration_ms: currentTimeMs() - start_ms,
            repaired: false,
        };
    }

    // Attempt repairText fallback if provided
    if (repair_fn := opts.repair_text) {
        let initial_err = parsed.err_info orelse noObjectGeneratedError(NoObjectGeneratedParams{
            message: "No object generated: could not parse JSON.",
            text: raw_text,
        });
        let rep = try repair_fn(allocator, raw_text, initial_err);
        if (repaired_str := rep.repaired) {
            let parsed2 = try parseCompleteOutput(allocator, out_spec, repaired_str);
            if (parsed2.success) {
                return GenerateObjectResult{
                    object: parsed2.value,
                    raw_text: repaired_str,
                    finish_reason: gen_res.finish_reason,
                    usage: gen_res.usage,
                    warnings: gen_res.warnings,
                    request: gen_res.request,
                    response: gen_res.response,
                    provider_metadata: gen_res.provider_metadata,
                    duration_ms: currentTimeMs() - start_ms,
                    repaired: true,
                };
            }
        }
    }

    let cause_msg = if (ei := parsed.err_info) ei.message else "Output validation failed";
    let no_obj_err = noObjectGeneratedError(NoObjectGeneratedParams{
        message: "No object generated: response did not match schema.",
        cause_message: cause_msg,
        text: raw_text,
        finish_reason: finishReasonName(gen_res.finish_reason),
        usage_summary: ErrorUsageSummary{
            input_tokens: gen_res.usage.input_tokens,
            output_tokens: gen_res.usage.output_tokens,
            total_tokens: gen_res.usage.total_tokens,
        },
        response_summary: ErrorResponseSummary{
            id: gen_res.response.id,
            timestamp_ms: gen_res.response.timestamp_ms,
            model_id: gen_res.response.model_id,
        },
    });
    return GenerateObjectResult{
        raw_text: raw_text,
        finish_reason: gen_res.finish_reason,
        usage: gen_res.usage,
        warnings: gen_res.warnings,
        request: gen_res.request,
        response: gen_res.response,
        provider_metadata: gen_res.provider_metadata,
        duration_ms: currentTimeMs() - start_ms,
        err_info: no_obj_err,
    };
}

// ============================================================================
// streamObject (Incremental Partial JSON & Array Element Streaming)
// ============================================================================

pub struct StreamObjectResult {
    partial_objects: []const JSONValue = [],
    element_stream: []const JSONValue = [],
    text_stream: []const string = [],
    object: JSONValue = JSONValue.nil(),
    raw_text: string = "",
    finish_reason: FinishReason = .Stop,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    duration_ms: i64 = 0,
    err_info: AIError? = null,
}

pub fn streamObject(allocator: std.mem.Allocator, opts: GenerateObjectOptions): !StreamObjectResult {
    let start_ms = currentTimeMs();
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }

    let std_prompt = try standardizePrompt(allocator, PromptInput{
        system: opts.system,
        prompt: opts.prompt,
        messages: opts.messages,
    });

    let out_spec = buildOutputSpec(opts.output, opts.schema, opts.element_schema, opts.enum_values, opts.schema_name, opts.schema_description);
    let resp_fmt = try out_spec.toResponseFormat(allocator);
    let sys_with_schema = try injectJsonInstruction(allocator, std_prompt.system, resp_fmt.schema_json, "", "");
    let model_msgs = try convertToModelMessages(allocator, std_prompt.messages);

    let call_opts = LanguageModelV2CallOptions{
        system: sys_with_schema,
        prompt_messages: model_msgs,
        max_output_tokens: opts.settings.max_output_tokens,
        temperature: opts.settings.temperature,
        top_p: opts.settings.top_p,
        stop_sequences: opts.settings.stop_sequences,
        seed: opts.settings.seed,
        response_format: resp_fmt,
        headers: opts.settings.headers,
        provider_options: opts.provider_options,
    };

    let stream_res = try opts.model.stream(allocator, call_opts);
    if (err_val := stream_res.err_info) {
        return StreamObjectResult{
            err_info: err_val,
            duration_ms: currentTimeMs() - start_ms,
        };
    }

    let acc_text = std.ArrayListUnmanaged(u8).empty;
    let text_chunks = std.ArrayListUnmanaged(string).empty;
    let partials = std.ArrayListUnmanaged(JSONValue).empty;
    let elements = std.ArrayListUnmanaged(JSONValue).empty;
    let last_partial: JSONValue? = null;
    let emitted_elements: usize = 0;

    let finish_reason: FinishReason = .Stop;
    let usage = LanguageModelUsage.zero();
    let warnings: []const CallWarning = [];

    for (mp of stream_res.parts) {
        switch (mp.kind) {
            .StreamStart => warnings = mp.warnings,
            .TextDelta => {
                try text_chunks.append(allocator, mp.delta);
                try acc_text.appendSlice(allocator, mp.delta);
                let pr = try parsePartialJson(allocator, acc_text.items);
                if (val := pr.value) {
                    let is_dup = if (lp := last_partial) jsonEqual(lp, val) else false;
                    if (!is_dup) {
                        try partials.append(allocator, val);
                        last_partial = val;
                    }
                    // Emit newly completed array elements (all but the last potentially-incomplete element)
                    if (opts.output == .Array) {
                        let arr_opt = extractArrayValue(val);
                        if (arr := arr_opt) {
                            if (arr.len > 1) {
                                let ready = arr.len - 1;
                                while (emitted_elements < ready) {
                                    try elements.append(allocator, arr[emitted_elements]);
                                    emitted_elements += 1;
                                }
                            }
                        }
                    }
                }
            },
            .Finish => {
                finish_reason = mp.finish_reason;
                usage = mp.usage;
            },
            else => {},
        }
    }

    let final_raw = try acc_text.toOwnedSlice(allocator);
    let final_parse = try parseCompleteOutput(allocator, out_spec, final_raw);

    let final_obj = JSONValue.nil();
    let final_err: AIError? = null;
    if (final_parse.success) {
        final_obj = final_parse.value;
        if (opts.output == .Array && final_obj.kind == .Array) {
            while (emitted_elements < final_obj.arr_val.len) {
                try elements.append(allocator, final_obj.arr_val[emitted_elements]);
                emitted_elements += 1;
            }
        }
    } else if (repair_fn := opts.repair_text) {
        let initial_err = final_parse.err_info orelse noObjectGeneratedError(NoObjectGeneratedParams{ text: final_raw });
        let rep = try repair_fn(allocator, final_raw, initial_err);
        if (repaired_str := rep.repaired) {
            let p2 = try parseCompleteOutput(allocator, out_spec, repaired_str);
            if (p2.success) {
                final_obj = p2.value;
                if (opts.output == .Array && final_obj.kind == .Array) {
                    while (emitted_elements < final_obj.arr_val.len) {
                        try elements.append(allocator, final_obj.arr_val[emitted_elements]);
                        emitted_elements += 1;
                    }
                }
            } else {
                final_err = p2.err_info;
            }
        } else {
            final_err = final_parse.err_info;
        }
    } else {
        final_err = final_parse.err_info;
    }

    return StreamObjectResult{
        partial_objects: try partials.toOwnedSlice(allocator),
        element_stream: try elements.toOwnedSlice(allocator),
        text_stream: try text_chunks.toOwnedSlice(allocator),
        object: final_obj,
        raw_text: final_raw,
        finish_reason: finish_reason,
        usage: usage,
        warnings: warnings,
        duration_ms: currentTimeMs() - start_ms,
        err_info: final_err,
    };
}

fn buildOutputSpec(
    strategy: ObjectOutputStrategy,
    schema: Schema?,
    element_schema: (*const JsonSchema)?,
    enum_values: []const string,
    name: string,
    description: string
): OutputSpec {
    switch (strategy) {
        .Object => {
            if (s := schema) {
                return OutputSpec.object(s, name, description);
            }
            return OutputSpec.json(name, description);
        },
        .Array => {
            if (es := element_schema) {
                return OutputSpec.array(es, name, description);
            }
            return OutputSpec{ kind: .Array, name: name, description: description };
        },
        .Enum => return OutputSpec.choice(enum_values, name, description),
        .NoSchema => return OutputSpec.json(name, description),
    }
}

fn extractArrayValue(val: JSONValue): ([]const JSONValue)? {
    if (val.kind == .Array) return val.arr_val;
    if (val.kind == .Object) {
        if (els := val.getField("elements")) {
            if (els.kind == .Array) return els.arr_val;
        }
    }
    return null;
}
