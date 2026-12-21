// Multi-image, text, vector & bitstream formats: ICO, CUR, ICNS, PNM/PAM/PFM, SVG, JXL / JXL-Stream.
const std = @import("std");
import { eqIgnoreCase, isSpace, isDigit } from "cap:ascii";
import { View, ImageDim, ImageResult, ImageSizeError, BitReader, fourCC, findBox } from "./view.cp";

// --- ICO & CUR ---
const ICO_HEADER_SIZE: usize = 6;
const ICO_ENTRY_SIZE: usize = 16;

fn icoByteToDim(b: u8): u32 {
    return if (b == 0) 256 else (b as u32);
}

fn validateIcoCommon(view: View, expected_type: u16): bool {
    const reserved = view.u16le(0) catch return false;
    const image_count = view.u16le(4) catch return false;
    if (reserved != 0 || image_count == 0) return false;
    const image_type = view.u16le(2) catch return false;
    return image_type == expected_type;
}

pub fn validateIco(view: View): bool {
    return validateIcoCommon(view, 1);
}

pub fn validateCur(view: View): bool {
    return validateIcoCommon(view, 2);
}

pub fn calcIco(alloc: std.mem.Allocator, view: View, type_name: []const u8): ImageSizeError!ImageResult {
    const count = (try view.u16le(4)) as usize;
    if (ICO_HEADER_SIZE + count * ICO_ENTRY_SIZE > view.len()) return ImageSizeError.InvalidImage;
    const w0 = icoByteToDim(try view.u8At(ICO_HEADER_SIZE));
    const h0 = icoByteToDim(try view.u8At(ICO_HEADER_SIZE + 1));
    if (count == 1) {
        return ImageResult { width: w0, height: h0, type_name: type_name };
    }
    let imgs = unsafe { alloc.alloc(ImageDim, count) } catch return ImageSizeError.OutOfMemory;
    for (i of 0..count) {
        const off = ICO_HEADER_SIZE + i * ICO_ENTRY_SIZE;
        imgs[i] = ImageDim {
            width: icoByteToDim(try view.u8At(off)),
            height: icoByteToDim(try view.u8At(off + 1)),
        };
    }
    return ImageResult { width: w0, height: h0, type_name: type_name, images: imgs };
}

// --- ICNS ---
struct IcnsEntry {
    code: u32,
    size: u32,
    name: []const u8,
}

fn lookupIcnsType(code: u32): IcnsEntry? {
    if (code == fourCC("ICON")) return IcnsEntry { code: code, size: 32, name: "ICON" };
    if (code == fourCC("ICN#")) return IcnsEntry { code: code, size: 32, name: "ICN#" };
    if (code == fourCC("icm#")) return IcnsEntry { code: code, size: 16, name: "icm#" };
    if (code == fourCC("icm4")) return IcnsEntry { code: code, size: 16, name: "icm4" };
    if (code == fourCC("icm8")) return IcnsEntry { code: code, size: 16, name: "icm8" };
    if (code == fourCC("ic04")) return IcnsEntry { code: code, size: 16, name: "ic04" };
    if (code == fourCC("ic05")) return IcnsEntry { code: code, size: 32, name: "ic05" };
    if (code == fourCC("ics#")) return IcnsEntry { code: code, size: 16, name: "ics#" };
    if (code == fourCC("ics4")) return IcnsEntry { code: code, size: 16, name: "ics4" };
    if (code == fourCC("ics8")) return IcnsEntry { code: code, size: 16, name: "ics8" };
    if (code == fourCC("is32")) return IcnsEntry { code: code, size: 16, name: "is32" };
    if (code == fourCC("s8mk")) return IcnsEntry { code: code, size: 16, name: "s8mk" };
    if (code == fourCC("icp4")) return IcnsEntry { code: code, size: 16, name: "icp4" };
    if (code == fourCC("icl4")) return IcnsEntry { code: code, size: 32, name: "icl4" };
    if (code == fourCC("icl8")) return IcnsEntry { code: code, size: 32, name: "icl8" };
    if (code == fourCC("il32")) return IcnsEntry { code: code, size: 32, name: "il32" };
    if (code == fourCC("l8mk")) return IcnsEntry { code: code, size: 32, name: "l8mk" };
    if (code == fourCC("icp5")) return IcnsEntry { code: code, size: 32, name: "icp5" };
    if (code == fourCC("ic11")) return IcnsEntry { code: code, size: 32, name: "ic11" };
    if (code == fourCC("ich#")) return IcnsEntry { code: code, size: 48, name: "ich#" };
    if (code == fourCC("ich4")) return IcnsEntry { code: code, size: 48, name: "ich4" };
    if (code == fourCC("ich8")) return IcnsEntry { code: code, size: 48, name: "ich8" };
    if (code == fourCC("ih32")) return IcnsEntry { code: code, size: 48, name: "ih32" };
    if (code == fourCC("h8mk")) return IcnsEntry { code: code, size: 48, name: "h8mk" };
    if (code == fourCC("icp6")) return IcnsEntry { code: code, size: 64, name: "icp6" };
    if (code == fourCC("ic12")) return IcnsEntry { code: code, size: 32, name: "ic12" };
    if (code == fourCC("it32")) return IcnsEntry { code: code, size: 128, name: "it32" };
    if (code == fourCC("t8mk")) return IcnsEntry { code: code, size: 128, name: "t8mk" };
    if (code == fourCC("ic07")) return IcnsEntry { code: code, size: 128, name: "ic07" };
    if (code == fourCC("ic08")) return IcnsEntry { code: code, size: 256, name: "ic08" };
    if (code == fourCC("ic13")) return IcnsEntry { code: code, size: 256, name: "ic13" };
    if (code == fourCC("ic09")) return IcnsEntry { code: code, size: 512, name: "ic09" };
    if (code == fourCC("ic14")) return IcnsEntry { code: code, size: 512, name: "ic14" };
    if (code == fourCC("ic10")) return IcnsEntry { code: code, size: 1024, name: "ic10" };
    return null;
}

