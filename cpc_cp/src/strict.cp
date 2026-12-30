// cpc_cp/src/strict.cp
// 1:1 lossless port of cpc/src/strict.rs (`--strict`) + `--strict-raii` static purity checks
// (E0301..E0311, E0230, E0231, and purity gate counters matching cpc/src/brief.rs).

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Span } from "./span.cp";
import { Token, TokenKind } from "./token.cp";
import { tokenize } from "./lexer.cp";
import { DiagnosticBag } from "./diagnostic.cp";

fn isTypeIntro(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.Colon,
        TokenKind.Assign,
        TokenKind.Comma,
        TokenKind.LParen,
        TokenKind.LBracket,
        TokenKind.Arrow,
        TokenKind.Return => true,
        else => false,
    };
}

fn isTypeStart(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.Ident,
        TokenKind.Star,
        TokenKind.LBracket,
        TokenKind.I8,
        TokenKind.U8,
        TokenKind.I16,
        TokenKind.U16,
        TokenKind.I32,
        TokenKind.U32,
        TokenKind.I64,
        TokenKind.U64,
        TokenKind.I128,
        TokenKind.U128,
        TokenKind.ISize,
        TokenKind.USize,
        TokenKind.F32,
        TokenKind.F64,
        TokenKind.Bool,
        TokenKind.String,
        TokenKind.CStr,
        TokenKind.Void,
        TokenKind.Any,
        TokenKind.Const => true,
        else => false,
    };
}

fn isDeclIntro(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.Fn,
        TokenKind.Const,
        TokenKind.Let,
        TokenKind.Struct,
        TokenKind.Enum,
        TokenKind.Union => true,
        else => false,
    };
}

fn isAllocatorReceiverName(name: []const u8): bool {
    if (std.mem.eql(u8, name, "alloc")
        || std.mem.eql(u8, name, "allocator")
        || std.mem.eql(u8, name, "gpa")
        || std.mem.eql(u8, name, "arena")
        || std.mem.eql(u8, name, "fa"))
    {
        return true;
    }
    return std.mem.endsWith(u8, name, "_allocator");
}

fn isManualAllocMethod(name: []const u8): bool {
    return std.mem.eql(u8, name, "alloc")
        || std.mem.eql(u8, name, "dupe")
        || std.mem.eql(u8, name, "dupeZ")
        || std.mem.eql(u8, name, "free")
        || std.mem.eql(u8, name, "create")
        || std.mem.eql(u8, name, "destroy")
        || std.mem.eql(u8, name, "realloc");
}

fn isUnmanagedZigContainer(name: []const u8): bool {
    return std.mem.eql(u8, name, "ArrayListUnmanaged")
        || std.mem.eql(u8, name, "ArrayList")
        || std.mem.eql(u8, name, "StringHashMapUnmanaged")
        || std.mem.eql(u8, name, "AutoHashMapUnmanaged")
        || std.mem.eql(u8, name, "ArrayHashMapUnmanaged");
}

