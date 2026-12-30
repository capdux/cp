// cpc_cp/src/modular_pool.cp
// Shared-pool multi-module AST loader (`parseModuleIntoPool`) & `ParsedModuleCache`.
// Relocates source-backed `StrRef`s into `AstPool.string_pool` (`in_pool = true`)
// so multiple modules share one `AstPool` with zero cross-file pointer dangling
// while preserving original byte `Span`s for diagnostics & source maps.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "./span.cp";
import { StrSlice, DiagnosticBag } from "./diagnostic.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits } from "./limits.cp";
import {
    StrRef, IdRange, Ident, Module, Decl, TypeNode, ErrorType, ArraySize,
    RangeBound, Pattern, Lit, Expr, GenericParam, MetaArg,
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import { readFileOwned } from "./resolver.cp";

struct AstPoolSnap {
    strings: usize = 0,
    idents: usize = 0,
    imports: usize = 0,
    import_specs: usize = 0,
    exports: usize = 0,
    export_specs: usize = 0,
    decls: usize = 0,
    funcs: usize = 0,
    classes: usize = 0,
    traits: usize = 0,
    impls: usize = 0,
    enums: usize = 0,
    enum_variants: usize = 0,
    interfaces: usize = 0,
    error_sets: usize = 0,
    meta_defs: usize = 0,
    meta_params: usize = 0,
    meta_items: usize = 0,
    meta_args: usize = 0,
    dec_defs: usize = 0,
    macro_defs: usize = 0,
    type_aliases: usize = 0,
    fuzz_decls: usize = 0,
    container_tests: usize = 0,
    generic_params: usize = 0,
    params: usize = 0,
    fields: usize = 0,
    method_sigs: usize = 0,
    if_stmts: usize = 0,
    while_stmts: usize = 0,
    for_stmts: usize = 0,
    try_catches: usize = 0,
    patterns: usize = 0,
    enum_patterns: usize = 0,
    object_pat_props: usize = 0,
    range_patterns: usize = 0,
    types: usize = 0,
    exprs: usize = 0,
    member_exprs: usize = 0,
    match_arms: usize = 0,
    if_exprs: usize = 0,
    enum_inits: usize = 0,
    enum_init_fields: usize = 0,
    object_fields: usize = 0,
    catch_exprs: usize = 0,
    downcast_exprs: usize = 0,
    labeled_continues: usize = 0,
    labeled_breaks: usize = 0,
    labeled_blocks: usize = 0,
}

fn takeSnap(pool: &AstPool): AstPoolSnap {
    return AstPoolSnap{
        strings: pool.strings.len,
        idents: pool.idents.len,
        imports: pool.imports.len,
        import_specs: pool.import_specs.len,
        exports: pool.exports.len,
        export_specs: pool.export_specs.len,
        decls: pool.decls.len,
        funcs: pool.funcs.len,
        classes: pool.classes.len,
        traits: pool.traits.len,
        impls: pool.impls.len,
        enums: pool.enums.len,
        enum_variants: pool.enum_variants.len,
        interfaces: pool.interfaces.len,
        error_sets: pool.error_sets.len,
        meta_defs: pool.meta_defs.len,
        meta_params: pool.meta_params.len,
        meta_items: pool.meta_items.len,
        meta_args: pool.meta_args.len,
        dec_defs: pool.dec_defs.len,
        macro_defs: pool.macro_defs.len,
        type_aliases: pool.type_aliases.len,
        fuzz_decls: pool.fuzz_decls.len,
        container_tests: pool.container_tests.len,
        generic_params: pool.generic_params.len,
        params: pool.params.len,
        fields: pool.fields.len,
        method_sigs: pool.method_sigs.len,
        if_stmts: pool.if_stmts.len,
        while_stmts: pool.while_stmts.len,
        for_stmts: pool.for_stmts.len,
        try_catches: pool.try_catches.len,
        patterns: pool.patterns.len,
        enum_patterns: pool.enum_patterns.len,
        object_pat_props: pool.object_pat_props.len,
        range_patterns: pool.range_patterns.len,
        types: pool.types.len,
        exprs: pool.exprs.len,
        member_exprs: pool.member_exprs.len,
        match_arms: pool.match_arms.len,
        if_exprs: pool.if_exprs.len,
        enum_inits: pool.enum_inits.len,
        enum_init_fields: pool.enum_init_fields.len,
        object_fields: pool.object_fields.len,
        catch_exprs: pool.catch_exprs.len,
        downcast_exprs: pool.downcast_exprs.len,
        labeled_continues: pool.labeled_continues.len,
        labeled_breaks: pool.labeled_breaks.len,
        labeled_blocks: pool.labeled_blocks.len,
    };
}

fn relStr(s: StrRef, base: u32): StrRef {
    if (s.len == 0 || s.in_pool) return s;
    return StrRef{ start: s.start + base, len: s.len, in_pool: true };
}

fn relOptStr(s_opt: StrRef?, base: u32): StrRef? {
    if (s := s_opt) return relStr(s, base);
    return null;
}

fn relId(id: Ident, base: u32): Ident {
    return Ident{ span: id.span, sym: relStr(id.sym, base) };
}

fn relOptId(id_opt: Ident?, base: u32): Ident? {
    if (id := id_opt) return relId(id, base);
    return null;
}

fn relRangeBound(b: RangeBound, base: u32): RangeBound {
    return switch (b) {
        .Ident => |id| RangeBound{ Ident: relId(id, base) },
        .NegIdent => |id| RangeBound{ NegIdent: relId(id, base) },
        else => b,
    };
}

fn relErrorType(et: ErrorType, base: u32): ErrorType {
    return switch (et) {
        .Named => |id| ErrorType{ Named: relId(id, base) },
        .BoxDyn => |id| ErrorType{ BoxDyn: relId(id, base) },
        else => et,
    };
}

fn relocateSourceStrRefs(pool: *AstPool, snap: AstPoolSnap, base: u32) {
    let i = snap.strings;
    while (i < pool.strings.len) : (i += 1) { pool.strings.items[i] = relStr(pool.strings.items[i], base); }
    i = snap.idents;
    while (i < pool.idents.len) : (i += 1) { pool.idents.items[i] = relId(pool.idents.items[i], base); }
    i = snap.imports;
    while (i < pool.imports.len) : (i += 1) {
        pool.imports.items[i].default_specifier = relOptId(pool.imports.items[i].default_specifier, base);
        pool.imports.items[i].source = relStr(pool.imports.items[i].source, base);
    }
    i = snap.import_specs;
    while (i < pool.import_specs.len) : (i += 1) {
        pool.import_specs.items[i].imported = relId(pool.import_specs.items[i].imported, base);
        pool.import_specs.items[i].local = relId(pool.import_specs.items[i].local, base);
    }
    i = snap.exports;
    while (i < pool.exports.len) : (i += 1) {
        pool.exports.items[i].source = relOptStr(pool.exports.items[i].source, base);
    }
    i = snap.export_specs;
    while (i < pool.export_specs.len) : (i += 1) {
        pool.export_specs.items[i].local = relId(pool.export_specs.items[i].local, base);
        pool.export_specs.items[i].exported = relId(pool.export_specs.items[i].exported, base);
    }
    i = snap.decls;
    while (i < pool.decls.len) : (i += 1) {
        switch (pool.decls.items[i]) {
            .CInclude => |ci| {
                let nc = ci;
                nc.header = relStr(nc.header, base);
                pool.decls.items[i] = Decl{ CInclude: nc };
            },
            else => {},
        }
    }
    i = snap.funcs;
    while (i < pool.funcs.len) : (i += 1) { pool.funcs.items[i].ident = relId(pool.funcs.items[i].ident, base); }
    i = snap.classes;
    while (i < pool.classes.len) : (i += 1) {
        pool.classes.items[i].ident = relId(pool.classes.items[i].ident, base);
        pool.classes.items[i].extends = relOptId(pool.classes.items[i].extends, base);
    }
    i = snap.traits;
    while (i < pool.traits.len) : (i += 1) { pool.traits.items[i].ident = relId(pool.traits.items[i].ident, base); }
    i = snap.impls;
    while (i < pool.impls.len) : (i += 1) {
        pool.impls.items[i].trait_name = relId(pool.impls.items[i].trait_name, base);
        pool.impls.items[i].target_name = relId(pool.impls.items[i].target_name, base);
    }
    i = snap.enums;
    while (i < pool.enums.len) : (i += 1) { pool.enums.items[i].ident = relId(pool.enums.items[i].ident, base); }
    i = snap.enum_variants;
    while (i < pool.enum_variants.len) : (i += 1) {
        pool.enum_variants.items[i].ident = relId(pool.enum_variants.items[i].ident, base);
        pool.enum_variants.items[i].from_err = relOptId(pool.enum_variants.items[i].from_err, base);
    }
    i = snap.interfaces;
    while (i < pool.interfaces.len) : (i += 1) { pool.interfaces.items[i].ident = relId(pool.interfaces.items[i].ident, base); }
    i = snap.error_sets;
    while (i < pool.error_sets.len) : (i += 1) { pool.error_sets.items[i].ident = relId(pool.error_sets.items[i].ident, base); }
    i = snap.meta_defs;
    while (i < pool.meta_defs.len) : (i += 1) { pool.meta_defs.items[i].ident = relId(pool.meta_defs.items[i].ident, base); }
    i = snap.meta_params;
    while (i < pool.meta_params.len) : (i += 1) { pool.meta_params.items[i].ident = relId(pool.meta_params.items[i].ident, base); }
    i = snap.meta_items;
    while (i < pool.meta_items.len) : (i += 1) { pool.meta_items.items[i].name = relId(pool.meta_items.items[i].name, base); }
    i = snap.meta_args;
    while (i < pool.meta_args.len) : (i += 1) {
        switch (pool.meta_args.items[i]) {
            .Named => |na| {
                let nna = na;
                nna.name = relId(nna.name, base);
                pool.meta_args.items[i] = MetaArg{ Named: nna };
            },
            else => {},
        }
    }
    i = snap.dec_defs;
    while (i < pool.dec_defs.len) : (i += 1) { pool.dec_defs.items[i].ident = relId(pool.dec_defs.items[i].ident, base); }
    i = snap.macro_defs;
    while (i < pool.macro_defs.len) : (i += 1) { pool.macro_defs.items[i].ident = relId(pool.macro_defs.items[i].ident, base); }
    i = snap.type_aliases;
    while (i < pool.type_aliases.len) : (i += 1) { pool.type_aliases.items[i].ident = relId(pool.type_aliases.items[i].ident, base); }
    i = snap.fuzz_decls;
    while (i < pool.fuzz_decls.len) : (i += 1) {
        pool.fuzz_decls.items[i].name = relStr(pool.fuzz_decls.items[i].name, base);
        pool.fuzz_decls.items[i].param_name = relStr(pool.fuzz_decls.items[i].param_name, base);
    }
    i = snap.container_tests;
    while (i < pool.container_tests.len) : (i += 1) { pool.container_tests.items[i].header = relStr(pool.container_tests.items[i].header, base); }
    i = snap.generic_params;
    while (i < pool.generic_params.len) : (i += 1) {
        switch (pool.generic_params.items[i]) {
            .Type => |gt| {
                let ng = gt;
                ng.ident = relId(ng.ident, base);
                pool.generic_params.items[i] = GenericParam{ Type: ng };
            },
            .Const => |gc| {
                let ng = gc;
                ng.ident = relId(ng.ident, base);
                pool.generic_params.items[i] = GenericParam{ Const: ng };
            },
        }
    }
    i = snap.params;
    while (i < pool.params.len) : (i += 1) { pool.params.items[i].ident = relId(pool.params.items[i].ident, base); }
    i = snap.fields;
    while (i < pool.fields.len) : (i += 1) { pool.fields.items[i].ident = relId(pool.fields.items[i].ident, base); }
    i = snap.method_sigs;
    while (i < pool.method_sigs.len) : (i += 1) { pool.method_sigs.items[i].ident = relId(pool.method_sigs.items[i].ident, base); }
    i = snap.if_stmts;
    while (i < pool.if_stmts.len) : (i += 1) { pool.if_stmts.items[i].capture = relOptId(pool.if_stmts.items[i].capture, base); }
    i = snap.while_stmts;
    while (i < pool.while_stmts.len) : (i += 1) {
        pool.while_stmts.items[i].capture = relOptId(pool.while_stmts.items[i].capture, base);
        pool.while_stmts.items[i].label = relOptId(pool.while_stmts.items[i].label, base);
    }
    i = snap.for_stmts;
    while (i < pool.for_stmts.len) : (i += 1) {
        pool.for_stmts.items[i].label = relOptId(pool.for_stmts.items[i].label, base);
        pool.for_stmts.items[i].raw_header = relOptStr(pool.for_stmts.items[i].raw_header, base);
    }
    i = snap.try_catches;
    while (i < pool.try_catches.len) : (i += 1) { pool.try_catches.items[i].err_ident = relOptId(pool.try_catches.items[i].err_ident, base); }
    i = snap.patterns;
    while (i < pool.patterns.len) : (i += 1) {
        switch (pool.patterns.items[i]) {
            .Ident => |id| { pool.patterns.items[i] = Pattern{ Ident: relId(id, base) }; },
            .Lit => |l| switch (l) {
                .Str => |s| { pool.patterns.items[i] = Pattern{ Lit: Lit{ Str: relStr(s, base) } }; },
                else => {},
            },
            .Binding => |bp| {
                let nb = bp;
                nb.ident = relId(nb.ident, base);
                pool.patterns.items[i] = Pattern{ Binding: nb };
            },
            .TypeMatch => |tm| {
                let nt = tm;
                nt.ident = relId(nt.ident, base);
                pool.patterns.items[i] = Pattern{ TypeMatch: nt };
            },
            else => {},
        }
    }
    i = snap.enum_patterns;
    while (i < pool.enum_patterns.len) : (i += 1) {
        pool.enum_patterns.items[i].enum_name = relId(pool.enum_patterns.items[i].enum_name, base);
        pool.enum_patterns.items[i].variant_name = relId(pool.enum_patterns.items[i].variant_name, base);
    }
    i = snap.object_pat_props;
    while (i < pool.object_pat_props.len) : (i += 1) { pool.object_pat_props.items[i].key = relId(pool.object_pat_props.items[i].key, base); }
    i = snap.range_patterns;
    while (i < pool.range_patterns.len) : (i += 1) {
        pool.range_patterns.items[i].start = relRangeBound(pool.range_patterns.items[i].start, base);
        pool.range_patterns.items[i].end = relRangeBound(pool.range_patterns.items[i].end, base);
    }
    i = snap.types;
    while (i < pool.types.len) : (i += 1) {
        switch (pool.types.items[i]) {
            .FixedArray => |fa| {
                let nfa = fa;
                nfa.size = switch (fa.size) {
                    .Ident => |id| ArraySize{ Ident: relId(id, base) },
                    .Expr => |s| ArraySize{ Expr: relStr(s, base) },
                    else => fa.size,
                };
                pool.types.items[i] = TypeNode{ FixedArray: nfa };
            },
            .Ref => |id| { pool.types.items[i] = TypeNode{ Ref: relId(id, base) }; },
            .BoxDyn => |id| { pool.types.items[i] = TypeNode{ BoxDyn: relId(id, base) }; },
            .BareDyn => |id| { pool.types.items[i] = TypeNode{ BareDyn: relId(id, base) }; },
            .ResultType => |rt| {
                let nrt = rt;
                nrt.err_ty = relErrorType(rt.err_ty, base);
                pool.types.items[i] = TypeNode{ ResultType: nrt };
            },
            .SentinelPtr => |sp| {
                let nsp = sp;
                nsp.sentinel = relStr(sp.sentinel, base);
                pool.types.items[i] = TypeNode{ SentinelPtr: nsp };
            },
            .SentinelSlice => |ss| {
                let nss = ss;
                nss.sentinel = relStr(ss.sentinel, base);
                pool.types.items[i] = TypeNode{ SentinelSlice: nss };
            },
            .Aligned => |al| {
                let nal = al;
                nal.qual = relStr(al.qual, base);
                pool.types.items[i] = TypeNode{ Aligned: nal };
            },
            else => {},
        }
    }
    i = snap.exprs;
    while (i < pool.exprs.len) : (i += 1) {
        switch (pool.exprs.items[i]) {
            .Ident => |id| { pool.exprs.items[i] = Expr{ Ident: relId(id, base) }; },
            .Lit => |l| switch (l) {
                .Str => |s| { pool.exprs.items[i] = Expr{ Lit: Lit{ Str: relStr(s, base) } }; },
                else => {},
            },
            .Zig => |z| {
                let nz = z;
                nz.code = relStr(z.code, base);
                pool.exprs.items[i] = Expr{ Zig: nz };
            },
            .Builtin => |b| {
                let nb = b;
                nb.name = relStr(b.name, base);
                pool.exprs.items[i] = Expr{ Builtin: nb };
            },
            .InlineAsm => |ia| {
                let nia = ia;
                nia.content = relStr(ia.content, base);
                pool.exprs.items[i] = Expr{ InlineAsm: nia };
            },
            else => {},
        }
    }
    i = snap.member_exprs;
    while (i < pool.member_exprs.len) : (i += 1) { pool.member_exprs.items[i].prop = relId(pool.member_exprs.items[i].prop, base); }
    i = snap.match_arms;
    while (i < pool.match_arms.len) : (i += 1) { pool.match_arms.items[i].capture = relOptId(pool.match_arms.items[i].capture, base); }
    i = snap.if_exprs;
    while (i < pool.if_exprs.len) : (i += 1) { pool.if_exprs.items[i].capture = relOptId(pool.if_exprs.items[i].capture, base); }
    i = snap.enum_inits;
    while (i < pool.enum_inits.len) : (i += 1) {
        pool.enum_inits.items[i].enum_name = relId(pool.enum_inits.items[i].enum_name, base);
        pool.enum_inits.items[i].variant_name = relId(pool.enum_inits.items[i].variant_name, base);
    }
    i = snap.enum_init_fields;
    while (i < pool.enum_init_fields.len) : (i += 1) { pool.enum_init_fields.items[i].key = relId(pool.enum_init_fields.items[i].key, base); }
    i = snap.object_fields;
    while (i < pool.object_fields.len) : (i += 1) { pool.object_fields.items[i].key = relOptId(pool.object_fields.items[i].key, base); }
    i = snap.catch_exprs;
    while (i < pool.catch_exprs.len) : (i += 1) { pool.catch_exprs.items[i].err_ident = relOptId(pool.catch_exprs.items[i].err_ident, base); }
    i = snap.downcast_exprs;
    while (i < pool.downcast_exprs.len) : (i += 1) { pool.downcast_exprs.items[i].target_ty = relId(pool.downcast_exprs.items[i].target_ty, base); }
    i = snap.labeled_continues;
    while (i < pool.labeled_continues.len) : (i += 1) { pool.labeled_continues.items[i].label = relId(pool.labeled_continues.items[i].label, base); }
    i = snap.labeled_breaks;
    while (i < pool.labeled_breaks.len) : (i += 1) { pool.labeled_breaks.items[i].label = relId(pool.labeled_breaks.items[i].label, base); }
    i = snap.labeled_blocks;
    while (i < pool.labeled_blocks.len) : (i += 1) { pool.labeled_blocks.items[i].label = relOptId(pool.labeled_blocks.items[i].label, base); }
}

pub fn parseModuleIntoPool(
    alloc: std.mem.Allocator,
    pool: *AstPool,
    code: []const u8,
    diags: *DiagnosticBag,
): RaiiColError!Module {
    const snap = takeSnap(pool);
    const str_base = pool.string_pool.len as u32;
    pool.string_pool.appendSlice(code)?;

    const lex_out = tokenize(alloc, code)?;
    let parser = Parser.init(
        alloc,
        code,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        pool,
        diags,
        activeLimits(),
    );
    const mod = parseModuleWithRecovery(&parser)?;
    relocateSourceStrRefs(pool, snap, str_base);
    return mod;
}

pub struct ParsedModuleEntry {
    pub mod: Module = Module{ span: Span.empty(), body: IdRange.empty() },
    pub source_slice: StrSlice = StrSlice{},
}

pub struct ParsedModuleCache {
    pub alloc: std.mem.Allocator,
    pub entries: ManagedVec<ParsedModuleEntry>,
    pub path_to_idx: ManagedStringMap<u32>,
    pub source_arena: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): ParsedModuleCache {
        return ParsedModuleCache{
            alloc: alloc,
            entries: ManagedVec<ParsedModuleEntry>.init(alloc),
            path_to_idx: ManagedStringMap<u32>.init(alloc),
            source_arena: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.entries.~init();
        _.path_to_idx.~init();
        _.source_arena.~init();
    }

    pub fn insert(*_, abs_path: []const u8, code: []const u8, mod: Module): RaiiColError!u32 {
        if (existing := _.path_to_idx.get(abs_path)) return existing;
        const start = _.source_arena.len as u32;
        _.source_arena.appendSlice(code)?;
        const idx = _.entries.len as u32;
        _.entries.push(ParsedModuleEntry{
            mod: mod,
            source_slice: StrSlice{ start: start, len: code.len as u32 },
        })?;
        _.path_to_idx.put(abs_path, idx)?;
        return idx;
    }

    pub fn getModule(idx: u32): Module {
        return _.entries.items[idx as usize].mod;
    }

    pub fn getSource(idx: u32): []const u8 {
        return _.entries.items[idx as usize].source_slice.slice(_.source_arena.asSlice());
    }

    pub fn getOrParse(
        *_,
        pool: *AstPool,
        abs_path: []const u8,
        err_out: *OwnedBytes,
    ): RaiiColError!u32? {
        if (existing := _.path_to_idx.get(abs_path)) return existing;
        if (raw_buf := readFileOwned(_.alloc, abs_path)) {
            let diags = DiagnosticBag.init(_.alloc);
            const mod = parseModuleIntoPool(_.alloc, pool, raw_buf.asSlice(), &diags)?;
            if (diags.hasErrors()) {
                diags.renderAll(raw_buf.asSlice(), abs_path, err_out)?;
                return null;
            }
            return _.insert(abs_path, raw_buf.asSlice(), mod)?;
        }
        err_out.appendFmt("Failed to read '{s}'\n", .{abs_path})?;
        return null;
    }
}
