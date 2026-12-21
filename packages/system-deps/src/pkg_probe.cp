// pkg-config `.pc` file parser, variable expansion, flag tokenizer, and registry prober
// Enables deterministic probing of `.pc` definitions in memory or from PKG_CONFIG_PATH.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { versionSatisfies } from "./metadata.cp";

pub struct PcVariable {
    pub key: []u8;
    pub val: []u8;
}

pub struct DefineEntry {
    pub key: []u8;
    pub val: ([]u8)?;
}

pub struct PcFile {
    pub name: []u8;
    pub description: []u8;
    pub version: []u8;
    pub variables: std.ArrayList(PcVariable);
    pub libs: std.ArrayList([]u8);
    pub link_paths: std.ArrayList([]u8);
    pub frameworks: std.ArrayList([]u8);
    pub framework_paths: std.ArrayList([]u8);
    pub include_paths: std.ArrayList([]u8);
    pub defines: std.ArrayList(DefineEntry);
    pub link_args: std.ArrayList([]u8);
    pub c_args: std.ArrayList([]u8);
    pub requires: std.ArrayList([]u8);
    pub is_static: bool;

    pub static fn init(alloc: std.mem.Allocator, pkg_name: []const u8): !PcFile {
        return PcFile{
            .name = try unsafe { alloc.dupe(u8, pkg_name) },
            .description = "",
            .version = "",
            .variables = std.ArrayList(PcVariable).empty,
            .libs = std.ArrayList([]u8).empty,
            .link_paths = std.ArrayList([]u8).empty,
            .frameworks = std.ArrayList([]u8).empty,
            .framework_paths = std.ArrayList([]u8).empty,
            .include_paths = std.ArrayList([]u8).empty,
            .defines = std.ArrayList(DefineEntry).empty,
            .link_args = std.ArrayList([]u8).empty,
            .c_args = std.ArrayList([]u8).empty,
            .requires = std.ArrayList([]u8).empty,
            .is_static = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.description.len > 0) unsafe { alloc.free(_.description); }
        if (_.version.len > 0) unsafe { alloc.free(_.version); }
        for (v of _.variables.items) {
            unsafe { alloc.free(v.key); }
            unsafe { alloc.free(v.val); }
        }
        _.variables.deinit(alloc);
        freeStrList(alloc, &_.libs);
        freeStrList(alloc, &_.link_paths);
        freeStrList(alloc, &_.frameworks);
        freeStrList(alloc, &_.framework_paths);
        freeStrList(alloc, &_.include_paths);
        for (d of _.defines.items) {
            unsafe { alloc.free(d.key); }
            if (dv := d.val) unsafe { alloc.free(dv); }
        }
        _.defines.deinit(alloc);
        freeStrList(alloc, &_.link_args);
        freeStrList(alloc, &_.c_args);
        freeStrList(alloc, &_.requires);
    }

    pub fn clone(alloc: std.mem.Allocator): !PcFile {
        let out = PcFile{
            .name = if (_.name.len > 0) try unsafe { alloc.dupe(u8, _.name) } else "",
            .description = if (_.description.len > 0) try unsafe { alloc.dupe(u8, _.description) } else "",
            .version = if (_.version.len > 0) try unsafe { alloc.dupe(u8, _.version) } else "",
            .variables = std.ArrayList(PcVariable).empty,
            .libs = std.ArrayList([]u8).empty,
            .link_paths = std.ArrayList([]u8).empty,
            .frameworks = std.ArrayList([]u8).empty,
            .framework_paths = std.ArrayList([]u8).empty,
            .include_paths = std.ArrayList([]u8).empty,
            .defines = std.ArrayList(DefineEntry).empty,
            .link_args = std.ArrayList([]u8).empty,
            .c_args = std.ArrayList([]u8).empty,
            .requires = std.ArrayList([]u8).empty,
            .is_static = _.is_static,
        };
        errdefer out.deinit(alloc);
        for (v of _.variables.items) {
            try out.variables.append(alloc, PcVariable{
                .key = try unsafe { alloc.dupe(u8, v.key) },
                .val = try unsafe { alloc.dupe(u8, v.val) },
            });
        }
        try cloneStrList(alloc, &out.libs, _.libs.items);
        try cloneStrList(alloc, &out.link_paths, _.link_paths.items);
        try cloneStrList(alloc, &out.frameworks, _.frameworks.items);
        try cloneStrList(alloc, &out.framework_paths, _.framework_paths.items);
        try cloneStrList(alloc, &out.include_paths, _.include_paths.items);
        for (d of _.defines.items) {
            try out.defines.append(alloc, DefineEntry{
                .key = try unsafe { alloc.dupe(u8, d.key) },
                .val = if (dv := d.val) try unsafe { alloc.dupe(u8, dv) } else null,
            });
        }
        try cloneStrList(alloc, &out.link_args, _.link_args.items);
        try cloneStrList(alloc, &out.c_args, _.c_args.items);
        try cloneStrList(alloc, &out.requires, _.requires.items);
        return out;
    }