/// Strict CP purification gate (`cpc check --strict`, E0301..E0311).
/// Appends non-overlapping diagnostics to `bag` and returns the number of new diagnostics emitted.
pub fn collectStrictDiagnostics(
    alloc: std.mem.Allocator,
    code: []const u8,
    bag: *DiagnosticBag,
): RaiiColError!usize {
    const lex_out = tokenize(alloc, code)?;
    const pool = lex_out.string_pool.asSlice();

    // Filter out Error and Eof tokens to mirror Rust `lexer.next().ok()`
    let valid_tokens = ManagedVec<Token>.init(alloc);
    let raw_i: usize = 0;
    while (raw_i < lex_out.tokens.len) : (raw_i += 1) {
        const t = lex_out.tokens.items[raw_i];
        if (t.kind != TokenKind.Error && t.kind != TokenKind.Eof) {
            valid_tokens.push(t)?;
        }
    }

    const len = valid_tokens.len;
    let added: usize = 0;
    let i: usize = 0;

    while (i < len) {
        const tok = valid_tokens.items[i];
        const span = tok.span;
        const has_prev = i > 0;
        const has_next = i + 1 < len;
        const prev_kind: TokenKind = if (has_prev) valid_tokens.items[i - 1].kind else TokenKind.Eof;
        const next_kind: TokenKind = if (has_next) valid_tokens.items[i + 1].kind else TokenKind.Eof;

        const is_member_access = has_prev && (prev_kind == TokenKind.Dot || prev_kind == TokenKind.QuestionDot);
        const is_decl_name = (has_prev && isDeclIntro(prev_kind)) || (has_next && next_kind == TokenKind.Colon);

        if (tok.kind == TokenKind.Ident) {
            const id = tok.text(code, pool);
            if (!is_member_access && !is_decl_name) {
                if (std.mem.eql(u8, id, "orelse")) {
                    if (!bag.hasOverlappingSpan(span)) {
                        const d = bag.add("E0301", "legacy Zig operator 'orelse' is prohibited in --strict mode")?;
                        bag.setSpan(d, span);
                        bag.setCause(d, "CP uses '??' instead of Zig's 'orelse' for optional fallback.")?;
                        bag.setHelp(d, "replace 'orelse' with '??'.")?;
                        bag.setSuggestion(d, "const y = x ?? 0;")?;
                        added += 1;
                    }
                } else if (std.mem.eql(u8, id, "and")) {
                    if (!bag.hasOverlappingSpan(span)) {
                        const d = bag.add("E0302", "legacy Zig operator 'and' is prohibited in --strict mode")?;
                        bag.setSpan(d, span);
                        bag.setCause(d, "CP uses '&&' instead of Zig's 'and' for logical conjunction.")?;
                        bag.setHelp(d, "replace 'and' with '&&'.")?;
                        bag.setSuggestion(d, "if (a && b) { ... }")?;
                        added += 1;
                    }
                } else if (std.mem.eql(u8, id, "or")) {
                    if (!bag.hasOverlappingSpan(span)) {
                        const d = bag.add("E0303", "legacy Zig operator 'or' is prohibited in --strict mode")?;
                        bag.setSpan(d, span);
                        bag.setCause(d, "CP uses '||' instead of Zig's 'or' for logical disjunction.")?;
                        bag.setHelp(d, "replace 'or' with '||'.")?;
                        bag.setSuggestion(d, "if (a || b) { ... }")?;
                        added += 1;
                    }
                } else if (std.mem.eql(u8, id, "self")) {
                    if (!bag.hasOverlappingSpan(span)) {
                        const d = bag.add("E0305", "legacy receiver 'self' is prohibited in --strict mode")?;
                        bag.setSpan(d, span);
                        bag.setCause(d, "CP uses '_' as the unified implicit instance receiver.")?;
                        bag.setHelp(d, "omit explicit 'self' parameter and use '_' inside methods.")?;
                        bag.setSuggestion(d, "return _.field;")?;
                        added += 1;
                    }
                } else if (std.mem.eql(u8, id, "this")) {
                    if (!bag.hasOverlappingSpan(span)) {
                        const d = bag.add("E0306", "legacy receiver 'this' is prohibited in --strict mode")?;
                        bag.setSpan(d, span);
                        bag.setCause(d, "CP uses '_' as the unified implicit instance receiver.")?;
                        bag.setHelp(d, "omit explicit 'this' parameter and use '_' inside methods.")?;
                        bag.setSuggestion(d, "return _.field;")?;
                        added += 1;
                    }
                }
            }
        } else if (tok.kind == TokenKind.Try && !(has_next && next_kind == TokenKind.LBrace)) {
            if (!bag.hasOverlappingSpan(span)) {
                const d = bag.add("E0304", "prefix 'try' is prohibited in --strict mode")?;
                bag.setSpan(d, span);
                bag.setCause(d, "CP uses postfix '?' error propagation instead of Zig prefix 'try'.")?;
                bag.setHelp(d, "move error propagation to postfix '?'.")?;
                bag.setSuggestion(d, "const v = fallibleCall()?;")?;
                added += 1;
            }
        } else if (tok.kind == TokenKind.Pipe) {
            const after_capture_trigger = has_prev && (prev_kind == TokenKind.RParen || prev_kind == TokenKind.Catch || prev_kind == TokenKind.Else);
            if (after_capture_trigger) {
                let j = i + 1;
                let valid_capture = false;
                while (j < len && j <= i + 8) {
                    const jk = valid_tokens.items[j].kind;
                    if (jk == TokenKind.Pipe) {
                        if (j > i + 1) valid_capture = true;
                        break;
                    }
                    if (jk == TokenKind.Ident || jk == TokenKind.Star || jk == TokenKind.Comma) {
                        j += 1;
                    } else {
                        break;
                    }
                }
                if (valid_capture) {
                    const cap_span = Span.new(span.start, valid_tokens.items[j].span.end);
                    if (!bag.hasOverlappingSpan(cap_span)) {
                        const d = bag.add("E0307", "legacy Zig payload capture '|...|' is prohibited in --strict mode")?;
                        bag.setSpan(d, cap_span);
                        bag.setCause(d, "CP uses 'if (v := opt)', 'for (v of slice)', and 'catch (err)' instead of '|capture|'.")?;
                        bag.setHelp(d, "rewrite '|v|' capture to modern CP binding syntax.")?;
                        bag.setSuggestion(d, "if (v := opt) { ... }")?;
                        added += 1;
                    }
                    i = j + 1;
                    continue;
                }
            }
        } else if (tok.kind == TokenKind.ZigEscape && !is_member_access && has_next && next_kind == TokenKind.LBrace) {
            if (!bag.hasOverlappingSpan(span)) {
                const d = bag.add("E0308", "raw 'zig { ... }' escape block is prohibited in --strict mode")?;
                bag.setSpan(d, span);
                bag.setCause(d, "purified CP modules must not contain raw 'zig { ... }' escape hatches.")?;
                bag.setHelp(d, "rewrite the block using pure CP syntax.")?;
                added += 1;
            }
        } else if (tok.kind == TokenKind.Var) {
            if (!bag.hasOverlappingSpan(span)) {
                const d = bag.add("E0309", "legacy 'var' declaration is prohibited in --strict mode")?;
                bag.setSpan(d, span);
                bag.setCause(d, "CP uses 'let' for mutable variables and 'const' for immutable bindings.")?;
                bag.setHelp(d, "replace 'var' with 'let'.")?;
                bag.setSuggestion(d, "let x = 0;")?;
                added += 1;
            }
        } else if (tok.kind == TokenKind.Question) {
            if (has_prev && has_next && isTypeIntro(prev_kind) && isTypeStart(next_kind)) {
                const q_span = Span.new(span.start, valid_tokens.items[i + 1].span.end);
                if (!bag.hasOverlappingSpan(q_span)) {
                    const d = bag.add("E0310", "prefix optional type '?T' is prohibited in --strict mode")?;
                    bag.setSpan(d, q_span);
                    bag.setCause(d, "CP uses postfix optional syntax 'T?' instead of Zig prefix '?T'.")?;
                    bag.setHelp(d, "place '?' at the end of the type (e.g. 'i32?' or '(*T)?').")?;
                    bag.setSuggestion(d, "replace '?T' with 'T?'")?;
                    added += 1;
                }
            }
        } else if (tok.kind == TokenKind.Void) {
            const has_pp = i >= 2;
            const pp_kind: TokenKind = if (has_pp) valid_tokens.items[i - 2].kind else TokenKind.Eof;
            let is_fn_return_void = false;
            if (has_prev && prev_kind == TokenKind.Colon && has_pp && pp_kind == TokenKind.RParen && has_next) {
                if (next_kind == TokenKind.LBrace) {
                    is_fn_return_void = true;
                } else if (next_kind == TokenKind.Semicolon) {
                    let depth: usize = 0;
                    let j: usize = i - 2;
                    let is_named_fn = false;
                    while (true) {
                        const jk = valid_tokens.items[j].kind;
                        if (jk == TokenKind.RParen) {
                            depth += 1;
                        } else if (jk == TokenKind.LParen) {
                            if (depth > 0) depth -= 1;
                            if (depth == 0) {
                                is_named_fn = j > 0 && valid_tokens.items[j - 1].kind != TokenKind.Fn;
                                break;
                            }
                        }
                        if (j == 0) break;
                        j -= 1;
                    }
                    is_fn_return_void = is_named_fn;
                }
            }
            if (is_fn_return_void) {
                const v_span = Span.new(valid_tokens.items[i - 1].span.start, span.end);
                if (!bag.hasOverlappingSpan(v_span)) {
                    const d = bag.add("E0311", "redundant ': void' return type is prohibited in --strict mode")?;
                    bag.setSpan(d, v_span);
                    bag.setCause(d, "in CP, void functions omit ': void'.")?;
                    bag.setHelp(d, "remove ': void' from the function signature.")?;
                    bag.setSuggestion(d, "fn foo() { ... }")?;
                    added += 1;
                }
            }
        }

        i += 1;
    }

    return added;
}

