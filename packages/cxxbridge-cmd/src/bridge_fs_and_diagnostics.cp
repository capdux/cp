// Virtual filesystem abstraction (`writeIfChanged`, atomic symlink planner),
// compiler environment detector, and comprehensive ABI safety audit engine.
// 1:1 port of dtolnay/cxx bridge/fs.rs, gen/build/src/{out,cargo}.rs helpers,
// and extended syntax/check.rs ABI diagnostics.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Atom, Lang, Safety } from "./syntax_atom.cp";
import { ApiKind, BridgeFile, CxxType, TypeKind } from "./syntax_types.cp";
import { TypesIndex } from "./syntax_symbols.cp";
import { AbiPassMode, analyzeFnLifetimes, classifyTypeAbi, estimateStructLayout } from "./syntax_layout.cp";

pub struct VfsFile {
    pub path: []u8;
    pub content: []u8;
    pub write_count: usize;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.content); }
    }
}

pub struct VfsSymlink {
    pub link_path: []u8;
    pub target_path: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.link_path); }
        unsafe { alloc.free(_.target_path); }
    }
}

pub struct VirtualFs {
    pub files: ManagedVec<VfsFile>;
    pub symlinks: ManagedVec<VfsSymlink>;

    pub static fn init(): VirtualFs {
        return VirtualFs{
            .files = ManagedVec<VfsFile>.init(std.heap.page_allocator),
            .symlinks = ManagedVec<VfsSymlink>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.files.items) f.deinit(alloc);
        _.files.deinit();
        for (*s of _.symlinks.items) s.deinit(alloc);
        _.symlinks.deinit();
    }

    /// Idempotent write: skips rewriting if file already exists with identical content.
    /// Returns true if the file was created or updated, false if unchanged.
    pub fn writeIfChanged(*_, alloc: std.mem.Allocator, path: []const u8, content: []const u8): !bool {
        let i: usize = 0;
        while (i < _.files.items.len) {
            if (std.mem.eql(u8, _.files.items[i].path, path)) {
                if (std.mem.eql(u8, _.files.items[i].content, content)) {
                    return false;
                }
                unsafe { alloc.free(_.files.items[i].content); }
                _.files.items[i].content = try unsafe { alloc.dupe(u8, content) };
                _.files.items[i].write_count += 1;
                return true;
            }
            i += 1;
        }
        if (_.files.capacity() == 0) _.files.alloc = alloc;
        try _.files.push(VfsFile{
            .path = try unsafe { alloc.dupe(u8, path) },
            .content = try unsafe { alloc.dupe(u8, content) },
            .write_count = 1,
        });
        return true;
    }

    pub fn symlinkFile(*_, alloc: std.mem.Allocator, original: []const u8, link: []const u8): !void {
        let i: usize = 0;
        while (i < _.symlinks.items.len) {
            if (std.mem.eql(u8, _.symlinks.items[i].link_path, link)) {
                unsafe { alloc.free(_.symlinks.items[i].target_path); }
                _.symlinks.items[i].target_path = try unsafe { alloc.dupe(u8, original) };
                return;
            }
            i += 1;
        }
        if (_.symlinks.capacity() == 0) _.symlinks.alloc = alloc;
        try _.symlinks.push(VfsSymlink{
            .link_path = try unsafe { alloc.dupe(u8, link) },
            .target_path = try unsafe { alloc.dupe(u8, original) },
        });
    }

    pub fn readFile(path: []const u8): ([]const u8)? {
        for (f of _.files.items) {
            if (std.mem.eql(u8, f.path, path)) return f.content;
        }
        return null;
    }

    pub fn fileCount(): usize {
        return _.files.items.len;
    }

    pub fn symlinkCount(): usize {
        return _.symlinks.items.len;
    }
}

pub enum AbiFindingSeverity {
    Info,
    Warning,
    Error,
}

pub struct AbiFinding {
    pub severity: AbiFindingSeverity;
    pub code: []const u8;
    pub item_name: []u8;
    pub detail: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.item_name); }
        unsafe { alloc.free(_.detail); }
    }
}

pub struct AbiAuditReport {
    pub findings: ManagedVec<AbiFinding>;
    pub checked_structs: usize;
    pub checked_enums: usize;
    pub checked_fns: usize;
    pub indirect_returns: usize;
    pub fat_pointer_args: usize;

    pub static fn init(): AbiAuditReport {
        return AbiAuditReport{
            .findings = ManagedVec<AbiFinding>.init(std.heap.page_allocator),
            .checked_structs = 0,
            .checked_enums = 0,
            .checked_fns = 0,
            .indirect_returns = 0,
            .fat_pointer_args = 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.findings.items) f.deinit(alloc);
        _.findings.deinit();
    }

