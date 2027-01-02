// Pure CP port of jsPDF 4.2.1 AcroForm interactive form fields (TextField, PasswordField, CheckBox, RadioButton, ComboBox, ListBox, EditBox, PushButton) and Appearance streams.
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { Color, JsPdfError } from "./types.cp";
import { pdfEscape, appendF2, transformY } from "./utils.cp";

/// AcroForm field bit manipulation helpers (matching jsPDF `API.__acroform__`).
pub fn setBit(number: u32, bit_position: u5): u32 {
    return number | (@as(u32, 1) << bit_position);
}

pub fn clearBit(number: u32, bit_position: u5): u32 {
    return number & ~(@as(u32, 1) << bit_position);
}

pub fn getBit(number: u32, bit_position: u5): bool {
    return ((number >> bit_position) & 1) != 0;
}

/// PDF specification uses 1-based bit positions for /Ff and /F flags.
pub fn getBitForPdf(number: u32, pdf_bit_position: u5): bool {
    if (pdf_bit_position == 0) return false;
    return getBit(number, pdf_bit_position - 1);
}

pub fn setBitForPdf(number: u32, pdf_bit_position: u5): u32 {
    if (pdf_bit_position == 0) return number;
    return setBit(number, pdf_bit_position - 1);
}

pub fn clearBitForPdf(number: u32, pdf_bit_position: u5): u32 {
    if (pdf_bit_position == 0) return number;
    return clearBit(number, pdf_bit_position - 1);
}

/// AcroForm field types.
pub enum AcroFormFieldKind {
    TextField,
    PasswordField,
    CheckBox,
    RadioButton,
    ComboBox,
    ListBox,
    EditBox,
    PushButton,

    /// PDF `/FT` field type name.
    pub fn pdfFieldType(): []const u8 {
        return switch (_) {
            .TextField, .PasswordField => "/Tx",
            .CheckBox, .RadioButton, .PushButton => "/Btn",
            .ComboBox, .ListBox, .EditBox => "/Ch",
        };
    }
}

/// Text alignment inside an AcroForm field (`/Q` quadding).
pub enum AcroFormTextAlign {
    Left,
    Center,
    Right,

    pub fn pdfCode(): u8 {
        return switch (_) {
            .Left => 0,
            .Center => 1,
            .Right => 2,
        };
    }
}

/// Appearance style for CheckBox & RadioButton symbols (ZapfDingbats glyph codes).
pub enum AcroFormCheckStyle {
    Check,
    Circle,
    Cross,
    Diamond,
    Square,
    Star,

    pub fn zapfDingbatsChar(): []const u8 {
        return switch (_) {
            .Check => "4",
            .Circle => "l",
            .Cross => "8",
            .Diamond => "u",
            .Square => "n",
            .Star => "H",
        };
    }
}

/// Individual choice option for ComboBox / ListBox / EditBox (`/Opt`).
pub struct ChoiceOption {
    export_value: []u8,
    display_value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.export_value.len > 0) unsafe { alloc.free(_.export_value); }
        if (_.display_value.len > 0) unsafe { alloc.free(_.display_value); }
    }
}

/// Child option button belonging to a `RadioButton` group.
pub struct RadioButtonOption {
    x: f64 = 0.0,
    y: f64 = 0.0,
    w: f64 = 5.0,
    h: f64 = 5.0,
    appearance_state: []u8 = "",
    caption: []u8 = "",
    checked: bool = false,
    object_number: u32 = 0,
    on_ap_obj_num: u32 = 0,
    off_ap_obj_num: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.appearance_state.len > 0) unsafe { alloc.free(_.appearance_state); }
        if (_.caption.len > 0) unsafe { alloc.free(_.caption); }
    }
}