/// Static Strict-RAII memory-safety gate (`--strict-raii`, E0230 & E0231).
/// Skips `unsafe { ... }` blocks and `unsafe fn ... { ... }` bodies.
pub fn collectStrictRaiiDiagnostics(
    alloc: std.mem.Allocator,
    code: []const u8,
    bag: *DiagnosticBag,
): RaiiColError!usize {
    const lex_out = tokenize(alloc, code)?;
    const pool = lex_out.string_pool.asSlice();

    let valid_tokens = ManagedVec<Token>.init(alloc);
    let raw_i: usize = 0;
    while (raw_i < lex_out.tokens.len) : (raw_i += 1) {
        const t = lex_out.tokens.items[raw_i];
        if (t.kind != TokenKind.Error && t.kind != TokenKind.Eof) {
            valid_tokens.push(t)?;
        }
    }

    const len = valid_tokens.len;
    let added: usize = 0;
    let tmp = OwnedBytes.init(alloc);
    let i: usize = 0;

    while (i < len) {
        const tok = valid_tokens.items[i];

        // Skip `unsafe { ... }` and `unsafe fn ... { ... }`
        if (tok.kind == TokenKind.Unsafe && i + 1 < len) {
            const nk = valid_tokens.items[i + 1].kind;
            if (nk == TokenKind.LBrace) {
                let depth: usize = 1;
                let j = i + 2;
                while (j < len && depth > 0) : (j += 1) {
                    if (valid_tokens.items[j].kind == TokenKind.LBrace) {
                        depth += 1;
                    } else if (valid_tokens.items[j].kind == TokenKind.RBrace) {
                        depth -= 1;
                    }
                }
                i = j;
                continue;
            }
            if (nk == TokenKind.Fn) {
                let k = i + 2;
                let paren_depth: usize = 0;
                let found_brace = false;
                while (k < len) : (k += 1) {
                    const kk = valid_tokens.items[k].kind;
                    if (kk == TokenKind.LParen) {
                        paren_depth += 1;
                    } else if (kk == TokenKind.RParen) {
                        if (paren_depth > 0) paren_depth -= 1;
                    } else if (kk == TokenKind.LBrace && paren_depth == 0) {
                        found_brace = true;
                        break;
                    } else if (kk == TokenKind.Semicolon && paren_depth == 0) {
                        break;
                    }
                }
                if (found_brace) {
                    let depth: usize = 1;
                    k += 1;
                    while (k < len && depth > 0) : (k += 1) {
                        if (valid_tokens.items[k].kind == TokenKind.LBrace) {
                            depth += 1;
                        } else if (valid_tokens.items[k].kind == TokenKind.RBrace) {
                            depth -= 1;
                        }
                    }
                    i = k;
                    continue;
                }
            }
        }

        // E0230: `<allocator>.<method>(` outside unsafe
        if (tok.kind == TokenKind.Dot && i > 0 && i + 2 < len) {
            const recv_tok = valid_tokens.items[i - 1];
            const meth_tok = valid_tokens.items[i + 1];
            const call_tok = valid_tokens.items[i + 2];
            if ((recv_tok.kind == TokenKind.Ident || recv_tok.kind == TokenKind.Arena)
                && meth_tok.kind == TokenKind.Ident
                && call_tok.kind == TokenKind.LParen)
            {
                const recv_name = recv_tok.text(code, pool);
                const meth_name = meth_tok.text(code, pool);
                if (isAllocatorReceiverName(recv_name) && isManualAllocMethod(meth_name)) {
                    const sp = Span.new(recv_tok.span.start, call_tok.span.end);
                    if (!bag.hasOverlappingSpan(sp)) {
                        tmp.clear();
                        tmp.appendFmt("manual heap operation '{s}.{s}(...)' is prohibited in --strict-raii mode", .{ recv_name, meth_name })?;
                        const d = bag.add("E0230", tmp.asSlice())?;
                        bag.setSpan(d, sp);
                        bag.setCause(d, "Safe CP enforces zero manual heap allocation/free outside explicit `unsafe { ... }` blocks.")?;
                        bag.setHelp(d, "use `cap:col` RAII containers (`OwnedBytes`, `ManagedVec<T>`, `ManagedStringMap<V>`) or move low-level allocator internals into `unsafe { ... }`.")?;
                        bag.setSuggestion(d, "replace manual allocator calls with `OwnedBytes` or `ManagedVec<T>` from `cap:col`")?;
                        added += 1;
                    }
                }
            }
        }

        // E0231: `std.ArrayList*` / `std.*HashMapUnmanaged` outside unsafe
        if (tok.kind == TokenKind.Ident && i + 2 < len) {
            const name = tok.text(code, pool);
            if (std.mem.eql(u8, name, "std")
                && valid_tokens.items[i + 1].kind == TokenKind.Dot
                && valid_tokens.items[i + 2].kind == TokenKind.Ident)
            {
                const cont_tok = valid_tokens.items[i + 2];
                const cont_name = cont_tok.text(code, pool);
                if (isUnmanagedZigContainer(cont_name)) {
                    const sp = Span.new(tok.span.start, cont_tok.span.end);
                    if (!bag.hasOverlappingSpan(sp)) {
                        tmp.clear();
                        tmp.appendFmt("unmanaged Zig container 'std.{s}' is prohibited in --strict-raii mode", .{cont_name})?;
                        const d = bag.add("E0231", tmp.asSlice())?;
                        bag.setSpan(d, sp);
                        bag.setCause(d, "unmanaged Zig containers have no deterministic `~init()` destructor and leak unless manually freed.")?;
                        bag.setHelp(d, "replace with `ManagedVec<T>`, `OwnedBytes`, or `ManagedStringMap<V>` from `cap:col`.")?;
                        bag.setSuggestion(d, "import { ManagedVec, OwnedBytes, ManagedStringMap } from \"cap:col\";")?;
                        added += 1;
                    }
                }
            }
        }

        i += 1;
    }

    return added;
}