    pub fn addFinding(
        *_,
        alloc: std.mem.Allocator,
        sev: AbiFindingSeverity,
        code: []const u8,
        item: []const u8,
        detail: []const u8,
    ): !void {
        if (_.findings.capacity() == 0) _.findings.alloc = alloc;
        try _.findings.push(AbiFinding{
            .severity = sev,
            .code = code,
            .item_name = try unsafe { alloc.dupe(u8, item) },
            .detail = try unsafe { alloc.dupe(u8, detail) },
        });
    }

    pub fn errorCount(): usize {
        let n: usize = 0;
        for (f of _.findings.items) {
            if (f.severity == AbiFindingSeverity.Error) n += 1;
        }
        return n;
    }

    pub fn warningCount(): usize {
        let n: usize = 0;
        for (f of _.findings.items) {
            if (f.severity == AbiFindingSeverity.Warning) n += 1;
        }
        return n;
    }
}

pub fn auditBridgeAbi(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !AbiAuditReport {
    let report = AbiAuditReport.init();
    errdefer report.deinit(alloc);

    for (api of bridge.apis.items) {
        switch (api.kind) {
            ApiKind.Struct => {
                if (st := api.struct_item) {
                    report.checked_structs += 1;
                    const est = estimateStructLayout(st, types);
                    if (est.size_bytes > 256) {
                        try report.addFinding(
                            alloc,
                            AbiFindingSeverity.Warning,
                            "CXX-W001",
                            st.name.rust,
                            "large shared struct (>256 bytes) passed by value may incur copy overhead; consider Box or UniquePtr",
                        );
                    }
                    if (!est.is_relocatable) {
                        try report.addFinding(
                            alloc,
                            AbiFindingSeverity.Error,
                            "CXX-E002",
                            st.name.rust,
                            "shared struct contains non-relocatable field",
                        );
                    }
                }
            },
            ApiKind.Enum => {
                if (en := api.enum_item) {
                    report.checked_enums += 1;
                    if (!en.explicit_repr) {
                        try report.addFinding(
                            alloc,
                            AbiFindingSeverity.Info,
                            "CXX-I001",
                            en.name.rust,
                            "enum uses inferred integer representation",
                        );
                    }
                }
            },
            ApiKind.CxxFunction, ApiKind.RustFunction => {
                if (efn := api.extern_fn) {
                    report.checked_fns += 1;
                    const lt = analyzeFnLifetimes(efn);
                    if (lt.elision_ambiguous) {
                        try report.addFinding(
                            alloc,
                            AbiFindingSeverity.Warning,
                            "CXX-W002",
                            efn.name.rust,
                            "return reference lifetime may require explicit lifetime annotation",
                        );
                    }
                    for (a of efn.args.items) {
                        const cls = classifyTypeAbi(a.ty, types);
                        if (cls.pass_mode == AbiPassMode.FatPointer) {
                            report.fat_pointer_args += 1;
                        }
                    }
                    if (r := efn.ret) {
                        const cls = classifyTypeAbi(r, types);
                        if (cls.pass_mode == AbiPassMode.IndirectReturnPtr) {
                            report.indirect_returns += 1;
                        }
                    }
                }
            },
            else => {},
        }
    }
    return report;
}

pub enum CppCompilerKind {
    Clang,
    Gcc,
    Msvc,
    Unknown,

    pub fn asStr(): []const u8 {
        switch (_) {
            CppCompilerKind.Clang => return "clang++",
            CppCompilerKind.Gcc => return "g++",
            CppCompilerKind.Msvc => return "cl.exe",
            CppCompilerKind.Unknown => return "c++",
        }
    }
}

pub fn detectCompilerFromName(tool: []const u8): CppCompilerKind {
    if (std.mem.indexOf(u8, tool, "clang") != null) return CppCompilerKind.Clang;
    if (std.mem.indexOf(u8, tool, "g++") != null || std.mem.indexOf(u8, tool, "gcc") != null) return CppCompilerKind.Gcc;
    if (std.mem.indexOf(u8, tool, "cl.exe") != null || std.mem.eql(u8, tool, "cl")) return CppCompilerKind.Msvc;
    return CppCompilerKind.Unknown;
}

pub fn defaultWarningFlags(compiler: CppCompilerKind): []const []const u8 {
    switch (compiler) {
        CppCompilerKind.Msvc => return &.{ "/W4", "/EHsc" },
        CppCompilerKind.Clang => return &.{ "-Wall", "-Wextra", "-Wno-dollar-in-identifier-extension" },
        CppCompilerKind.Gcc => return &.{ "-Wall", "-Wextra", "-Wno-dollar-in-identifier-extension" },
        CppCompilerKind.Unknown => return &.{ "-Wall" },
    }
}