/// Unified AcroForm interactive field matching jsPDF's AcroFormField hierarchy.
pub struct AcroFormField {
    kind: AcroFormFieldKind = AcroFormFieldKind.TextField,
    page_number: usize = 1,
    x: f64 = 0.0,
    y: f64 = 0.0,
    w: f64 = 50.0,
    h: f64 = 10.0,
    field_name: []u8 = "",
    value: []u8 = "",
    default_value: []u8 = "",
    caption: []u8 = "",
    font_name: []u8 = "",
    font_style: []u8 = "",
    font_size: f64 = 0.0, // 0 = auto-size
    color: Color = Color.black(),
    background_color: Color? = null,
    border_color: Color? = null,
    text_align: AcroFormTextAlign = AcroFormTextAlign.Left,
    max_length: u32 = 0,
    /// PDF `/Ff` field flags bitmask.
    field_flags: u32 = 0,
    /// PDF `/F` annotation flags bitmask (default bit 3 = Print = 4).
    annot_flags: u32 = 4,
    /// CheckBox / RadioButton appearance style.
    check_style: AcroFormCheckStyle = AcroFormCheckStyle.Check,
    /// Whether CheckBox is checked.
    checked: bool = false,
    /// Choice options for ComboBox / ListBox / EditBox.
    options: ManagedVec<ChoiceOption>? = null,
    /// Child options for RadioButton group.
    radio_options: ManagedVec<RadioButtonOption>? = null,
    /// Assigned PDF object numbers during serialization.
    object_number: u32 = 0,
    ap_normal_obj_num: u32 = 0,
    ap_off_obj_num: u32 = 0,

