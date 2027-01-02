// Batch template rendering and JSON template bundle import/export for MiniJinja.
// Enables rendering many contexts against a compiled template with error collection,
// fail-fast policies, and aggregate metrics.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { MjError, ErrorKind, Result } from "./error.cp";
import { Value, ValueKind } from "./value/value_core.cp";
import { valueToJson, valueFromJson } from "./value/value_serde.cp";
import { Environment } from "./environment.cp";
import { Template } from "./template.cp";

/// Error handling policy for `BatchRenderer`.
pub enum BatchErrorPolicy {
    /// Stop immediately on the first failed render item.
    FailFast,
    /// Continue rendering remaining items and record errors per item.
    CollectErrors,
}

/// Outcome of a single item in a batch render run.
pub struct BatchItemResult {
    index: usize = 0,
    ok: bool = false,
    output: ([]u8)? = null,
    err_msg: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (o := _.output) unsafe { alloc.free(o); }
        if (e := _.err_msg) unsafe { alloc.free(e); }
        _.output = null;
        _.err_msg = null;
    }
}

/// Aggregate result of rendering a batch of contexts against a template.
pub struct BatchRenderReport {
    items: ManagedVec<BatchItemResult>,
    succeeded: usize = 0,
    failed: usize = 0,
    total_output_bytes: usize = 0,

    pub static fn init(): BatchRenderReport {
        return BatchRenderReport{ items: ManagedVec<BatchItemResult>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): BatchRenderReport {
        return BatchRenderReport{ items: ManagedVec<BatchItemResult>.init(alloc) };
    }

    pub fn allSucceeded(): bool {
        return _.failed == 0;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit();
    }
}

/// Renders a slice of context `Value`s against a compiled `Template` using `policy`.
pub fn renderBatch(
    alloc: std.mem.Allocator,
    tpl: Template,
    contexts: []const Value,
    policy: BatchErrorPolicy,
): BatchRenderReport! {
    let report = BatchRenderReport.initAlloc(alloc);
    errdefer report.deinit(alloc);

    let i: usize = 0;
    while (i < contexts.len) : (i += 1) {
        const res = tpl.render(alloc, contexts[i]);
        if (res.isOk()) {
            const rendered = res.unwrap();
            report.total_output_bytes += rendered.len;
            report.succeeded += 1;
            report.items.push(BatchItemResult{
                index: i,
                ok: true,
                output: rendered,
                err_msg: null,
            })?;
        } else {
            let err = res.unwrapErr();
            defer err.deinit(alloc);
            const msg = err.toStringAlloc(alloc)?;
            report.failed += 1;
            report.items.push(BatchItemResult{
                index: i,
                ok: false,
                output: null,
                err_msg: msg,
            })?;
            if (policy == BatchErrorPolicy.FailFast) break;
        }
    }
    return report;
}

/// Renders a template against a JSON array of context objects (`[{...}, {...}]`).
pub fn renderBatchFromJson(
    alloc: std.mem.Allocator,
    tpl: Template,
    json_array: []const u8,
    policy: BatchErrorPolicy,
): Result(BatchRenderReport) {
    const parsed_res = valueFromJson(alloc, json_array);
    if (parsed_res.isErr()) return Result(BatchRenderReport){ .Err = parsed_res.unwrapErr() };
    let root = parsed_res.unwrap();
    defer root.deinit(alloc);

    const items = root.asSeqSlice() ?? return Result(BatchRenderReport){
        .Err = MjError.invalidOperation("renderBatchFromJson expects a JSON array of contexts"),
    };
    const rep = renderBatch(alloc, tpl, items, policy) catch {
        return Result(BatchRenderReport){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(BatchRenderReport){ .Ok = rep };
}

/// Loads a JSON object mapping `{ "name.html": "template source...", ... }` into `env`.
/// Returns the number of templates loaded.
pub fn loadTemplateBundleJson(
    alloc: std.mem.Allocator,
    env: *Environment,
    bundle_json: []const u8,
): Result(usize) {
    const parsed_res = valueFromJson(alloc, bundle_json);
    if (parsed_res.isErr()) return Result(usize){ .Err = parsed_res.unwrapErr() };
    let root = parsed_res.unwrap();
    defer root.deinit(alloc);

    const entries = root.asMapEntries() ?? return Result(usize){
        .Err = MjError.invalidOperation("template bundle JSON must be an object mapping names to sources"),
    };
    let loaded: usize = 0;
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        const k = entries[i].key.asStr() ?? continue;
        const v = entries[i].val.asStr() ?? return Result(usize){
            .Err = MjError.invalidOperation("template bundle entry value must be a string"),
        };
        const add_res = env.addTemplate(k, v);
        if (add_res.isErr()) return Result(usize){ .Err = add_res.unwrapErr() };
        loaded += 1;
    }
    return Result(usize){ .Ok = loaded };
}

/// Exports all templates currently registered in `env` as a compact JSON object string.
pub fn exportTemplateBundleJson(alloc: std.mem.Allocator, env: *const Environment): ([]u8)! {
    let root = Value.emptyMap(alloc)?;
    defer root.deinit(alloc);

    let i: usize = 0;
    while (i < env.templates.entries.items.len) : (i += 1) {
        const ent = env.templates.entries.items[i];
        const v = Value.fromStrOwned(alloc, ent.source)?;
        if (root.map_ptr != null) {
            unsafe {
                root.map_ptr.?.setStr(alloc, ent.name, v)?;
            }
        }
    }
    return valueToJson(alloc, root);
}
