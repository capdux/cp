// Origin: Absorbed from DeerFlow 2.0 feishu.py & feishu_card_interaction.py (MIT, bytedance/deer-flow)
// Pure-CP, zero-FFI Feishu Interactive Card Schema 2.0 Builder, Callback Parser (v2 & legacy v1),
// Toast / In-Place Card Update Response Builder, Pending Card Registry, and Approval Workflow.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { JsonParser, JsonValue } from "cap:json";
import { FeishuError, appendJsonEscapedStr, rewriteFeishuCardMarkdown } from "./feishu.cp";

// ============================================================================
// 1. Constants, Errors & Card Schema 2.0 Enums
// ============================================================================

pub const MAX_CLARIFICATION_CARD_OPTIONS: usize = 4;
pub const DEFAULT_PENDING_CARD_TTL_SECS: i64 = 30 * 60;
pub const DEFAULT_PENDING_CARD_MAX_ENTRIES: usize = 1000;

pub err FeishuCardError {
    OutOfMemory,
    InvalidJson,
    InvalidCallback,
    MissingField,
    InvalidTemplateColor,
    TooManyOptions,
    EmptyOptions,
    PendingCardNotFound,
    PendingCardExpired,
    NotOriginator,
    InvalidOption,
    DuplicateToken,
    InvalidAction,
    InvalidConfig,
    EncodingFailed,
}

/// All 12 official Feishu Interactive Card Schema 2.0 header template colors.
pub enum CardTemplateColor {
    Blue, Wathet, Turquoise, Green, Yellow, Orange,
    Red, Carmine, Violet, Purple, Indigo, Grey,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Blue => "blue", .Wathet => "wathet", .Turquoise => "turquoise",
            .Green => "green", .Yellow => "yellow", .Orange => "orange",
            .Red => "red", .Carmine => "carmine", .Violet => "violet",
            .Purple => "purple", .Indigo => "indigo", .Grey => "grey",
        };
    }

    pub static fn parse(raw: []const u8): CardTemplateColor? {
        if (std.mem.eql(u8, raw, "blue")) return .Blue;
        if (std.mem.eql(u8, raw, "wathet")) return .Wathet;
        if (std.mem.eql(u8, raw, "turquoise")) return .Turquoise;
        if (std.mem.eql(u8, raw, "green")) return .Green;
        if (std.mem.eql(u8, raw, "yellow")) return .Yellow;
        if (std.mem.eql(u8, raw, "orange")) return .Orange;
        if (std.mem.eql(u8, raw, "red")) return .Red;
        if (std.mem.eql(u8, raw, "carmine")) return .Carmine;
        if (std.mem.eql(u8, raw, "violet")) return .Violet;
        if (std.mem.eql(u8, raw, "purple")) return .Purple;
        if (std.mem.eql(u8, raw, "indigo")) return .Indigo;
        if (std.mem.eql(u8, raw, "grey") || std.mem.eql(u8, raw, "gray")) return .Grey;
        return null;
    }
}

pub enum CardButtonType {
    Default, Primary, Danger, PrimaryFilled, DangerFilled, Laser,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Default => "default", .Primary => "primary", .Danger => "danger",
            .PrimaryFilled => "primary_filled", .DangerFilled => "danger_filled", .Laser => "laser",
        };
    }
}

pub enum CardToastType {
    Info, Success, Warning, Error,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Info => "info", .Success => "success", .Warning => "warning", .Error => "error",
        };
    }
}

pub enum CardStreamStatus {
    Thinking, Streaming, Completed, Failed, Cancelled,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Thinking => "thinking", .Streaming => "streaming", .Completed => "completed",
            .Failed => "failed", .Cancelled => "cancelled",
        };
    }

    pub fn defaultLabel(): []const u8 {
        return switch (_) {
            .Thinking => "⏳ 思考中...", .Streaming => "⚡ 生成中...",
            .Completed => "✅ 已完成", .Failed => "❌ 执行失败", .Cancelled => "⏹ 已取消",
        };
    }

    pub fn templateColor(): CardTemplateColor {
        return switch (_) {
            .Thinking => .Wathet, .Streaming => .Blue,
            .Completed => .Green, .Failed => .Red, .Cancelled => .Grey,
        };
    }
}

pub enum ApprovalRiskLevel {
    Low, Medium, High, Critical,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Low => "LOW", .Medium => "MEDIUM", .High => "HIGH", .Critical => "CRITICAL",
        };
    }

    pub fn templateColor(): CardTemplateColor {
        return switch (_) {
            .Low => .Turquoise, .Medium => .Yellow, .High => .Orange, .Critical => .Red,
        };
    }
}

pub enum ApprovalDecisionKind {
    Approved, Rejected, NotOriginator, ExpiredOrUnknown, InvalidAction,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Approved => "approved", .Rejected => "rejected",
            .NotOriginator => "not_originator", .ExpiredOrUnknown => "expired_or_unknown",
            .InvalidAction => "invalid_action",
        };
    }
}

// ============================================================================
// 2. Card Element Specifications
// ============================================================================

pub struct CardConfirmModal {
    title: []const u8,
    text: []const u8,
    confirm_text: []const u8 = "确认",
    cancel_text: []const u8 = "取消",
}

pub struct CardButtonSpec {
    label: []const u8,
    btn_type: CardButtonType = .Default,
    value_json: []const u8 = "{}",
    name: []const u8 = "",
    disabled: bool = false,
    confirm: CardConfirmModal? = null,
}

pub struct CardSelectOption {
    label: []const u8,
    value: []const u8,
}

pub struct CardInputSpec {
    name: []const u8,
    placeholder: []const u8 = "",
    default_value: []const u8 = "",
    label: []const u8 = "",
    required: bool = false,
    max_length: usize = 0,
}

pub struct CardDivField {
    content_md: []const u8,
    is_short: bool = true,
}

// ============================================================================
// 3. Internal JSON & Element Serialization Helpers
// ============================================================================

fn cardOwnStr(alloc: std.mem.Allocator, src: []const u8): FeishuCardError!OwnedBytes {
    return OwnedBytes.fromSlice(alloc, src) catch return FeishuCardError.OutOfMemory;
}

fn cardAppendEscaped(out: *OwnedBytes, src: []const u8): FeishuCardError!void {
    appendJsonEscapedStr(out, src) catch e => {
        return switch (e) {
            FeishuError.OutOfMemory => FeishuCardError.OutOfMemory,
            else => FeishuCardError.EncodingFailed,
        };
    };
}

fn cardAppendU64(out: *OwnedBytes, val: u64): FeishuCardError!void {
    let buf: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(buf[0..], "{d}", .{val}) catch return FeishuCardError.EncodingFailed;
    out.appendSlice(formatted) catch return FeishuCardError.OutOfMemory;
}

fn jsonObjGetStr(obj: JsonValue, key: []const u8): []const u8 {
    if (obj.tag != .Object) return "";
    let i: usize = 0;
    while (i < obj.obj_val.len) : (i += 1) {
        if (std.mem.eql(u8, obj.obj_val[i].key, key)) {
            return if (obj.obj_val[i].value.tag == .String) obj.obj_val[i].value.str_val else "";
        }
    }
    return "";
}

fn ownJsonPath2(alloc: std.mem.Allocator, root: JsonValue, k1: []const u8, k2: []const u8): FeishuCardError!OwnedBytes {
    if (o1 := root.get(k1)) {
        if (o1.isObject()) return cardOwnStr(alloc, jsonObjGetStr(o1, k2));
    }
    return OwnedBytes.init(alloc);
}

