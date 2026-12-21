// packages/lalrpop/src/codegen_templates.cp
// Standard LALRPOP macro templates, `lalrpop-util` runtime helpers, and batch grammar compiler
// supporting multi-grammar workspaces & build.rs automation (`src/api/mod.rs`).

import { LalrpopError, Configuration, StringBuf, strEq } from "./session.cp";
import { CompiledGrammar, processGrammarSource } from "./build_driver.cp";

// ============================================================================
// Standard LALRPOP Macro Templates (Comma<T>, Semicolon<T>, Delimited<T, D>)
// ============================================================================

/// Standard LALRPOP macro for comma-separated list with optional trailing comma.
pub const MACRO_COMMA_TRAILING: []const u8 =
    "Comma<T>: Vec<T> = {\n" ++
    "    <mut v:(<T> \",\")*> <e:T?> => match e {\n" ++
    "        None => v,\n" ++
    "        Some(e) => { v.push(e); v }\n" ++
    "    }\n" ++
    "};\n";

/// Standard LALRPOP macro for non-empty comma-separated list.
pub const MACRO_COMMA_NONEMPTY: []const u8 =
    "Comma1<T>: Vec<T> = {\n" ++
    "    <e:T> => vec![e],\n" ++
    "    <mut v:Comma1<T>> \",\" <e:T> => { v.push(e); v },\n" ++
    "};\n";

/// Standard LALRPOP macro for semicolon-separated statements.
pub const MACRO_SEMI_LIST: []const u8 =
    "Semi<T>: Vec<T> = {\n" ++
    "    <mut v:(<T> \";\")*> <e:T?> => match e {\n" ++
    "        None => v,\n" ++
    "        Some(e) => { v.push(e); v }\n" ++
    "    }\n" ++
    "};\n";

/// Standard LALRPOP macro for parenthesized expression `Paren<T>`.
pub const MACRO_PAREN: []const u8 =
    "Paren<T>: T = \"(\" <T> \")\";\n";

/// Standard LALRPOP macro for bracketed expression `Bracket<T>`.
pub const MACRO_BRACKET: []const u8 =
    "Bracket<T>: T = \"[\" <T> \"]\";\n";

/// Standard LALRPOP macro for braced block `Brace<T>`.
pub const MACRO_BRACE: []const u8 =
    "Brace<T>: T = \"{\" <T> \"}\";\n";

/// Lookup a built-in macro template by name (`"Comma"`, `"Comma1"`, `"Semi"`, `"Paren"`, `"Bracket"`, `"Brace"`).
pub fn lookupBuiltinMacro(name: []const u8): ([]const u8)? {
    if (strEq(name, "Comma")) return MACRO_COMMA_TRAILING;
    if (strEq(name, "Comma1")) return MACRO_COMMA_NONEMPTY;
    if (strEq(name, "Semi")) return MACRO_SEMI_LIST;
    if (strEq(name, "Paren")) return MACRO_PAREN;
    if (strEq(name, "Bracket")) return MACRO_BRACKET;
    if (strEq(name, "Brace")) return MACRO_BRACE;
    return null;
}

// ============================================================================
// Multi-Grammar Batch Compiler (`BatchGrammarInput`, `BatchCompileReport`)
// ============================================================================

pub struct BatchGrammarInput {
    name: []const u8;
    source: []const u8;
}

pub struct BatchItemSummary {
    name: []const u8;
    succeeded: bool;
    num_states: usize;
    num_conflicts: usize;
    code_bytes: usize;
}

