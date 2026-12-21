// Generate Rust source code from serialized ISLE decision trees.
// Ported from `crates.io/cranelift-isle@0.138.1/src/codegen.rs`.

const std = @import("std");
import { Files, Prefix } from "./files.cp";
import { StableSet } from "./stablemapset.cp";
import {
    TypeId,
    TermId,
    IntType,
    BuiltinTypeKind,
    SemaType,
    SemaTypeKind,
    SemaFields,
    SemaFieldsKind,
    TypeEnv,
} from "./sema_types.cp";
import {
    Term,
    TermEnv,
    ReturnKind,
    ExternalSig,
} from "./sema.cp";
import {
    Binding,
    BindingKind,
    BindingId,
    Constraint,
    ConstraintKind,
    RuleSet,
    TermRuleSet,
} from "./trie_again.cp";
import {
    Block,
    EvalStep,
    ControlFlow,
    ControlFlowKind,
    MatchArm,
    serialize,
} from "./serialize.cp";

pub const DEFAULT_MATCH_ARM_BODY_CLOSURE_THRESHOLD: usize = 256;

/// Options for code generation.
pub struct CodegenOptions {
    /// Do not include `#![allow(...)]` pragmas in the generated source.
    pub exclude_global_allow_pragmas: bool = false;
    /// Prefixes to replace when printing file names in generated comments.
    pub prefixes: []const Prefix = &.{},
    /// Emit `log::debug!` invocations when rules match.
    pub emit_logging: bool = false;
    /// Split large match arms into local closures when generating iterator terms.
    pub split_match_arms: bool = false;
    /// Custom threshold for splitting match arms into local closures.
    pub match_arm_split_threshold: usize? = null;

    pub static fn defaultOptions(): CodegenOptions {
        return CodegenOptions {};
    }
}

/// Emit Rust source code for the given type and term environments.
pub fn codegen(
    alloc: std.mem.Allocator,
    files: *const Files,
    typeenv: *const TypeEnv,
    termenv: *const TermEnv,
    terms: []const TermRuleSet,
    options: *const CodegenOptions,
): ![]u8 {
    let cg = Codegen {
        files: files,
        typeenv: typeenv,
        termenv: termenv,
        terms: terms,
    };
    return cg.generateRust(alloc, options);
}

/// Format an integer literal with its exact Rust type suffix and wrapping semantics.
pub fn rustIntLiteral(alloc: std.mem.Allocator, ty: IntType, val: i128): ![]u8 {
    const bits: u128 = @bitCast(val);
    switch (ty) {
        .U8 => {
            const v: u8 = @truncate(bits);
            return std.fmt.allocPrint(alloc, "0x{x}_u8", .{v});
        },
        .U16 => {
            const v: u16 = @truncate(bits);
            return std.fmt.allocPrint(alloc, "0x{x}_u16", .{v});
        },
        .U32 => {
            const v: u32 = @truncate(bits);
            return std.fmt.allocPrint(alloc, "0x{x}_u32", .{v});
        },
        .U64 => {
            const v: u64 = @truncate(bits);
            return std.fmt.allocPrint(alloc, "0x{x}_u64", .{v});
        },
        .U128 => {
            return std.fmt.allocPrint(alloc, "0x{x}_u128", .{bits});
        },
        .USize => {
            const v: usize = @truncate(bits);
            return std.fmt.allocPrint(alloc, "0x{x}_usize", .{v});
        },
        .I8 => {
            const v: i8 = @bitCast(@as(u8, @truncate(bits)));
            return std.fmt.allocPrint(alloc, "{d}_i8", .{v});
        },
        .I16 => {
            const v: i16 = @bitCast(@as(u16, @truncate(bits)));
            return std.fmt.allocPrint(alloc, "{d}_i16", .{v});
        },
        .I32 => {
            const v: i32 = @bitCast(@as(u32, @truncate(bits)));
            return std.fmt.allocPrint(alloc, "{d}_i32", .{v});
        },
        .I64 => {
            const v: i64 = @bitCast(@as(u64, @truncate(bits)));
            return std.fmt.allocPrint(alloc, "{d}_i64", .{v});
        },
        .I128 => {
            return std.fmt.allocPrint(alloc, "{d}_i128", .{val});
        },
        .ISize => {
            const v: isize = @bitCast(@as(usize, @truncate(bits)));
            return std.fmt.allocPrint(alloc, "{d}_isize", .{v});
        },
    }
}

struct BodyContext {
    out: *std.ArrayListUnmanaged(u8);
    ruleset: *const RuleSet;
    indent: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    is_ref: StableSet<BindingId> = StableSet<BindingId>.new();
    is_bound: StableSet<BindingId> = StableSet<BindingId>.new();
    term_name: []const u8 = "";
    emit_logging: bool = false;
    split_match_arms: bool = false;
    match_arm_split_threshold: usize? = null;
    match_split: usize = 0;
    iter_overflow_action: []const u8 = "return;";

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.indent.deinit(alloc);
        _.is_ref.deinit(alloc);
        _.is_bound.deinit(alloc);
    }

    fn enterScope(*_, alloc: std.mem.Allocator): !StableSet<BindingId> {
        const saved = _.is_bound;
        _.is_bound = try saved.clone(alloc);
        return saved;
    }

    fn beginBlock(*_, alloc: std.mem.Allocator): !void {
        try _.indent.appendSlice(alloc, "    ");
        try _.out.appendSlice(alloc, " {\n");
    }

    fn endBlock(*_, alloc: std.mem.Allocator, last_line: []const u8, saved_scope: StableSet<BindingId>): !void {
        if (last_line.len > 0) {
            try _.out.appendSlice(alloc, _.indent.items);
            try _.out.appendSlice(alloc, last_line);
            try _.out.append(alloc, '\n');
        }
        _.is_bound.deinit(alloc);
        _.is_bound = saved_scope;
        try _.endBlockWithoutNewline(alloc);
        try _.out.append(alloc, '\n');
    }

    fn endBlockWithoutNewline(*_, alloc: std.mem.Allocator): !void {
        if (_.indent.items.len >= 4) {
            _.indent.items.len -= 4;
        }
        try _.out.appendSlice(alloc, _.indent.items);
        try _.out.append(alloc, '}');
    }

    fn setRef(*_, alloc: std.mem.Allocator, binding: BindingId, is_r: bool): !void {
        if (is_r) {
            * = try _.is_ref.insert(alloc, binding);
        }
    }
}