pub fn validateIcns(view: View): bool {
    return view.is(0, "icns");
}

pub fn calcIcns(alloc: std.mem.Allocator, view: View): ImageSizeError!ImageResult {
    const file_len = (try view.u32be(4)) as usize;
    let offset: usize = 8;
    let list = std.ArrayList(ImageDim).empty;
    errdefer list.deinit(alloc);
    while (offset < file_len && offset < view.len()) {
        if (offset + 8 > view.len()) return ImageSizeError.InvalidImage;
        const entry_len = (try view.u32be(offset + 4)) as usize;
        if (entry_len < 8) return ImageSizeError.InvalidImage;
        const icon = lookupIcnsType(try view.u32be(offset)) orelse return ImageSizeError.InvalidImage;
        list.append(alloc, ImageDim { width: icon.size, height: icon.size, type_name: icon.name }) catch return ImageSizeError.OutOfMemory;
        offset += entry_len;
    }
    if (list.items.len == 0) return ImageSizeError.InvalidImage;
    const w0 = list.items[0].width;
    const h0 = list.items[0].height;
    if (list.items.len == 1) {
        list.deinit(alloc);
        return ImageResult { width: w0, height: h0, type_name: "icns" };
    }
    const imgs = list.toOwnedSlice(alloc) catch return ImageSizeError.OutOfMemory;
    return ImageResult { width: w0, height: h0, type_name: "icns", images: imgs };
}

// --- PNM / PAM / PFM ---
pub fn validatePnm(view: View): bool {
    if (view.len() < 2) return false;
    const b0 = view.u8At(0) catch return false;
    const b1 = view.u8At(1) catch return false;
    if (b0 != 'P') return false;
    return (b1 >= '1' && b1 <= '7') || b1 == 'F';
}

fn parseUintSlice(s: []const u8): u32? {
    if (s.len == 0) return null;
    let val: u32 = 0;
    for (i of 0..s.len) {
        if (!isDigit(s[i])) return null;
        val = val * 10 + ((s[i] - '0') as u32);
    }
    return val;
}

pub fn calcPnm(view: View): ImageSizeError!ImageResult {
    const b1 = try view.u8At(1);
    if (b1 == '7') {
        // PAM header
        let width: u32 = 0;
        let height: u32 = 0;
        let line_start: usize = 0;
        let i: usize = 0;
        while (i <= view.len() && (width == 0 || height == 0)) {
            const is_eol = i == view.len() || view.data[i] == '\n' || view.data[i] == '\r';
            if (is_eol) {
                const line = view.data[line_start..i];
                if (line.len > 0 && line.len <= 32) {
                    if (sp := std.mem.indexOfScalar(u8, line, ' ')) {
                        const key = line[0..sp];
                        const val_str = line[sp + 1 ..];
                        if (eqIgnoreCase(key, "WIDTH")) {
                            if (v := parseUintSlice(val_str)) width = v;
                        } else if (eqIgnoreCase(key, "HEIGHT")) {
                            if (v := parseUintSlice(val_str)) height = v;
                        }
                    }
                }
                line_start = i + 1;
            }
            i += 1;
        }
        if (width == 0 || height == 0) return ImageSizeError.InvalidImage;
        return ImageResult { width: width, height: height, type_name: "pnm" };
    }

    let tokens: [2]u32 = [0, 0];
    let tok_count: usize = 0;
    let in_comment = false;
    let tok_start: usize? = null;
    for (i of 2..view.len()) {
        if (tok_count >= 2) break;
        const c = view.data[i];
        if (in_comment) {
            if (c == '\n' || c == '\r') in_comment = false;
            continue;
        }
        if (c == '#') {
            if (ts := tok_start) {
                tokens[tok_count] = parseUintSlice(view.data[ts..i]) orelse return ImageSizeError.InvalidImage;
                tok_count += 1;
                tok_start = null;
            }
            in_comment = true;
        } else if (isSpace(c)) {
            if (ts := tok_start) {
                tokens[tok_count] = parseUintSlice(view.data[ts..i]) orelse return ImageSizeError.InvalidImage;
                tok_count += 1;
                tok_start = null;
            }
        } else {
            if (tok_start == null) tok_start = i;
        }
    }
    if (tok_count < 2) {
        if (ts := tok_start) {
            tokens[tok_count] = parseUintSlice(view.data[ts..view.len()]) orelse return ImageSizeError.InvalidImage;
            tok_count += 1;
        }
    }
    if (tok_count < 2) return ImageSizeError.InvalidImage;
    return ImageResult { width: tokens[0], height: tokens[1], type_name: "pnm" };
}