    pub fn getVar(key: []const u8): ([]const u8)? {
        for (v of _.variables.items) {
            if (std.mem.eql(u8, v.key, key)) {
                return v.val;
            }
        }
        return null;
    }

    pub fn setVar(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        let i: usize = 0;
        while (i < _.variables.items.len) {
            if (std.mem.eql(u8, _.variables.items[i].key, key)) {
                unsafe { alloc.free(_.variables.items[i].val); }
                _.variables.items[i].val = try unsafe { alloc.dupe(u8, val) };
                return;
            }
            i += 1;
        }
        try _.variables.append(alloc, PcVariable{
            .key = try unsafe { alloc.dupe(u8, key) },
            .val = try unsafe { alloc.dupe(u8, val) },
        });
    }

    pub fn expandVarsAlloc(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
        let buf = OwnedBytes.init(alloc);

        let i: usize = 0;
        while (i < raw.len) {
            if (raw[i] == '$' && i + 1 < raw.len && raw[i + 1] == '{') {
                if (end_idx := std.mem.indexOfScalarPos(u8, raw, i + 2, '}')) {
                    const var_name = raw[i + 2 .. end_idx];
                    if (val := _.getVar(var_name)) {
                        try buf.appendSlice(val);
                    }
                    i = end_idx + 1;
                    continue;
                }
            }
            try buf.appendByte(raw[i]);
            i += 1;
        }
        return try buf.toOwnedSlice();
    }
    pub fn parseLibsFlags(*_, alloc: std.mem.Allocator, flags: []const u8): !void {
        let it = std.mem.tokenizeAny(u8, flags, " \t");
        let expect_framework = false;
        let expect_fw_path = false;
        while (tok := it.next()) {
            if (expect_framework) {
                try _.frameworks.append(alloc, try unsafe { alloc.dupe(u8, tok) });
                expect_framework = false;
                continue;
            }
            if (expect_fw_path) {
                try _.framework_paths.append(alloc, try unsafe { alloc.dupe(u8, tok) });
                expect_fw_path = false;
                continue;
            }
            if (std.mem.eql(u8, tok, "-framework")) {
                expect_framework = true;
            } else if (std.mem.eql(u8, tok, "-F")) {
                expect_fw_path = true;
            } else if (std.mem.startsWith(u8, tok, "-F") && tok.len > 2) {
                try _.framework_paths.append(alloc, try unsafe { alloc.dupe(u8, tok[2..]) });
            } else if (std.mem.startsWith(u8, tok, "-L") && tok.len > 2) {
                try _.link_paths.append(alloc, try unsafe { alloc.dupe(u8, tok[2..]) });
            } else if (std.mem.startsWith(u8, tok, "-l") && tok.len > 2) {
                try _.libs.append(alloc, try unsafe { alloc.dupe(u8, tok[2..]) });
            } else if (tok.len > 0) {
                try _.link_args.append(alloc, try unsafe { alloc.dupe(u8, tok) });
            }
        }
    }

    pub fn parseCflags(*_, alloc: std.mem.Allocator, flags: []const u8): !void {
        let it = std.mem.tokenizeAny(u8, flags, " \t");
        while (tok := it.next()) {
            if (std.mem.startsWith(u8, tok, "-I") && tok.len > 2) {
                try _.include_paths.append(alloc, try unsafe { alloc.dupe(u8, tok[2..]) });
            } else if (std.mem.startsWith(u8, tok, "-D") && tok.len > 2) {
                const body = tok[2..];
                if (eq := std.mem.indexOfScalar(u8, body, '=')) {
                    try _.defines.append(alloc, DefineEntry{
                        .key = try unsafe { alloc.dupe(u8, body[0..eq]) },
                        .val = try unsafe { alloc.dupe(u8, body[eq + 1 ..]) },
                    });
                } else {
                    try _.defines.append(alloc, DefineEntry{
                        .key = try unsafe { alloc.dupe(u8, body) },
                        .val = null,
                    });
                }
            } else if (tok.len > 0) {
                try _.c_args.append(alloc, try unsafe { alloc.dupe(u8, tok) });
            }
        }
    }
}

fn freeStrList(alloc: std.mem.Allocator, list: *std.ArrayList([]u8)) {
    for (s of list.items) {
        unsafe { alloc.free(s); }
    }
    list.deinit(alloc);
}

fn cloneStrList(alloc: std.mem.Allocator, dst: *std.ArrayList([]u8), src: []const []u8): !void {
    for (s of src) {
        try dst.append(alloc, try unsafe { alloc.dupe(u8, s) });
    }
}