struct Codegen {
    files: *const Files;
    typeenv: *const TypeEnv;
    termenv: *const TermEnv;
    terms: []const TermRuleSet;

    fn generateRust(alloc: std.mem.Allocator, options: *const CodegenOptions): ![]u8 {
        let code = std.ArrayListUnmanaged(u8).empty;
        errdefer code.deinit(alloc);

        try _.generateHeader(alloc, &code, options);
        try _.generateCtxTrait(alloc, &code);
        try _.generateInternalTypes(alloc, &code);
        try _.generateInternalTermConstructors(alloc, &code, options);

        return code.toOwnedSlice(alloc);
    }

    fn generateHeader(alloc: std.mem.Allocator, code: *std.ArrayListUnmanaged(u8), options: *const CodegenOptions): !void {
        try code.appendSlice(alloc, "// GENERATED BY ISLE. DO NOT EDIT!\n");
        try code.appendSlice(alloc, "//\n");
        try code.appendSlice(alloc, "// Generated automatically from the instruction-selection DSL code in:\n");
        for (fname of _.files.file_names.items) {
            try code.appendSlice(alloc, "// - ");
            try code.appendSlice(alloc, fname);
            try code.append(alloc, '\n');
        }

        if (!options.exclude_global_allow_pragmas) {
            try code.appendSlice(alloc, "\n#![allow(dead_code, unreachable_code, unreachable_patterns)]\n");
            try code.appendSlice(alloc, "#![allow(unused_imports, unused_variables, non_snake_case, unused_mut)]\n");
            try code.appendSlice(alloc, "#![allow(irrefutable_let_patterns, unused_assignments, non_camel_case_types)]\n");
        }

        try code.appendSlice(alloc, "\nuse super::*;  // Pulls in all external types.\n");
        try code.appendSlice(alloc, "use core::marker::PhantomData;\n");
    }

    fn typeName(alloc: std.mem.Allocator, typeid: TypeId, by_ref: bool): ![]u8 {
        let sty = &_.typeenv.types.items[typeid];
        switch (sty.kind) {
            .Builtin => return unsafe { alloc.dupe(u8, sty.builtin.name()) },
            .Primitive => return unsafe { alloc.dupe(u8, _.typeenv.symName(sty.name_sym)) },
            .Enum, .Struct => {
                const name = _.typeenv.symName(sty.name_sym);
                if (by_ref) {
                    return std.fmt.allocPrint(alloc, "&{s}", .{name});
                }
                return unsafe { alloc.dupe(u8, name) };
            },
        }
    }

    fn isRefType(typeid: TypeId): bool {
        let sty = &_.typeenv.types.items[typeid];
        return sty.kind == .Enum or sty.kind == .Struct;
    }

    fn generateTraitSig(alloc: std.mem.Allocator, code: *std.ArrayListUnmanaged(u8), indent: []const u8, sig: *const ExternalSig): !void {
        let ret_tuple = std.ArrayListUnmanaged(u8).empty;
        defer ret_tuple.deinit(alloc);
        if (sig.ret_tys.items.len != 1) try ret_tuple.append(alloc, '(');
        let i: usize = 0;
        while (i < sig.ret_tys.items.len) {
            if (i > 0) try ret_tuple.appendSlice(alloc, ", ");
            const tn = try _.typeName(alloc, sig.ret_tys.items[i], false);
            defer { unsafe { alloc.free(tn); } }
            try ret_tuple.appendSlice(alloc, tn);
            i += 1;
        }
        if (sig.ret_tys.items.len != 1) try ret_tuple.append(alloc, ')');

        if (sig.ret_kind == .Iterator) {
            const line = try std.fmt.allocPrint(
                alloc,
                "{s}type {s}_returns: Default + IntoContextIter<Context = Self, Output = {s}>;\n",
                .{ indent, sig.func_name, ret_tuple.items },
            );
            defer { unsafe { alloc.free(line); } }
            try code.appendSlice(alloc, line);
        }

        let ret_ty_str: []u8 = "";
        switch (sig.ret_kind) {
            .Plain => ret_ty_str = try unsafe { alloc.dupe(u8, ret_tuple.items) },
            .Option => ret_ty_str = try std.fmt.allocPrint(alloc, "Option<{s}>", .{ret_tuple.items}),
            .Iterator => ret_ty_str = try unsafe { alloc.dupe(u8, "()") },
        }
        defer { unsafe { alloc.free(ret_ty_str); } }

        let params = std.ArrayListUnmanaged(u8).empty;
        defer params.deinit(alloc);
        i = 0;
        while (i < sig.param_tys.items.len) {
            if (i > 0) try params.appendSlice(alloc, ", ");
            const tn = try _.typeName(alloc, sig.param_tys.items[i], true);
            defer { unsafe { alloc.free(tn); } }
            const pstr = try std.fmt.allocPrint(alloc, "arg{d}: {s}", .{ i, tn });
            defer { unsafe { alloc.free(pstr); } }
            try params.appendSlice(alloc, pstr);
            i += 1;
        }
        if (sig.ret_kind == .Iterator) {
            if (params.items.len > 0) try params.appendSlice(alloc, ", ");
            const rstr = try std.fmt.allocPrint(alloc, "returns: &mut Self::{s}_returns", .{sig.func_name});
            defer { unsafe { alloc.free(rstr); } }
            try params.appendSlice(alloc, rstr);
        }

        const fn_line = try std.fmt.allocPrint(
            alloc,
            "{s}fn {s}(&mut self, {s}) -> {s};\n",
            .{ indent, sig.func_name, params.items, ret_ty_str },
        );
        defer { unsafe { alloc.free(fn_line); } }
        try code.appendSlice(alloc, fn_line);
    }

