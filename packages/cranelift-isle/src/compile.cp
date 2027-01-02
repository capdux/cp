// End-to-end compilation pipeline: Lex -> Parse -> Sema -> Overlap -> Recursion -> Codegen.
// Ported from `crates.io/cranelift-isle@0.138.1/src/compile.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Files, NamedSource } from "./files.cp";
import { IsleError, Errors } from "./error.cp";
import { Lexer } from "./lexer.cp";
import { Def, deinitDefs } from "./ast.cp";
import { parse } from "./parser.cp";
import { TypeEnv } from "./sema_types.cp";
import { TermEnv } from "./sema.cp";
import { check as overlapCheck } from "./overlap.cp";
import { check as recursionCheck } from "./recursion.cp";
import { CodegenOptions, codegen } from "./codegen.cp";

/// Result of compiling ISLE source(s) to Rust code.
pub struct CompileResult {
    pub ok: bool = true;
    pub code: ([]u8)? = null;
    pub errors: Errors = Errors.empty();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (c := _.code) {
            unsafe { alloc.free(c); }
            _.code = null;
        }
        _.errors.deinit(alloc);
    }

    pub fn codeSlice(): []const u8 {
        return _.code orelse "";
    }
}

/// Compile the given AST definitions into Rust source code.
pub fn compile(
    alloc: std.mem.Allocator,
    files: *const Files,
    defs: []const Def,
    options: *const CodegenOptions,
): !CompileResult {
    let ty_res = try TypeEnv.fromAst(alloc, defs);
    defer ty_res.deinit(alloc);
    if (!ty_res.ok) {
        let errs = Errors.new(files);
        errs.errors = ty_res.errors;
        ty_res.errors = ManagedVec<IsleError>.init(alloc);
        return CompileResult { ok: false, code: null, errors: errs };
    }

    let term_res = try TermEnv.fromAst(alloc, &ty_res.tyenv, defs, true);
    defer term_res.deinit(alloc);
    if (!term_res.ok) {
        let errs = Errors.new(files);
        errs.errors = term_res.errors;
        term_res.errors = ManagedVec<IsleError>.init(alloc);
        return CompileResult { ok: false, code: null, errors: errs };
    }

    let ov_res = try overlapCheck(alloc, &term_res.termenv);
    defer ov_res.deinit(alloc);
    if (ov_res.errors.items.len > 0) {
        let errs = Errors.new(files);
        errs.errors = ov_res.errors;
        ov_res.errors = ManagedVec<IsleError>.init(alloc);
        return CompileResult { ok: false, code: null, errors: errs };
    }

    let rec_errs = try recursionCheck(alloc, ov_res.terms.items, &term_res.termenv);
    if (rec_errs.items.len > 0) {
        let errs = Errors.new(files);
        errs.errors = rec_errs;
        return CompileResult { ok: false, code: null, errors: errs };
    }
    rec_errs.deinit();

    const out = try codegen(alloc, files, &ty_res.tyenv, &term_res.termenv, ov_res.terms.items, options);
    return CompileResult {
        ok: true,
        code: out,
        errors: Errors.empty(),
    };
}

/// Compile a slice of in-memory `(name, contents)` ISLE sources into Rust code.
pub fn compileSources(
    alloc: std.mem.Allocator,
    sources: []const NamedSource,
    options: *const CodegenOptions,
): !CompileResult {
    let files = try Files.fromNamesAndContents(alloc, sources);
    defer files.deinit(alloc);

    let defs = ManagedVec<Def>.init(alloc);
    defer deinitDefs(alloc, &defs);

    let file_idx: usize = 0;
    while (file_idx < files.file_texts.items.len) {
        const src = files.file_texts.items[file_idx];
        const lex_init = try Lexer.init(alloc, file_idx, src);
        if (!lex_init.ok) {
            let errs = Errors.new(null);
            if (e := lex_init.err) {
                try errs.push(alloc, e);
            }
            return CompileResult { ok: false, code: null, errors: errs };
        }
        let parse_res = try parse(alloc, lex_init.lexer.?);
        if (!parse_res.ok) {
            let errs = Errors.new(null);
            if (e := parse_res.err) {
                try errs.push(alloc, e);
                parse_res.err = null;
            }
            parse_res.deinit(alloc);
            return CompileResult { ok: false, code: null, errors: errs };
        }
        for (d of parse_res.defs.items) {
            try defs.push(d);
        }
        parse_res.defs.clearRetainingCapacity();
        parse_res.deinit(alloc);
        file_idx += 1;
    }

    let res = try compile(alloc, &files, defs.items, options);
    // Detach dangling pointer to stack-local `files` before returning.
    res.errors.files = null;
    return res;
}

/// Compile ISLE files from disk paths into Rust source code.
pub fn fromFiles(
    alloc: std.mem.Allocator,
    paths: []const []const u8,
    options: *const CodegenOptions,
): !CompileResult {
    let files = Files.fromPaths(alloc, paths, options.prefixes) catch {
        const errs = try Errors.fromIo(alloc, "cannot read input ISLE file", "I/O error");
        return CompileResult { ok: false, code: null, errors: errs };
    };
    defer files.deinit(alloc);

    let defs = ManagedVec<Def>.init(alloc);
    defer deinitDefs(alloc, &defs);

    let file_idx: usize = 0;
    while (file_idx < files.file_texts.items.len) {
        const src = files.file_texts.items[file_idx];
        const lex_init = try Lexer.init(alloc, file_idx, src);
        if (!lex_init.ok) {
            let errs = Errors.new(null);
            if (e := lex_init.err) {
                try errs.push(alloc, e);
            }
            return CompileResult { ok: false, code: null, errors: errs };
        }
        let parse_res = try parse(alloc, lex_init.lexer.?);
        if (!parse_res.ok) {
            let errs = Errors.new(null);
            if (e := parse_res.err) {
                try errs.push(alloc, e);
                parse_res.err = null;
            }
            parse_res.deinit(alloc);
            return CompileResult { ok: false, code: null, errors: errs };
        }
        for (d of parse_res.defs.items) {
            try defs.push(d);
        }
        parse_res.defs.clearRetainingCapacity();
        parse_res.deinit(alloc);
        file_idx += 1;
    }

    let res = try compile(alloc, &files, defs.items, options);
    res.errors.files = null;
    return res;
}
