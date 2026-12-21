// packages/dotenv/src/parse.cp — .env line parser, escapes, and variable substitution

const std = @import("std");
import { CpVec } from "cap:collections";
import { DotenvError } from "./errors.cp";

pub struct EnvEntry {
    pub key: string = "";
    pub value: string = "";
    pub has_value: bool = false;
}

pub struct SubstitutionMap {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    keys: CpVec<string> = CpVec<string>.new();
    values: CpVec<([]const u8)?> = CpVec<([]const u8)?>.new();

    pub static fn init(alloc: std.mem.Allocator): SubstitutionMap {
        return SubstitutionMap { alloc: alloc, keys: CpVec<string>.new(), values: CpVec<([]const u8)?>.new() };
    }

    pub fn deinit(*_) {
        for (i of 0.._.keys.len) {
            if (k := _.keys.get(i)) unsafe { _.alloc.free(k); }
            if (opt := _.values.get(i)) {
                if (v := opt) unsafe { _.alloc.free(v); }
            }
        }
        _.keys.deinit();
        _.values.deinit();
    }

    pub fn insert(*_, key: string, val: ([]const u8)?) {
        for (i of 0.._.keys.len) {
            if (existing := _.keys.get(i)) {
                if (std.mem.eql(u8, existing, key)) {
                    if (old_opt := _.values.get(i)) {
                        if (old_v := old_opt) unsafe { _.alloc.free(old_v); }
                    }
                    const next_v: ([]const u8)? = if (v := val) (unsafe { _.alloc.dupe(u8, v) } catch null) else null;
                    _.values.set(i, next_v);
                    return;
                }
            }
        }
        const k_dup = unsafe { _.alloc.dupe(u8, key) } catch return;
        const v_dup: ([]const u8)? = if (v := val) (unsafe { _.alloc.dupe(u8, v) } catch null) else null;
        _.keys.push(k_dup);
        _.values.push(v_dup);
    }

    pub fn get(key: string): ([]const u8)? {
        for (i of 0.._.keys.len) {
            if (existing := _.keys.get(i)) {
                if (std.mem.eql(u8, existing, key)) {
                    if (opt := _.values.get(i)) return opt;
                    return null;
                }
            }
        }
        return null;
    }
}

pub struct ParsedLine {
    pub has_item: bool = false;
    pub key: string = "";
    pub value: string = "";
    pub err: DotenvError = DotenvError {};
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub fn isOk(): bool { return _.err.isOk(); }
    pub fn deinit(*_) {
        if (_.key.len > 0) { unsafe { _.alloc.free(_.key); } _.key = ""; }
        if (_.value.len > 0) { unsafe { _.alloc.free(_.value); } _.value = ""; }
        _.err.deinit();
    }
}

enum SubstitutionMode { None, Block, EscapedBlock }