    fn generateCtxTrait(alloc: std.mem.Allocator, code: *std.ArrayListUnmanaged(u8)): !void {
        try code.appendSlice(alloc, "\n/// Context during lowering: an implementation of this trait\n");
        try code.appendSlice(alloc, "/// must be provided with all external constructors and extractors.\n");
        try code.appendSlice(alloc, "/// A mutable borrow is passed along through all lowering logic.\n");
        try code.appendSlice(alloc, "pub trait Context {\n");

        for (term of _.termenv.terms.items) {
            if (term.hasExternalExtractor()) {
                let sig_opt = try term.extractorSig(alloc, _.typeenv);
                if (sig_opt != null) {
                    defer sig_opt.?.deinit(alloc);
                    try _.generateTraitSig(alloc, code, "    ", &sig_opt.?);
                }
            }
            if (term.hasExternalConstructor()) {
                let sig_opt = try term.constructorSig(alloc, _.typeenv);
                if (sig_opt != null) {
                    defer sig_opt.?.deinit(alloc);
                    try _.generateTraitSig(alloc, code, "    ", &sig_opt.?);
                }
            }
        }
        try code.appendSlice(alloc, "}\n\n");
        try code.appendSlice(alloc, "pub trait ContextIter {\n");
        try code.appendSlice(alloc, "    type Context;\n");
        try code.appendSlice(alloc, "    type Output;\n");
        try code.appendSlice(alloc, "    fn next(&mut self, ctx: &mut Self::Context) -> Option<Self::Output>;\n");
        try code.appendSlice(alloc, "    fn size_hint(&self) -> (usize, Option<usize>) { (0, None) }\n");
        try code.appendSlice(alloc, "}\n\n");
        try code.appendSlice(alloc, "pub trait IntoContextIter {\n");
        try code.appendSlice(alloc, "    type Context;\n");
        try code.appendSlice(alloc, "    type Output;\n");
        try code.appendSlice(alloc, "    type IntoIter: ContextIter<Context = Self::Context, Output = Self::Output>;\n");
        try code.appendSlice(alloc, "    fn into_context_iter(self) -> Self::IntoIter;\n");
        try code.appendSlice(alloc, "}\n\n");
        try code.appendSlice(alloc, "pub trait Length {\n");
        try code.appendSlice(alloc, "    fn len(&self) -> usize;\n");
        try code.appendSlice(alloc, "}\n\n");
        try code.appendSlice(alloc, "impl<T> Length for alloc::vec::Vec<T> {\n");
        try code.appendSlice(alloc, "    fn len(&self) -> usize {\n");
        try code.appendSlice(alloc, "        alloc::vec::Vec::len(self)\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n\n");
        try code.appendSlice(alloc, "pub struct ContextIterWrapper<I, C> {\n");
        try code.appendSlice(alloc, "    iter: I,\n");
        try code.appendSlice(alloc, "    _ctx: core::marker::PhantomData<C>,\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<I: Default, C> Default for ContextIterWrapper<I, C> {\n");
        try code.appendSlice(alloc, "    fn default() -> Self {\n");
        try code.appendSlice(alloc, "        ContextIterWrapper {\n");
        try code.appendSlice(alloc, "            iter: I::default(),\n");
        try code.appendSlice(alloc, "            _ctx: core::marker::PhantomData\n");
        try code.appendSlice(alloc, "        }\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<I, C> core::ops::Deref for ContextIterWrapper<I, C> {\n");
        try code.appendSlice(alloc, "    type Target = I;\n");
        try code.appendSlice(alloc, "    fn deref(&self) -> &I {\n");
        try code.appendSlice(alloc, "        &self.iter\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<I, C> core::ops::DerefMut for ContextIterWrapper<I, C> {\n");
        try code.appendSlice(alloc, "    fn deref_mut(&mut self) -> &mut I {\n");
        try code.appendSlice(alloc, "        &mut self.iter\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<I: Iterator, C: Context> From<I> for ContextIterWrapper<I, C> {\n");
        try code.appendSlice(alloc, "    fn from(iter: I) -> Self {\n");
        try code.appendSlice(alloc, "        Self { iter, _ctx: core::marker::PhantomData }\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<I: Iterator, C: Context> ContextIter for ContextIterWrapper<I, C> {\n");
        try code.appendSlice(alloc, "    type Context = C;\n");
        try code.appendSlice(alloc, "    type Output = I::Item;\n");
        try code.appendSlice(alloc, "    fn next(&mut self, _ctx: &mut Self::Context) -> Option<Self::Output> {\n");
        try code.appendSlice(alloc, "        self.iter.next()\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "    fn size_hint(&self) -> (usize, Option<usize>) {\n");
        try code.appendSlice(alloc, "        self.iter.size_hint()\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<I: IntoIterator, C: Context> IntoContextIter for ContextIterWrapper<I, C> {\n");
        try code.appendSlice(alloc, "    type Context = C;\n");
        try code.appendSlice(alloc, "    type Output = I::Item;\n");
        try code.appendSlice(alloc, "    type IntoIter = ContextIterWrapper<I::IntoIter, C>;\n");
        try code.appendSlice(alloc, "    fn into_context_iter(self) -> Self::IntoIter {\n");
        try code.appendSlice(alloc, "        ContextIterWrapper {\n");
        try code.appendSlice(alloc, "            iter: self.iter.into_iter(),\n");
        try code.appendSlice(alloc, "            _ctx: core::marker::PhantomData\n");
        try code.appendSlice(alloc, "        }\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<T, E: Extend<T>, C> Extend<T> for ContextIterWrapper<E, C> {\n");
        try code.appendSlice(alloc, "    fn extend<I: IntoIterator<Item = T>>(&mut self, iter: I) {\n");
        try code.appendSlice(alloc, "        self.iter.extend(iter);\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
        try code.appendSlice(alloc, "impl<L: Length, C> Length for ContextIterWrapper<L, C> {\n");
        try code.appendSlice(alloc, "    fn len(&self) -> usize {\n");
        try code.appendSlice(alloc, "        self.iter.len()\n");
        try code.appendSlice(alloc, "    }\n");
        try code.appendSlice(alloc, "}\n");
    }

    fn generateInternalTypes(alloc: std.mem.Allocator, code: *std.ArrayListUnmanaged(u8)): !void {
        for (sty of _.typeenv.types.items) {
            if (sty.kind == .Enum and !sty.is_extern) {
                const name = _.typeenv.symName(sty.name_sym);
                const loc = try sty.pos.prettyPrintLine(alloc, _.files);
                defer { unsafe { alloc.free(loc); } }
                const hdr = try std.fmt.allocPrint(alloc, "\n/// Internal type {s}: defined at {s}.\n", .{ name, loc });
                defer { unsafe { alloc.free(hdr); } }
                try code.appendSlice(alloc, hdr);

                const debug_derive = if (sty.is_nodebug) "" else ", Debug";
                let all_unit = true;
                for (v of sty.variants.items) {
                    if (v.fields.kind != .Unit) {
                        all_unit = false;
                        break;
                    }
                }
                if (all_unit) {
                    const d = try std.fmt.allocPrint(alloc, "#[derive(Copy, Clone, PartialEq, Eq{s})]\n", .{debug_derive});
                    defer { unsafe { alloc.free(d); } }
                    try code.appendSlice(alloc, d);
                } else {
                    const d = try std.fmt.allocPrint(alloc, "#[derive(Clone{s})]\n", .{debug_derive});
                    defer { unsafe { alloc.free(d); } }
                    try code.appendSlice(alloc, d);
                }

                const eh = try std.fmt.allocPrint(alloc, "pub enum {s} {{\n", .{name});
                defer { unsafe { alloc.free(eh); } }
                try code.appendSlice(alloc, eh);

                for (v of sty.variants.items) {
                    const vname = _.typeenv.symName(v.name);
                    try code.appendSlice(alloc, "    ");
                    try code.appendSlice(alloc, vname);
                    try _.generateFields(alloc, code, &v.fields, "    ", false);
                    try code.appendSlice(alloc, ",\n");
                }
                try code.appendSlice(alloc, "}\n");
            } else if (sty.kind == .Struct and !sty.is_extern) {
                const name = _.typeenv.symName(sty.name_sym);
                const loc = try sty.pos.prettyPrintLine(alloc, _.files);
                defer { unsafe { alloc.free(loc); } }
                const hdr = try std.fmt.allocPrint(alloc, "\n/// Internal type {s}: defined at {s}.\n", .{ name, loc });
                defer { unsafe { alloc.free(hdr); } }
                try code.appendSlice(alloc, hdr);

                const debug_derive = if (sty.is_nodebug) "" else ", Debug";
                if (sty.fields.kind == .Unit) {
                    const d = try std.fmt.allocPrint(alloc, "#[derive(Copy, Clone, PartialEq, Eq{s})]\npub struct {s};\n", .{ debug_derive, name });
                    defer { unsafe { alloc.free(d); } }
                    try code.appendSlice(alloc, d);
                } else {
                    const d = try std.fmt.allocPrint(alloc, "#[derive(Clone{s})]\npub struct {s}", .{ debug_derive, name });
                    defer { unsafe { alloc.free(d); } }
                    try code.appendSlice(alloc, d);
                    try _.generateFields(alloc, code, &sty.fields, "", true);
                    if (sty.fields.kind == .Tuple) {
                        try code.append(alloc, ';');
                    }
                    try code.append(alloc, '\n');
                }
            }
        }
    }

    fn generateFields(
        alloc: std.mem.Allocator,
        code: *std.ArrayListUnmanaged(u8),
        fields: *const SemaFields,
        pad: []const u8,
        allow_pub: bool,
    ): !void {
        const pub_kw = if (allow_pub) "pub " else "";
        switch (fields.kind) {
            .Unit => {},
            .Struct => {
                try code.appendSlice(alloc, " {\n");
                for (f of fields.struct_fields.fields.items) {
                    const fname = _.typeenv.symName(f.name);
                    const tname = _.typeenv.types.items[f.ty].name(_.typeenv);
                    const line = try std.fmt.allocPrint(alloc, "{s}    {s}{s}: {s},\n", .{ pad, pub_kw, fname, tname });
                    defer { unsafe { alloc.free(line); } }
                    try code.appendSlice(alloc, line);
                }
                try code.appendSlice(alloc, pad);
                try code.append(alloc, '}');
            },
            .Tuple => {
                try code.append(alloc, '(');
                let i: usize = 0;
                while (i < fields.tuple_fields.fields.items.len) {
                    if (i > 0) try code.appendSlice(alloc, ", ");
                    const tname = _.typeenv.types.items[fields.tuple_fields.fields.items[i].ty].name(_.typeenv);
                    try code.appendSlice(alloc, pub_kw);
                    try code.appendSlice(alloc, tname);
                    i += 1;
                }
                try code.append(alloc, ')');
            },
        }
    }

    fn generateInternalTermConstructors(
        alloc: std.mem.Allocator,
        code: *std.ArrayListUnmanaged(u8),
        options: *const CodegenOptions,
    ): !void {
        for (trs of _.terms) {
            let root = try serialize(alloc, &trs.ruleset);
            defer root.deinit(alloc);

            let td = &_.termenv.terms.items[trs.term_id];
            const term_name = _.typeenv.symName(td.name);

            let ctx = BodyContext {
                out: code,
                ruleset: &trs.ruleset,
                term_name: term_name,
                emit_logging: options.emit_logging,
                split_match_arms: options.split_match_arms,
                match_arm_split_threshold: options.match_arm_split_threshold,
                iter_overflow_action: "return;",
            };
            defer ctx.deinit(alloc);

            const comment = try std.fmt.allocPrint(alloc, "\n// Generated as internal constructor for term {s}.\n", .{term_name});
            defer { unsafe { alloc.free(comment); } }
            try ctx.out.appendSlice(alloc, comment);

            let sig = (try td.constructorSig(alloc, _.typeenv)).?;
            defer sig.deinit(alloc);

            const fn_hdr = try std.fmt.allocPrint(alloc, "pub fn {s}<C: Context>(\n    ctx: &mut C,\n", .{sig.func_name});
            defer { unsafe { alloc.free(fn_hdr); } }
            try ctx.out.appendSlice(alloc, fn_hdr);

            let i: usize = 0;
            while (i < sig.param_tys.items.len) {
                const pty = sig.param_tys.items[i];
                const is_ref = _.isRefType(pty);
                const tname = _.typeenv.types.items[pty].name(_.typeenv);
                const arg_line = try std.fmt.allocPrint(alloc, "    arg{d}: {s}{s},\n", .{
                    i,
                    if (is_ref) "&" else "",
                    tname,
                });
                defer { unsafe { alloc.free(arg_line); } }
                try ctx.out.appendSlice(alloc, arg_line);

                const probe = Binding { kind: BindingKind.Argument, index: @intCast(i) };
                if (bid := ctx.ruleset.findBinding(&probe)) {
                    try ctx.setRef(alloc, bid, is_ref);
                }
                i += 1;
            }

            const ret_name = _.typeenv.types.items[sig.ret_tys.items[0]].name(_.typeenv);
            if (sig.ret_kind == .Iterator) {
                const rline = try std.fmt.allocPrint(alloc, "    returns: &mut (impl Extend<{s}> + Length),\n", .{ret_name});
                defer { unsafe { alloc.free(rline); } }
                try ctx.out.appendSlice(alloc, rline);
            }

            switch (sig.ret_kind) {
                .Iterator => try ctx.out.appendSlice(alloc, ") -> ()"),
                .Option => {
                    const r = try std.fmt.allocPrint(alloc, ") -> Option<{s}>", .{ret_name});
                    defer { unsafe { alloc.free(r); } }
                    try ctx.out.appendSlice(alloc, r);
                },
                .Plain => {
                    const r = try std.fmt.allocPrint(alloc, ") -> {s}", .{ret_name});
                    defer { unsafe { alloc.free(r); } }
                    try ctx.out.appendSlice(alloc, r);
                },
            }

            let last_expr: []u8 = "";
            let owns_last = false;
            const has_fallback = root.steps.items.len > 0 and root.steps.items[root.steps.items.len - 1].check.kind == .Return;
            if (!has_fallback) {
                switch (sig.ret_kind) {
                    .Iterator => {},
                    .Option => {
                        last_expr = try unsafe { alloc.dupe(u8, "None") };
                        owns_last = true;
                    },
                    .Plain => {
                        const loc = try td.decl_pos.prettyPrintLine(alloc, _.files);
                        defer { unsafe { alloc.free(loc); } }
                        last_expr = try std.fmt.allocPrint(
                            alloc,
                            "unreachable!(\"no rule matched for term {{}} at {{}}; should it be partial?\", \"{s}\", \"{s}\")",
                            .{ term_name, loc },
                        );
                        owns_last = true;
                    },
                }
            }
            defer if (owns_last) unsafe { alloc.free(last_expr); }

            const scope = try ctx.enterScope(alloc);
            try ctx.beginBlock(alloc);
            try _.emitBlockContents(alloc, &ctx, &root, sig.ret_kind, last_expr, scope);
        }
    }

    fn emitBlockContents(
        alloc: std.mem.Allocator,
        ctx: *BodyContext,
        block: *const Block,
        ret_kind: ReturnKind,
        last_line: []const u8,
        saved_scope: StableSet<BindingId>,
    ): !void {
        for (step of block.steps.items) {
            for (expr of step.bind_order.items) {
                const b = &ctx.ruleset.bindings.items[expr];
                let iter_ty: ([]u8)? = null;
                if (b.kind == .Extractor) {
                    let td = &_.termenv.terms.items[b.term];
                    let sig_opt = try td.extractorSig(alloc, _.typeenv);
                    if (sig_opt != null) {
                        defer sig_opt.?.deinit(alloc);
                        if (sig_opt.?.ret_kind == .Iterator) {
                            if (td.hasExternalExtractor()) {
                                iter_ty = try std.fmt.allocPrint(alloc, "C::{s}_returns", .{sig_opt.?.func_name});
                            } else {
                                iter_ty = try unsafe { alloc.dupe(u8, "ContextIterWrapper::<ConstructorVec<_>, _>") };
                            }
                        }
                    }
                } else if (b.kind == .Constructor) {
                    let td = &_.termenv.terms.items[b.term];
                    let sig_opt = try td.constructorSig(alloc, _.typeenv);
                    if (sig_opt != null) {
                        defer sig_opt.?.deinit(alloc);
                        if (sig_opt.?.ret_kind == .Iterator) {
                            if (td.hasExternalConstructor()) {
                                iter_ty = try std.fmt.allocPrint(alloc, "C::{s}_returns", .{sig_opt.?.func_name});
                            } else {
                                iter_ty = try unsafe { alloc.dupe(u8, "ContextIterWrapper::<ConstructorVec<_>, _>") };
                            }
                        }
                    }
                }

                if (ty_str := iter_ty) {
                    defer { unsafe { alloc.free(ty_str); } }
                    const decl = try std.fmt.allocPrint(alloc, "{s}let mut v{d} = {s}::default();\n{s}", .{
                        ctx.indent.items,
                        expr,
                        ty_str,
                        ctx.indent.items,
                    });
                    defer { unsafe { alloc.free(decl); } }
                    try ctx.out.appendSlice(alloc, decl);
                } else {
                    const decl = try std.fmt.allocPrint(alloc, "{s}let v{d} = ", .{ ctx.indent.items, expr });
                    defer { unsafe { alloc.free(decl); } }
                    try ctx.out.appendSlice(alloc, decl);
                }
                try _.emitExpr(alloc, ctx, expr);
                try ctx.out.appendSlice(alloc, ";\n");
                * = try ctx.is_bound.insert(alloc, expr);
            }

            switch (step.check.kind) {
                .Match => {
                    const source = step.check.primary_id;
                    const arms = step.check.arms.items;
                    if (arms.len == 1) {
                        const arm = &arms[0];
                        const scope = try ctx.enterScope(alloc);
                        switch (arm.constraint.kind) {
                            .ConstBool, .ConstInt, .ConstPrim => {
                                try ctx.out.appendSlice(alloc, ctx.indent.items);
                                try ctx.out.appendSlice(alloc, "if ");
                                try _.emitExpr(alloc, ctx, source);
                                try ctx.out.appendSlice(alloc, " == ");
                                try _.emitConstraint(alloc, ctx, source, arm);
                            },
                            .Variant, .Struct, .Some => {
                                try ctx.out.appendSlice(alloc, ctx.indent.items);
                                try ctx.out.appendSlice(alloc, "if let ");
                                try _.emitConstraint(alloc, ctx, source, arm);
                                try ctx.out.appendSlice(alloc, " = ");
                                try _.emitSource(alloc, ctx, source, arm.constraint);
                            },
                        }
                        try ctx.beginBlock(alloc);
                        try _.emitBlockContents(alloc, ctx, &arm.body, ret_kind, "", scope);
                    } else if (arms.len > 1) {
                        const match_scope = try ctx.enterScope(alloc);
                        try ctx.out.appendSlice(alloc, ctx.indent.items);
                        try ctx.out.appendSlice(alloc, "match ");
                        try _.emitSource(alloc, ctx, source, arms[0].constraint);
                        try ctx.beginBlock(alloc);

                        for (arm of arms) {
                            const arm_scope = try ctx.enterScope(alloc);
                            try ctx.out.appendSlice(alloc, ctx.indent.items);
                            try _.emitConstraint(alloc, ctx, source, &arm);
                            try ctx.out.appendSlice(alloc, " =>");
                            try ctx.beginBlock(alloc);

                            const thresh = ctx.match_arm_split_threshold orelse DEFAULT_MATCH_ARM_BODY_CLOSURE_THRESHOLD;
                            if (ctx.split_match_arms and ret_kind == .Iterator and blockWeight(&arm.body) > thresh) {
                                const cid = ctx.match_split;
                                ctx.match_split += 1;
                                try ctx.out.appendSlice(alloc, ctx.indent.items);
                                try ctx.out.appendSlice(alloc, "if (|| -> bool");
                                try ctx.beginBlock(alloc);

                                const old_act = ctx.iter_overflow_action;
                                ctx.iter_overflow_action = "return true;";
                                const cscope = try ctx.enterScope(alloc);
                                try _.emitBlockContents(alloc, ctx, &arm.body, ret_kind, "false", cscope);
                                ctx.iter_overflow_action = old_act;

                                const tail = try std.fmt.allocPrint(alloc, "{s})() {{ {s} }} // __isle_arm_{d}\n", .{
                                    ctx.indent.items,
                                    ctx.iter_overflow_action,
                                    cid,
                                });
                                defer { unsafe { alloc.free(tail); } }
                                try ctx.out.appendSlice(alloc, tail);
                                try ctx.endBlock(alloc, "", arm_scope);
                            } else {
                                try _.emitBlockContents(alloc, ctx, &arm.body, ret_kind, "", arm_scope);
                            }
                        }

                        try ctx.endBlock(alloc, "_ => {}", match_scope);
                    }
                },
                .Equal => {
                    const scope = try ctx.enterScope(alloc);
                    try ctx.out.appendSlice(alloc, ctx.indent.items);
                    try ctx.out.appendSlice(alloc, "if ");
                    try _.emitExpr(alloc, ctx, step.check.primary_id);
                    try ctx.out.appendSlice(alloc, " == ");
                    try _.emitExpr(alloc, ctx, step.check.secondary_id);
                    try ctx.beginBlock(alloc);
                    try _.emitBlockContents(alloc, ctx, &step.check.body, ret_kind, "", scope);
                },
                .Loop => {
                    const result = step.check.primary_id;
                    const src = ctx.ruleset.bindings.items[result].source;
                    const scope = try ctx.enterScope(alloc);
                    const l1 = try std.fmt.allocPrint(alloc, "{s}let mut v{d} = v{d}.into_context_iter();\n{s}while let Some(v{d}) = v{d}.next(ctx)", .{
                        ctx.indent.items,
                        src,
                        src,
                        ctx.indent.items,
                        result,
                        src,
                    });
                    defer { unsafe { alloc.free(l1); } }
                    try ctx.out.appendSlice(alloc, l1);
                    * = try ctx.is_bound.insert(alloc, result);
                    try ctx.beginBlock(alloc);
                    try _.emitBlockContents(alloc, ctx, &step.check.body, ret_kind, "", scope);
                },
                .Return => {
                    const loc = try step.check.pos.prettyPrintLine(alloc, _.files);
                    defer { unsafe { alloc.free(loc); } }
                    const rcomm = try std.fmt.allocPrint(alloc, "{s}// Rule at {s}.\n", .{ ctx.indent.items, loc });
                    defer { unsafe { alloc.free(rcomm); } }
                    try ctx.out.appendSlice(alloc, rcomm);

                    if (ctx.emit_logging) {
                        const log_line = try std.fmt.allocPrint(alloc, "{s}log::debug!(\"ISLE {{}} {{}}\", \"{s}\", \"{s}\");\n", .{
                            ctx.indent.items,
                            ctx.term_name,
                            loc,
                        });
                        defer { unsafe { alloc.free(log_line); } }
                        try ctx.out.appendSlice(alloc, log_line);
                    }

                    try ctx.out.appendSlice(alloc, ctx.indent.items);
                    if (ret_kind == .Iterator) {
                        try ctx.out.appendSlice(alloc, "returns.extend(Some(");
                    } else {
                        try ctx.out.appendSlice(alloc, "return ");
                    }
                    try _.emitExpr(alloc, ctx, step.check.primary_id);
                    if (ctx.is_ref.contains(step.check.primary_id)) {
                        try ctx.out.appendSlice(alloc, ".clone()");
                    }
                    if (ret_kind == .Iterator) {
                        const ov = try std.fmt.allocPrint(alloc, "));\n{s}if returns.len() >= MAX_ISLE_RETURNS {{ {s} }}\n", .{
                            ctx.indent.items,
                            ctx.iter_overflow_action,
                        });
                        defer { unsafe { alloc.free(ov); } }
                        try ctx.out.appendSlice(alloc, ov);
                    } else {
                        try ctx.out.appendSlice(alloc, ";\n");
                    }
                },
            }
        }
        try ctx.endBlock(alloc, last_line, saved_scope);
    }

    fn emitCall(
        alloc: std.mem.Allocator,
        ctx: *BodyContext,
        result: BindingId,
        parameters: []const BindingId,
        sig: *const ExternalSig,
    ): !void {
        if (sig.ret_tys.items.len == 1 and _.isRefType(sig.ret_tys.items[0])) {
            try ctx.setRef(alloc, result, true);
            try ctx.out.append(alloc, '&');
        }
        try ctx.out.appendSlice(alloc, sig.full_name);
        try ctx.out.appendSlice(alloc, "(ctx");

        const n = @min(parameters.len, sig.param_tys.items.len);
        let i: usize = 0;
        while (i < n) {
            const p = parameters[i];
            const arg_is_ref = _.isRefType(sig.param_tys.items[i]);
            const p_is_ref = ctx.is_ref.contains(p);
            try ctx.out.appendSlice(alloc, ", ");
            if (arg_is_ref and !p_is_ref) try ctx.out.append(alloc, '&');
            try _.emitExpr(alloc, ctx, p);
            if (!arg_is_ref and p_is_ref) try ctx.out.appendSlice(alloc, ".clone()");
            i += 1;
        }
        if (sig.ret_kind == .Iterator) {
            const ret_arg = try std.fmt.allocPrint(alloc, ", &mut v{d}", .{result});
            defer { unsafe { alloc.free(ret_arg); } }
            try ctx.out.appendSlice(alloc, ret_arg);
        }
        try ctx.out.append(alloc, ')');
    }

    fn emitConstructFields(
        alloc: std.mem.Allocator,
        ctx: *BodyContext,
        field_bindings: []const BindingId,
        fields: *const SemaFields,
    ): !void {
        if (field_bindings.len == 0) return;
        try ctx.beginBlock(alloc);
        let i: usize = 0;
        while (i < field_bindings.len) {
            const val = field_bindings[i];
            try ctx.out.appendSlice(alloc, ctx.indent.items);
            if (fields.kind == .Struct) {
                const fname = _.typeenv.symName(fields.struct_fields.fields.items[i].name);
                try ctx.out.appendSlice(alloc, fname);
            } else {
                const idx_str = try std.fmt.allocPrint(alloc, "{d}", .{i});
                defer { unsafe { alloc.free(idx_str); } }
                try ctx.out.appendSlice(alloc, idx_str);
            }
            try ctx.out.appendSlice(alloc, ": ");
            try _.emitExpr(alloc, ctx, val);
            if (ctx.is_ref.contains(val)) {
                try ctx.out.appendSlice(alloc, ".clone()");
            }
            try ctx.out.appendSlice(alloc, ",\n");
            i += 1;
        }
        try ctx.endBlockWithoutNewline(alloc);
    }

    fn emitExpr(alloc: std.mem.Allocator, ctx: *BodyContext, result: BindingId): !void {
        if (ctx.is_bound.contains(result)) {
            const v = try std.fmt.allocPrint(alloc, "v{d}", .{result});
            defer { unsafe { alloc.free(v); } }
            try ctx.out.appendSlice(alloc, v);
            return;
        }
        const b = &ctx.ruleset.bindings.items[result];
        switch (b.kind) {
            .ConstBool => try ctx.out.appendSlice(alloc, if (b.bool_val) "true" else "false"),
            .ConstInt => try _.emitInt(alloc, ctx, b.int_val, b.ty),
            .ConstPrim => try ctx.out.appendSlice(alloc, _.typeenv.symName(b.sym_val)),
            .Argument => {
                const a = try std.fmt.allocPrint(alloc, "arg{d}", .{b.index});
                defer { unsafe { alloc.free(a); } }
                try ctx.out.appendSlice(alloc, a);
            },
            .Extractor => {
                let td = &_.termenv.terms.items[b.term];
                let sig = (try td.extractorSig(alloc, _.typeenv)).?;
                defer sig.deinit(alloc);
                let one_param: [1]BindingId = .{b.source};
                try _.emitCall(alloc, ctx, result, &one_param, &sig);
            },
            .Constructor => {
                let td = &_.termenv.terms.items[b.term];
                let sig = (try td.constructorSig(alloc, _.typeenv)).?;
                defer sig.deinit(alloc);
                try _.emitCall(alloc, ctx, result, b.params.items, &sig);
            },
            .MakeVariant => {
                let sty = &_.typeenv.types.items[b.ty];
                const v = &sty.variants.items[b.variant];
                try ctx.out.appendSlice(alloc, _.typeenv.symName(sty.name_sym));
                try ctx.out.appendSlice(alloc, "::");
                try ctx.out.appendSlice(alloc, _.typeenv.symName(v.name));
                try _.emitConstructFields(alloc, ctx, b.params.items, &v.fields);
            },
            .MakeStruct => {
                let sty = &_.typeenv.types.items[b.ty];
                try ctx.out.appendSlice(alloc, _.typeenv.symName(sty.name_sym));
                try _.emitConstructFields(alloc, ctx, b.params.items, &sty.fields);
            },
            .MakeSome => {
                try ctx.out.appendSlice(alloc, "Some(");
                try _.emitExpr(alloc, ctx, b.source);
                try ctx.out.append(alloc, ')');
            },
            .MatchSome => {
                try _.emitExpr(alloc, ctx, b.source);
                if (ctx.is_ref.contains(b.source)) {
                    try ctx.out.appendSlice(alloc, ".as_ref()?");
                } else {
                    try ctx.out.append(alloc, '?');
                }
            },
            .MatchTuple => {
                try _.emitExpr(alloc, ctx, b.source);
                const f = try std.fmt.allocPrint(alloc, ".{d}", .{b.index});
                defer { unsafe { alloc.free(f); } }
                try ctx.out.appendSlice(alloc, f);
            },
            .MatchVariant, .ExtractStruct => {
                try _.emitExpr(alloc, ctx, b.source);
                const f = try std.fmt.allocPrint(alloc, ".{d} /*FIXME*/", .{b.index});
                defer { unsafe { alloc.free(f); } }
                try ctx.out.appendSlice(alloc, f);
            },
            .Iterator => {
                try _.emitExpr(alloc, ctx, b.source);
                try ctx.out.appendSlice(alloc, ".next() /*FIXME*/");
            },
        }
    }

    fn emitSource(alloc: std.mem.Allocator, ctx: *BodyContext, source: BindingId, constraint: Constraint): !void {
        if (constraint.kind == .Variant or constraint.kind == .Struct) {
            if (!ctx.is_ref.contains(source)) {
                try ctx.out.append(alloc, '&');
            }
        }
        try _.emitExpr(alloc, ctx, source);
    }

    fn emitConstraint(alloc: std.mem.Allocator, ctx: *BodyContext, source: BindingId, arm: *const MatchArm): !void {
        for (opt_b of arm.bindings.items) {
            if (b := opt_b) {
                * = try ctx.is_bound.insert(alloc, b);
            }
        }
        switch (arm.constraint.kind) {
            .ConstBool => try ctx.out.appendSlice(alloc, if (arm.constraint.bool_val) "true" else "false"),
            .ConstInt => try _.emitInt(alloc, ctx, arm.constraint.int_val, arm.constraint.ty),
            .ConstPrim => try ctx.out.appendSlice(alloc, _.typeenv.symName(arm.constraint.prim_val)),
            .Variant => {
                let sty = &_.typeenv.types.items[arm.constraint.ty];
                const v = &sty.variants.items[arm.constraint.variant];
                try ctx.out.append(alloc, '&');
                try ctx.out.appendSlice(alloc, _.typeenv.symName(sty.name_sym));
                try ctx.out.appendSlice(alloc, "::");
                try ctx.out.appendSlice(alloc, _.typeenv.symName(v.name));
                try _.emitMatchFields(alloc, ctx, arm.bindings.items, &v.fields);
            },
            .Struct => {
                let sty = &_.typeenv.types.items[arm.constraint.ty];
                try ctx.out.append(alloc, '&');
                try ctx.out.appendSlice(alloc, _.typeenv.symName(sty.name_sym));
                try _.emitMatchFields(alloc, ctx, arm.bindings.items, &sty.fields);
            },
            .Some => {
                try ctx.out.appendSlice(alloc, "Some(");
                if (arm.bindings.items.len > 0) {
                    if (b := arm.bindings.items[0]) {
                        try ctx.setRef(alloc, b, ctx.is_ref.contains(source));
                        const v = try std.fmt.allocPrint(alloc, "v{d}", .{b});
                        defer { unsafe { alloc.free(v); } }
                        try ctx.out.appendSlice(alloc, v);
                    } else {
                        try ctx.out.append(alloc, '_');
                    }
                } else {
                    try ctx.out.append(alloc, '_');
                }
                try ctx.out.append(alloc, ')');
            },
        }
    }

    fn emitMatchFields(
        alloc: std.mem.Allocator,
        ctx: *BodyContext,
        bindings: []const BindingId?,
        fields: *const SemaFields,
    ): !void {
        if (bindings.len == 0) return;
        try ctx.beginBlock(alloc);
        let skipped = false;
        let i: usize = 0;
        while (i < bindings.len) {
            if (b := bindings[i]) {
                try ctx.out.appendSlice(alloc, ctx.indent.items);
                let field_ty: usize = 0;
                if (fields.kind == .Struct) {
                    const f = fields.struct_fields.fields.items[i];
                    try ctx.out.appendSlice(alloc, _.typeenv.symName(f.name));
                    field_ty = f.ty;
                } else {
                    const idx_str = try std.fmt.allocPrint(alloc, "{d}", .{i});
                    defer { unsafe { alloc.free(idx_str); } }
                    try ctx.out.appendSlice(alloc, idx_str);
                    field_ty = fields.tuple_fields.fields.items[i].ty;
                }
                try ctx.out.appendSlice(alloc, ": ");
                if (_.isRefType(field_ty)) {
                    try ctx.setRef(alloc, b, true);
                    try ctx.out.appendSlice(alloc, "ref ");
                }
                const v = try std.fmt.allocPrint(alloc, "v{d},\n", .{b});
                defer { unsafe { alloc.free(v); } }
                try ctx.out.appendSlice(alloc, v);
            } else {
                skipped = true;
            }
            i += 1;
        }
        if (skipped) {
            try ctx.out.appendSlice(alloc, ctx.indent.items);
            try ctx.out.appendSlice(alloc, "..\n");
        }
        try ctx.endBlockWithoutNewline(alloc);
    }

    fn emitInt(alloc: std.mem.Allocator, ctx: *BodyContext, val: i128, ty: TypeId): !void {
        let sty = &_.typeenv.types.items[ty];
        if (sty.kind == .Builtin and sty.builtin.kind == .Int) {
            const lit = try rustIntLiteral(alloc, sty.builtin.int_ty, val);
            defer { unsafe { alloc.free(lit); } }
            try ctx.out.appendSlice(alloc, lit);
        } else {
            const bits: u128 = @bitCast(val);
            const lit = try std.fmt.allocPrint(alloc, "0x{x}", .{bits});
            defer { unsafe { alloc.free(lit); } }
            try ctx.out.appendSlice(alloc, lit);
        }
    }
}

/// Compute the heuristic weight of a `Block` for match-arm closure splitting.
pub fn blockWeight(block: *const Block): usize {
    let total: usize = 0;
    for (step of block.steps.items) {
        total += 1;
        switch (step.check.kind) {
            .Match => {
                for (arm of step.check.arms.items) {
                    total += blockWeight(&arm.body);
                }
            },
            .Equal, .Loop => total += blockWeight(&step.check.body),
            .Return => {},
        }
    }
    return total;
}