// --- SVG ---
fn findSvgTag(data: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i + 5 <= data.len) {
        if (data[i] == '<' && data[i + 1] == 's' && data[i + 2] == 'v' && data[i + 3] == 'g' && isSpace(data[i + 4])) {
            let j = i + 5;
            let quote: u8 = 0;
            while (j < data.len) {
                const c = data[j];
                if (quote != 0) {
                    if (c == quote) quote = 0;
                } else if (c == '"' || c == '\'') {
                    quote = c;
                } else if (c == '>') {
                    return data[i .. j + 1];
                }
                j += 1;
            }
            return null;
        }
        i += 1;
    }
    return null;
}

fn parseSvgLength(raw: []const u8): u32? {
    let s = raw;
    while (s.len > 0 && isSpace(s[0])) s = s[1..];
    while (s.len > 0 && isSpace(s[s.len - 1])) s = s[0 .. s.len - 1];
    if (s.len == 0) return null;
    if (std.mem.indexOfScalar(u8, s, '%') != null) return null;

    let num_end: usize = 0;
    while (num_end < s.len && (isDigit(s[num_end]) || s[num_end] == '.' || s[num_end] == 'e' || s[num_end] == 'E' || s[num_end] == '+' || s[num_end] == '-')) {
        num_end += 1;
    }
    if (num_end == 0) return null;
    const base_val = std.fmt.parseFloat(f64, s[0..num_end]) catch return null;
    const unit = s[num_end..];
    let factor: f64 = 1.0;
    if (unit.len == 0 || eqIgnoreCase(unit, "px")) { factor = 1.0; }
    else if (eqIgnoreCase(unit, "in")) { factor = 96.0; }
    else if (eqIgnoreCase(unit, "cm")) { factor = 96.0 / 2.54; }
    else if (eqIgnoreCase(unit, "mm")) { factor = 96.0 / 2.54 / 10.0; }
    else if (eqIgnoreCase(unit, "m")) { factor = (96.0 / 2.54) * 100.0; }
    else if (eqIgnoreCase(unit, "pt")) { factor = 96.0 / 72.0; }
    else if (eqIgnoreCase(unit, "pc")) { factor = 96.0 / 72.0 / 12.0; }
    else if (eqIgnoreCase(unit, "em")) { factor = 16.0; }
    else if (eqIgnoreCase(unit, "ex")) { factor = 8.0; }
    else return null;

    const scaled = base_val * factor;
    if (!std.math.isFinite(scaled) || scaled < 0.0) return null;
    return @intFromFloat(@round(scaled));
}

fn extractSvgAttr(tag: []const u8, attr_name: []const u8): ([]const u8)? {
    let i: usize = 4;
    while (i + attr_name.len + 2 < tag.len) {
        if (isSpace(tag[i])) {
            const start = i + 1;
            if (start + attr_name.len < tag.len && eqIgnoreCase(tag[start .. start + attr_name.len], attr_name)) {
                const eq_pos = start + attr_name.len;
                if (eq_pos + 2 < tag.len && tag[eq_pos] == '=') {
                    const q = tag[eq_pos + 1];
                    if (q == '"' || q == '\'') {
                        const val_start = eq_pos + 2;
                        let val_end = val_start;
                        while (val_end < tag.len && tag[val_end] != q) val_end += 1;
                        if (val_end < tag.len) return tag[val_start..val_end];
                    }
                }
            }
        }
        i += 1;
    }
    return null;
}

pub fn validateSvg(view: View): bool {
    const cap_len = @min(view.len(), 1000);
    return findSvgTag(view.data[0..cap_len]) != null;
}

