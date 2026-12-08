// Core Directives, WhitespacePattern, and TemplatableReader for js-beautify
const std = @import("std");
import { isAlpha, isDigit, isSpace } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
import { InputScanner, isAsciiWordChar } from "./input_scanner.cp";
import { DirectivesInfo } from "./token.cp";
import { TemplatingConfig } from "./options.cp";

pub struct Directives {
    pub start_block: []const u8,
    pub end_block: []const u8,

    pub static fn init(start_block: []const u8, end_block: []const u8): Directives {
        return Directives{
            start_block: start_block,
            end_block: end_block,
        };
    }

    pub fn getDirectives(text: []const u8): DirectivesInfo {
        let info = DirectivesInfo{};
        if (text.len < _.start_block.len + _.end_block.len + 10) {
            return info;
        }
        if (!std.mem.startsWith(u8, text, _.start_block)) {
            return info;
        }
        if (!std.mem.endsWith(u8, text, _.end_block)) {
            return info;
        }

        let pos: usize = _.start_block.len;
        const limit: usize = text.len - _.end_block.len;
        const prefix = " beautify";
        if (pos + prefix.len > limit or !std.mem.eql(u8, text[pos .. pos + prefix.len], prefix)) {
            return info;
        }
        pos += prefix.len;

        let count: usize = 0;
        while (pos < limit) {
            if (text[pos] != ' ') {
                return DirectivesInfo{};
            }
            pos += 1;
            if (pos >= limit) {
                break;
            }
            const key_start = pos;
            while (pos < limit and isAsciiWordChar(text[pos])) : (pos += 1) {}
            if (pos == key_start or pos >= limit or text[pos] != ':') {
                return DirectivesInfo{};
            }
            const key = text[key_start..pos];
            pos += 1;
            const val_start = pos;
            while (pos < limit and isAsciiWordChar(text[pos])) : (pos += 1) {}
            if (pos == val_start) {
                return DirectivesInfo{};
            }
            const val = text[val_start..pos];
            info.set(key, val);
            count += 1;
            if (pos < limit and text[pos] == ' ' and pos + 1 == limit) {
                pos += 1;
                break;
            }
        }
        if (count == 0 or pos != limit) {
            return DirectivesInfo{};
        }
        return info;
    }

    pub fn readIgnored(scanner: *InputScanner): []const u8 {
        const start = scanner.position;
        const s = scanner.input;
        let pos = scanner.position;
        while (pos < s.len) {
            if (pos + _.start_block.len <= s.len and
                std.mem.eql(u8, s[pos .. pos + _.start_block.len], _.start_block)) {
                let p = pos + _.start_block.len;
                if (p < s.len and isSpace(s[p])) {
                    p += 1;
                    const kw = "beautify";
                    if (p + kw.len <= s.len and std.mem.eql(u8, s[p .. p + kw.len], kw)) {
                        p += kw.len;
                        if (p < s.len and isSpace(s[p])) {
                            p += 1;
                            const ign = "ignore:end";
                            if (p + ign.len <= s.len and std.mem.eql(u8, s[p .. p + ign.len], ign)) {
                                p += ign.len;
                                if (p < s.len and isSpace(s[p])) {
                                    p += 1;
                                    if (p + _.end_block.len <= s.len and
                                        std.mem.eql(u8, s[p .. p + _.end_block.len], _.end_block)) {
                                        const end_pos = p + _.end_block.len;
                                        scanner.position = end_pos;
                                        return s[start..end_pos];
                                    }
                                }
                            }
                        }
                    }
                }
            }
            pos += 1;
        }
        scanner.position = s.len;
        return s[start..s.len];
    }
}

pub fn isUnicodeJsWhitespace(cp: u32): bool {
    if (cp == ' ' or cp == '\t' or cp == 0x00A0 or cp == 0x1680 or cp == 0x180E) {
        return true;
    }
    if (cp >= 0x2000 and cp <= 0x200A) {
        return true;
    }
    return cp == 0x202F or cp == 0x205F or cp == 0x3000 or cp == 0xFEFF;
}