fn ownJsonPath3(alloc: std.mem.Allocator, root: JsonValue, k1: []const u8, k2: []const u8, k3: []const u8): FeishuCardError!OwnedBytes {
    if (o1 := root.get(k1)) {
        if (o1.isObject()) return ownJsonPath2(alloc, o1, k2, k3);
    }
    return OwnedBytes.init(alloc);
}

fn serializeJsonValue(out: *OwnedBytes, val: JsonValue): FeishuCardError!void {
    switch (val.tag) {
        .Null => out.appendSlice("null") catch return FeishuCardError.OutOfMemory,
        .Bool => out.appendSlice(if (val.bool_val) "true" else "false") catch return FeishuCardError.OutOfMemory,
        .Number => {
            let num_buf: [64]u8 = undefined;
            const floored = @floor(val.num_val);
            if (floored == val.num_val && val.num_val >= -9007199254740992.0 && val.num_val <= 9007199254740992.0) {
                const iv = val.num_val as i64;
                const s = std.fmt.bufPrint(num_buf[0..], "{d}", .{iv}) catch return FeishuCardError.EncodingFailed;
                out.appendSlice(s) catch return FeishuCardError.OutOfMemory;
            } else {
                const s = std.fmt.bufPrint(num_buf[0..], "{d}", .{val.num_val}) catch return FeishuCardError.EncodingFailed;
                out.appendSlice(s) catch return FeishuCardError.OutOfMemory;
            }
        },
        .String => cardAppendEscaped(out, val.str_val)?,
        .Array => {
            out.appendByte('[') catch return FeishuCardError.OutOfMemory;
            let i: usize = 0;
            while (i < val.arr_val.len) : (i += 1) {
                if (i > 0) out.appendByte(',') catch return FeishuCardError.OutOfMemory;
                serializeJsonValue(out, val.arr_val[i])?;
            }
            out.appendByte(']') catch return FeishuCardError.OutOfMemory;
        },
        .Object => {
            out.appendByte('{') catch return FeishuCardError.OutOfMemory;
            let i: usize = 0;
            while (i < val.obj_val.len) : (i += 1) {
                if (i > 0) out.appendByte(',') catch return FeishuCardError.OutOfMemory;
                cardAppendEscaped(out, val.obj_val[i].key)?;
                out.appendByte(':') catch return FeishuCardError.OutOfMemory;
                serializeJsonValue(out, val.obj_val[i].value)?;
            }
            out.appendByte('}') catch return FeishuCardError.OutOfMemory;
        },
    }
}

