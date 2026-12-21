// Diagnostic help sections (Note, Warning, Suggestion, Error, Command, Custom).
// Mirrors crates.io/color-eyre/src/section/help.rs and section/mod.rs.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Style, ThemeColor, IndentedWriter } from "./writers.cp";

/// Category of a help section attached to a color-eyre Report.
pub enum HelpInfoKind: u8 {
    error_sec,
    custom_sec,
    note_sec,
    warning_sec,
    suggestion_sec,
    command_sec,
}

/// A single diagnostic section attached to an error report.
pub struct HelpSection {
    kind: HelpInfoKind,
    header: []u8,
    body: []u8,

    pub static fn init(alloc: std.mem.Allocator, kind: HelpInfoKind, header: []const u8, body: []const u8): !HelpSection {
        const h_copy = try unsafe { alloc.dupe(u8, header) };
        errdefer { unsafe { alloc.free(h_copy); } }
        const b_copy = try unsafe { alloc.dupe(u8, body) };
        return HelpSection {
            kind: kind,
            header: h_copy,
            body: b_copy,
        };
    }

    pub static fn note(alloc: std.mem.Allocator, text: []const u8): !HelpSection {
        return try HelpSection.init(alloc, HelpInfoKind.note_sec, "Note: ", text);
    }

    pub static fn warning(alloc: std.mem.Allocator, text: []const u8): !HelpSection {
        return try HelpSection.init(alloc, HelpInfoKind.warning_sec, "Warning: ", text);
    }

    pub static fn suggestion(alloc: std.mem.Allocator, text: []const u8): !HelpSection {
        return try HelpSection.init(alloc, HelpInfoKind.suggestion_sec, "Suggestion: ", text);
    }

    pub static fn errorSection(alloc: std.mem.Allocator, text: []const u8): !HelpSection {
        return try HelpSection.init(alloc, HelpInfoKind.error_sec, "Error: ", text);
    }

    pub static fn commandOutput(alloc: std.mem.Allocator, cmd_name: []const u8, output: []const u8): !HelpSection {
        let hdr = OwnedBytes.init(alloc);
        try hdr.appendSlice("Command: ");
        try hdr.appendSlice(cmd_name);
        try hdr.appendByte('\n');
        return try HelpSection.init(alloc, HelpInfoKind.command_sec, hdr.items, output);
    }

    pub static fn custom(alloc: std.mem.Allocator, header: []const u8, body: []const u8): !HelpSection {
        return try HelpSection.init(alloc, HelpInfoKind.custom_sec, header, body);
    }

    pub fn clone(alloc: std.mem.Allocator): !HelpSection {
        return try HelpSection.init(alloc, _.kind, _.header, _.body);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.header.len > 0) {
            unsafe { alloc.free(_.header); }
            _.header = &.{};
        }
        if (_.body.len > 0) {
            unsafe { alloc.free(_.body); }
            _.body = &.{};
        }
    }

    pub fn sectionKind(): HelpInfoKind {
        return _.kind;
    }

    pub fn headerSlice(): []const u8 {
        return _.header;
    }

    pub fn bodySlice(): []const u8 {
        return _.body;
    }

    /// Render this section with theme styling.
    pub fn writeTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        note_style: Style,
        warning_style: Style,
        suggestion_style: Style,
        error_style: Style,
        use_color: bool,
    ): !void {
        const hdr_style = switch (_.kind) {
            HelpInfoKind.note_sec => note_style,
            HelpInfoKind.warning_sec => warning_style,
            HelpInfoKind.suggestion_sec => suggestion_style,
            HelpInfoKind.error_sec => error_style,
            HelpInfoKind.command_sec => note_style,
            HelpInfoKind.custom_sec => note_style,
        };

        switch (_.kind) {
            HelpInfoKind.custom_sec => {
                if (_.header.len > 0) {
                    try hdr_style.writeStyled(alloc, out, _.header, use_color);
                    if (_.header[_.header.len - 1] != '\n' and _.body.len > 0) {
                        try out.append(alloc, '\n');
                    }
                }
                if (_.body.len > 0) {
                    let ind = IndentedWriter.init(out, "   ");
                    try ind.writeStr(alloc, _.body);
                    if (_.body[_.body.len - 1] != '\n') {
                        try out.append(alloc, '\n');
                    }
                }
            },
            HelpInfoKind.command_sec => {
                try hdr_style.writeStyled(alloc, out, _.header, use_color);
                if (_.body.len > 0) {
                    let ind = IndentedWriter.init(out, "   ");
                    try ind.writeStr(alloc, _.body);
                    if (_.body[_.body.len - 1] != '\n') {
                        try out.append(alloc, '\n');
                    }
                }
            },
            else => {
                try hdr_style.writeStyled(alloc, out, _.header, use_color);
                if (_.body.len > 0) {
                    let ind = IndentedWriter.initSkipFirst(out, "      ");
                    try ind.writeStr(alloc, _.body);
                    if (_.body[_.body.len - 1] != '\n') {
                        try out.append(alloc, '\n');
                    }
                } else {
                    try out.append(alloc, '\n');
                }
            },
        }
    }
}

