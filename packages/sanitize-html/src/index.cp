// Source: npm/sanitize-html@2.18.2 (https://github.com/apostrophecms/apostrophe, MIT) | Upstream LOC: 1322 -> CP LOC: 1419 (107.3%)
// Pure CP migration of apostrophecms/sanitize-html@2.18.2 — HTML allowlist sanitizer.
// Reuses cap:html for entity unescaping, escaping, and srcset candidate parsing.

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

export {
    MAX_IFRAME_FALLBACK_DEPTH,
    SanitizeError,
    DisallowedTagsMode,
    HtmlAttr,
    AttrSpec,
    TagAttrRule,
    TagSchemeRule,
    TagClassRule,
    StylePropRule,
    TagStyleRule,
    StaticAttr,
    TagTransform,
    FrameInfo,
    ExclusiveFilterFn,
    TextFilterFn,
    MEDIA_TAGS,
    VULNERABLE_TAGS,
    SVG_ANIMATION_TAGS,
    ALWAYS_URL_ATTRIBUTES,
    DEFAULT_NON_TEXT_TAGS,
    DEFAULT_ALLOWED_EMPTY_ATTRIBUTES,
    DEFAULT_SELF_CLOSING,
    DEFAULT_ALLOWED_SCHEMES,
    DEFAULT_ALLOWED_SCHEMES_APPLIED_TO_ATTRIBUTES,
    DEFAULT_ALLOWED_TAGS,
    DEFAULT_ALLOWED_ATTRIBUTES,
    NON_BOOLEAN_ATTRIBUTES,
    SanitizeOptions,
    defaultOptions,
    simpleTransform,
    listContains,
    listContainsIgnoreCase,
} from "./defaults.cp";

export {
    isValidHtmlAttributeName,
    matchGlob,
    escapeHtmlAlloc,
    unescapeHtmlAlloc,
    isAlwaysUrlAttribute,
    extractScheme,
    isNaughtyHref,
    extractHostname,
    isAllowedIframeUrl,
    sanitizeSrcset,
    filterClasses,
    filterStyleAttribute,
} from "./helpers.cp";

import {
    MAX_IFRAME_FALLBACK_DEPTH,
    SanitizeError,
    DisallowedTagsMode,
    HtmlAttr,
    TagTransform,
    FrameInfo,
    MEDIA_TAGS,
    SVG_ANIMATION_TAGS,
    SanitizeOptions,
    listContains,
    listContainsIgnoreCase,
} from "./defaults.cp";

import {
    isAsciiSpace,
    trimAscii,
    toLowerAlloc,
    isValidHtmlAttributeName,
    matchGlob,
    escapeHtmlAlloc,
    unescapeHtmlAlloc,
    isAlwaysUrlAttribute,
    isNaughtyHref,
    isAllowedIframeUrl,
    sanitizeSrcset,
    filterClasses,
    filterStyleAttribute,
    replaceCdataOutsideXml,
} from "./helpers.cp";

struct Frame {
    tag: []u8,
    tag_position: usize,
    opening_tag_length: usize = 0,
    attrib_count: usize = 0,
    text: std.ArrayList(u8) = std.ArrayList(u8).empty,
    media_children_count: usize = 0,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tag); }
        _.text.deinit(alloc);
    }
}

struct ParsedTag {
    name: []u8,
    is_closing: bool = false,
    self_closing: bool = false,
    attrs: std.ArrayList(HtmlAttr) = std.ArrayList(HtmlAttr).empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        for (i of 0.._.attrs.items.len) {
            unsafe { alloc.free(_.attrs.items[i].name); }
            unsafe { alloc.free(_.attrs.items[i].value); }
        }
        _.attrs.deinit(alloc);
    }
}

fn isTagAllowed(name: []const u8, options: SanitizeOptions): bool {
    if (options.allow_all_tags) return true;
    return listContains(options.allowed_tags, name);
}

fn findTransform(name: []const u8, options: SanitizeOptions): TagTransform? {
    for (i of 0..options.transform_tags.len) {
        if (std.mem.eql(u8, options.transform_tags[i].from_tag, name)) {
            return options.transform_tags[i];
        }
    }
    return null;
}