pub fn calcSvg(view: View): ImageSizeError!ImageResult {
    const tag = findSvgTag(view.data) orelse return ImageSizeError.InvalidImage;
    let width: u32? = null;
    let height: u32? = null;
    if (w_str := extractSvgAttr(tag, "width")) width = parseSvgLength(w_str);
    if (h_str := extractSvgAttr(tag, "height")) height = parseSvgLength(h_str);

    if (width != null && height != null) {
        return ImageResult { width: width.?, height: height.?, type_name: "svg" };
    }
    if (vb_str := extractSvgAttr(tag, "viewBox")) {
        let parts: [4]([]const u8) = ["", "", "", ""];
        let count: usize = 0;
        let idx: usize = 0;
        while (idx < vb_str.len && count < 4) {
            while (idx < vb_str.len && (isSpace(vb_str[idx]) || vb_str[idx] == ',')) idx += 1;
            const s0 = idx;
            while (idx < vb_str.len && !isSpace(vb_str[idx]) && vb_str[idx] != ',') idx += 1;
            if (idx > s0) {
                parts[count] = vb_str[s0..idx];
                count += 1;
            }
        }
        if (count == 4) {
            const vb_w = parseSvgLength(parts[2]) orelse return ImageSizeError.InvalidImage;
            const vb_h = parseSvgLength(parts[3]) orelse return ImageSizeError.InvalidImage;
            if (vb_w == 0 || vb_h == 0) return ImageSizeError.InvalidImage;
            const ratio: f64 = (vb_w as f64) / (vb_h as f64);
            if (w := width) {
                return ImageResult { width: w, height: @intFromFloat(@floor((w as f64) / ratio)), type_name: "svg" };
            }
            if (h := height) {
                return ImageResult { width: @intFromFloat(@floor((h as f64) * ratio)), height: h, type_name: "svg" };
            }
            return ImageResult { width: vb_w, height: vb_h, type_name: "svg" };
        }
    }
    return ImageSizeError.InvalidImage;
}

// --- JXL-Stream & JXL Container ---
fn jxlCalcDim(reader: *BitReader, is_small: bool): ImageSizeError!u32 {
    if (is_small) return 8 * (1 + (try reader.getBits(5)));
    const size_class = try reader.getBits(2);
    const extra_bits: [4]u6 = [9, 13, 18, 30];
    return 1 + (try reader.getBits(extra_bits[size_class]));
}

fn jxlCalcWidth(reader: *BitReader, is_small: bool, width_mode: u32, height: u32): ImageSizeError!u32 {
    if (is_small && width_mode == 0) return 8 * (1 + (try reader.getBits(5)));
    if (width_mode == 0) return try jxlCalcDim(reader, false);
    const ratios: [7]f64 = [1.0, 1.2, 4.0 / 3.0, 1.5, 16.0 / 9.0, 5.0 / 4.0, 2.0];
    return @intFromFloat(@floor((height as f64) * ratios[width_mode - 1]));
}

pub fn validateJxlStream(view: View): bool {
    if (view.len() < 2) return false;
    const b0 = view.u8At(0) catch return false;
    const b1 = view.u8At(1) catch return false;
    return b0 == 0xFF && b1 == 0x0A;
}

pub fn calcJxlStream(view: View): ImageSizeError!ImageResult {
    let reader = BitReader.init(view.data, true);
    const is_small = (try reader.getBits(1)) == 1;
    const height = try jxlCalcDim(&reader, is_small);
    const width_mode = try reader.getBits(3);
    const width = try jxlCalcWidth(&reader, is_small, width_mode, height);
    return ImageResult { width: width, height: height, type_name: "jxl-stream" };
}

pub fn validateJxl(view: View): bool {
    if (!view.is(4, "JXL ")) return false;
    const ftyp = findBox(view, "ftyp", 0) orelse return false;
    return view.is(ftyp.offset + 8, "jxl ");
}

pub fn calcJxl(view: View): ImageSizeError!ImageResult {
    if (jxlc := findBox(view, "jxlc", 0)) {
        const sub = try view.subview(jxlc.offset + 8, jxlc.size - 8);
        let res = try calcJxlStream(sub);
        res.type_name = "jxl";
        return res;
    }
    let prefix: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let pos: usize = 0;
    let offset: usize = 0;
    while (offset < view.len() && pos < 16) {
        const jxlp = findBox(view, "jxlp", offset) orelse break;
        if (jxlp.size < 12) return ImageSizeError.InvalidImage;
        const copy_len = @min(jxlp.size - 12, 16 - pos);
        @memcpy(prefix[pos .. pos + copy_len], view.data[jxlp.offset + 12 .. jxlp.offset + 12 + copy_len]);
        pos += copy_len;
        offset = jxlp.offset + jxlp.size;
    }
    if (pos < 2) return ImageSizeError.InvalidImage;
    let res = try calcJxlStream(View.from(prefix[0..pos]));
    res.type_name = "jxl";
    return res;
}