pub fn parsePcContent(alloc: std.mem.Allocator, pkg_name: []const u8, content: []const u8, include_private: bool): !PcFile {
    let pc = try PcFile.init(alloc, pkg_name);
    errdefer pc.deinit(alloc);
    pc.is_static = include_private;

    let lines = std.mem.splitScalar(u8, content, '\n');
    while (raw_line := lines.next()) {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 || line[0] == '#') {
            continue;
        }

        // Check whether '=' appears before ':' (variable assignment) or ':' appears first (field)
        const eq_pos = std.mem.indexOfScalar(u8, line, '=');
        const col_pos = std.mem.indexOfScalar(u8, line, ':');

        if (eq_pos != null && (col_pos == null || eq_pos.? < col_pos.?)) {
            const idx = eq_pos.?;
            const k = std.mem.trim(u8, line[0..idx], " \t");
            const raw_v = std.mem.trim(u8, line[idx + 1 ..], " \t");
            const expanded = try pc.expandVarsAlloc(alloc, raw_v);
            defer { unsafe { alloc.free(expanded); } }
            try pc.setVar(alloc, k, expanded);
            continue;
        }

        if (idx := col_pos) {
            const field = std.mem.trim(u8, line[0..idx], " \t");
            const raw_v = std.mem.trim(u8, line[idx + 1 ..], " \t");
            const expanded = try pc.expandVarsAlloc(alloc, raw_v);
            defer { unsafe { alloc.free(expanded); } }

            if (std.mem.eql(u8, field, "Name")) {
                if (pc.name.len > 0) unsafe { alloc.free(pc.name); }
                pc.name = try unsafe { alloc.dupe(u8, expanded) };
            } else if (std.mem.eql(u8, field, "Description")) {
                if (pc.description.len > 0) unsafe { alloc.free(pc.description); }
                pc.description = try unsafe { alloc.dupe(u8, expanded) };
            } else if (std.mem.eql(u8, field, "Version")) {
                if (pc.version.len > 0) unsafe { alloc.free(pc.version); }
                pc.version = try unsafe { alloc.dupe(u8, expanded) };
            } else if (std.mem.eql(u8, field, "Libs")) {
                try pc.parseLibsFlags(alloc, expanded);
            } else if (std.mem.eql(u8, field, "Libs.private")) {
                if (include_private) {
                    try pc.parseLibsFlags(alloc, expanded);
                }
            } else if (std.mem.eql(u8, field, "Cflags")) {
                try pc.parseCflags(alloc, expanded);
            } else if (std.mem.eql(u8, field, "Requires") || (include_private && std.mem.eql(u8, field, "Requires.private"))) {
                let it = std.mem.tokenizeAny(u8, expanded, " \t,");
                while (tok := it.next()) {
                    if (tok.len > 0 && tok[0] != '>' && tok[0] != '<' && tok[0] != '=' && !(tok[0] >= '0' && tok[0] <= '9')) {
                        try pc.requires.append(alloc, try unsafe { alloc.dupe(u8, tok) });
                    }
                }
            }
        }
    }

    return pc;
}

pub struct PcRegistryEntry {
    pub pkg_name: []u8;
    pub content: []u8;
}

pub struct PkgConfigRegistry {
    pub entries: std.ArrayList(PcRegistryEntry);
    pub dont_define_prefix_supported: bool;

    pub static fn init(): PkgConfigRegistry {
        return PkgConfigRegistry{
            .entries = std.ArrayList(PcRegistryEntry).empty,
            .dont_define_prefix_supported = true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { alloc.free(e.pkg_name); }
            unsafe { alloc.free(e.content); }
        }
        _.entries.deinit(alloc);
    }

    pub fn registerPc(*_, alloc: std.mem.Allocator, pkg_name: []const u8, content: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].pkg_name, pkg_name)) {
                unsafe { alloc.free(_.entries.items[i].content); }
                _.entries.items[i].content = try unsafe { alloc.dupe(u8, content) };
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, PcRegistryEntry{
            .pkg_name = try unsafe { alloc.dupe(u8, pkg_name) },
            .content = try unsafe { alloc.dupe(u8, content) },
        });
    }

    pub fn probe(
        alloc: std.mem.Allocator,
        pkg_name: []const u8,
        version_req: ([]const u8)?,
        static_link: bool,
    ): !PcFile {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.pkg_name, pkg_name)) {
                let pc = try parsePcContent(alloc, pkg_name, e.content, static_link);
                errdefer pc.deinit(alloc);
                if (req := version_req) {
                    if (!versionSatisfies(pc.version, req)) {
                        return error.PkgConfigVersionMismatch;
                    }
                }
                return pc;
            }
        }
        return error.PkgConfigNotFound;
    }

    pub fn hasPackage(pkg_name: []const u8): bool {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.pkg_name, pkg_name)) {
                return true;
            }
        }
        return false;
    }
}