fn isAttrAllowedForTag(tag_name: []const u8, attr_name: []const u8, attr_val: []const u8, options: SanitizeOptions): bool {
    if (options.allow_all_attributes) return true;
    for (i of 0..options.allowed_attributes.len) {
        const rule = options.allowed_attributes[i];
        if (!std.mem.eql(u8, rule.tag, tag_name) and !std.mem.eql(u8, rule.tag, "*")) continue;
        for (a of 0..rule.attrs.len) {
            if (matchGlob(rule.attrs[a], attr_name)) return true;
        }
        for (s of 0..rule.specs.len) {
            const spec = rule.specs[s];
            if (std.mem.eql(u8, spec.name, attr_name)) {
                if (spec.values.len == 0) return true;
                if (spec.multiple) {
                    let all_ok = true;
                    let idx: usize = 0;
                    while (idx < attr_val.len) {
                        while (idx < attr_val.len and isAsciiSpace(attr_val[idx])) idx += 1;
                        const st = idx;
                        while (idx < attr_val.len and !isAsciiSpace(attr_val[idx])) idx += 1;
                        if (idx > st and !listContains(spec.values, attr_val[st..idx])) {
                            all_ok = false;
                            break;
                        }
                    }
                    if (all_ok) return true;
                } else if (listContains(spec.values, attr_val)) {
                    return true;
                }
            }
        }
    }
    return false;
}

fn isUrlAttribute(attr_name: []const u8, options: SanitizeOptions): bool {
    if (isAlwaysUrlAttribute(attr_name)) return true;
    return listContainsIgnoreCase(options.allowed_schemes_applied_to_attributes, attr_name);
}

struct ParseTagResult {
    found: bool = false,
    tag: ParsedTag = ParsedTag{ .name = "" },
    next_pos: usize = 0,
}

fn parseTagAt(alloc: std.mem.Allocator, input: []const u8, start: usize, options: SanitizeOptions): ParseTagResult ! SanitizeError {
    if (start + 1 >= input.len or input[start] != '<') return ParseTagResult{ .found = false };
    let i = start + 1;
    let is_closing = false;
    if (i < input.len and input[i] == '/') {
        is_closing = true;
        i += 1;
    }
    if (i >= input.len) return ParseTagResult{ .found = false };
    const first = input[i];
    const is_alpha = (first >= 'a' and first <= 'z') or (first >= 'A' and first <= 'Z');
    if (!is_alpha) return ParseTagResult{ .found = false };

    const name_start = i;
    while (i < input.len and !isAsciiSpace(input[i]) and input[i] != '>' and input[i] != '/') i += 1;
    const raw_name = input[name_start..i];
    const lower_name = if (options.xml_mode)
        (unsafe { alloc.dupe(u8, raw_name) } catch return SanitizeError.OutOfMemory)
    else
        try toLowerAlloc(alloc, raw_name);

    let parsed = ParsedTag{ .name = lower_name, .is_closing = is_closing };
    errdefer parsed.deinit(alloc);

    while (i < input.len) {
        while (i < input.len and isAsciiSpace(input[i])) i += 1;
        if (i >= input.len) break;
        if (input[i] == '>') {
            i += 1;
            break;
        }
        if (input[i] == '/') {
            if (i + 1 < input.len and input[i + 1] == '>') {
                parsed.self_closing = true;
                i += 2;
                break;
            }
            i += 1;
            continue;
        }

        // Parse attribute name
        const aname_start = i;
        while (i < input.len and !isAsciiSpace(input[i]) and input[i] != '=' and input[i] != '>' and input[i] != '/') {
            i += 1;
        }
        if (i == aname_start) {
            i += 1;
            continue;
        }
        const raw_aname = input[aname_start..i];
        const aname = if (options.xml_mode)
            (unsafe { alloc.dupe(u8, raw_aname) } catch return SanitizeError.OutOfMemory)
        else
            try toLowerAlloc(alloc, raw_aname);

        while (i < input.len and isAsciiSpace(input[i])) i += 1;
        let has_value = false;
        let aval: []u8 = unsafe { alloc.alloc(u8, 0) } catch {
            unsafe { alloc.free(aname); }
            return SanitizeError.OutOfMemory;
        };

        if (i < input.len and input[i] == '=') {
            has_value = true;
            i += 1;
            while (i < input.len and isAsciiSpace(input[i])) i += 1;
            let raw_val: []const u8 = "";
            if (i < input.len and (input[i] == '"' or input[i] == '\'')) {
                const quote = input[i];
                i += 1;
                const vstart = i;
                while (i < input.len and input[i] != quote) i += 1;
                raw_val = input[vstart..i];
                if (i < input.len and input[i] == quote) i += 1;
            } else {
                const vstart = i;
                while (i < input.len and !isAsciiSpace(input[i]) and input[i] != '>') i += 1;
                raw_val = input[vstart..i];
            }
            unsafe { alloc.free(aval); }
            aval = if (options.decode_entities)
                (unescapeHtmlAlloc(alloc, raw_val) catch |e| {
                    unsafe { alloc.free(aname); }
                    return e;
                })
            else
                (unsafe { alloc.dupe(u8, raw_val) } catch {
                    unsafe { alloc.free(aname); }
                    return SanitizeError.OutOfMemory;
                });
        }

        if (!is_closing) {
            parsed.attrs.append(alloc, HtmlAttr{ .name = aname, .value = aval, .has_value = has_value }) catch {
                unsafe { alloc.free(aname); }
                unsafe { alloc.free(aval); }
                return SanitizeError.OutOfMemory;
            };
        } else {
            unsafe { alloc.free(aname); }
            unsafe { alloc.free(aval); }
        }
    }

    return ParseTagResult{ .found = true, .tag = parsed, .next_pos = i };
}