    pub static fn initTextField(alloc: std.mem.Allocator, name: []const u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField {
        return .{
            .kind = .TextField,
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .field_name = try unsafe { alloc.dupe(u8, name) },
        };
    }

    pub static fn initPasswordField(alloc: std.mem.Allocator, name: []const u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField {
        let f = try AcroFormField.initTextField(alloc, name, x, y, w, h);
        f.kind = .PasswordField;
        f.field_flags = setBitForPdf(f.field_flags, 14); // Password flag (bit 14)
        return f;
    }

    pub static fn initCheckBox(alloc: std.mem.Allocator, name: []const u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField {
        return .{
            .kind = .CheckBox,
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .field_name = try unsafe { alloc.dupe(u8, name) },
        };
    }

    pub static fn initRadioButton(alloc: std.mem.Allocator, name: []const u8): !AcroFormField {
        let flags: u32 = 0;
        flags = setBitForPdf(flags, 16); // Radio button flag (bit 16)
        flags = setBitForPdf(flags, 15); // NoToggleToOff (bit 15)
        return .{
            .kind = .RadioButton,
            .field_name = try unsafe { alloc.dupe(u8, name) },
            .field_flags = flags,
        };
    }

    pub static fn initComboBox(alloc: std.mem.Allocator, name: []const u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField {
        let flags: u32 = 0;
        flags = setBitForPdf(flags, 18); // Combo flag (bit 18)
        return .{
            .kind = .ComboBox,
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .field_name = try unsafe { alloc.dupe(u8, name) },
            .field_flags = flags,
        };
    }

    pub static fn initEditBox(alloc: std.mem.Allocator, name: []const u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField {
        let f = try AcroFormField.initComboBox(alloc, name, x, y, w, h);
        f.kind = .EditBox;
        f.field_flags = setBitForPdf(f.field_flags, 19); // Edit flag (bit 19)
        return f;
    }

    pub static fn initListBox(alloc: std.mem.Allocator, name: []const u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField {
        return .{
            .kind = .ListBox,
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .field_name = try unsafe { alloc.dupe(u8, name) },
        };
    }

    pub static fn initPushButton(alloc: std.mem.Allocator, name: []const u8, caption: []const u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField {
        let flags: u32 = 0;
        flags = setBitForPdf(flags, 17); // Pushbutton flag (bit 17)
        const name_copy = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(name_copy); } }
        const cap_copy = try unsafe { alloc.dupe(u8, caption) };
        return .{
            .kind = .PushButton,
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .field_name = name_copy,
            .caption = cap_copy,
            .field_flags = flags,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.field_name.len > 0) unsafe { alloc.free(_.field_name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        if (_.default_value.len > 0) unsafe { alloc.free(_.default_value); }
        if (_.caption.len > 0) unsafe { alloc.free(_.caption); }
        if (_.font_name.len > 0) unsafe { alloc.free(_.font_name); }
        if (_.font_style.len > 0) unsafe { alloc.free(_.font_style); }
        if (_.options != null) {
            let i: usize = 0;
            while (i < _.options.?.items.len) {
                _.options.?.items[i].deinit(alloc);
                i += 1;
            }
            _.options.?.deinit();
            _.options = null;
        }
        if (_.radio_options != null) {
            let i: usize = 0;
            while (i < _.radio_options.?.items.len) {
                _.radio_options.?.items[i].deinit(alloc);
                i += 1;
            }
            _.radio_options.?.deinit();
            _.radio_options = null;
        }
    }

    pub fn setValue(*_, alloc: std.mem.Allocator, val: []const u8): !void {
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.value = try unsafe { alloc.dupe(u8, val) };
    }

    pub fn setDefaultValue(*_, alloc: std.mem.Allocator, val: []const u8): !void {
        if (_.default_value.len > 0) unsafe { alloc.free(_.default_value); }
        _.default_value = try unsafe { alloc.dupe(u8, val) };
    }

    pub fn setReadOnly(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 1) else clearBitForPdf(_.field_flags, 1);
    }

    pub fn isReadOnly(): bool {
        return getBitForPdf(_.field_flags, 1);
    }

    pub fn setRequired(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 2) else clearBitForPdf(_.field_flags, 2);
    }

    pub fn isRequired(): bool {
        return getBitForPdf(_.field_flags, 2);
    }

    pub fn setMultiline(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 13) else clearBitForPdf(_.field_flags, 13);
    }

    pub fn isMultiline(): bool {
        return getBitForPdf(_.field_flags, 13);
    }

    pub fn setMultiSelect(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 22) else clearBitForPdf(_.field_flags, 22);
    }

    pub fn isMultiSelect(): bool {
        return getBitForPdf(_.field_flags, 22);
    }

    pub fn setDoNotSpellCheck(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 23) else clearBitForPdf(_.field_flags, 23);
    }

    pub fn setDoNotScroll(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 24) else clearBitForPdf(_.field_flags, 24);
    }

    pub fn setComb(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 25) else clearBitForPdf(_.field_flags, 25);
    }

    pub fn setSort(*_, v: bool) {
        _.field_flags = if (v) setBitForPdf(_.field_flags, 20) else clearBitForPdf(_.field_flags, 20);
    }

    pub fn addOption(*_, alloc: std.mem.Allocator, export_val: []const u8, display_val: []const u8): !void {
        const ev = try unsafe { alloc.dupe(u8, export_val) };
        errdefer { unsafe { alloc.free(ev); } }
        const dv = try unsafe { alloc.dupe(u8, display_val) };
        errdefer { unsafe { alloc.free(dv); } }
        if (_.options == null) {
            _.options = ManagedVec<ChoiceOption>.init(alloc);
        }
        try _.options.?.push(.{ .export_value = ev, .display_value = dv });
    }

    pub fn addRadioOption(
        *_,
        alloc: std.mem.Allocator,
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        appearance_state: []const u8,
        checked: bool,
    ): !usize {
        const ap_copy = try unsafe { alloc.dupe(u8, appearance_state) };
        errdefer { unsafe { alloc.free(ap_copy); } }
        if (_.radio_options == null) {
            _.radio_options = ManagedVec<RadioButtonOption>.init(alloc);
        }
        const idx = _.radio_options.?.items.len;
        try _.radio_options.?.push(.{
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .appearance_state = ap_copy,
            .checked = checked,
        });
        return idx;
    }
}

