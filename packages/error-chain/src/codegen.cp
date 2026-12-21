// error-chain/src/codegen.cp — Codegen emitter mirroring error_chain! and impl_error_chain_kind!
const std = @import("std");
import { ErrorChainDef } from "./registry.cp";

/// Formatting options for `ErrorChainCodegen`.
pub struct CodegenOptions {
    include_backtrace: bool,
    include_result_alias: bool,
    include_deprecated_description: bool,
    doc_comments: bool,

    pub static fn default(): CodegenOptions {
        return CodegenOptions {
            include_backtrace: true,
            include_result_alias: true,
            include_deprecated_description: false,
            doc_comments: true,
        };
    }
}

/// Generates boilerplate `Error`, `ErrorKind`, `ResultExt`, `ChainedError`, and `From` impls
/// from a declarative `ErrorChainDef` schema (mirroring upstream `error_chain.rs` + `impl_error_chain_kind.rs`).
pub struct ErrorChainCodegen {
    opts: CodegenOptions,

    pub static fn init(opts: CodegenOptions): ErrorChainCodegen {
        return ErrorChainCodegen { opts: opts };
    }

    /// Emit the complete generated module text for `def`.
    pub fn emitModule(alloc: std.mem.Allocator, def: *const ErrorChainDef): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        try _.emitErrorStruct(alloc, &out, def);
        try _.emitChainedErrorImpl(alloc, &out, def);
        try _.emitErrorKindEnum(alloc, &out, def);
        try _.emitErrorKindImpl(alloc, &out, def);
        try _.emitFromImpls(alloc, &out, def);
        try _.emitResultExt(alloc, &out, def);
        if (_.opts.include_result_alias) {
            try _.emitResultAlias(alloc, &out, def);
        }
        return out.toOwnedSlice(alloc);
    }

    fn emitErrorStruct(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        def: *const ErrorChainDef,
    ): !void {
        if (_.opts.doc_comments) {
            try out.appendSlice(alloc, "/// The Error type.\n");
        }
        const decl = try std.fmt.allocPrint(
            alloc,
            "#[derive(Debug)]\npub struct {s}(pub {s}, pub error_chain::State);\n\n",
            .{ def.error_type_name, def.kind_type_name },
        );
        defer { unsafe { alloc.free(decl); } }
        try out.appendSlice(alloc, decl);
    }

    fn emitChainedErrorImpl(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        def: *const ErrorChainDef,
    ): !void {
        const header = try std.fmt.allocPrint(
            alloc,
            "impl error_chain::ChainedError for {s} {{\n    type ErrorKind = {s};\n",
            .{ def.error_type_name, def.kind_type_name },
        );
        defer { unsafe { alloc.free(header); } }
        try out.appendSlice(alloc, header);

        const body = try std.fmt.allocPrint(
            alloc,
            "    fn new(kind: {s}, state: error_chain::State) -> {s} {{\n" ++
                "        {s}(kind, state)\n" ++
                "    }}\n" ++
                "    fn from_kind(kind: Self::ErrorKind) -> Self {{\n" ++
                "        Self::from_kind(kind)\n" ++
                "    }}\n" ++
                "    fn kind(&self) -> &Self::ErrorKind {{\n" ++
                "        &self.0\n" ++
                "    }}\n" ++
                "    fn iter(&self) -> error_chain::Iter {{\n" ++
                "        error_chain::Iter::new(Some(self))\n" ++
                "    }}\n" ++
                "    fn backtrace(&self) -> Option<&error_chain::Backtrace> {{\n" ++
                "        self.1.backtrace()\n" ++
                "    }}\n",
            .{ def.kind_type_name, def.error_type_name, def.error_type_name },
        );
        defer { unsafe { alloc.free(body); } }
        try out.appendSlice(alloc, body);

        if (_.opts.include_backtrace) {
            try out.appendSlice(alloc, "    fn extract_backtrace(e: &(std::error::Error + Send + 'static)) -> Option<error_chain::InternalBacktrace> {\n");
            for (cl of def.chain_links.items) {
                const branch = try std.fmt.allocPrint(
                    alloc,
                    "        if let Some(err) = e.downcast_ref::<{s}>() {{ return Some(err.1.backtrace.clone()); }}\n",
                    .{cl.target_error_type},
                );
                defer { unsafe { alloc.free(branch); } }
                try out.appendSlice(alloc, branch);
            }
            try out.appendSlice(alloc, "        None\n    }\n");
        }
        try out.appendSlice(alloc, "}\n\n");
    }

    fn emitErrorKindEnum(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        def: *const ErrorChainDef,
    ): !void {
        if (_.opts.doc_comments) {
            try out.appendSlice(alloc, "/// The kind of an error.\n");
        }
        const hdr = try std.fmt.allocPrint(alloc, "#[derive(Debug)]\npub enum {s} {{\n", .{def.kind_type_name});
        defer { unsafe { alloc.free(hdr); } }
        try out.appendSlice(alloc, hdr);
        try out.appendSlice(alloc, "    Msg(String),\n");

        for (cl of def.chain_links.items) {
            const line = try std.fmt.allocPrint(alloc, "    {s}({s}),\n", .{ cl.variant_name, cl.target_kind_type });
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(alloc, line);
        }
        for (fl of def.foreign_links.items) {
            const line = try std.fmt.allocPrint(alloc, "    {s}({s}),\n", .{ fl.variant_name, fl.source_type });
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(alloc, line);
        }
        for (ce of def.custom_errors.items) {
            const line = try std.fmt.allocPrint(alloc, "    {s},\n", .{ce.variant_name});
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(alloc, line);
        }
        try out.appendSlice(alloc, "    __Nonexhaustive {},\n}\n\n");
    }

    fn emitErrorKindImpl(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        def: *const ErrorChainDef,
    ): !void {
        const hdr = try std.fmt.allocPrint(
            alloc,
            "impl {s} {{\n    pub fn description(&self) -> &str {{\n        match *self {{\n",
            .{def.kind_type_name},
        );
        defer { unsafe { alloc.free(hdr); } }
        try out.appendSlice(alloc, hdr);
        const msg_arm = try std.fmt.allocPrint(alloc, "            {s}::Msg(ref s) => s,\n", .{def.kind_type_name});
        defer { unsafe { alloc.free(msg_arm); } }
        try out.appendSlice(alloc, msg_arm);

        for (cl of def.chain_links.items) {
            const arm = try std.fmt.allocPrint(
                alloc,
                "            {s}::{s}(ref e) => e.description(),\n",
                .{ def.kind_type_name, cl.variant_name },
            );
            defer { unsafe { alloc.free(arm); } }
            try out.appendSlice(alloc, arm);
        }
        for (fl of def.foreign_links.items) {
            const arm = try std.fmt.allocPrint(
                alloc,
                "            {s}::{s}(ref e) => std::error::Error::description(e),\n",
                .{ def.kind_type_name, fl.variant_name },
            );
            defer { unsafe { alloc.free(arm); } }
            try out.appendSlice(alloc, arm);
        }
        for (ce of def.custom_errors.items) {
            const arm = try std.fmt.allocPrint(
                alloc,
                "            {s}::{s} => \"{s}\",\n",
                .{ def.kind_type_name, ce.variant_name, ce.description_template },
            );
            defer { unsafe { alloc.free(arm); } }
            try out.appendSlice(alloc, arm);
        }
        const tail = try std.fmt.allocPrint(
            alloc,
            "            {s}::__Nonexhaustive {{}} => unreachable!(),\n        }}\n    }}\n}}\n\n",
            .{def.kind_type_name},
        );
        defer { unsafe { alloc.free(tail); } }
        try out.appendSlice(alloc, tail);
    }

    fn emitFromImpls(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        def: *const ErrorChainDef,
    ): !void {
        for (fl of def.foreign_links.items) {
            const block = try std.fmt.allocPrint(
                alloc,
                "impl From<{s}> for {s} {{\n    fn from(e: {s}) -> Self {{\n        {s}::from_kind({s}::{s}(e))\n    }}\n}}\n\n",
                .{ fl.source_type, def.error_type_name, fl.source_type, def.error_type_name, def.kind_type_name, fl.variant_name },
            );
            defer { unsafe { alloc.free(block); } }
            try out.appendSlice(alloc, block);
        }
        for (cl of def.chain_links.items) {
            const block = try std.fmt.allocPrint(
                alloc,
                "impl From<{s}> for {s} {{\n    fn from(e: {s}) -> Self {{\n        {s}({s}::{s}(e.0), e.1)\n    }}\n}}\n\n",
                .{ cl.target_error_type, def.error_type_name, cl.target_error_type, def.error_type_name, def.kind_type_name, cl.variant_name },
            );
            defer { unsafe { alloc.free(block); } }
            try out.appendSlice(alloc, block);
        }
    }

    fn emitResultExt(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        def: *const ErrorChainDef,
    ): !void {
        const block = try std.fmt.allocPrint(
            alloc,
            "pub trait {s}<T> {{\n    fn chain_err<F, EK>(self, callback: F) -> std::result::Result<T, {s}>\n    where\n        F: FnOnce() -> EK,\n        EK: Into<{s}>;\n}}\n\n",
            .{ def.result_ext_name, def.error_type_name, def.kind_type_name },
        );
        defer { unsafe { alloc.free(block); } }
        try out.appendSlice(alloc, block);
    }

    fn emitResultAlias(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        def: *const ErrorChainDef,
    ): !void {
        const alias = try std.fmt.allocPrint(
            alloc,
            "pub type Result<T> = std::result::Result<T, {s}>;\n",
            .{def.error_type_name},
        );
        defer { unsafe { alloc.free(alias); } }
        try out.appendSlice(alloc, alias);
    }
}