pub struct BatchCompileReport {
    items: []BatchItemSummary;
    succeeded_count: usize;
    failed_count: usize;
    total_states: usize;
    total_conflicts: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.items); }
    }

    pub fn formatReport(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, "=== LALRPOP Batch Compile Report ===\n");
        try sb.pushStr(alloc, "Succeeded: ");
        try sb.pushUsize(alloc, _.succeeded_count);
        try sb.pushStr(alloc, " | Failed: ");
        try sb.pushUsize(alloc, _.failed_count);
        try sb.pushStr(alloc, " | Total States: ");
        try sb.pushUsize(alloc, _.total_states);
        try sb.pushStr(alloc, " | Total Conflicts: ");
        try sb.pushUsize(alloc, _.total_conflicts);
        try sb.pushByte(alloc, '\n');

        let i: usize = 0;
        while (i < _.items.len) {
            let it = _.items[i];
            try sb.pushStr(alloc, "  - ");
            try sb.pushStr(alloc, it.name);
            try sb.pushStr(alloc, ": ");
            if (it.succeeded) {
                try sb.pushStr(alloc, "OK (states=");
                try sb.pushUsize(alloc, it.num_states);
                try sb.pushStr(alloc, ", conflicts=");
                try sb.pushUsize(alloc, it.num_conflicts);
                try sb.pushStr(alloc, ", bytes=");
                try sb.pushUsize(alloc, it.code_bytes);
                try sb.pushStr(alloc, ")\n");
            } else {
                try sb.pushStr(alloc, "FAIL\n");
            }
            i += 1;
        }
        return try sb.toOwnedSlice(alloc);
    }
}

/// Compile a batch of `.lalrpop` grammar sources with a shared `Configuration`.
pub fn processGrammarBatch(
    alloc: std.mem.Allocator,
    config: Configuration,
    inputs: []const BatchGrammarInput,
): LalrpopError!BatchCompileReport {
    let items = unsafe { alloc.alloc(BatchItemSummary, inputs.len) } catch return LalrpopError.OutOfMemory;
    let ok_cnt: usize = 0;
    let fail_cnt: usize = 0;
    let tot_states: usize = 0;
    let tot_confs: usize = 0;

    let i: usize = 0;
    while (i < inputs.len) {
        let maybe = processGrammarSource(alloc, config, inputs[i].source) catch {
            items[i] = BatchItemSummary {
                name: inputs[i].name,
                succeeded: false,
                num_states: 0,
                num_conflicts: 0,
                code_bytes: 0,
            };
            fail_cnt += 1;
            i += 1;
            continue;
        };
        items[i] = BatchItemSummary {
            name: inputs[i].name,
            succeeded: true,
            num_states: maybe.numStates(),
            num_conflicts: maybe.numConflicts(),
            code_bytes: maybe.generated_code.len,
        };
        ok_cnt += 1;
        tot_states += maybe.numStates();
        tot_confs += maybe.numConflicts();
        maybe.deinit(alloc);
        i += 1;
    }

    return BatchCompileReport {
        items: items,
        succeeded_count: ok_cnt,
        failed_count: fail_cnt,
        total_states: tot_states,
        total_conflicts: tot_confs,
    };
}

/// Check if a filename ends with `.lalrpop`.
pub fn isLalrpopFileName(path: []const u8): bool {
    let suffix = ".lalrpop";
    if (path.len < suffix.len) return false;
    return strEq(path[path.len - suffix.len .. path.len], suffix);
}

/// Compute the default `.rs` output path for a `.lalrpop` input path (replacing `.lalrpop` with `.rs`).
pub fn defaultRustOutputPath(alloc: std.mem.Allocator, input_path: []const u8): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    if (isLalrpopFileName(input_path)) {
        try sb.pushStr(alloc, input_path[0 .. input_path.len - 8]);
    } else {
        try sb.pushStr(alloc, input_path);
    }
    try sb.pushStr(alloc, ".rs");
    return try sb.toOwnedSlice(alloc);
}

/// Compute the default `.cp` output path for a `.lalrpop` input path (replacing `.lalrpop` with `.cp`).
pub fn defaultCpOutputPath(alloc: std.mem.Allocator, input_path: []const u8): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    if (isLalrpopFileName(input_path)) {
        try sb.pushStr(alloc, input_path[0 .. input_path.len - 8]);
    } else {
        try sb.pushStr(alloc, input_path);
    }
    try sb.pushStr(alloc, ".cp");
    return try sb.toOwnedSlice(alloc);
}