/// Appearance stream generator matching jsPDF `AcroFormAppearance`.
pub fn buildCheckBoxAppearanceOn(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64, style: AcroFormCheckStyle): ![]u8 {
    const font_size = @min(w_pt, h_pt) * 0.8;
    const tx = (w_pt - font_size * 0.7) / 2.0;
    const ty = (h_pt - font_size * 0.7) / 2.0;
    return std.fmt.allocPrint(
        alloc,
        "q\n0 0 {d:.2} {d:.2} re\nW n\nBT\n/ZaDb {d:.2} Tf\n0 g\n{d:.2} {d:.2} Td\n({s}) Tj\nET\nQ\n",
        .{ w_pt, h_pt, font_size, tx, ty, style.zapfDingbatsChar() },
    );
}

pub fn buildCheckBoxAppearanceOff(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64): ![]u8 {
    return std.fmt.allocPrint(alloc, "q\n0 0 {d:.2} {d:.2} re\nW n\nQ\n", .{ w_pt, h_pt });
}

pub fn buildPushButtonAppearance(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64, caption: []const u8): ![]u8 {
    const esc = try pdfEscape(alloc, caption);
    defer { unsafe { alloc.free(esc); } }
    const font_size = @min(h_pt * 0.6, 12.0);
    const ty = (h_pt - font_size) / 2.0 + 2.0;
    return std.fmt.allocPrint(
        alloc,
        "q\n0.85 g\n0 0 {d:.2} {d:.2} re f\n0.4 G\n0.5 w\n0.25 0.25 {d:.2} {d:.2} re S\nBT\n/F1 {d:.2} Tf\n0 g\n4 {d:.2} Td\n({s}) Tj\nET\nQ\n",
        .{ w_pt, h_pt, @max(w_pt - 0.5, 0.5), @max(h_pt - 0.5, 0.5), font_size, ty, esc },
    );
}

pub fn buildTextFieldAppearance(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64, text: []const u8, font_size_in: f64): ![]u8 {
    const esc = try pdfEscape(alloc, text);
    defer { unsafe { alloc.free(esc); } }
    const font_size = if (font_size_in > 0.0) font_size_in else @min(h_pt * 0.65, 12.0);
    const ty = @max((h_pt - font_size) / 2.0 + 1.0, 2.0);
    return std.fmt.allocPrint(
        alloc,
        "/Tx BMC\nq\n1 1 {d:.2} {d:.2} re W n\nBT\n/F1 {d:.2} Tf\n0 g\n2 {d:.2} Td\n({s}) Tj\nET\nQ\nEMC\n",
        .{ @max(w_pt - 2.0, 1.0), @max(h_pt - 2.0, 1.0), font_size, ty, esc },
    );
}

/// AcroForm document-level registry.
pub struct AcroFormRegistry {
    fields: ManagedVec<AcroFormField>? = null,
    acroform_dict_obj_num: u32 = 0,
    need_appearances: bool = true,