/// Summary of the 6 static purity gates checked by `cpc brief --strict-raii`.
pub struct PurityGates {
    pub zig_block: u32 = 0,
    pub var_decl: u32 = 0,
    pub tuple_at_n: u32 = 0,
    pub anyopaque: u32 = 0,
    pub raw_alloc: u32 = 0,
    pub zig_unmanaged: u32 = 0,

    pub fn isClean(strict_raii: bool): bool {
        if (_.zig_block > 0 || _.var_decl > 0 || _.tuple_at_n > 0 || _.anyopaque > 0) {
            return false;
        }
        if (strict_raii && (_.raw_alloc > 0 || _.zig_unmanaged > 0)) {
            return false;
        }
        return true;
    }
}

fn findUnsafeRegionEnd(tokens: []const Token, start: usize): usize? {
    const len = tokens.len;
    if (start + 1 >= len || tokens[start].kind != TokenKind.Unsafe) return null;
    const nk = tokens[start + 1].kind;
    if (nk == TokenKind.LBrace) {
        let depth: usize = 1;
        let j = start + 2;
        while (j < len && depth > 0) : (j += 1) {
            if (tokens[j].kind == TokenKind.LBrace) {
                depth += 1;
            } else if (tokens[j].kind == TokenKind.RBrace) {
                depth -= 1;
            }
        }
        return j;
    }
    if (nk == TokenKind.Fn) {
        let k = start + 2;
        let paren_depth: usize = 0;
        let found_brace = false;
        while (k < len) : (k += 1) {
            const kk = tokens[k].kind;
            if (kk == TokenKind.LParen) {
                paren_depth += 1;
            } else if (kk == TokenKind.RParen) {
                if (paren_depth > 0) paren_depth -= 1;
            } else if (kk == TokenKind.LBrace && paren_depth == 0) {
                found_brace = true;
                break;
            } else if (kk == TokenKind.Semicolon && paren_depth == 0) {
                break;
            }
        }
        if (found_brace) {
            let depth: usize = 1;
            k += 1;
            while (k < len && depth > 0) : (k += 1) {
                if (tokens[k].kind == TokenKind.LBrace) {
                    depth += 1;
                } else if (tokens[k].kind == TokenKind.RBrace) {
                    depth -= 1;
                }
            }
            return k;
        }
    }
    return null;
}