pub fn isJsNewlineCodepoint(cp: u32): bool {
    return cp == '\n' or cp == '\r' or cp == 0x2028 or cp == 0x2029;
}

pub struct WhitespaceScanner {
    pub unicode_mode: bool = false,
    pub newline_count: usize = 0,
    pub whitespace_before_token: []const u8 = "",

    pub static fn init(unicode_mode: bool): WhitespaceScanner {
        return WhitespaceScanner{
            unicode_mode: unicode_mode,
        };
    }

    pub fn read(*_, scanner: *InputScanner): []const u8 {
        _.newline_count = 0;
        _.whitespace_before_token = "";

        const start = scanner.position;
        let last_line_start = start;
        const s = scanner.input;

        while (scanner.position < s.len) {
            const b = s[scanner.position];
            if (b == ' ' or b == '\t') {
                scanner.position += 1;
                continue;
            }
            if (b == '\r') {
                scanner.position += 1;
                if (scanner.position < s.len and s[scanner.position] == '\n') {
                    scanner.position += 1;
                }
                _.newline_count += 1;
                last_line_start = scanner.position;
                continue;
            }
            if (b == '\n') {
                scanner.position += 1;
                _.newline_count += 1;
                last_line_start = scanner.position;
                continue;
            }
            if (_.unicode_mode and b >= 0x80) {
                const decoded = decodeCodepoint(s, scanner.position);
                if (!decoded.valid) break;
                if (isJsNewlineCodepoint(decoded.codepoint)) {
                    scanner.position += decoded.len;
                    _.newline_count += 1;
                    last_line_start = scanner.position;
                    continue;
                }
                if (isUnicodeJsWhitespace(decoded.codepoint)) {
                    scanner.position += decoded.len;
                    continue;
                }
            }
            break;
        }

        if (scanner.position > start) {
            _.whitespace_before_token = s[last_line_start..scanner.position];
        }
        return s[start..scanner.position];
    }
}

pub struct TemplatableReader {
    pub disabled_angular: bool = true,
    pub disabled_django: bool = true,
    pub disabled_erb: bool = true,
    pub disabled_handlebars: bool = true,
    pub disabled_php: bool = true,
    pub disabled_smarty: bool = true,

    pub excluded_angular: bool = false,
    pub excluded_django: bool = false,
    pub excluded_erb: bool = false,
    pub excluded_handlebars: bool = false,
    pub excluded_php: bool = false,
    pub excluded_smarty: bool = false,

    pub static fn fromConfig(cfg: TemplatingConfig): TemplatableReader {
        return TemplatableReader{
            disabled_angular: !cfg.isEnabled("angular"),
            disabled_django: !cfg.isEnabled("django"),
            disabled_erb: !cfg.isEnabled("erb"),
            disabled_handlebars: !cfg.isEnabled("handlebars"),
            disabled_php: !cfg.isEnabled("php"),
            disabled_smarty: !cfg.isEnabled("smarty"),
        };
    }

    pub fn excludeHandlebars(): TemplatableReader {
        return TemplatableReader{
            disabled_angular: _.disabled_angular,
            disabled_django: _.disabled_django,
            disabled_erb: _.disabled_erb,
            disabled_handlebars: _.disabled_handlebars,
            disabled_php: _.disabled_php,
            disabled_smarty: _.disabled_smarty,
            excluded_angular: _.excluded_angular,
            excluded_django: _.excluded_django,
            excluded_erb: _.excluded_erb,
            excluded_handlebars: true,
            excluded_php: _.excluded_php,
            excluded_smarty: _.excluded_smarty,
        };
    }