    pub static fn init(): AcroFormRegistry {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.fields != null) {
            let i: usize = 0;
            while (i < _.fields.?.items.len) {
                _.fields.?.items[i].deinit(alloc);
                i += 1;
            }
            _.fields.?.deinit();
            _.fields = null;
        }
    }

    pub fn addField(*_, alloc: std.mem.Allocator, page_number: usize, field_in: AcroFormField): !usize {
        if (_.fields == null) {
            _.fields = ManagedVec<AcroFormField>.init(alloc);
        }
        const idx = _.fields.?.items.len;
        try _.fields.?.push(field_in);
        _.fields.?.items[idx].page_number = page_number;
        return idx;
    }

    pub fn isEmpty(): bool {
        if (_.fields == null) return true;
        return _.fields.?.items.len == 0;
    }

    pub fn count(): usize {
        if (_.fields == null) return 0;
        return _.fields.?.items.len;
    }

    /// Serialize an individual AcroForm widget/field dictionary.
    pub static fn serializeFieldDict(
        alloc: std.mem.Allocator,
        field: AcroFormField,
        page_height_pt: f64,
        scale_factor: f64,
    ): ![]u8 {
        let out = OwnedBytes.init(alloc);

        const x1 = field.x * scale_factor;
        const y2 = transformY(field.y, page_height_pt, scale_factor);
        const x2 = (field.x + field.w) * scale_factor;
        const y1 = transformY(field.y + field.h, page_height_pt, scale_factor);

        try out.appendSlice("<< /Type /Annot /Subtype /Widget /FT ");
        try out.appendSlice(field.kind.pdfFieldType());

        const esc_name = try pdfEscape(alloc, field.field_name);
        defer { unsafe { alloc.free(esc_name); } }
        try out.appendSlice(" /T (");
        try out.appendSlice(esc_name);
        try out.appendByte(')');

        if (field.kind != .RadioButton) {
            try out.appendSlice(" /Rect [");
            try appendF2(alloc, &out, x1);
            try out.appendByte(' ');
            try appendF2(alloc, &out, y1);
            try out.appendByte(' ');
            try appendF2(alloc, &out, x2);
            try out.appendByte(' ');
            try appendF2(alloc, &out, y2);
            try out.appendByte(']');
        }

        const flags_s = try std.fmt.allocPrint(alloc, " /F {d} /Ff {d}", .{ field.annot_flags, field.field_flags });
        defer { unsafe { alloc.free(flags_s); } }
        try out.appendSlice(flags_s);

        if (field.text_align != .Left) {
            const q_s = try std.fmt.allocPrint(alloc, " /Q {d}", .{field.text_align.pdfCode()});
            defer { unsafe { alloc.free(q_s); } }
            try out.appendSlice(q_s);
        }

        if (field.max_length > 0 and (field.kind == .TextField or field.kind == .PasswordField)) {
            const ml_s = try std.fmt.allocPrint(alloc, " /MaxLen {d}", .{field.max_length});
            defer { unsafe { alloc.free(ml_s); } }
            try out.appendSlice(ml_s);
        }

        const rgb = field.color.toRgbBytes();
        const da_s = try std.fmt.allocPrint(
            alloc,
            " /DA (/F1 {d:.2} Tf {d:.3} {d:.3} {d:.3} rg)",
            .{
                field.font_size,
                @as(f64, @floatFromInt(rgb[0])) / 255.0,
                @as(f64, @floatFromInt(rgb[1])) / 255.0,
                @as(f64, @floatFromInt(rgb[2])) / 255.0,
            },
        );
        defer { unsafe { alloc.free(da_s); } }
        try out.appendSlice(da_s);

        if (field.kind == .CheckBox) {
            const state: []const u8 = if (field.checked) "/On" else "/Off";
            try out.appendSlice(" /V ");
            try out.appendSlice(state);
            try out.appendSlice(" /AS ");
            try out.appendSlice(state);
        } else if (field.value.len > 0) {
            const esc_val = try pdfEscape(alloc, field.value);
            defer { unsafe { alloc.free(esc_val); } }
            try out.appendSlice(" /V (");
            try out.appendSlice(esc_val);
            try out.appendByte(')');
        }

        if (field.default_value.len > 0) {
            const esc_dv = try pdfEscape(alloc, field.default_value);
            defer { unsafe { alloc.free(esc_dv); } }
            try out.appendSlice(" /DV (");
            try out.appendSlice(esc_dv);
            try out.appendByte(')');
        }

        if (field.options != null and field.options.?.items.len > 0) {
            try out.appendSlice(" /Opt [");
            for (opt of field.options.?.items) {
                const ev = try pdfEscape(alloc, opt.export_value);
                defer { unsafe { alloc.free(ev); } }
                const dv = try pdfEscape(alloc, opt.display_value);
                defer { unsafe { alloc.free(dv); } }
                try out.appendSlice(" [(");
                try out.appendSlice(ev);
                try out.appendSlice(") (");
                try out.appendSlice(dv);
                try out.appendSlice(")]");
            }
            try out.appendByte(']');
        }

        if (field.caption.len > 0 or field.background_color != null or field.border_color != null) {
            try out.appendSlice(" /MK <<");
            if (field.caption.len > 0) {
                const esc_c = try pdfEscape(alloc, field.caption);
                defer { unsafe { alloc.free(esc_c); } }
                try out.appendSlice(" /CA (");
                try out.appendSlice(esc_c);
                try out.appendByte(')');
            }
            if (bg := field.background_color) {
                const bg_rgb = bg.toRgbBytes();
                const bg_s = try std.fmt.allocPrint(alloc, " /BG [{d:.3} {d:.3} {d:.3}]", .{
                    @as(f64, @floatFromInt(bg_rgb[0])) / 255.0,
                    @as(f64, @floatFromInt(bg_rgb[1])) / 255.0,
                    @as(f64, @floatFromInt(bg_rgb[2])) / 255.0,
                });
                defer { unsafe { alloc.free(bg_s); } }
                try out.appendSlice(bg_s);
            }
            if (bc := field.border_color) {
                const bc_rgb = bc.toRgbBytes();
                const bc_s = try std.fmt.allocPrint(alloc, " /BC [{d:.3} {d:.3} {d:.3}]", .{
                    @as(f64, @floatFromInt(bc_rgb[0])) / 255.0,
                    @as(f64, @floatFromInt(bc_rgb[1])) / 255.0,
                    @as(f64, @floatFromInt(bc_rgb[2])) / 255.0,
                });
                defer { unsafe { alloc.free(bc_s); } }
                try out.appendSlice(bc_s);
            }
            try out.appendSlice(" >>");
        }

        if (field.radio_options != null and field.radio_options.?.items.len > 0) {
            try out.appendSlice(" /Kids [");
            for (ro of field.radio_options.?.items) {
                if (ro.object_number > 0) {
                    const ks = try std.fmt.allocPrint(alloc, "{d} 0 R ", .{ro.object_number});
                    defer { unsafe { alloc.free(ks); } }
                    try out.appendSlice(ks);
                }
            }
            try out.appendByte(']');
        }

        if (field.ap_normal_obj_num > 0) {
            if (field.kind == .CheckBox and field.ap_off_obj_num > 0) {
                const ap_s = try std.fmt.allocPrint(
                    alloc,
                    " /AP << /N << /On {d} 0 R /Off {d} 0 R >> >>",
                    .{ field.ap_normal_obj_num, field.ap_off_obj_num },
                );
                defer { unsafe { alloc.free(ap_s); } }
                try out.appendSlice(ap_s);
            } else {
                const ap_s = try std.fmt.allocPrint(alloc, " /AP << /N {d} 0 R >>", .{field.ap_normal_obj_num});
                defer { unsafe { alloc.free(ap_s); } }
                try out.appendSlice(ap_s);
            }
        }

        try out.appendSlice(" >>");
        return out.toOwnedSlice();
    }

    /// Serialize the top-level `/AcroForm` dictionary referenced by the PDF Catalog.
    pub fn serializeAcroFormDict(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("<< /Fields [");
        if (_.fields != null) {
            for (f of _.fields.?.items) {
                if (f.object_number > 0) {
                    const fs = try std.fmt.allocPrint(alloc, "{d} 0 R ", .{f.object_number});
                    defer { unsafe { alloc.free(fs); } }
                    try out.appendSlice(fs);
                }
            }
        }
        try out.appendSlice("] /NeedAppearances ");
        try out.appendSlice(if (_.need_appearances) "true" else "false");
        try out.appendSlice(" /DR << /Font << /ZaDb << /Type /Font /Subtype /Type1 /BaseFont /ZapfDingbats >> >> >> >>");
        return out.toOwnedSlice();
    }
}