fn findClosingTag(input: []const u8, start_pos: usize, tag_name: []const u8): usize? {
    let i = start_pos;
    while (i + 3 + tag_name.len <= input.len) {
        if (input[i] == '<' and input[i + 1] == '/') {
            const end_name = i + 2 + tag_name.len;
            if (std.ascii.eqlIgnoreCase(input[i + 2 .. end_name], tag_name)) {
                let k = end_name;
                while (k < input.len and isAsciiSpace(input[k])) k += 1;
                if (k < input.len and input[k] == '>') return i;
            }
        }
        i += 1;
    }
    return null;
}

/// Public entry point matching npm `sanitize-html(dirty, options)`.
pub fn sanitizeHtml(alloc: std.mem.Allocator, dirty: []const u8, options: SanitizeOptions): ([]u8) ! SanitizeError {
    return sanitizeHtmlInternal(alloc, dirty, options, 0, 0);
}

fn sanitizeHtmlInternal(
    alloc: std.mem.Allocator,
    dirty: []const u8,
    options: SanitizeOptions,
    base_depth: usize,
    iframe_fallback_depth: usize,
): ([]u8) ! SanitizeError {
    if (dirty.len == 0) {
        return unsafe { alloc.alloc(u8, 0) } catch return SanitizeError.OutOfMemory;
    }

    const work_html = if (!options.xml_mode)
        try replaceCdataOutsideXml(alloc, dirty)
    else
        (unsafe { alloc.dupe(u8, dirty) } catch return SanitizeError.OutOfMemory);
    defer { unsafe { alloc.free(work_html); } }

    let result = OwnedBytes.init(alloc);

    let stack = ManagedVec<Frame>.init(alloc);
    defer {
        for (s of 0..stack.items.len) stack.items[s].deinit(alloc);
        stack.deinit();
    }

    let skip_map_depth: usize = 0;
    let depth: usize = base_depth;
    let non_text_depth: usize = 0;
    let completely_discard_depth: usize = 0;
    let in_discarded_iframe: bool = false;
    let html_boundary_active: bool = !options.enforce_html_boundary;

    let pos: usize = 0;
    while (pos < work_html.len) {
        if (work_html[pos] == '<') {
            // HTML comments: <!-- ... -->
            if (pos + 4 <= work_html.len and std.mem.eql(u8, work_html[pos .. pos + 4], "<!--")) {
                if (end_idx := std.mem.indexOfPos(u8, work_html, pos + 4, "-->")) {
                    pos = end_idx + 3;
                } else {
                    pos = work_html.len;
                }
                continue;
            }
            // Doctype / bogus comments: <! ... > or <? ... >
            if (pos + 1 < work_html.len and (work_html[pos + 1] == '!' or work_html[pos + 1] == '?')) {
                if (gt := std.mem.indexOfScalarPos(u8, work_html, pos + 2, '>')) {
                    pos = gt + 1;
                } else {
                    pos = work_html.len;
                }
                continue;
            }

            const parsed_res = try parseTagAt(alloc, work_html, pos, options);
            if (parsed_res.found) {
                let tag = parsed_res.tag;
                defer tag.deinit(alloc);
                pos = parsed_res.next_pos;

                if (options.enforce_html_boundary and std.mem.eql(u8, tag.name, "html")) {
                    html_boundary_active = !tag.is_closing;
                    continue;
                }
                if (!html_boundary_active) continue;

                if (!tag.is_closing) {
                    // Handle opening tag
                    if (non_text_depth > 0 or completely_discard_depth > 0) {
                        if (listContains(options.non_text_tags, tag.name)) non_text_depth += 1;
                        if (completely_discard_depth > 0) completely_discard_depth += 1;
                        continue;
                    }

                    // Apply transformTags
                    let eff_name = unsafe { alloc.dupe(u8, tag.name) } catch return SanitizeError.OutOfMemory;
                    defer { unsafe { alloc.free(eff_name); } }
                    if (tr := findTransform(tag.name, options)) {
                        unsafe { alloc.free(eff_name); }
                        eff_name = unsafe { alloc.dupe(u8, tr.to_tag) } catch return SanitizeError.OutOfMemory;
                        if (!tr.merge_attribs) {
                            for (a of 0..tag.attrs.items.len) {
                                unsafe { alloc.free(tag.attrs.items[a].name); }
                                unsafe { alloc.free(tag.attrs.items[a].value); }
                            }
                            tag.attrs.clearRetainingCapacity();
                        }
                        for (a of 0..tr.add_attribs.len) {
                            const sa = tr.add_attribs[a];
                            let replaced = false;
                            for (k of 0..tag.attrs.items.len) {
                                if (std.mem.eql(u8, tag.attrs.items[k].name, sa.name)) {
                                    unsafe { alloc.free(tag.attrs.items[k].value); }
                                    tag.attrs.items[k].value = unsafe { alloc.dupe(u8, sa.value) } catch return SanitizeError.OutOfMemory;
                                    tag.attrs.items[k].has_value = true;
                                    replaced = true;
                                    break;
                                }
                            }
                            if (!replaced) {
                                const k_dup = unsafe { alloc.dupe(u8, sa.name) } catch return SanitizeError.OutOfMemory;
                                const v_dup = unsafe { alloc.dupe(u8, sa.value) } catch {
                                    unsafe { alloc.free(k_dup); }
                                    return SanitizeError.OutOfMemory;
                                };
                                tag.attrs.append(alloc, HtmlAttr{ .name = k_dup, .value = v_dup, .has_value = true }) catch {
                                    unsafe { alloc.free(k_dup); }
                                    unsafe { alloc.free(v_dup); }
                                    return SanitizeError.OutOfMemory;
                                };
                            }
                        }
                    }

                    let allowed = isTagAllowed(eff_name, options);
                    if (limit := options.nesting_limit) {
                        if (depth >= limit) allowed = false;
                    }

                    // Check iframe hostname restrictions
                    if (allowed and std.mem.eql(u8, eff_name, "iframe")) {
                        let src_ok = false;
                        for (a of 0..tag.attrs.items.len) {
                            if (std.mem.eql(u8, tag.attrs.items[a].name, "src")) {
                                src_ok = isAllowedIframeUrl(tag.attrs.items[a].value, options);
                                break;
                            }
                        }
                        if (!src_ok and (options.allowed_iframe_hostnames.len > 0 or options.allowed_iframe_domains.len > 0)) {
                            allowed = false;
                        }
                    }

                    const is_self_closing = tag.self_closing or listContains(options.self_closing, eff_name);

                    if (!allowed) {
                        if (listContains(options.non_text_tags, eff_name)) {
                            if (!is_self_closing) {
                                if (close_pos := findClosingTag(work_html, pos, tag.name)) {
                                    if (gt := std.mem.indexOfScalarPos(u8, work_html, close_pos, '>')) {
                                        pos = gt + 1;
                                    }
                                } else {
                                    non_text_depth += 1;
                                }
                            }
                            continue;
                        }
                        if (options.disallowed_tags_mode == DisallowedTagsMode.CompletelyDiscard) {
                            if (!is_self_closing) completely_discard_depth += 1;
                            continue;
                        }
                        if (options.disallowed_tags_mode == DisallowedTagsMode.Escape or
                            options.disallowed_tags_mode == DisallowedTagsMode.RecursiveEscape)
                        {
                            result.appendSlice("&lt;") catch return SanitizeError.OutOfMemory;
                            result.appendSlice(eff_name) catch return SanitizeError.OutOfMemory;
                            for (a of 0..tag.attrs.items.len) {
                                const attr = tag.attrs.items[a];
                                if (!isValidHtmlAttributeName(attr.name)) continue;
                                result.appendByte(' ') catch return SanitizeError.OutOfMemory;
                                result.appendSlice(attr.name) catch return SanitizeError.OutOfMemory;
                                if (attr.has_value) {
                                    const esc_v = try escapeHtmlAlloc(alloc, attr.value, true);
                                    defer { unsafe { alloc.free(esc_v); } }
                                    result.appendSlice("=\"") catch return SanitizeError.OutOfMemory;
                                    result.appendSlice(esc_v) catch return SanitizeError.OutOfMemory;
                                    result.appendByte('"') catch return SanitizeError.OutOfMemory;
                                }
                            }
                            if (is_self_closing) result.appendSlice(" /") catch return SanitizeError.OutOfMemory;
                            result.appendSlice("&gt;") catch return SanitizeError.OutOfMemory;
                            if (!is_self_closing) skip_map_depth += 1;
                            continue;
                        }
                        // Default: Discard tag, keep inner content (special-case iframe fallback)
                        if (std.mem.eql(u8, eff_name, "iframe") and !is_self_closing) {
                            in_discarded_iframe = true;
                        }
                        if (!is_self_closing) skip_map_depth += 1;
                        continue;
                    }

                    // Tag is allowed: emit opening tag and filter attributes
                    const tag_pos = result.items.len;
                    result.append(alloc, '<') catch return SanitizeError.OutOfMemory;
                    result.appendSlice(alloc, eff_name) catch return SanitizeError.OutOfMemory;

                    const is_svg_anim = listContains(&SVG_ANIMATION_TAGS, eff_name);
                    let svg_targets_url = false;
                    if (is_svg_anim) {
                        for (a of 0..tag.attrs.items.len) {
                            if (std.ascii.eqlIgnoreCase(tag.attrs.items[a].name, "attributename")) {
                                if (isUrlAttribute(trimAscii(tag.attrs.items[a].value), options)) {
                                    svg_targets_url = true;
                                }
                            }
                        }
                    }

                    let kept_attrs: usize = 0;
                    for (a of 0..tag.attrs.items.len) {
                        const attr = tag.attrs.items[a];
                        if (!isValidHtmlAttributeName(attr.name)) continue;
                        if (!isAttrAllowedForTag(eff_name, attr.name, attr.value, options)) continue;

                        if (svg_targets_url and (std.ascii.eqlIgnoreCase(attr.name, "from") or
                            std.ascii.eqlIgnoreCase(attr.name, "to") or
                            std.ascii.eqlIgnoreCase(attr.name, "by") or
                            std.ascii.eqlIgnoreCase(attr.name, "values")))
                        {
                            if (try isNaughtyHref(alloc, eff_name, attr.value, options)) continue;
                        }

                        if (isUrlAttribute(attr.name, options)) {
                            if (try isNaughtyHref(alloc, eff_name, attr.value, options)) continue;
                        }

                        let final_val: []u8 = undefined;
                        if (std.mem.eql(u8, attr.name, "srcset")) {
                            final_val = try sanitizeSrcset(alloc, eff_name, attr.value, options);
                        } else if (std.mem.eql(u8, attr.name, "class")) {
                            final_val = try filterClasses(alloc, eff_name, attr.value, options.allowed_classes);
                        } else if (std.mem.eql(u8, attr.name, "style") and options.parse_style_attributes) {
                            final_val = try filterStyleAttribute(alloc, eff_name, attr.value, options.allowed_styles);
                        } else {
                            final_val = unsafe { alloc.dupe(u8, attr.value) } catch return SanitizeError.OutOfMemory;
                        }
                        defer { unsafe { alloc.free(final_val); } }

                        if (final_val.len == 0 and !listContains(options.allowed_empty_attributes, attr.name)) {
                            if (listContains(options.non_boolean_attributes, attr.name) or attr.has_value) {
                                if (std.mem.eql(u8, attr.name, "class") or std.mem.eql(u8, attr.name, "style")) continue;
                            }
                        }

                        result.append(alloc, ' ') catch return SanitizeError.OutOfMemory;
                        result.appendSlice(alloc, attr.name) catch return SanitizeError.OutOfMemory;
                        if (final_val.len > 0 or listContains(options.allowed_empty_attributes, attr.name)) {
                            const esc_v = try escapeHtmlAlloc(alloc, final_val, true);
                            defer { unsafe { alloc.free(esc_v); } }
                            result.appendSlice(alloc, "=\"") catch return SanitizeError.OutOfMemory;
                            result.appendSlice(alloc, esc_v) catch return SanitizeError.OutOfMemory;
                            result.append(alloc, '"') catch return SanitizeError.OutOfMemory;
                        } else if (!listContains(options.non_boolean_attributes, attr.name) and !attr.has_value) {
                            // Boolean attribute without value
                        } else {
                            result.appendSlice(alloc, "=\"\"") catch return SanitizeError.OutOfMemory;
                        }
                        kept_attrs += 1;
                    }

                    if (is_self_closing) {
                        result.appendSlice(alloc, " />") catch return SanitizeError.OutOfMemory;
                        if (stack.items.len > 0 and listContains(&MEDIA_TAGS, eff_name)) {
                            stack.items[stack.items.len - 1].media_children_count += 1;
                        }
                    } else {
                        result.append(alloc, '>') catch return SanitizeError.OutOfMemory;
                        const frame_name = unsafe { alloc.dupe(u8, eff_name) } catch return SanitizeError.OutOfMemory;
                        stack.append(alloc, Frame{
                            .tag = frame_name,
                            .tag_position = tag_pos,
                            .opening_tag_length = result.items.len - tag_pos,
                            .attrib_count = kept_attrs,
                        }) catch {
                            unsafe { alloc.free(frame_name); }
                            return SanitizeError.OutOfMemory;
                        };
                        depth += 1;
                    }
                } else {
                    // Handle closing tag
                    if (non_text_depth > 0) {
                        if (listContains(options.non_text_tags, tag.name)) non_text_depth -= 1;
                        continue;
                    }
                    if (completely_discard_depth > 0) {
                        completely_discard_depth -= 1;
                        continue;
                    }

                    let eff_close: []const u8 = tag.name;
                    if (tr := findTransform(tag.name, options)) eff_close = tr.to_tag;

                    if (std.mem.eql(u8, eff_close, "iframe") and in_discarded_iframe) {
                        in_discarded_iframe = false;
                        if (skip_map_depth > 0) skip_map_depth -= 1;
                        continue;
                    }

                    if (!isTagAllowed(eff_close, options)) {
                        if (options.disallowed_tags_mode == DisallowedTagsMode.Escape or
                            options.disallowed_tags_mode == DisallowedTagsMode.RecursiveEscape)
                        {
                            result.appendSlice(alloc, "&lt;/") catch return SanitizeError.OutOfMemory;
                            result.appendSlice(alloc, eff_close) catch return SanitizeError.OutOfMemory;
                            result.appendSlice(alloc, "&gt;") catch return SanitizeError.OutOfMemory;
                        }
                        if (skip_map_depth > 0) skip_map_depth -= 1;
                        continue;
                    }

                    if (listContains(options.self_closing, eff_close)) continue;

                    if (stack.items.len > 0) {
                        let popped = stack.pop().?;
                        defer popped.deinit(alloc);
                        if (depth > base_depth) depth -= 1;

                        let should_drop = false;
                        if (ef := options.exclusive_filter) {
                            const info = FrameInfo{
                                .tag = popped.tag,
                                .text = popped.text.items,
                                .attrib_count = popped.attrib_count,
                                .media_children_count = popped.media_children_count,
                            };
                            should_drop = ef(info);
                        }

                        if (should_drop) {
                            result.items.len = popped.tag_position;
                        } else {
                            if (stack.items.len > 0) {
                                stack.items[stack.items.len - 1].text.appendSlice(alloc, popped.text.items) catch return SanitizeError.OutOfMemory;
                                if (listContains(&MEDIA_TAGS, popped.tag)) {
                                    stack.items[stack.items.len - 1].media_children_count += 1;
                                }
                            }
                            result.appendSlice(alloc, "</") catch return SanitizeError.OutOfMemory;
                            result.appendSlice(alloc, popped.tag) catch return SanitizeError.OutOfMemory;
                            result.append(alloc, '>') catch return SanitizeError.OutOfMemory;
                        }
                    }
                }
                continue;
            }
        }

        // Plain text segment until next '<'
        const text_start = pos;
        pos += 1;
        while (pos < work_html.len and work_html[pos] != '<') pos += 1;
        if (!html_boundary_active or non_text_depth > 0 or completely_discard_depth > 0) continue;

        const raw_text = work_html[text_start..pos];
        const decoded_text = if (options.decode_entities)
            try unescapeHtmlAlloc(alloc, raw_text)
        else
            (unsafe { alloc.dupe(u8, raw_text) } catch return SanitizeError.OutOfMemory);
        defer { unsafe { alloc.free(decoded_text); } }

        if (in_discarded_iframe and iframe_fallback_depth < MAX_IFRAME_FALLBACK_DEPTH) {
            const sub = try sanitizeHtmlInternal(alloc, decoded_text, options, depth, iframe_fallback_depth + 1);
            defer { unsafe { alloc.free(sub); } }
            result.appendSlice(alloc, sub) catch return SanitizeError.OutOfMemory;
            continue;
        }

        let escaped = try escapeHtmlAlloc(alloc, decoded_text, false);
        defer { unsafe { alloc.free(escaped); } }

        const parent_tag: []const u8 = if (stack.items.len > 0) stack.items[stack.items.len - 1].tag else "";
        if (tf := options.text_filter) {
            const filtered = try tf(alloc, escaped, parent_tag);
            defer { unsafe { alloc.free(filtered); } }
            result.appendSlice(alloc, filtered) catch return SanitizeError.OutOfMemory;
            if (stack.items.len > 0) {
                stack.items[stack.items.len - 1].text.appendSlice(alloc, filtered) catch return SanitizeError.OutOfMemory;
            }
        } else {
            result.appendSlice(alloc, escaped) catch return SanitizeError.OutOfMemory;
            if (stack.items.len > 0) {
                stack.items[stack.items.len - 1].text.appendSlice(alloc, escaped) catch return SanitizeError.OutOfMemory;
            }
        }
    }

    // Close any unclosed open tags left on the stack
    while (stack.items.len > 0) {
        let popped = stack.pop().?;
        defer popped.deinit(alloc);
        result.appendSlice(alloc, "</") catch return SanitizeError.OutOfMemory;
        result.appendSlice(alloc, popped.tag) catch return SanitizeError.OutOfMemory;
        result.append(alloc, '>') catch return SanitizeError.OutOfMemory;
    }

    return result.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}