fn isAsciiAlpha(c: u8): bool { return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z'); }
fn isAsciiAlnum(c: u8): bool { return isAsciiAlpha(c) or (c >= '0' and c <= '9'); }
fn isWhitespace(c: u8): bool { return c == ' ' or c == '\t' or c == '\r' or c == '\n'; }

fn trimEndWhitespace(s: string): string {
    let end = s.len;
    while (end > 0 and isWhitespace(s[end - 1])) end -= 1;
    return s[0..end];
}

fn readProcessEnv(alloc: std.mem.Allocator, name: string): ([]const u8)? {
    if (name.len == 0) return null;
    const zname = alloc.dupeSentinel(u8, name, 0) catch return null;
    defer { unsafe { alloc.free(zname); } }
    const raw = std.c.getenv(zname) orelse return null;
    return std.mem.span(raw);
}

struct LineParser {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    original_line: string = "";
    line: string = "";
    pos: usize = 0;

    static fn init(alloc: std.mem.Allocator, raw_line: string): LineParser {
        return LineParser { alloc: alloc, original_line: raw_line, line: trimEndWhitespace(raw_line), pos: 0 };
    }

    fn makeErr(): DotenvError { return DotenvError.lineParse(_.alloc, _.original_line, _.pos); }

    fn skipWhitespace(*_) {
        let idx: usize = 0;
        while (idx < _.line.len and isWhitespace(_.line[idx])) idx += 1;
        _.pos += idx;
        _.line = _.line[idx..];
    }

    fn expectEqual(*_): bool {
        if (_.line.len == 0 or _.line[0] != '=') return false;
        _.line = _.line[1..];
        _.pos += 1;
        return true;
    }

    fn parseKey(*_): ([]const u8)? {
        if (_.line.len == 0 or (!isAsciiAlpha(_.line[0]) and _.line[0] != '_')) return null;
        let idx: usize = 0;
        while (idx < _.line.len and (isAsciiAlnum(_.line[idx]) or _.line[idx] == '_' or _.line[idx] == '.')) idx += 1;
        const key_slice = _.line[0..idx];
        _.pos += idx;
        _.line = _.line[idx..];
        return key_slice;
    }
}

fn appendBytes(out: *CpVec<u8>, s: string) {
    for (i of 0..s.len) out.push(s[i]);
}

fn applySubstitution(alloc: std.mem.Allocator, sub_data: *SubstitutionMap, sub_name: *CpVec<u8>, out: *CpVec<u8>) {
    if (sub_name.len == 0) return;
    const name = sub_name.asSlice();
    if (env_val := readProcessEnv(alloc, name)) {
        appendBytes(out, env_val);
    } else if (stored := sub_data.get(name)) {
        appendBytes(out, stored);
    }
    sub_name.clear();
}

fn parseValue(alloc: std.mem.Allocator, input: string, sub_data: *SubstitutionMap, err_out: *DotenvError): ([]const u8)? {
    let strong_quote = false;
    let weak_quote = false;
    let escaped = false;
    let expecting_end = false;
    let output: CpVec<u8> = CpVec<u8>.new();
    defer output.deinit();
    let sub_mode = SubstitutionMode.None;
    let sub_name: CpVec<u8> = CpVec<u8>.new();
    defer sub_name.deinit();

    for (index of 0..input.len) {
        const c = input[index];
        if (expecting_end) {
            if (c == ' ' or c == '\t') continue;
            if (c == '#') break;
            err_out.* = DotenvError.lineParse(alloc, input, index);
            return null;
        } else if (escaped) {
            if (c == '\\' or c == '\'' or c == '"' or c == '$' or c == ' ') {
                output.push(c);
            } else if (c == 'n') {
                output.push('\n');
            } else {
                err_out.* = DotenvError.lineParse(alloc, input, index);
                return null;
            }
            escaped = false;
        } else if (strong_quote) {
            if (c == '\'') strong_quote = false else output.push(c);
        } else if (sub_mode != SubstitutionMode.None) {
            if (isAsciiAlnum(c) or c == '_') {
                sub_name.push(c);
            } else if (sub_mode == SubstitutionMode.Block) {
                if (c == '{' and sub_name.len == 0) {
                    sub_mode = SubstitutionMode.EscapedBlock;
                } else {
                    applySubstitution(alloc, sub_data, &sub_name, &output);
                    if (c == '$') {
                        sub_mode = SubstitutionMode.Block;
                    } else {
                        sub_mode = SubstitutionMode.None;
                        if (weak_quote and c == '"') weak_quote = false
                        else if (!weak_quote and (c == ' ' or c == '\t')) expecting_end = true
                        else output.push(c);
                    }
                }
            } else if (c == '}') {
                sub_mode = SubstitutionMode.None;
                applySubstitution(alloc, sub_data, &sub_name, &output);
            } else {
                sub_name.push(c);
            }
        } else if (c == '$') {
            sub_mode = SubstitutionMode.Block;
        } else if (weak_quote) {
            if (c == '"') weak_quote = false
            else if (c == '\\') escaped = true
            else output.push(c);
        } else if (c == '\'') {
            strong_quote = true;
        } else if (c == '"') {
            weak_quote = true;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == ' ' or c == '\t') {
            expecting_end = true;
        } else {
            output.push(c);
        }
    }

    if (sub_mode == SubstitutionMode.EscapedBlock or strong_quote or weak_quote) {
        err_out.* = DotenvError.lineParse(alloc, input, if (input.len == 0) 0 else input.len - 1);
        return null;
    }
    applySubstitution(alloc, sub_data, &sub_name, &output);
    return unsafe { alloc.dupe(u8, output.asSlice()) } catch null;
}

/// Parse a single `.env` line with escape handling and `$VAR` / `${VAR}` substitution.
pub fn parseLine(alloc: std.mem.Allocator, raw_line: string, sub_data: *SubstitutionMap): ParsedLine {
    let parser = LineParser.init(alloc, raw_line);
    parser.skipWhitespace();
    if (parser.line.len == 0 or parser.line[0] == '#') return ParsedLine { alloc: alloc };

    let key = parser.parseKey() orelse return ParsedLine { err: parser.makeErr(), alloc: alloc };
    parser.skipWhitespace();
    if (std.mem.eql(u8, key, "export")) {
        if (!parser.expectEqual()) {
            key = parser.parseKey() orelse return ParsedLine { err: parser.makeErr(), alloc: alloc };
            parser.skipWhitespace();
            if (!parser.expectEqual()) return ParsedLine { err: parser.makeErr(), alloc: alloc };
        }
    } else if (!parser.expectEqual()) {
        return ParsedLine { err: parser.makeErr(), alloc: alloc };
    }
    parser.skipWhitespace();

    const key_owned = unsafe { alloc.dupe(u8, key) } catch return ParsedLine { err: DotenvError.ioOther("out of memory"), alloc: alloc };
    if (parser.line.len == 0 or parser.line[0] == '#') {
        sub_data.insert(key_owned, null);
        return ParsedLine { has_item: true, key: key_owned, value: "", alloc: alloc };
    }
    let val_err = DotenvError.ok();
    const parsed_val = parseValue(alloc, parser.line, sub_data, &val_err) orelse {
        unsafe { alloc.free(key_owned); }
        return ParsedLine { err: val_err, alloc: alloc };
    };
    sub_data.insert(key_owned, parsed_val);
    return ParsedLine { has_item: true, key: key_owned, value: parsed_val, alloc: alloc };
}