fn serializeButtonElement(out: *OwnedBytes, btn: CardButtonSpec, form_action_type: []const u8): FeishuCardError!void {
    out.appendSlice("{\"tag\":\"button\",\"type\":") catch return FeishuCardError.OutOfMemory;
    cardAppendEscaped(out, btn.btn_type.asStr())?;
    if (btn.name.len > 0) {
        out.appendSlice(",\"name\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, btn.name)?;
    }
    if (form_action_type.len > 0) {
        out.appendSlice(",\"form_action_type\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, form_action_type)?;
    }
    out.appendSlice(",\"text\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
    cardAppendEscaped(out, btn.label)?;
    out.appendByte('}') catch return FeishuCardError.OutOfMemory;
    if (btn.disabled) out.appendSlice(",\"disabled\":true") catch return FeishuCardError.OutOfMemory;
    out.appendSlice(",\"value\":") catch return FeishuCardError.OutOfMemory;
    out.appendSlice(if (btn.value_json.len > 0) btn.value_json else "{}") catch return FeishuCardError.OutOfMemory;

    if (cm := btn.confirm) {
        out.appendSlice(",\"confirm\":{\"title\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, cm.title)?;
        out.appendSlice("},\"text\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, cm.text)?;
        out.appendSlice("},\"confirm_text\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, cm.confirm_text)?;
        out.appendSlice("},\"cancel_text\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, cm.cancel_text)?;
        out.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
    }
    out.appendByte('}') catch return FeishuCardError.OutOfMemory;
}

fn serializeInputElement(out: *OwnedBytes, spec: CardInputSpec): FeishuCardError!void {
    out.appendSlice("{\"tag\":\"input\",\"name\":") catch return FeishuCardError.OutOfMemory;
    cardAppendEscaped(out, spec.name)?;
    if (spec.required) out.appendSlice(",\"required\":true") catch return FeishuCardError.OutOfMemory;
    if (spec.max_length > 0) {
        out.appendSlice(",\"max_length\":") catch return FeishuCardError.OutOfMemory;
        cardAppendU64(out, spec.max_length as u64)?;
    }
    if (spec.placeholder.len > 0) {
        out.appendSlice(",\"placeholder\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, spec.placeholder)?;
        out.appendByte('}') catch return FeishuCardError.OutOfMemory;
    }
    if (spec.default_value.len > 0) {
        out.appendSlice(",\"default_value\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, spec.default_value)?;
    }
    if (spec.label.len > 0) {
        out.appendSlice(",\"label\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(out, spec.label)?;
        out.appendByte('}') catch return FeishuCardError.OutOfMemory;
    }
    out.appendByte('}') catch return FeishuCardError.OutOfMemory;
}

// ============================================================================
// 4. FeishuCardBuilder (Interactive Card Schema 2.0 + v1 Compat)
// ============================================================================

struct OwnedHeaderTag {
    text: OwnedBytes,
    color: CardTemplateColor = .Blue,
    pub fn deinit(*_) { _.~init(); }
    ~init() { _.text.deinit(); }
}

pub struct FeishuCardBuilder {
    alloc: std.mem.Allocator,
    schema_v2: bool = true,
    wide_screen_mode: bool = true,
    update_multi: bool = true,
    streaming_mode: bool = false,
    body_padding: OwnedBytes,
    summary_text: OwnedBytes,
    has_header: bool = false,
    header_title: OwnedBytes,
    header_subtitle: OwnedBytes,
    header_template: CardTemplateColor = .Blue,
    header_tags: ManagedVec<OwnedHeaderTag>,
    elements: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): FeishuCardBuilder {
        return FeishuCardBuilder{
            alloc: alloc,
            body_padding: OwnedBytes.init(alloc),
            summary_text: OwnedBytes.init(alloc),
            header_title: OwnedBytes.init(alloc),
            header_subtitle: OwnedBytes.init(alloc),
            header_tags: ManagedVec<OwnedHeaderTag>.init(alloc),
            elements: ManagedVec<OwnedBytes>.init(alloc),
        };
    }

    pub fn setSchemaV2(*_, enabled: bool) { _.schema_v2 = enabled; }
    pub fn setWideScreen(*_, enabled: bool) { _.wide_screen_mode = enabled; }
    pub fn setUpdateMulti(*_, enabled: bool) { _.update_multi = enabled; }
    pub fn setStreamingMode(*_, enabled: bool) { _.streaming_mode = enabled; }

    pub fn setBodyPadding(*_, padding: []const u8): FeishuCardError!void {
        _.body_padding.clear();
        _.body_padding.appendSlice(padding) catch return FeishuCardError.OutOfMemory;
    }

    pub fn setSummary(*_, summary: []const u8): FeishuCardError!void {
        _.summary_text.clear();
        _.summary_text.appendSlice(summary) catch return FeishuCardError.OutOfMemory;
    }

    pub fn setHeader(*_, title: []const u8, subtitle: []const u8, template_color: CardTemplateColor): FeishuCardError!void {
        _.has_header = true;
        _.header_title.clear();
        _.header_title.appendSlice(title) catch return FeishuCardError.OutOfMemory;
        _.header_subtitle.clear();
        _.header_subtitle.appendSlice(subtitle) catch return FeishuCardError.OutOfMemory;
        _.header_template = template_color;
    }

    pub fn addHeaderTag(*_, tag_text: []const u8, color: CardTemplateColor): FeishuCardError!void {
        if (tag_text.len == 0) return;
        let owned = cardOwnStr(_.alloc, tag_text)?;
        errdefer owned.deinit();
        _.header_tags.push(OwnedHeaderTag{ text: owned, color: color }) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addMarkdown(*_, content: []const u8): FeishuCardError!void {
        let safe_md = rewriteFeishuCardMarkdown(_.alloc, content) catch return FeishuCardError.OutOfMemory;
        defer safe_md.deinit();
        return _.addRawMarkdown(safe_md.asSlice());
    }

    pub fn addRawMarkdown(*_, content: []const u8): FeishuCardError!void {
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        el.appendSlice("{\"tag\":\"markdown\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&el, content)?;
        el.appendByte('}') catch return FeishuCardError.OutOfMemory;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addPlainDiv(*_, content: []const u8): FeishuCardError!void {
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        el.appendSlice("{\"tag\":\"div\",\"text\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&el, content)?;
        el.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addLarkMdDiv(*_, content: []const u8): FeishuCardError!void {
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        el.appendSlice("{\"tag\":\"div\",\"text\":{\"tag\":\"lark_md\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&el, content)?;
        el.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addDivWithFields(*_, fields: []const CardDivField): FeishuCardError!void {
        if (fields.len == 0) return;
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        el.appendSlice("{\"tag\":\"div\",\"fields\":[") catch return FeishuCardError.OutOfMemory;
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            if (i > 0) el.appendByte(',') catch return FeishuCardError.OutOfMemory;
            el.appendSlice("{\"is_short\":") catch return FeishuCardError.OutOfMemory;
            el.appendSlice(if (fields[i].is_short) "true" else "false") catch return FeishuCardError.OutOfMemory;
            el.appendSlice(",\"text\":{\"tag\":\"lark_md\",\"content\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&el, fields[i].content_md)?;
            el.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
        }
        el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addDivider(*_): FeishuCardError!void {
        let el = cardOwnStr(_.alloc, "{\"tag\":\"hr\"}")?;
        errdefer el.deinit();
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addNote(*_, items: []const []const u8): FeishuCardError!void {
        if (items.len == 0) return;
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        if (_.schema_v2) {
            let joined = OwnedBytes.init(_.alloc);
            defer joined.deinit();
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (i > 0) joined.appendSlice(" · ") catch return FeishuCardError.OutOfMemory;
                joined.appendSlice(items[i]) catch return FeishuCardError.OutOfMemory;
            }
            el.appendSlice("{\"tag\":\"markdown\",\"text_size\":\"notation\",\"content\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&el, joined.asSlice())?;
            el.appendByte('}') catch return FeishuCardError.OutOfMemory;
        } else {
            el.appendSlice("{\"tag\":\"note\",\"elements\":[") catch return FeishuCardError.OutOfMemory;
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (i > 0) el.appendByte(',') catch return FeishuCardError.OutOfMemory;
                el.appendSlice("{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
                cardAppendEscaped(&el, items[i])?;
                el.appendByte('}') catch return FeishuCardError.OutOfMemory;
            }
            el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
        }
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addCollapsiblePanel(*_, title: []const u8, body_markdown: []const u8, expanded: bool, border_color: CardTemplateColor?): FeishuCardError!void {
        let safe_body = rewriteFeishuCardMarkdown(_.alloc, body_markdown) catch return FeishuCardError.OutOfMemory;
        defer safe_body.deinit();
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        el.appendSlice("{\"tag\":\"collapsible_panel\",\"expanded\":") catch return FeishuCardError.OutOfMemory;
        el.appendSlice(if (expanded) "true" else "false") catch return FeishuCardError.OutOfMemory;
        el.appendSlice(",\"header\":{\"title\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&el, title)?;
        el.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
        if (bc := border_color) {
            el.appendSlice(",\"border\":{\"color\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&el, bc.asStr())?;
            el.appendByte('}') catch return FeishuCardError.OutOfMemory;
        }
        el.appendSlice(",\"elements\":[{\"tag\":\"markdown\",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&el, safe_body.asSlice())?;
        el.appendSlice("}]}") catch return FeishuCardError.OutOfMemory;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addStreamingFooter(*_, status: CardStreamStatus, detail: []const u8, elapsed_ms: u64): FeishuCardError!void {
        _.addDivider()?;
        let line = OwnedBytes.init(_.alloc);
        defer line.deinit();
        line.appendSlice(status.defaultLabel()) catch return FeishuCardError.OutOfMemory;
        if (detail.len > 0) {
            line.appendSlice(" · ") catch return FeishuCardError.OutOfMemory;
            line.appendSlice(detail) catch return FeishuCardError.OutOfMemory;
        }
        if (elapsed_ms > 0) {
            line.appendSlice(" (") catch return FeishuCardError.OutOfMemory;
            cardAppendU64(&line, elapsed_ms)?;
            line.appendSlice("ms)") catch return FeishuCardError.OutOfMemory;
        }
        const notes: [1][]const u8 = [line.asSlice()];
        return _.addNote(notes[0..]);
    }

    pub fn addButtonRow(*_, buttons: []const CardButtonSpec): FeishuCardError!void {
        if (buttons.len == 0) return;
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        if (_.schema_v2) {
            el.appendSlice("{\"tag\":\"column_set\",\"flex_mode\":\"none\",\"horizontal_spacing\":\"small\",\"columns\":[") catch return FeishuCardError.OutOfMemory;
            let i: usize = 0;
            while (i < buttons.len) : (i += 1) {
                if (i > 0) el.appendByte(',') catch return FeishuCardError.OutOfMemory;
                el.appendSlice("{\"tag\":\"column\",\"width\":\"auto\",\"elements\":[") catch return FeishuCardError.OutOfMemory;
                serializeButtonElement(&el, buttons[i], "")?;
                el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
            }
            el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
        } else {
            el.appendSlice("{\"tag\":\"action\",\"actions\":[") catch return FeishuCardError.OutOfMemory;
            let i: usize = 0;
            while (i < buttons.len) : (i += 1) {
                if (i > 0) el.appendByte(',') catch return FeishuCardError.OutOfMemory;
                serializeButtonElement(&el, buttons[i], "")?;
            }
            el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
        }
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addSelectDropdown(
        *_,
        name: []const u8,
        placeholder: []const u8,
        options: []const CardSelectOption,
        initial_option: []const u8,
        value_json: []const u8,
    ): FeishuCardError!void {
        if (options.len == 0) return FeishuCardError.EmptyOptions;
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        el.appendSlice("{\"tag\":\"select_static\"") catch return FeishuCardError.OutOfMemory;
        if (name.len > 0) { el.appendSlice(",\"name\":") catch return FeishuCardError.OutOfMemory; cardAppendEscaped(&el, name)?; }
        if (placeholder.len > 0) {
            el.appendSlice(",\"placeholder\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&el, placeholder)?;
            el.appendByte('}') catch return FeishuCardError.OutOfMemory;
        }
        if (initial_option.len > 0) { el.appendSlice(",\"initial_option\":") catch return FeishuCardError.OutOfMemory; cardAppendEscaped(&el, initial_option)?; }
        if (value_json.len > 0) { el.appendSlice(",\"value\":") catch return FeishuCardError.OutOfMemory; el.appendSlice(value_json) catch return FeishuCardError.OutOfMemory; }
        el.appendSlice(",\"options\":[") catch return FeishuCardError.OutOfMemory;
        let i: usize = 0;
        while (i < options.len) : (i += 1) {
            if (i > 0) el.appendByte(',') catch return FeishuCardError.OutOfMemory;
            el.appendSlice("{\"text\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&el, options[i].label)?;
            el.appendSlice("},\"value\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&el, options[i].value)?;
            el.appendByte('}') catch return FeishuCardError.OutOfMemory;
        }
        el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addFormInput(*_, spec: CardInputSpec): FeishuCardError!void {
        if (spec.name.len == 0) return FeishuCardError.MissingField;
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        serializeInputElement(&el, spec)?;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn addFormSection(*_, form_name: []const u8, inputs: []const CardInputSpec, submit_btn: CardButtonSpec, cancel_btn: CardButtonSpec?): FeishuCardError!void {
        if (form_name.len == 0) return FeishuCardError.MissingField;
        let el = OwnedBytes.init(_.alloc);
        errdefer el.deinit();
        el.appendSlice("{\"tag\":\"form\",\"name\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&el, form_name)?;
        el.appendSlice(",\"elements\":[") catch return FeishuCardError.OutOfMemory;
        let count: usize = 0;
        let i: usize = 0;
        while (i < inputs.len) : (i += 1) {
            if (count > 0) el.appendByte(',') catch return FeishuCardError.OutOfMemory;
            serializeInputElement(&el, inputs[i])?;
            count += 1;
        }
        if (count > 0) el.appendByte(',') catch return FeishuCardError.OutOfMemory;
        el.appendSlice("{\"tag\":\"column_set\",\"flex_mode\":\"none\",\"horizontal_spacing\":\"small\",\"columns\":[{\"tag\":\"column\",\"width\":\"auto\",\"elements\":[") catch return FeishuCardError.OutOfMemory;
        serializeButtonElement(&el, submit_btn, "submit")?;
        el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
        if (cb := cancel_btn) {
            el.appendSlice(",{\"tag\":\"column\",\"width\":\"auto\",\"elements\":[") catch return FeishuCardError.OutOfMemory;
            serializeButtonElement(&el, cb, "reset")?;
            el.appendSlice("]}") catch return FeishuCardError.OutOfMemory;
        }
        el.appendSlice("]}]}") catch return FeishuCardError.OutOfMemory;
        _.elements.push(el) catch return FeishuCardError.OutOfMemory;
    }

    pub fn elementCount(): usize { return _.elements.length(); }

    pub fn build(alloc: std.mem.Allocator): FeishuCardError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendByte('{') catch return FeishuCardError.OutOfMemory;
        if (_.schema_v2) out.appendSlice("\"schema\":\"2.0\",") catch return FeishuCardError.OutOfMemory;

        out.appendSlice("\"config\":{\"wide_screen_mode\":") catch return FeishuCardError.OutOfMemory;
        out.appendSlice(if (_.wide_screen_mode) "true" else "false") catch return FeishuCardError.OutOfMemory;
        out.appendSlice(",\"update_multi\":") catch return FeishuCardError.OutOfMemory;
        out.appendSlice(if (_.update_multi) "true" else "false") catch return FeishuCardError.OutOfMemory;
        if (_.streaming_mode) out.appendSlice(",\"streaming_mode\":true") catch return FeishuCardError.OutOfMemory;
        if (_.summary_text.length() > 0) {
            out.appendSlice(",\"summary\":{\"content\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&out, _.summary_text.asSlice())?;
            out.appendByte('}') catch return FeishuCardError.OutOfMemory;
        }
        out.appendByte('}') catch return FeishuCardError.OutOfMemory;

        if (_.has_header) {
            out.appendSlice(",\"header\":{\"template\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&out, _.header_template.asStr())?;
            out.appendSlice(",\"title\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
            cardAppendEscaped(&out, _.header_title.asSlice())?;
            out.appendByte('}') catch return FeishuCardError.OutOfMemory;
            if (_.header_subtitle.length() > 0) {
                out.appendSlice(",\"subtitle\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
                cardAppendEscaped(&out, _.header_subtitle.asSlice())?;
                out.appendByte('}') catch return FeishuCardError.OutOfMemory;
            }
            if (_.header_tags.length() > 0) {
                out.appendSlice(",\"text_tag_list\":[") catch return FeishuCardError.OutOfMemory;
                let ti: usize = 0;
                while (ti < _.header_tags.length()) : (ti += 1) {
                    if (ti > 0) out.appendByte(',') catch return FeishuCardError.OutOfMemory;
                    out.appendSlice("{\"tag\":\"text_tag\",\"color\":") catch return FeishuCardError.OutOfMemory;
                    cardAppendEscaped(&out, _.header_tags.buf[ti].color.asStr())?;
                    out.appendSlice(",\"text\":{\"tag\":\"plain_text\",\"content\":") catch return FeishuCardError.OutOfMemory;
                    cardAppendEscaped(&out, _.header_tags.buf[ti].text.asSlice())?;
                    out.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
                }
                out.appendByte(']') catch return FeishuCardError.OutOfMemory;
            }
            out.appendByte('}') catch return FeishuCardError.OutOfMemory;
        }

        if (_.schema_v2) {
            out.appendSlice(",\"body\":{\"direction\":\"vertical\"") catch return FeishuCardError.OutOfMemory;
            if (_.body_padding.length() > 0) {
                out.appendSlice(",\"padding\":") catch return FeishuCardError.OutOfMemory;
                cardAppendEscaped(&out, _.body_padding.asSlice())?;
            }
            out.appendSlice(",\"elements\":[") catch return FeishuCardError.OutOfMemory;
        } else {
            out.appendSlice(",\"elements\":[") catch return FeishuCardError.OutOfMemory;
        }

        let ei: usize = 0;
        while (ei < _.elements.length()) : (ei += 1) {
            if (ei > 0) out.appendByte(',') catch return FeishuCardError.OutOfMemory;
            out.appendSlice(_.elements.buf[ei].asSlice()) catch return FeishuCardError.OutOfMemory;
        }
        out.appendSlice(if (_.schema_v2) "]}}" else "]}") catch return FeishuCardError.OutOfMemory;
        return out;
    }

    pub static fn buildStreamingPatchCard(
        alloc: std.mem.Allocator,
        title: []const u8,
        markdown: []const u8,
        status: CardStreamStatus,
        detail: []const u8,
        elapsed_ms: u64,
    ): FeishuCardError!OwnedBytes {
        let builder = FeishuCardBuilder.init(alloc);
        defer builder.deinit();
        builder.setStreamingMode(status == .Thinking || status == .Streaming);
        if (title.len > 0) builder.setHeader(title, "", status.templateColor())?;
        builder.addMarkdown(markdown)?;
        builder.addStreamingFooter(status, detail, elapsed_ms)?;
        return builder.build(alloc);
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.body_padding.deinit(); _.summary_text.deinit();
        _.header_title.deinit(); _.header_subtitle.deinit();
        let ti: usize = 0;
        while (ti < _.header_tags.length()) : (ti += 1) _.header_tags.buf[ti].deinit();
        _.header_tags.deinit();
        let ei: usize = 0;
        while (ei < _.elements.length()) : (ei += 1) _.elements.buf[ei].deinit();
        _.elements.deinit();
    }
}

// ============================================================================
// 5. Interactive Card Callback Parser (`card.action.trigger` v2 & legacy v1)
// ============================================================================

pub struct KeyValueEntry {
    key: OwnedBytes,
    value: OwnedBytes,
    pub fn deinit(*_) { _.~init(); }
    ~init() { _.key.deinit(); _.value.deinit(); }
}

pub struct FeishuCardCallback {
    is_v2: bool = false,
    event_id: OwnedBytes,
    app_id: OwnedBytes,
    tenant_key: OwnedBytes,
    header_token: OwnedBytes,
    token: OwnedBytes,
    operator_open_id: OwnedBytes,
    operator_user_id: OwnedBytes,
    operator_union_id: OwnedBytes,
    open_message_id: OwnedBytes,
    open_chat_id: OwnedBytes,
    action_tag: OwnedBytes,
    action_name: OwnedBytes,
    action_option: OwnedBytes,
    action_input_value: OwnedBytes,
    action_value_json: OwnedBytes,
    action_values: ManagedVec<KeyValueEntry>,
    form_values: ManagedVec<KeyValueEntry>,

    pub fn getActionValue(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.action_values.length()) : (i += 1) {
            if (std.mem.eql(u8, _.action_values.buf[i].key.asSlice(), key)) return _.action_values.buf[i].value.asSlice();
        }
        return null;
    }

    pub fn getFormValue(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.form_values.length()) : (i += 1) {
            if (std.mem.eql(u8, _.form_values.buf[i].key.asSlice(), key)) return _.form_values.buf[i].value.asSlice();
        }
        return null;
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.event_id.deinit(); _.app_id.deinit(); _.tenant_key.deinit();
        _.header_token.deinit(); _.token.deinit();
        _.operator_open_id.deinit(); _.operator_user_id.deinit(); _.operator_union_id.deinit();
        _.open_message_id.deinit(); _.open_chat_id.deinit();
        _.action_tag.deinit(); _.action_name.deinit(); _.action_option.deinit();
        _.action_input_value.deinit(); _.action_value_json.deinit();
        let i: usize = 0;
        while (i < _.action_values.length()) : (i += 1) _.action_values.buf[i].deinit();
        _.action_values.deinit();
        let j: usize = 0;
        while (j < _.form_values.length()) : (j += 1) _.form_values.buf[j].deinit();
        _.form_values.deinit();
    }
}

fn extractFlatObjectStrings(alloc: std.mem.Allocator, obj: JsonValue, dst: *ManagedVec<KeyValueEntry>): FeishuCardError!void {
    if (!obj.isObject()) return;
    let i: usize = 0;
    while (i < obj.obj_val.len) : (i += 1) {
        const field = obj.obj_val[i];
        let k = cardOwnStr(alloc, field.key)?;
        errdefer k.deinit();
        let v = OwnedBytes.init(alloc);
        errdefer v.deinit();
        if (field.value.isString()) {
            v.appendSlice(field.value.str_val) catch return FeishuCardError.OutOfMemory;
        } else {
            serializeJsonValue(&v, field.value)?;
        }
        dst.push(KeyValueEntry{ key: k, value: v }) catch return FeishuCardError.OutOfMemory;
    }
}

fn parseActionFields(alloc: std.mem.Allocator, act: JsonValue, value_json: *OwnedBytes, action_values: *ManagedVec<KeyValueEntry>, form_values: *ManagedVec<KeyValueEntry>): FeishuCardError!void {
    if (av := act.get("value")) {
        serializeJsonValue(value_json, av)?;
        if (av.isObject()) extractFlatObjectStrings(alloc, av, action_values)?;
    }
    if (fv := act.get("form_value")) {
        if (fv.isObject()) extractFlatObjectStrings(alloc, fv, form_values)?;
    }
}

pub static struct FeishuCardCallbackParser {
    pub fn parse(alloc: std.mem.Allocator, raw_json: []const u8): FeishuCardError!FeishuCardCallback {
        let parse_arena = std.heap.ArenaAllocator.init(alloc);
        defer parse_arena.deinit();
        const root = JsonParser.parse(parse_arena.allocator(), raw_json) catch return FeishuCardError.InvalidJson;
        if (!root.isObject()) return FeishuCardError.InvalidCallback;

        const is_v2 = std.mem.eql(u8, jsonObjGetStr(root, "schema"), "2.0") ||
            (root.get("event") != null && root.get("header") != null);

        let action_value_json = OwnedBytes.init(alloc);
        errdefer action_value_json.deinit();
        let action_values = ManagedVec<KeyValueEntry>.init(alloc);
        errdefer {
            let ai: usize = 0;
            while (ai < action_values.length()) : (ai += 1) action_values.buf[ai].deinit();
            action_values.deinit();
        }
        let form_values = ManagedVec<KeyValueEntry>.init(alloc);
        errdefer {
            let fi: usize = 0;
            while (fi < form_values.length()) : (fi += 1) form_values.buf[fi].deinit();
            form_values.deinit();
        }

        let action_tag = OwnedBytes.init(alloc);
        errdefer action_tag.deinit();
        let action_name = OwnedBytes.init(alloc);
        errdefer action_name.deinit();
        let action_option = OwnedBytes.init(alloc);
        errdefer action_option.deinit();
        let action_input_value = OwnedBytes.init(alloc);
        errdefer action_input_value.deinit();

        if (is_v2) {
            const ev = root.get("event") ?? return FeishuCardError.InvalidCallback;
            if (!ev.isObject()) return FeishuCardError.InvalidCallback;
            const act = ev.get("action") ?? return FeishuCardError.InvalidCallback;
            if (!act.isObject()) return FeishuCardError.InvalidCallback;
            action_tag.appendSlice(jsonObjGetStr(act, "tag")) catch return FeishuCardError.OutOfMemory;
            action_name.appendSlice(jsonObjGetStr(act, "name")) catch return FeishuCardError.OutOfMemory;
            action_option.appendSlice(jsonObjGetStr(act, "option")) catch return FeishuCardError.OutOfMemory;
            action_input_value.appendSlice(jsonObjGetStr(act, "input_value")) catch return FeishuCardError.OutOfMemory;
            parseActionFields(alloc, act, &action_value_json, &action_values, &form_values)?;
        } else {
            const act = root.get("action") ?? return FeishuCardError.InvalidCallback;
            if (!act.isObject()) return FeishuCardError.InvalidCallback;
            action_tag.appendSlice(jsonObjGetStr(act, "tag")) catch return FeishuCardError.OutOfMemory;
            action_name.appendSlice(jsonObjGetStr(act, "name")) catch return FeishuCardError.OutOfMemory;
            action_option.appendSlice(jsonObjGetStr(act, "option")) catch return FeishuCardError.OutOfMemory;
            action_input_value.appendSlice(jsonObjGetStr(act, "input_value")) catch return FeishuCardError.OutOfMemory;
            parseActionFields(alloc, act, &action_value_json, &action_values, &form_values)?;
        }

        let operator_open_id = if (is_v2) ownJsonPath3(alloc, root, "event", "operator", "open_id")? else cardOwnStr(alloc, jsonObjGetStr(root, "open_id"))?;
        errdefer operator_open_id.deinit();
        if (operator_open_id.length() == 0 && action_tag.length() == 0) return FeishuCardError.InvalidCallback;

        let event_id = if (is_v2) ownJsonPath2(alloc, root, "header", "event_id")? else OwnedBytes.init(alloc);
        errdefer event_id.deinit();
        let app_id = if (is_v2) ownJsonPath2(alloc, root, "header", "app_id")? else OwnedBytes.init(alloc);
        errdefer app_id.deinit();
        let tenant_key = if (is_v2) ownJsonPath2(alloc, root, "header", "tenant_key")? else cardOwnStr(alloc, jsonObjGetStr(root, "tenant_key"))?;
        errdefer tenant_key.deinit();
        let header_token = if (is_v2) ownJsonPath2(alloc, root, "header", "token")? else cardOwnStr(alloc, jsonObjGetStr(root, "token"))?;
        errdefer header_token.deinit();
        let token = if (is_v2) ownJsonPath2(alloc, root, "event", "token")? else cardOwnStr(alloc, jsonObjGetStr(root, "token"))?;
        errdefer token.deinit();
        let operator_user_id = if (is_v2) ownJsonPath3(alloc, root, "event", "operator", "user_id")? else cardOwnStr(alloc, jsonObjGetStr(root, "user_id"))?;
        errdefer operator_user_id.deinit();
        let operator_union_id = if (is_v2) ownJsonPath3(alloc, root, "event", "operator", "union_id")? else cardOwnStr(alloc, jsonObjGetStr(root, "union_id"))?;
        errdefer operator_union_id.deinit();
        let open_message_id = if (is_v2) ownJsonPath3(alloc, root, "event", "context", "open_message_id")? else cardOwnStr(alloc, jsonObjGetStr(root, "open_message_id"))?;
        errdefer open_message_id.deinit();
        let open_chat_id = if (is_v2) ownJsonPath3(alloc, root, "event", "context", "open_chat_id")? else cardOwnStr(alloc, jsonObjGetStr(root, "open_chat_id"))?;

        return FeishuCardCallback{
            is_v2: is_v2,
            event_id: event_id,
            app_id: app_id,
            tenant_key: tenant_key,
            header_token: header_token,
            token: token,
            operator_open_id: operator_open_id,
            operator_user_id: operator_user_id,
            operator_union_id: operator_union_id,
            open_message_id: open_message_id,
            open_chat_id: open_chat_id,
            action_tag: action_tag,
            action_name: action_name,
            action_option: action_option,
            action_input_value: action_input_value,
            action_value_json: action_value_json,
            action_values: action_values,
            form_values: form_values,
        };
    }
}

// ============================================================================
// 6. FeishuCardCallbackResponse Builder (Toast & In-Place Replacement Card)
// ============================================================================

pub static struct FeishuCardCallbackResponse {
    pub fn toast(alloc: std.mem.Allocator, toast_type: CardToastType, content: []const u8): FeishuCardError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice("{\"toast\":{\"type\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&out, toast_type.asStr())?;
        out.appendSlice(",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&out, content)?;
        out.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
        return out;
    }

    pub fn toastWithCard(alloc: std.mem.Allocator, toast_type: CardToastType, content: []const u8, replacement_card_json: []const u8): FeishuCardError!OwnedBytes {
        if (replacement_card_json.len == 0) return FeishuCardCallbackResponse.toast(alloc, toast_type, content);
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice("{\"toast\":{\"type\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&out, toast_type.asStr())?;
        out.appendSlice(",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&out, content)?;
        out.appendSlice("},\"card\":{\"type\":\"raw\",\"data\":") catch return FeishuCardError.OutOfMemory;
        out.appendSlice(replacement_card_json) catch return FeishuCardError.OutOfMemory;
        out.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
        return out;
    }

    pub fn cardOnly(alloc: std.mem.Allocator, replacement_card_json: []const u8): FeishuCardError!OwnedBytes {
        if (replacement_card_json.len == 0) return FeishuCardError.MissingField;
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice("{\"card\":{\"type\":\"raw\",\"data\":") catch return FeishuCardError.OutOfMemory;
        out.appendSlice(replacement_card_json) catch return FeishuCardError.OutOfMemory;
        out.appendSlice("}}") catch return FeishuCardError.OutOfMemory;
        return out;
    }

    pub fn legacyToastWithCard(alloc: std.mem.Allocator, toast_type: CardToastType, content: []const u8, replacement_card_json: []const u8): FeishuCardError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice("{\"toast\":{\"type\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&out, toast_type.asStr())?;
        out.appendSlice(",\"content\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&out, content)?;
        out.appendSlice("},\"card\":") catch return FeishuCardError.OutOfMemory;
        out.appendSlice(replacement_card_json) catch return FeishuCardError.OutOfMemory;
        out.appendByte('}') catch return FeishuCardError.OutOfMemory;
        return out;
    }
}

// ============================================================================
// 7. PendingCardRegistry (Originator-Bound One-Time Card Token Guard)
// ============================================================================

pub struct PendingCardInput {
    callback_token: []const u8,
    request_id: []const u8,
    source: []const u8 = "agent",
    thread_id: []const u8 = "",
    chat_id: []const u8 = "",
    originator_open_id: []const u8 = "",
    card_message_id: []const u8 = "",
    allowed_actions: []const []const u8 = &.{},
    created_at_secs: i64 = 0,
}

pub struct PendingCardEntry {
    callback_token: OwnedBytes,
    request_id: OwnedBytes,
    source: OwnedBytes,
    thread_id: OwnedBytes,
    chat_id: OwnedBytes,
    originator_open_id: OwnedBytes,
    card_message_id: OwnedBytes,
    allowed_actions: ManagedVec<OwnedBytes>,
    created_at_secs: i64 = 0,
    active: bool = false,

    pub fn allowsAction(action: []const u8): bool {
        if (_.allowed_actions.length() == 0) return true;
        let i: usize = 0;
        while (i < _.allowed_actions.length()) : (i += 1) {
            if (std.mem.eql(u8, _.allowed_actions.buf[i].asSlice(), action)) return true;
        }
        return false;
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.callback_token.deinit(); _.request_id.deinit(); _.source.deinit();
        _.thread_id.deinit(); _.chat_id.deinit(); _.originator_open_id.deinit();
        _.card_message_id.deinit();
        let i: usize = 0;
        while (i < _.allowed_actions.length()) : (i += 1) _.allowed_actions.buf[i].deinit();
        _.allowed_actions.deinit();
    }
}

pub struct ConsumedPendingCard {
    request_id: OwnedBytes,
    source: OwnedBytes,
    thread_id: OwnedBytes,
    chat_id: OwnedBytes,
    originator_open_id: OwnedBytes,
    card_message_id: OwnedBytes,

    pub fn deinit(*_) { _.~init(); }
    ~init() {
        _.request_id.deinit(); _.source.deinit(); _.thread_id.deinit();
        _.chat_id.deinit(); _.originator_open_id.deinit(); _.card_message_id.deinit();
    }
}

pub struct PendingCardRegistry {
    alloc: std.mem.Allocator,
    entries: ManagedVec<PendingCardEntry>,
    token_index: ManagedStringMap<usize>,
    ttl_secs: i64 = DEFAULT_PENDING_CARD_TTL_SECS,
    max_entries: usize = DEFAULT_PENDING_CARD_MAX_ENTRIES,
    active_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, ttl_secs: i64, max_entries: usize): FeishuCardError!PendingCardRegistry {
        if (max_entries == 0 || ttl_secs < 0) return FeishuCardError.InvalidConfig;
        return PendingCardRegistry{
            alloc: alloc,
            entries: ManagedVec<PendingCardEntry>.init(alloc),
            token_index: ManagedStringMap<usize>.init(alloc),
            ttl_secs: ttl_secs,
            max_entries: max_entries,
        };
    }

    pub fn count(): usize { return _.active_count; }

    fn deactivateSlot(*_, idx: usize) {
        if (!_.entries.buf[idx].active) return;
        * = _.token_index.remove(_.entries.buf[idx].callback_token.asSlice());
        _.entries.buf[idx].active = false;
        if (_.active_count > 0) _.active_count -= 1;
    }

    pub fn pruneExpired(*_, now_secs: i64): usize {
        if (_.ttl_secs == 0) return 0;
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.entries.length()) : (i += 1) {
            if (_.entries.buf[i].active && (now_secs - _.entries.buf[i].created_at_secs) > _.ttl_secs) {
                _.deactivateSlot(i);
                pruned += 1;
            }
        }
        return pruned;
    }

    pub fn register(*_, input: PendingCardInput): FeishuCardError!void {
        if (input.callback_token.len == 0 || input.request_id.len == 0) return FeishuCardError.MissingField;
        * = _.pruneExpired(input.created_at_secs);
        if (_.token_index.contains(input.callback_token)) return FeishuCardError.DuplicateToken;

        if (_.active_count >= _.max_entries) {
            let i: usize = 0;
            while (i < _.entries.length()) : (i += 1) {
                if (_.entries.buf[i].active) { _.deactivateSlot(i); break; }
            }
        }

        let tok = cardOwnStr(_.alloc, input.callback_token)?; errdefer tok.deinit();
        let req = cardOwnStr(_.alloc, input.request_id)?; errdefer req.deinit();
        let src = cardOwnStr(_.alloc, input.source)?; errdefer src.deinit();
        let tid = cardOwnStr(_.alloc, input.thread_id)?; errdefer tid.deinit();
        let cid = cardOwnStr(_.alloc, input.chat_id)?; errdefer cid.deinit();
        let orig = cardOwnStr(_.alloc, input.originator_open_id)?; errdefer orig.deinit();
        let mid = cardOwnStr(_.alloc, input.card_message_id)?; errdefer mid.deinit();

        let actions = ManagedVec<OwnedBytes>.init(_.alloc);
        errdefer {
            let ai: usize = 0;
            while (ai < actions.length()) : (ai += 1) actions.buf[ai].deinit();
            actions.deinit();
        }
        let ai: usize = 0;
        while (ai < input.allowed_actions.len) : (ai += 1) {
            let act = cardOwnStr(_.alloc, input.allowed_actions[ai])?;
            actions.push(act) catch { act.deinit(); return FeishuCardError.OutOfMemory; };
        }

        const slot = _.entries.length();
        _.entries.push(PendingCardEntry{
            callback_token: tok, request_id: req, source: src, thread_id: tid,
            chat_id: cid, originator_open_id: orig, card_message_id: mid,
            allowed_actions: actions, created_at_secs: input.created_at_secs, active: true,
        }) catch return FeishuCardError.OutOfMemory;

        _.token_index.put(input.callback_token, slot) catch {
            _.entries.buf[slot].active = false;
            return FeishuCardError.OutOfMemory;
        };
        _.active_count += 1;
    }

    pub fn consumeIfOriginator(
        *_,
        alloc: std.mem.Allocator,
        callback_token: []const u8,
        operator_open_id: []const u8,
        action_value: []const u8,
        now_secs: i64,
    ): FeishuCardError!ConsumedPendingCard {
        const slot = _.token_index.get(callback_token) ?? return FeishuCardError.PendingCardNotFound;
        if (!_.entries.buf[slot].active) return FeishuCardError.PendingCardNotFound;
        if (_.ttl_secs > 0 && (now_secs - _.entries.buf[slot].created_at_secs) > _.ttl_secs) {
            _.deactivateSlot(slot);
            return FeishuCardError.PendingCardExpired;
        }
        const expected_orig = _.entries.buf[slot].originator_open_id.asSlice();
        if (expected_orig.len > 0 && !std.mem.eql(u8, expected_orig, operator_open_id)) return FeishuCardError.NotOriginator;
        if (!_.entries.buf[slot].allowsAction(action_value)) return FeishuCardError.InvalidOption;

        let req = cardOwnStr(alloc, _.entries.buf[slot].request_id.asSlice())?; errdefer req.deinit();
        let src = cardOwnStr(alloc, _.entries.buf[slot].source.asSlice())?; errdefer src.deinit();
        let tid = cardOwnStr(alloc, _.entries.buf[slot].thread_id.asSlice())?; errdefer tid.deinit();
        let cid = cardOwnStr(alloc, _.entries.buf[slot].chat_id.asSlice())?; errdefer cid.deinit();
        let orig = cardOwnStr(alloc, _.entries.buf[slot].originator_open_id.asSlice())?; errdefer orig.deinit();
        let mid = cardOwnStr(alloc, _.entries.buf[slot].card_message_id.asSlice())?;

        _.deactivateSlot(slot);
        return ConsumedPendingCard{ request_id: req, source: src, thread_id: tid, chat_id: cid, originator_open_id: orig, card_message_id: mid };
    }

    pub fn discardThread(*_, thread_id: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.length()) : (i += 1) {
            if (_.entries.buf[i].active && std.mem.eql(u8, _.entries.buf[i].thread_id.asSlice(), thread_id)) {
                _.deactivateSlot(i);
                removed += 1;
            }
        }
        return removed;
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        let i: usize = 0;
        while (i < _.entries.length()) : (i += 1) _.entries.buf[i].deinit();
        _.entries.deinit();
        _.token_index.deinit();
        _.active_count = 0;
    }
}

// ============================================================================
// 8. Approval Workflow Helpers (`buildApprovalCard` & `handleApprovalAction`)
// ============================================================================

pub struct ApprovalCardSpec {
    request_id: []const u8,
    callback_token: []const u8,
    title: []const u8 = "高危操作审批请求",
    tool_name: []const u8 = "",
    summary: []const u8 = "",
    details_markdown: []const u8 = "",
    requester: []const u8 = "",
    risk_level: ApprovalRiskLevel = .High,
    approve_label: []const u8 = "批准执行",
    reject_label: []const u8 = "拒绝操作",
    require_confirm_on_reject: bool = true,
    include_reason_input: bool = false,
}

pub struct ApprovalActionResult {
    decision: ApprovalDecisionKind = .InvalidAction,
    request_id: OwnedBytes,
    operator_open_id: OwnedBytes,
    reason: OwnedBytes,
    response_json: OwnedBytes,

    pub fn deinit(*_) { _.~init(); }
    ~init() { _.request_id.deinit(); _.operator_open_id.deinit(); _.reason.deinit(); _.response_json.deinit(); }
}

fn buildApprovalActionValueJson(
    alloc: std.mem.Allocator,
    decision: []const u8,
    request_id: []const u8,
    callback_token: []const u8,
    title: []const u8,
    tool_name: []const u8,
): FeishuCardError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.appendSlice("{\"workflow\":\"approval\",\"decision\":") catch return FeishuCardError.OutOfMemory;
    cardAppendEscaped(&out, decision)?;
    out.appendSlice(",\"request_id\":") catch return FeishuCardError.OutOfMemory;
    cardAppendEscaped(&out, request_id)?;
    out.appendSlice(",\"callback_token\":") catch return FeishuCardError.OutOfMemory;
    cardAppendEscaped(&out, callback_token)?;
    out.appendSlice(",\"title\":") catch return FeishuCardError.OutOfMemory;
    cardAppendEscaped(&out, title)?;
    if (tool_name.len > 0) {
        out.appendSlice(",\"tool_name\":") catch return FeishuCardError.OutOfMemory;
        cardAppendEscaped(&out, tool_name)?;
    }
    out.appendByte('}') catch return FeishuCardError.OutOfMemory;
    return out;
}

pub fn buildApprovalCard(alloc: std.mem.Allocator, spec: ApprovalCardSpec): FeishuCardError!OwnedBytes {
    if (spec.request_id.len == 0) return FeishuCardError.MissingField;
    let builder = FeishuCardBuilder.init(alloc);
    defer builder.deinit();

    builder.setHeader(spec.title, spec.tool_name, spec.risk_level.templateColor())?;
    builder.addHeaderTag(spec.risk_level.asStr(), spec.risk_level.templateColor())?;
    if (spec.summary.len > 0) builder.addMarkdown(spec.summary)?;

    let f_req = OwnedBytes.init(alloc); defer f_req.deinit();
    f_req.appendSlice("**请求 ID**\n`") catch return FeishuCardError.OutOfMemory;
    f_req.appendSlice(spec.request_id) catch return FeishuCardError.OutOfMemory;
    f_req.appendByte('`') catch return FeishuCardError.OutOfMemory;

    let f_who = OwnedBytes.init(alloc); defer f_who.deinit();
    f_who.appendSlice("**发起人**\n") catch return FeishuCardError.OutOfMemory;
    f_who.appendSlice(if (spec.requester.len > 0) spec.requester else "Agent") catch return FeishuCardError.OutOfMemory;

    const fields: [2]CardDivField = [
        CardDivField{ content_md: f_req.asSlice(), is_short: true },
        CardDivField{ content_md: f_who.asSlice(), is_short: true },
    ];
    builder.addDivWithFields(fields[0..])?;

    if (spec.details_markdown.len > 0) builder.addCollapsiblePanel("查看详细参数", spec.details_markdown, false, .Grey)?;
    builder.addDivider()?;

    let approve_val = buildApprovalActionValueJson(alloc, "approve", spec.request_id, spec.callback_token, spec.title, spec.tool_name)?;
    defer approve_val.deinit();
    let reject_val = buildApprovalActionValueJson(alloc, "reject", spec.request_id, spec.callback_token, spec.title, spec.tool_name)?;
    defer reject_val.deinit();

    const reject_confirm: CardConfirmModal? = if (spec.require_confirm_on_reject)
        CardConfirmModal{ title: "确认拒绝该操作？", text: "拒绝后 Agent 将中止本次执行并记录审批结果。", confirm_text: "确认拒绝", cancel_text: "返回" }
    else
        null;

    if (spec.include_reason_input) {
        const inputs: [1]CardInputSpec = [
            CardInputSpec{ name: "approval_reason", placeholder: "可选：填写审批备注或拒绝原因", label: "审批备注", max_length: 200 },
        ];
        builder.addFormSection(
            "approval_form",
            inputs[0..],
            CardButtonSpec{ label: spec.approve_label, btn_type: .Primary, value_json: approve_val.asSlice(), name: "btn_approve" },
            CardButtonSpec{ label: spec.reject_label, btn_type: .Danger, value_json: reject_val.asSlice(), name: "btn_reject", confirm: reject_confirm },
        )?;
    } else {
        const btns: [2]CardButtonSpec = [
            CardButtonSpec{ label: spec.approve_label, btn_type: .Primary, value_json: approve_val.asSlice(), name: "btn_approve" },
            CardButtonSpec{ label: spec.reject_label, btn_type: .Danger, value_json: reject_val.asSlice(), name: "btn_reject", confirm: reject_confirm },
        ];
        builder.addButtonRow(btns[0..])?;
    }

    const notes: [1][]const u8 = ["审批按钮仅可生效一次，点击后卡片将自动更新为终态"];
    builder.addNote(notes[0..])?;
    return builder.build(alloc);
}

fn buildResolvedApprovalCard(
    alloc: std.mem.Allocator,
    approved: bool,
    title: []const u8,
    request_id: []const u8,
    operator_open_id: []const u8,
    reason: []const u8,
): FeishuCardError!OwnedBytes {
    let builder = FeishuCardBuilder.init(alloc);
    defer builder.deinit();
    const color: CardTemplateColor = if (approved) .Green else .Red;
    builder.setHeader(if (title.len > 0) title else "审批结果", request_id, color)?;
    builder.addHeaderTag(if (approved) "已批准" else "已拒绝", color)?;

    let body = OwnedBytes.init(alloc);
    defer body.deinit();
    body.appendSlice(if (approved) "✅ **审批已通过**" else "❌ **审批已拒绝**") catch return FeishuCardError.OutOfMemory;
    body.appendSlice("\n\n- **操作人**：`") catch return FeishuCardError.OutOfMemory;
    body.appendSlice(operator_open_id) catch return FeishuCardError.OutOfMemory;
    body.appendSlice("`\n- **请求 ID**：`") catch return FeishuCardError.OutOfMemory;
    body.appendSlice(request_id) catch return FeishuCardError.OutOfMemory;
    body.appendByte('`') catch return FeishuCardError.OutOfMemory;
    if (reason.len > 0) {
        body.appendSlice("\n- **审批备注**：") catch return FeishuCardError.OutOfMemory;
        body.appendSlice(reason) catch return FeishuCardError.OutOfMemory;
    }
    builder.addMarkdown(body.asSlice())?;
    return builder.build(alloc);
}

pub fn handleApprovalAction(
    alloc: std.mem.Allocator,
    callback: *const FeishuCardCallback,
    registry: (*PendingCardRegistry)?,
    now_secs: i64,
): FeishuCardError!ApprovalActionResult {
    const decision_str = callback.getActionValue("decision") ?? "";
    const req_id_str = callback.getActionValue("request_id") ?? "";
    const cb_token = callback.getActionValue("callback_token") ?? "";
    const title_str = callback.getActionValue("title") ?? "高危操作审批请求";
    const op_id = callback.operator_open_id.asSlice();
    const reason_str = callback.getFormValue("approval_reason") ?? callback.action_input_value.asSlice();

    let req_owned = cardOwnStr(alloc, req_id_str)?; errdefer req_owned.deinit();
    let op_owned = cardOwnStr(alloc, op_id)?; errdefer op_owned.deinit();
    let reason_owned = cardOwnStr(alloc, reason_str)?; errdefer reason_owned.deinit();

    const is_approve = std.mem.eql(u8, decision_str, "approve");
    const is_reject = std.mem.eql(u8, decision_str, "reject");
    if (!is_approve && !is_reject) {
        let resp = FeishuCardCallbackResponse.toast(alloc, .Warning, "无法识别的审批操作")?;
        return ApprovalActionResult{ decision: .InvalidAction, request_id: req_owned, operator_open_id: op_owned, reason: reason_owned, response_json: resp };
    }

    if (reg := registry) {
        let consumed = reg.consumeIfOriginator(alloc, cb_token, op_id, decision_str, now_secs) catch e => {
            if (e == FeishuCardError.NotOriginator) {
                let resp = FeishuCardCallbackResponse.toast(alloc, .Warning, "仅审批发起人或指定审批人可操作")?;
                return ApprovalActionResult{ decision: .NotOriginator, request_id: req_owned, operator_open_id: op_owned, reason: reason_owned, response_json: resp };
            }
            let resp = FeishuCardCallbackResponse.toast(alloc, .Warning, "该审批卡片已失效或已处理")?;
            return ApprovalActionResult{ decision: .ExpiredOrUnknown, request_id: req_owned, operator_open_id: op_owned, reason: reason_owned, response_json: resp };
        };
        consumed.deinit();
    }

    let terminal_card = buildResolvedApprovalCard(alloc, is_approve, title_str, req_id_str, op_id, reason_str)?;
    defer terminal_card.deinit();

    const toast_type: CardToastType = if (is_approve) .Success else .Info;
    const toast_msg: []const u8 = if (is_approve) "已批准执行" else "已拒绝操作";
    let resp = if (callback.is_v2)
        FeishuCardCallbackResponse.toastWithCard(alloc, toast_type, toast_msg, terminal_card.asSlice())?
    else
        FeishuCardCallbackResponse.legacyToastWithCard(alloc, toast_type, toast_msg, terminal_card.asSlice())?;

    return ApprovalActionResult{
        decision: if (is_approve) .Approved else .Rejected,
        request_id: req_owned,
        operator_open_id: op_owned,
        reason: reason_owned,
        response_json: resp,
    };
}
