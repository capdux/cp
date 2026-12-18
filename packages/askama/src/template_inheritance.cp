// askama/src/template_inheritance.cp — Template inheritance ({% extends %}, {% block %}, {{ super() }}) and macros.
// Implements Askama's Jinja2 block override & inheritance resolution on top of TemplateRegistry.

import { CpVec } from "cap:collections";
import {
    AskamaError,
    AskamaResult,
    ByteBuf,
    strEq,
    strStartsWith,
    appendStr,
    trimAsciiSlice,
} from "./error.cp";
import { ValuesStore } from "./values.cp";
import { TemplateConfig, TemplateRegistry, renderTemplateWithConfig } from "./template_eval.cp";

pub struct NamedBlock {
    name: []const u8 = "";
    content: []const u8 = "";
}

pub struct ParsedExtends {
    has_extends: bool = false;
    parent_name: []const u8 = "";
    blocks: CpVec<NamedBlock> = CpVec<NamedBlock>.new();

    pub static fn empty(): ParsedExtends {
        return ParsedExtends{
            has_extends: false,
            parent_name: "",
            blocks: CpVec<NamedBlock>.new(),
        };
    }

    pub fn findBlock(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.blocks.len) {
            const b = _.blocks.at(i);
            if (strEq(b.name, name)) {
                return b.content;
            }
            i += 1;
        }
        return null;
    }

    pub fn blockCount(): usize {
        return _.blocks.len;
    }
}

pub fn extractExtendsAndBlocks(src: []const u8): ParsedExtends {
    let out = ParsedExtends.empty();
    let i: usize = 0;
    while (i + 1 < src.len) {
        if (src[i] == '{' && src[i + 1] == '%') {
            const tag_end = findBlockTagClose(src, i + 2);
            if (tag_end == src.len) {
                break;
            }
            const tag_inner = trimAsciiSlice(src[i + 2 .. tag_end]);
            if (strStartsWith(tag_inner, "extends ")) {
                const raw = trimAsciiSlice(tag_inner[8 .. tag_inner.len]);
                out.has_extends = true;
                out.parent_name = stripQuotes(raw);
                i = tag_end + 2;
                continue;
            }
            if (strStartsWith(tag_inner, "block ")) {
                const bname = trimAsciiSlice(tag_inner[6 .. tag_inner.len]);
                const body_start = tag_end + 2;
                const end_pos = findMatchingEndblock(src, body_start);
                if (end_pos.found) {
                    out.blocks.push(NamedBlock{
                        name: bname,
                        content: src[body_start .. end_pos.body_end],
                    });
                    i = end_pos.after_tag;
                    continue;
                }
            }
            i = tag_end + 2;
        } else {
            i += 1;
        }
    }
    return out;
}

struct EndblockMatch {
    found: bool = false;
    body_end: usize = 0;
    after_tag: usize = 0;
}

fn findBlockTagClose(src: []const u8, start: usize): usize {
    let i = start;
    while (i + 1 < src.len) {
        if (src[i] == '%' && src[i + 1] == '}') {
            return i;
        }
        i += 1;
    }
    return src.len;
}

fn findMatchingEndblock(src: []const u8, start: usize): EndblockMatch {
    let depth: usize = 1;
    let i = start;
    while (i + 1 < src.len) {
        if (src[i] == '{' && src[i + 1] == '%') {
            const close = findBlockTagClose(src, i + 2);
            if (close == src.len) {
                break;
            }
            const inner = trimAsciiSlice(src[i + 2 .. close]);
            if (strStartsWith(inner, "block ")) {
                depth += 1;
            } else if (strEq(inner, "endblock") || strStartsWith(inner, "endblock ")) {
                depth -= 1;
                if (depth == 0) {
                    return EndblockMatch{
                        found: true,
                        body_end: i,
                        after_tag: close + 2,
                    };
                }
            }
            i = close + 2;
        } else {
            i += 1;
        }
    }
    return EndblockMatch{ found: false, body_end: 0, after_tag: 0 };
}

fn stripQuotes(s: []const u8): []const u8 {
    if (s.len >= 2 && ((s[0] == '"' && s[s.len - 1] == '"') || (s[0] == '\'' && s[s.len - 1] == '\''))) {
        return s[1 .. s.len - 1];
    }
    return s;
}

fn substituteSuper(child_body: []const u8, parent_body: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(child_body.len + parent_body.len);
    const marker = "{{ super() }}";
    const marker_tight = "{{super()}}";
    let i: usize = 0;
    while (i < child_body.len) {
        if (i + marker.len <= child_body.len && strEq(child_body[i .. i + marker.len], marker)) {
            appendStr(*out, parent_body);
            i += marker.len;
        } else if (i + marker_tight.len <= child_body.len && strEq(child_body[i .. i + marker_tight.len], marker_tight)) {
            appendStr(*out, parent_body);
            i += marker_tight.len;
        } else {
            out.push(child_body[i]);
            i += 1;
        }
    }
    return out;
}

pub fn mergeTemplateWithParent(parent_src: []const u8, child_parsed: ParsedExtends): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(parent_src.len);
    let i: usize = 0;
    while (i < parent_src.len) {
        if (i + 1 < parent_src.len && parent_src[i] == '{' && parent_src[i + 1] == '%') {
            const close = findBlockTagClose(parent_src, i + 2);
            if (close < parent_src.len) {
                const inner = trimAsciiSlice(parent_src[i + 2 .. close]);
                if (strStartsWith(inner, "block ")) {
                    const bname = trimAsciiSlice(inner[6 .. inner.len]);
                    const body_start = close + 2;
                    const end_m = findMatchingEndblock(parent_src, body_start);
                    if (end_m.found) {
                        const parent_body = parent_src[body_start .. end_m.body_end];
                        if (override_body := child_parsed.findBlock(bname)) {
                            const merged = substituteSuper(override_body, parent_body);
                            appendStr(*out, merged.asSlice());
                        } else {
                            appendStr(*out, parent_body);
                        }
                        i = end_m.after_tag;
                        continue;
                    }
                }
            }
        }
        out.push(parent_src[i]);
        i += 1;
    }
    return out;
}

