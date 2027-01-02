// Prompt Engineering & Template Engine
// Mustache-style template renderer ({{var}}, {{#if cond}}...{{/if}}),
// System Prompt Composer, Few-Shot Example Formatter & Delimiter Sanitizer.

import { strEq } from "cap:ascii";
import { trimWhitespace } from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub struct TemplateVar {
    key: string,
    value: string,
}

pub fn renderPromptTemplate(
    allocator: std.mem.Allocator,
    template: string,
    vars: []const TemplateVar
): !string {
    let buf = OwnedBytes.init(allocator);

    let pos: usize = 0;
    while (pos < template.len) {
        let open_opt = std.mem.indexOfPos(u8, template, pos, "{{");
        if (open_opt == null) {
            try buf.appendSlice(template[pos..]);
            break;
        }
        let op = open_opt.?;
        try buf.appendSlice(template[pos..op]);
        let close_opt = std.mem.indexOfPos(u8, template, op + 2, "}}");
        if (close_opt == null) {
            try buf.appendSlice(template[op..]);
            break;
        }
        let cl = close_opt.?;
        let tag = trimWhitespace(template[op + 2 .. cl]);

        if (tag.len > 4 && strEq(tag[0..4], "#if ")) {
            let cond_name = trimWhitespace(tag[4..]);
            let end_tag = "{{/if}}";
            let end_opt = std.mem.indexOfPos(u8, template, cl + 2, end_tag);
            if (end_opt == null) {
                pos = cl + 2;
                continue;
            }
            let ep = end_opt.?;
            let inner = template[cl + 2 .. ep];
            let cond_val = lookupTemplateVar(vars, cond_name);
            if (cond_val != null && cond_val.?.len > 0 && !strEq(cond_val.?, "false") && !strEq(cond_val.?, "0")) {
                let rendered_inner = try renderPromptTemplate(allocator, inner, vars);
                defer { unsafe { allocator.free(rendered_inner); } }
                try buf.appendSlice(rendered_inner);
            }
            pos = ep + end_tag.len;
            continue;
        }

        if (v := lookupTemplateVar(vars, tag)) {
            try buf.appendSlice(v);
        }
        pos = cl + 2;
    }

    return try buf.toOwnedSlice();
}

fn lookupTemplateVar(vars: []const TemplateVar, key: string): string? {
    for (v of vars) {
        if (strEq(v.key, key)) return v.value;
    }
    return null;
}

pub struct FewShotExample {
    input: string,
    output: string,
}

pub struct SystemPromptBuilder {
    persona: string = "",
    rules: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    examples: ManagedVec<FewShotExample> = ManagedVec<FewShotExample>.init(std.heap.page_allocator),
    output_format: string = "",

    pub static fn init(persona: string): SystemPromptBuilder {
        return SystemPromptBuilder{ persona: persona };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.rules.deinit();
        _.examples.deinit();
    }

    pub fn addRule(*_, allocator: std.mem.Allocator, rule: string)! {
        if (_.rules.buf.len == 0) _.rules.alloc = allocator;
        try _.rules.push(rule);
    }

    pub fn addExample(*_, allocator: std.mem.Allocator, input: string, output: string)! {
        if (_.examples.buf.len == 0) _.examples.alloc = allocator;
        try _.examples.push(FewShotExample{ input: input, output: output });
    }

    pub fn setOutputFormat(*_, fmt: string) {
        _.output_format = fmt;
    }

    pub fn build(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);

        if (_.persona.len > 0) {
            try buf.appendSlice(_.persona);
            try buf.appendSlice("\n");
        }
        if (_.rules.items.len > 0) {
            try buf.appendSlice("\nRules:\n");
            for (r of _.rules.items) {
                try buf.appendSlice("- ");
                try buf.appendSlice(r);
                try buf.appendByte('\n');
            }
        }
        if (_.examples.items.len > 0) {
            try buf.appendSlice("\nExamples:\n");
            for (ex of _.examples.items) {
                try buf.appendSlice("Input: ");
                try buf.appendSlice(ex.input);
                try buf.appendSlice("\nOutput: ");
                try buf.appendSlice(ex.output);
                try buf.appendSlice("\n\n");
            }
        }
        if (_.output_format.len > 0) {
            try buf.appendSlice("\nOutput Format:\n");
            try buf.appendSlice(_.output_format);
            try buf.appendByte('\n');
        }
        return try buf.toOwnedSlice();
    }
}

pub fn wrapInXmlDelimiter(allocator: std.mem.Allocator, tag: string, content: string): !string {
    return try std.fmt.allocPrint(allocator, "<{s}>\n{s}\n</{s}>", .{ tag, content, tag });
}
