// Batch multi-argument validation (ensure.js from npm/type@2.7.3).
import {
    JsValue,
    TypeErrorDetail,
    EnsureOptions,
    EnsureResult,
    EnsureItemFn,
} from "./value.cp";
const std = @import("std");

pub struct ValidationDatum {
    name: string;
    value: JsValue;
    validator: EnsureItemFn;
    options: EnsureOptions? = null;
}

pub struct EnsureBatchResult {
    ok: bool;
    values: []JsValue;
    err_detail: TypeErrorDetail;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.values.len > 0) allocator.free(_.values);
        if (!_.ok && _.err_detail.message.len > 0) allocator.free(_.err_detail.message);
    }
}

fn mergeOptions(name: string, global_opt: EnsureOptions?, local_opt: EnsureOptions?): EnsureOptions {
    let out = EnsureOptions{ name: name };
    if (g := global_opt) {
        if (g.error_message.len > 0) out.error_message = g.error_message;
        if (g.error_code.len > 0) out.error_code = g.error_code;
        if (g.error_name.len > 0) out.error_name = g.error_name;
        if (g.is_optional) out.is_optional = true;
        if (g.has_default) {
            out.has_default = true;
            out.default_val = g.default_val;
        }
        if (g.has_min) {
            out.has_min = true;
            out.min_val = g.min_val;
        }
        if (g.has_max) {
            out.has_max = true;
            out.max_val = g.max_val;
        }
        if (g.allow_string) out.allow_string = true;
        if (g.deny_empty) out.deny_empty = true;
        if (g.has_allowed_keys) {
            out.has_allowed_keys = true;
            out.allowed_keys = g.allowed_keys;
        }
        if (g.ensure_item != null) out.ensure_item = g.ensure_item;
        if (g.ensure_property_value != null) out.ensure_property_value = g.ensure_property_value;
    }
    if (l := local_opt) {
        if (l.name.len > 0) out.name = l.name;
        if (l.error_message.len > 0) out.error_message = l.error_message;
        if (l.error_code.len > 0) out.error_code = l.error_code;
        if (l.error_name.len > 0) out.error_name = l.error_name;
        if (l.is_optional) out.is_optional = true;
        if (l.has_default) {
            out.has_default = true;
            out.default_val = l.default_val;
        }
        if (l.has_min) {
            out.has_min = true;
            out.min_val = l.min_val;
        }
        if (l.has_max) {
            out.has_max = true;
            out.max_val = l.max_val;
        }
        if (l.allow_string) out.allow_string = true;
        if (l.deny_empty) out.deny_empty = true;
        if (l.has_allowed_keys) {
            out.has_allowed_keys = true;
            out.allowed_keys = l.allowed_keys;
        }
        if (l.ensure_item != null) out.ensure_item = l.ensure_item;
        if (l.ensure_property_value != null) out.ensure_property_value = l.ensure_property_value;
    }
    return out;
}

pub fn ensure(allocator: std.mem.Allocator, data: []const ValidationDatum, global_options: EnsureOptions?): EnsureBatchResult ! anyerror {
    let results = std.ArrayList(JsValue).empty;
    errdefer results.deinit(allocator);
    let errors = std.ArrayList(TypeErrorDetail).empty;
    defer errors.deinit(allocator);

    for (datum of data) {
        let opts = mergeOptions(datum.name, global_options, datum.options);
        let res = try datum.validator(allocator, datum.value, opts);
        if (!res.ok) {
            try errors.append(allocator, res.err_detail);
            continue;
        }
        if (errors.items.len == 0) {
            try results.append(allocator, res.value);
        }
    }

    if (errors.items.len == 0) {
        return EnsureBatchResult{
            ok: true,
            values: try results.toOwnedSlice(allocator),
            err_detail: TypeErrorDetail{ message: "" },
        };
    }

    results.deinit(allocator);
    if (errors.items.len == 1) {
        return EnsureBatchResult{
            ok: false,
            values: &.{},
            err_detail: errors.items[0],
        };
    }

    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(allocator);
    try buf.appendSlice(allocator, "Approached following errors:");
    for (e of errors.items) {
        try buf.appendSlice(allocator, "\n - ");
        for (ch of e.message) {
            if (ch == '\n') {
                try buf.appendSlice(allocator, "\n   ");
            } else {
                try buf.append(allocator, ch);
            }
        }
        allocator.free(e.message);
    }
    let ename = if (global_options != null && global_options.?.error_name.len > 0)
        global_options.?.error_name
    else
        "TypeError";
    return EnsureBatchResult{
        ok: false,
        values: &.{},
        err_detail: TypeErrorDetail{
            message: try buf.toOwnedSlice(allocator),
            code: if (global_options != null) global_options.?.error_code else "",
            error_name: ename,
        },
    };
}