pub fn stripStandaloneBlocks(src: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(src.len);
    let i: usize = 0;
    while (i < src.len) {
        if (i + 1 < src.len && src[i] == '{' && src[i + 1] == '%') {
            const close = findBlockTagClose(src, i + 2);
            if (close < src.len) {
                const inner = trimAsciiSlice(src[i + 2 .. close]);
                if (strStartsWith(inner, "block ") || strEq(inner, "endblock") || strStartsWith(inner, "endblock ")) {
                    i = close + 2;
                    continue;
                }
            }
        }
        out.push(src[i]);
        i += 1;
    }
    return out;
}

pub struct InheritanceEngine {
    registry: TemplateRegistry = TemplateRegistry.new();
    max_depth: usize = 16;

    pub static fn new(): InheritanceEngine {
        return InheritanceEngine{
            registry: TemplateRegistry.new(),
            max_depth: 16,
        };
    }

    pub fn withConfig(*_, cfg: TemplateConfig) {
        _.registry.withConfig(cfg);
    }

    pub fn register(*_, name: []const u8, source: []const u8) {
        _.registry.register(name, source);
    }

    pub fn resolveSource(name: []const u8): AskamaResult<ByteBuf> {
        const src_opt = _.registry.getPartial(name);
        if (src := src_opt) {
            return _.resolveRecursive(src, 0);
        }
        return AskamaResult<ByteBuf>.fail(AskamaError.keyMissing(name));
    }

    fn resolveRecursive(src: []const u8, depth: usize): AskamaResult<ByteBuf> {
        if (depth >= _.max_depth) {
            return AskamaResult<ByteBuf>.fail(AskamaError.custom("template inheritance cycle or max depth exceeded"));
        }
        const parsed = extractExtendsAndBlocks(src);
        if (!parsed.has_extends) {
            return AskamaResult<ByteBuf>.success(stripStandaloneBlocks(src));
        }
        const parent_opt = _.registry.getPartial(parsed.parent_name);
        if (parent_src := parent_opt) {
            const merged = mergeTemplateWithParent(parent_src, parsed);
            const merged_parsed = extractExtendsAndBlocks(merged.asSlice());
            if (merged_parsed.has_extends) {
                return _.resolveRecursive(merged.asSlice(), depth + 1);
            }
            return AskamaResult<ByteBuf>.success(stripStandaloneBlocks(merged.asSlice()));
        }
        return AskamaResult<ByteBuf>.fail(AskamaError.keyMissing(parsed.parent_name));
    }

    pub fn render(name: []const u8, values: *ValuesStore): AskamaResult<ByteBuf> {
        const resolved = _.resolveSource(name);
        if (!resolved.ok) {
            return resolved;
        }
        return renderTemplateWithConfig(resolved.value.asSlice(), values, _.registry.config);
    }
}

// ============================================================================
// Reusable Template Macro Expansion
// ============================================================================

pub struct TemplateMacro {
    name: []const u8 = "";
    param_names: CpVec<[]const u8> = CpVec<[]const u8>.new();
    body: []const u8 = "";

    pub static fn new(name: []const u8, body: []const u8): TemplateMacro {
        return TemplateMacro{
            name: name,
            param_names: CpVec<[]const u8>.new(),
            body: body,
        };
    }

    pub fn addParam(*_, pname: []const u8) {
        _.param_names.push(pname);
    }

    pub fn invoke(args: []const []const u8, cfg: TemplateConfig): AskamaResult<ByteBuf> {
        let store = ValuesStore.new();
        let count = _.param_names.len;
        if (args.len < count) {
            count = args.len;
        }
        let i: usize = 0;
        while (i < count) {
            store.setStr(_.param_names.at(i), args[i]);
            i += 1;
        }
        return renderTemplateWithConfig(_.body, *store, cfg);
    }
}

pub struct TemplateMacroRegistry {
    macros: CpVec<TemplateMacro> = CpVec<TemplateMacro>.new();
    config: TemplateConfig = TemplateConfig.html();

    pub static fn new(): TemplateMacroRegistry {
        return TemplateMacroRegistry{
            macros: CpVec<TemplateMacro>.new(),
            config: TemplateConfig.html(),
        };
    }

    pub fn withConfig(*_, cfg: TemplateConfig) {
        _.config = cfg;
    }

    pub fn register(*_, mac: TemplateMacro) {
        let i: usize = 0;
        while (i < _.macros.len) {
            if (strEq(_.macros.at(i).name, mac.name)) {
                _.macros.set(i, mac);
                return;
            }
            i += 1;
        }
        _.macros.push(mac);
    }

    pub fn contains(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.macros.len) {
            if (strEq(_.macros.at(i).name, name)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.macros.len;
    }

    pub fn call(name: []const u8, args: []const []const u8): AskamaResult<ByteBuf> {
        let i: usize = 0;
        while (i < _.macros.len) {
            const m = _.macros.at(i);
            if (strEq(m.name, name)) {
                return m.invoke(args, _.config);
            }
            i += 1;
        }
        return AskamaResult<ByteBuf>.fail(AskamaError.keyMissing(name));
    }
}
