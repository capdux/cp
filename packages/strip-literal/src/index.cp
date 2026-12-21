// Source: npm/strip-literal@4.0.0 (https://github.com/antfu/strip-literal, MIT) | Upstream LOC: 66 -> CP LOC: 75 (113.6%)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { JsTokenKind, nextJsToken } from "../../js-tokens/src/index.cp";
pub const FILL_COMMENT: u8 = ' ';
pub enum TokenType { SingleLineComment, MultiLineComment, StringLiteral, NoSubstitutionTemplate, TemplateHead, TemplateMiddle, TemplateTail, RegularExpressionLiteral, IdentifierName, NumericLiteral, Punctuator, WhiteSpace, LineTerminatorSequence, Invalid }
pub struct Token { pub kind: TokenType, pub value: []const u8, pub closed: bool = true }
pub type FilterFn = *const fn ([]const u8) bool;
pub struct StripLiteralOptions { pub fillChar: u8 = ' ', pub filter: FilterFn? = null }
pub struct StripLiteralDetailedResult {
    pub result: []u8, pub tokens: []Token,
    pub fn deinit(allocator: std.mem.Allocator) { unsafe { allocator.free(_.result); } unsafe { allocator.free(_.tokens); } }
}
fn shouldStrip(body: []const u8, filter: FilterFn?) -> bool { if (f := filter) return f(body); return true; }
fn fillKeepNl(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8, ch: u8) -> !void { for (c of s) try out.append(alloc, if (c == '\n' || c == '\r') c else ch); }
fn isRegexKw(w: []const u8) -> bool { return std.mem.eql(u8, w, "return") || std.mem.eql(u8, w, "case") || std.mem.eql(u8, w, "throw") || std.mem.eql(u8, w, "typeof") || std.mem.eql(u8, w, "void") || std.mem.eql(u8, w, "delete") || std.mem.eql(u8, w, "in") || std.mem.eql(u8, w, "instanceof") || std.mem.eql(u8, w, "new") || std.mem.eql(u8, w, "yield") || std.mem.eql(u8, w, "await") || std.mem.eql(u8, w, "of") || std.mem.eql(u8, w, "else") || std.mem.eql(u8, w, "do"); }
fn mapKind(k: JsTokenKind) -> TokenType { return switch (k) { .SingleLineComment => .SingleLineComment, .MultiLineComment => .MultiLineComment, .StringLiteral => .StringLiteral, .NoSubstitutionTemplate => .NoSubstitutionTemplate, .TemplateHead => .TemplateHead, .IdentifierName => .IdentifierName, .NumericLiteral => .NumericLiteral, .Punctuator => .Punctuator, .WhiteSpace => .WhiteSpace, .LineTerminatorSequence => .LineTerminatorSequence, .Invalid => .Invalid }; }
fn appendStripped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), tok: Token, ch: u8, filter: FilterFn?) -> !void {
    const v = tok.value;
    switch (tok.kind) {
        .SingleLineComment => try out.appendNTimes(alloc, FILL_COMMENT, v.len),
        .MultiLineComment => try fillKeepNl(alloc, out, v, FILL_COMMENT),
        .StringLiteral, .NoSubstitutionTemplate, .TemplateTail => if (tok.closed && v.len >= 2 && shouldStrip(v[1 .. v.len - 1], filter)) { try out.append(alloc, v[0]); try fillKeepNl(alloc, out, v[1 .. v.len - 1], ch); try out.append(alloc, v[v.len - 1]); } else try out.appendSlice(alloc, v),
        .TemplateHead, .TemplateMiddle => if (v.len >= 3 && shouldStrip(v[1 .. v.len - 2], filter)) { try out.append(alloc, v[0]); try fillKeepNl(alloc, out, v[1 .. v.len - 2], ch); try out.appendSlice(alloc, "${"); } else try out.appendSlice(alloc, v),
        .RegularExpressionLiteral => {
            if (shouldStrip(v, filter) && v.len >= 2 && v[0] == '/') {
                let ls: usize = v.len - 1; while (ls > 0 && v[ls] != '/') ls -= 1;
                if (ls > 0) { try out.append(alloc, '/'); try out.appendNTimes(alloc, ch, ls - 1); try out.appendSlice(alloc, v[ls..]); return; }
            }
            try out.appendSlice(alloc, v);
        },
        else => try out.appendSlice(alloc, v),
    }
}
pub fn stripLiteralDetailed(allocator: std.mem.Allocator, code: []const u8, options: StripLiteralOptions) -> !StripLiteralDetailedResult {
    let tokens = ManagedVec<Token>.init(allocator); errdefer tokens.deinit();
    let out: std.ArrayListUnmanaged(u8) = .empty; errdefer out.deinit(allocator);
    let braces = OwnedBytes.init(allocator); defer braces.deinit();
    let pos: usize = 0; let expect_regex = true;
    while (pos < code.len) {
        let tok: Token = undefined;
        if (code[pos] == '}' && braces.items.len > 0 && braces.items[braces.items.len - 1] == 1) {
            let i = pos + 1; tok = Token{ .kind = .TemplateTail, .value = code[pos..], .closed = false };
            while (i < code.len) {
                if (code[i] == '\\' && i + 1 < code.len) { i += 2; continue; }
                if (code[i] == '`') { tok = Token{ .kind = .TemplateTail, .value = code[pos .. i + 1], .closed = true }; * = braces.pop(); expect_regex = false; break; }
                if (code[i] == '$' && i + 1 < code.len && code[i + 1] == '{') { tok = Token{ .kind = .TemplateMiddle, .value = code[pos .. i + 2], .closed = true }; expect_regex = true; break; }
                i += 1;
            }
        } else if (code[pos] == '/' && expect_regex && (pos + 1 >= code.len || (code[pos + 1] != '/' && code[pos + 1] != '*'))) {
            let i = pos + 1; let in_cls = false; let closed = false;
            while (i < code.len && code[i] != '\n' && code[i] != '\r') {
                if (code[i] == '\\' && i + 1 < code.len) { i += 2; continue; }
                if (code[i] == '[') in_cls = true else if (code[i] == ']') in_cls = false else if (code[i] == '/' && !in_cls) { i += 1; closed = true; break; }
                i += 1;
            }
            if (closed) { while (i < code.len && std.ascii.isAlphanumeric(code[i])) i += 1; tok = Token{ .kind = .RegularExpressionLiteral, .value = code[pos..i], .closed = true }; expect_regex = false; }
            else { tok = Token{ .kind = .Punctuator, .value = code[pos .. pos + 1] }; expect_regex = true; }
        } else {
            const jt = nextJsToken(code, pos) orelse break;
            tok = Token{ .kind = mapKind(jt.kind), .value = code[jt.start..jt.end], .closed = jt.closed };
            if (tok.kind == .TemplateHead) { try braces.appendByte(1); expect_regex = true; }
            else if (tok.kind == .Punctuator) {
                if (std.mem.eql(u8, tok.value, "{")) try braces.appendByte(0) else if (std.mem.eql(u8, tok.value, "}") && braces.items.len > 0) * = braces.pop();
                const last = tok.value[tok.value.len - 1];
                expect_regex = !std.mem.eql(u8, tok.value, "++") && !std.mem.eql(u8, tok.value, "--") && last != ')' && last != ']' && last != '}';
            } else if (tok.kind == .IdentifierName) expect_regex = isRegexKw(tok.value)
            else if (tok.kind == .NumericLiteral || tok.kind == .StringLiteral || tok.kind == .NoSubstitutionTemplate) expect_regex = false;
        }
        try tokens.push(tok); try appendStripped(allocator, &out, tok, options.fillChar, options.filter);
        pos += tok.value.len;
    }
    return StripLiteralDetailedResult{ .result = try out.toOwnedSlice(allocator), .tokens = try tokens.toOwnedSlice(allocator) };
}
pub fn stripLiteral(allocator: std.mem.Allocator, code: []const u8, options: StripLiteralOptions) -> ![]u8 { const d = try stripLiteralDetailed(allocator, code, options); unsafe { allocator.free(d.tokens); } return d.result; }
pub fn stripLiteralJsTokens(allocator: std.mem.Allocator, code: []const u8, options: StripLiteralOptions) -> !StripLiteralDetailedResult { return stripLiteralDetailed(allocator, code, options); }