    pub fn readTemplate(scanner: *InputScanner): []const u8 {
        const c_opt = scanner.peek0();
        if (c_opt == null) {
            return "";
        }
        const c = c_opt.?;
        if (c == '<') {
            const p1 = scanner.peek1() ?? 0;
            if (!_.disabled_php and !_.excluded_php and p1 == '?') {
                if (scanner.hasPrefix("<?php") or scanner.hasPrefix("<?=") or scanner.hasPrefix("<? ")) {
                    return scanner.readUntilLiteral("?>", true);
                }
            }
            if (!_.disabled_erb and !_.excluded_erb and p1 == '%') {
                const p2 = scanner.peek2() ?? 0;
                if (p2 != '%') {
                    const start = scanner.position;
                    scanner.position += 2;
                    while (scanner.position + 1 < scanner.input.len) {
                        if (scanner.input[scanner.position] == '%' and scanner.input[scanner.position + 1] == '>') {
                            if (scanner.position == start + 2 or scanner.input[scanner.position - 1] != '%') {
                                scanner.position += 2;
                                return scanner.input[start..scanner.position];
                            }
                        }
                        scanner.position += 1;
                    }
                    scanner.position = scanner.input.len;
                    return scanner.input[start..scanner.position];
                }
            }
        } else if (c == '{') {
            if (!_.disabled_handlebars and !_.excluded_handlebars) {
                if (scanner.hasPrefix("{{!--")) {
                    return scanner.readUntilLiteral("--}}", true);
                }
                if (scanner.hasPrefix("{{{")) {
                    return scanner.readUntilLiteral("}}}", true);
                }
                if (scanner.hasPrefix("{{")) {
                    return scanner.readUntilLiteral("}}", true);
                }
            }
            if (!_.disabled_django) {
                if (!_.excluded_django and !_.excluded_handlebars and scanner.hasPrefix("{{")) {
                    return scanner.readUntilLiteral("}}", true);
                }
                if (!_.excluded_django) {
                    if (scanner.hasPrefix("{#")) {
                        return scanner.readUntilLiteral("#}", true);
                    }
                    if (scanner.hasPrefix("{%")) {
                        return scanner.readUntilLiteral("%}", true);
                    }
                }
            }
            if (!_.disabled_smarty and _.disabled_django and _.disabled_handlebars) {
                if (scanner.hasPrefix("{*")) {
                    return scanner.readUntilLiteral("*}", true);
                }
                if (scanner.hasPrefix("{literal}")) {
                    return scanner.readUntilLiteral("{/literal}", true);
                }
                const p1 = scanner.peek1() ?? 0;
                if (p1 != 0 and p1 != '}' and p1 != '{' and !isSpace(p1)) {
                    return scanner.readUntilLiteral("}", true);
                }
            }
        }
        return "";
    }

    pub fn isAtTemplateStart(scanner: *InputScanner): bool {
        const c = scanner.peek0() ?? return false;
        if (c == '<') {
            if (!_.disabled_php and (scanner.hasPrefix("<?php") or scanner.hasPrefix("<?=") or scanner.hasPrefix("<? "))) {
                return true;
            }
            if (!_.disabled_erb and scanner.hasPrefix("<%") and (scanner.peek2() ?? 0) != '%') {
                return true;
            }
        } else if (c == '{') {
            if ((!_.disabled_handlebars or !_.disabled_angular) and scanner.hasPrefix("{{")) {
                return true;
            }
            if (!_.disabled_django and (scanner.hasPrefix("{%") or scanner.hasPrefix("{{") or scanner.hasPrefix("{#"))) {
                return true;
            }
            if (!_.disabled_smarty and _.disabled_django and _.disabled_handlebars) {
                const p1 = scanner.peek1() ?? 0;
                if (p1 != 0 and p1 != '}' and p1 != '{' and !isSpace(p1)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn readUntilStopBytes(scanner: *InputScanner, stop_bytes: []const u8, until_after: bool): []const u8 {
        const start = scanner.position;
        while (scanner.hasNext()) {
            const tmpl = _.readTemplate(scanner);
            if (tmpl.len > 0) {
                continue;
            }
            const b = scanner.peek0().?;
            if (std.mem.indexOfScalar(u8, stop_bytes, b) != null) {
                if (until_after) {
                    scanner.position += 1;
                }
                break;
            }
            scanner.position += 1;
        }
        return scanner.input[start..scanner.position];
    }
}