/// A formatted header+body section pair (mirrors `IndentedSection<H, B>`).
pub struct IndentedSection {
    header: []const u8,
    body: []const u8,
    indent: []const u8,

    pub static fn init(header: []const u8, body: []const u8): IndentedSection {
        return IndentedSection {
            header: header,
            body: body,
            indent: "   ",
        };
    }

    pub fn withIndent(indent_str: []const u8): IndentedSection {
        return IndentedSection {
            header: _.header,
            body: _.body,
            indent: indent_str,
        };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.header);
        if (_.header.len > 0 and _.header[_.header.len - 1] != '\n') {
            try out.append(alloc, '\n');
        }
        let w = IndentedWriter.init(&out, _.indent);
        try w.writeStr(alloc, _.body);
        if (_.body.len > 0 and _.body[_.body.len - 1] != '\n') {
            try out.append(alloc, '\n');
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Collection of HelpSections attached to a Report.
pub struct SectionList {
    items: std.ArrayListUnmanaged(HelpSection),

    pub static fn empty(): SectionList {
        return SectionList {
            items: std.ArrayListUnmanaged(HelpSection).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.items.items) {
            s.deinit(alloc);
        }
        _.items.deinit(alloc);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn push(*_, alloc: std.mem.Allocator, sec: HelpSection): !void {
        try _.items.append(alloc, sec);
    }

    pub fn addNote(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        const s = try HelpSection.note(alloc, text);
        try _.items.append(alloc, s);
    }

    pub fn addWarning(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        const s = try HelpSection.warning(alloc, text);
        try _.items.append(alloc, s);
    }

    pub fn addSuggestion(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        const s = try HelpSection.suggestion(alloc, text);
        try _.items.append(alloc, s);
    }

    pub fn addError(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        const s = try HelpSection.errorSection(alloc, text);
        try _.items.append(alloc, s);
    }

    pub fn addCustom(*_, alloc: std.mem.Allocator, header: []const u8, body: []const u8): !void {
        const s = try HelpSection.custom(alloc, header, body);
        try _.items.append(alloc, s);
    }

    pub fn get(index: usize): HelpSection? {
        if (index >= _.items.items.len) {
            return null;
        }
        return _.items.items[index];
    }

    pub fn clone(alloc: std.mem.Allocator): !SectionList {
        let out = SectionList.empty();
        errdefer out.deinit(alloc);
        for (s of _.items.items) {
            const c = try s.clone(alloc);
            try out.items.append(alloc, c);
        }
        return out;
    }

    /// Render all sections in order.
    pub fn writeAll(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        note_style: Style,
        warning_style: Style,
        suggestion_style: Style,
        error_style: Style,
        use_color: bool,
    ): !void {
        for (s of _.items.items) {
            try out.append(alloc, '\n');
            try s.writeTo(alloc, out, note_style, warning_style, suggestion_style, error_style, use_color);
        }
    }
}
