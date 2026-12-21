// C++ output buffer, `#include` ordering & deduplication, `#pragma`, `#ifndef` include guards,
// and nested C++ namespace open/close emitter.
// 1:1 port of dtolnay/cxx bridge/{out,include,pragma,guard,ifndef,nested,block}.rs.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { IncludeKind, Namespace } from "./syntax_atom.cp";

pub struct IncludeEntry {
    pub path: []u8;
    pub kind: IncludeKind;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
    }
}

pub struct Includes {
    pub custom: std.ArrayList(IncludeEntry);
    pub algorithm: bool;
    pub array: bool;
    pub cassert: bool;
    pub cstddef: bool;
    pub cstdint: bool;
    pub cstring: bool;
    pub exception: bool;
    pub functional: bool;
    pub initializer_list: bool;
    pub iterator: bool;
    pub memory: bool;
    pub new_hdr: bool;
    pub ranges: bool;
    pub stdexcept: bool;
    pub string: bool;
    pub string_view: bool;
    pub type_traits: bool;
    pub utility: bool;
    pub vector: bool;

    pub static fn init(): Includes {
        return Includes{
            .custom = std.ArrayList(IncludeEntry).empty,
            .algorithm = false,
            .array = false,
            .cassert = false,
            .cstddef = false,
            .cstdint = false,
            .cstring = false,
            .exception = false,
            .functional = false,
            .initializer_list = false,
            .iterator = false,
            .memory = false,
            .new_hdr = false,
            .ranges = false,
            .stdexcept = false,
            .string = false,
            .string_view = false,
            .type_traits = false,
            .utility = false,
            .vector = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.custom.items) {
            c.deinit(alloc);
        }
        _.custom.deinit(alloc);
    }

    pub fn addCustom(*_, alloc: std.mem.Allocator, path: []const u8, kind: IncludeKind): !void {
        for (existing of _.custom.items) {
            if (existing.kind == kind && std.mem.eql(u8, existing.path, path)) {
                return;
            }
        }
        try _.custom.append(alloc, IncludeEntry{
            .path = try unsafe { alloc.dupe(u8, path) },
            .kind = kind,
        });
    }

    pub fn writeTo(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
        for (c of _.custom.items) {
            if (c.kind == IncludeKind.Bracketed) {
                try buf.appendSlice(alloc, "#include <");
                try buf.appendSlice(alloc, c.path);
                try buf.appendSlice(alloc, ">\n");
            } else {
                try buf.appendSlice(alloc, "#include \"");
                try buf.appendSlice(alloc, c.path);
                try buf.appendSlice(alloc, "\"\n");
            }
        }
        if (_.algorithm) try buf.appendSlice(alloc, "#include <algorithm>\n");
        if (_.array) try buf.appendSlice(alloc, "#include <array>\n");
        if (_.cassert) try buf.appendSlice(alloc, "#include <cassert>\n");
        if (_.cstddef) try buf.appendSlice(alloc, "#include <cstddef>\n");
        if (_.cstdint) try buf.appendSlice(alloc, "#include <cstdint>\n");
        if (_.cstring) try buf.appendSlice(alloc, "#include <cstring>\n");
        if (_.exception) try buf.appendSlice(alloc, "#include <exception>\n");
        if (_.functional) try buf.appendSlice(alloc, "#include <functional>\n");
        if (_.initializer_list) try buf.appendSlice(alloc, "#include <initializer_list>\n");
        if (_.iterator) try buf.appendSlice(alloc, "#include <iterator>\n");
        if (_.memory) try buf.appendSlice(alloc, "#include <memory>\n");
        if (_.new_hdr) try buf.appendSlice(alloc, "#include <new>\n");
        if (_.ranges) try buf.appendSlice(alloc, "#include <ranges>\n");
        if (_.stdexcept) try buf.appendSlice(alloc, "#include <stdexcept>\n");
        if (_.string) try buf.appendSlice(alloc, "#include <string>\n");
        if (_.string_view) try buf.appendSlice(alloc, "#include <string_view>\n");
        if (_.type_traits) try buf.appendSlice(alloc, "#include <type_traits>\n");
        if (_.utility) try buf.appendSlice(alloc, "#include <utility>\n");
        if (_.vector) try buf.appendSlice(alloc, "#include <vector>\n");
    }
}

pub struct Pragma {
    pub gnu_diagnostic_ignore_dollar_in_identifier: bool;
    pub clang_diagnostic_ignore_dollar_in_identifier: bool;
    pub msvc_warning_disable_4100: bool;
    pub msvc_warning_disable_4505: bool;

    pub static fn init(): Pragma {
        return Pragma{
            .gnu_diagnostic_ignore_dollar_in_identifier = true,
            .clang_diagnostic_ignore_dollar_in_identifier = true,
            .msvc_warning_disable_4100 = false,
            .msvc_warning_disable_4505 = false,
        };
    }

