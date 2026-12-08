// Prompt Engineering & Template Engine
// Mustache-style template renderer ({{var}}, {{#if cond}}...{{/if}}),
// System Prompt Composer, Few-Shot Example Formatter & Delimiter Sanitizer.

import { strEq } from "cap:ascii";
import { trimWhitespace } from "./util.cp";
const std = @import("std");

pub struct TemplateVar {
    key: string,
    value: string,
}

pub fn renderPromptTemplate(
    allocator: std.mem.Allocator,
    template: string,
    vars: []const TemplateVar
): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    let pos: usize = 0;
    while (pos < template.len) {
        let open_opt = std.mem.indexOfPos(u8, template, pos, "{{");
        if (open_opt == null) {
            try buf.appendSlice(allocator, template[pos..]);
            break;
        }
        let op = open_opt.?;
        try buf.appendSlice(allocator, template[pos..op]);
        let close_opt = std.mem.indexOfPos(u8, template, op + 2, "}}");
        if (close_opt == null) {
            try buf.appendSlice(allocator, template[op..]);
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
                defer allocator.free(rendered_inner);
                try buf.appendSlice(allocator, rendered_inner);
            }
            pos = ep + end_tag.len;
            continue;
        }

        if (v := lookupTemplateVar(vars, tag)) {
            try buf.appendSlice(allocator, v);
        }
        pos = cl + 2;
    }

    return try buf.toOwnedSlice(allocator);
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
    rules: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    examples: std.ArrayListUnmanaged(FewShotExample) = std.ArrayListUnmanaged(FewShotExample).empty,
    output_format: string = "",

    pub static fn init(persona: string): SystemPromptBuilder {
        return SystemPromptBuilder{ persona: persona };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.rules.deinit(allocator);
        _.examples.deinit(allocator);
    }

    pub fn addRule(*_, allocator: std.mem.Allocator, rule: string)! {
        try _.rules.append(allocator, rule);
    }

    pub fn addExample(*_, allocator: std.mem.Allocator, input: string, output: string)! {
        try _.examples.append(allocator, FewShotExample{ input: input, output: output });
    }

    pub fn setOutputFormat(*_, fmt: string) {
        _.output_format = fmt;
    }

    pub fn build(allocator: std.mem.Allocator): !string {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);

        if (_.persona.len > 0) {
            try buf.appendSlice(allocator, _.persona);
            try buf.appendSlice(allocator, "\n");
        }
        if (_.rules.items.len > 0) {
            try buf.appendSlice(allocator, "\nRules:\n");
            for (r of _.rules.items) {
                try buf.appendSlice(allocator, "- ");
                try buf.appendSlice(allocator, r);
                try buf.append(allocator, '\n');
            }
        }
        if (_.examples.items.len > 0) {
            try buf.appendSlice(allocator, "\nExamples:\n");
            for (ex of _.examples.items) {
                try buf.appendSlice(allocator, "Input: ");
                try buf.appendSlice(allocator, ex.input);
                try buf.appendSlice(allocator, "\nOutput: ");
                try buf.appendSlice(allocator, ex.output);
                try buf.appendSlice(allocator, "\n\n");
            }
        }
        if (_.output_format.len > 0) {
            try buf.appendSlice(allocator, "\nOutput Format:\n");
            try buf.appendSlice(allocator, _.output_format);
            try buf.append(allocator, '\n');
        }
        return try buf.toOwnedSlice(allocator);
    }
}

pub fn wrapInXmlDelimiter(allocator: std.mem.Allocator, tag: string, content: string): !string {
    return try std.fmt.allocPrint(allocator, "<{s}>\n{s}\n</{s}>", .{ tag, content, tag });
}