/// Scan static purity gates (`zig{}`, `var`, `tuple.@N`, `anyopaque`, `raw_alloc`, `zig_unmanaged`).
pub fn scanPurityGates(alloc: std.mem.Allocator, code: []const u8): RaiiColError!PurityGates {
    let g = PurityGates{};
    const lex_out = tokenize(alloc, code)?;
    const pool = lex_out.string_pool.asSlice();

    let valid_tokens = ManagedVec<Token>.init(alloc);
    let raw_i: usize = 0;
    while (raw_i < lex_out.tokens.len) : (raw_i += 1) {
        const t = lex_out.tokens.items[raw_i];
        if (t.kind != TokenKind.Error && t.kind != TokenKind.Eof) {
            valid_tokens.push(t)?;
        }
    }

    // 1. Token-level counts (zig{}, var across whole file; raw_alloc, zig_unmanaged outside unsafe)
    const len = valid_tokens.len;
    let i: usize = 0;
    let unsafe_end: usize = 0;
    while (i < len) : (i += 1) {
        const tok = valid_tokens.items[i];
        if (tok.kind == TokenKind.ZigEscape) {
            const is_member = i > 0 && (valid_tokens.items[i - 1].kind == TokenKind.Dot || valid_tokens.items[i - 1].kind == TokenKind.QuestionDot);
            const followed_lbrace = i + 1 < len && valid_tokens.items[i + 1].kind == TokenKind.LBrace;
            if (!is_member && followed_lbrace) {
                g.zig_block += 1;
            }
        } else if (tok.kind == TokenKind.Var) {
            g.var_decl += 1;
        }

        if (i >= unsafe_end && tok.kind == TokenKind.Unsafe) {
            if (u_end := findUnsafeRegionEnd(valid_tokens.items, i)) {
                unsafe_end = u_end;
            }
        }

        if (i >= unsafe_end) {
            if (tok.kind == TokenKind.Dot && i > 0 && i + 2 < len) {
                const recv_tok = valid_tokens.items[i - 1];
                const meth_tok = valid_tokens.items[i + 1];
                if ((recv_tok.kind == TokenKind.Ident || recv_tok.kind == TokenKind.Arena)
                    && meth_tok.kind == TokenKind.Ident
                    && valid_tokens.items[i + 2].kind == TokenKind.LParen)
                {
                    if (isAllocatorReceiverName(recv_tok.text(code, pool))
                        && isManualAllocMethod(meth_tok.text(code, pool)))
                    {
                        g.raw_alloc += 1;
                    }
                }
            }
            if (tok.kind == TokenKind.Ident && i + 2 < len) {
                if (std.mem.eql(u8, tok.text(code, pool), "std")
                    && valid_tokens.items[i + 1].kind == TokenKind.Dot
                    && valid_tokens.items[i + 2].kind == TokenKind.Ident
                    && isUnmanagedZigContainer(valid_tokens.items[i + 2].text(code, pool)))
                {
                    g.zig_unmanaged += 1;
                }
            }
        }
    }

    // 2. Raw byte scans for tuple.@N and opaque pointer forms (matching cpc/src/brief.rs)
    let p: usize = 0;
    while (p < code.len) : (p += 1) {
        if (p + 4 < code.len && code[p] == '.' && code[p + 1] == '@' && code[p + 2] == '"') {
            let j = p + 3;
            const d_start = j;
            while (j < code.len && code[j] >= '0' && code[j] <= '9') : (j += 1) {}
            if (j > d_start && j < code.len && code[j] == '"') {
                g.tuple_at_n += 1;
                p = j;
                continue;
            }
        }
        if (code[p] == '*') {
            if (std.mem.startsWith(u8, code[p + 1 ..], "anyopaque")) {
                g.anyopaque += 1;
                p += 9;
                continue;
            }
            if (std.mem.startsWith(u8, code[p + 1 ..], "any!")) {
                g.anyopaque += 1;
                p += 4;
                continue;
            }
        }
    }

    return g;
}