    pub fn writeHeaderPrologue(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
        if (_.gnu_diagnostic_ignore_dollar_in_identifier) {
            try buf.appendSlice(alloc, "#ifdef __GNUC__\n");
            try buf.appendSlice(alloc, "#pragma GCC diagnostic push\n");
            try buf.appendSlice(alloc, "#pragma GCC diagnostic ignored \"-Wdollar-in-identifier-extension\"\n");
            try buf.appendSlice(alloc, "#endif\n");
        }
    }

    pub fn writeHeaderEpilogue(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
        if (_.gnu_diagnostic_ignore_dollar_in_identifier) {
            try buf.appendSlice(alloc, "#ifdef __GNUC__\n");
            try buf.appendSlice(alloc, "#pragma GCC diagnostic pop\n");
            try buf.appendSlice(alloc, "#endif\n");
        }
    }
}

pub struct Content {
    pub bytes: std.ArrayList(u8);
    pub section_started: bool;

    pub static fn init(): Content {
        return Content{
            .bytes = std.ArrayList(u8).empty,
            .section_started = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bytes.deinit(alloc);
    }

    pub fn nextSection(*_, alloc: std.mem.Allocator): !void {
        if (_.bytes.items.len > 0 && !std.mem.endsWith(u8, _.bytes.items, "\n\n")) {
            if (_.bytes.items[_.bytes.items.len - 1] != '\n') {
                try _.bytes.append(alloc, '\n');
            }
            try _.bytes.append(alloc, '\n');
        }
        _.section_started = true;
    }

    pub fn write(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.bytes.appendSlice(alloc, s);
    }

    pub fn writeLine(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.bytes.appendSlice(alloc, s);
        try _.bytes.append(alloc, '\n');
    }

    pub fn isEmpty(): bool {
        return _.bytes.items.len == 0;
    }
}

pub struct GuardEmitter {
    pub macro_name: []u8;

    pub static fn create(alloc: std.mem.Allocator, name: []const u8): !GuardEmitter {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice("CXXBRIDGE1_");
        for (c of name) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
                try buf.appendByte(std.ascii.toUpper(c));
            } else {
                try buf.appendByte('_');
            }
        }
        return GuardEmitter{
            .macro_name = try buf.toOwnedSlice(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.macro_name); }
    }

    pub fn open(alloc: std.mem.Allocator, out: *Content): !void {
        try out.write(alloc, "#ifndef ");
        try out.writeLine(alloc, _.macro_name);
        try out.write(alloc, "#define ");
        try out.writeLine(alloc, _.macro_name);
    }

    pub fn close(alloc: std.mem.Allocator, out: *Content): !void {
        try out.write(alloc, "#endif // ");
        try out.writeLine(alloc, _.macro_name);
    }
}

pub fn openNamespace(alloc: std.mem.Allocator, out: *Content, ns: Namespace): !void {
    for (seg of ns.segments.items) {
        try out.write(alloc, "namespace ");
        try out.write(alloc, seg);
        try out.writeLine(alloc, " {");
    }
}

pub fn closeNamespace(alloc: std.mem.Allocator, out: *Content, ns: Namespace): !void {
    let i = ns.segments.items.len;
    while (i > 0) {
        i -= 1;
        try out.write(alloc, "} // namespace ");
        try out.writeLine(alloc, ns.segments.items[i]);
    }
}

pub struct OutFile {
    pub is_header: bool;
    pub includes: Includes;
    pub pragma: Pragma;
    pub front: Content;
    pub body: Content;
    pub cxx_impl_annotations: ([]u8)?;

    pub static fn init(is_header: bool): OutFile {
        return OutFile{
            .is_header = is_header,
            .includes = Includes.init(),
            .pragma = Pragma.init(),
            .front = Content.init(),
            .body = Content.init(),
            .cxx_impl_annotations = null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.includes.deinit(alloc);
        _.front.deinit(alloc);
        _.body.deinit(alloc);
        if (ann := _.cxx_impl_annotations) {
            unsafe { alloc.free(ann); }
            _.cxx_impl_annotations = null;
        }
    }

    pub fn setAnnotations(*_, alloc: std.mem.Allocator, ann: []const u8): !void {
        if (old := _.cxx_impl_annotations) unsafe { alloc.free(old); }
        _.cxx_impl_annotations = try unsafe { alloc.dupe(u8, ann) };
    }

    pub fn renderAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);

        if (_.is_header) {
            try buf.appendSlice(alloc, "#pragma once\n");
        }
        try _.includes.writeTo(alloc, &buf);
        if (buf.items.len > 0) {
            try buf.append(alloc, '\n');
        }
        if (_.front.bytes.items.len > 0) {
            try buf.appendSlice(alloc, _.front.bytes.items);
            if (!std.mem.endsWith(u8, buf.items, "\n\n")) {
                try buf.append(alloc, '\n');
            }
        }
        try _.pragma.writeHeaderPrologue(alloc, &buf);
        try buf.appendSlice(alloc, _.body.bytes.items);
        try _.pragma.writeHeaderEpilogue(alloc, &buf);
        return try buf.toOwnedSlice(alloc);
    }
}
