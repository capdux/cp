// boxes.cp — ISO-BMFF / HEIF / MIAF / AVIF box definitions and serializers
// 1:1 port of `crates.io/avif-serialize@0.8.9/src/boxes.rs`.

const std = @import("std");
import { CpVec } from "cap:collections";
import {
    ColorPrimaries,
    TransferCharacteristics,
    MatrixCoefficients,
    colorPrimariesToU16,
    transferCharacteristicsToU16,
    matrixCoefficientsToU16,
} from "./constants.cp";
import { AvifError, Writer } from "./writer.cp";

pub const BASIC_BOX_SIZE: usize = 8;
pub const FULL_BOX_SIZE: usize = BASIC_BOX_SIZE + 4;

/// 4-byte ISO-BMFF box type / brand identifier.
pub struct FourCC {
    pub bytes: [4]u8,

    pub static fn fromBytes(b0: u8, b1: u8, b2: u8, b3: u8) -> FourCC {
        return FourCC { bytes: [b0, b1, b2, b3] };
    }

    pub static fn fromStr(s: []const u8) -> FourCC {
        if (s.len < 4) {
            return FourCC { bytes: [0, 0, 0, 0] };
        }
        return FourCC { bytes: [s[0], s[1], s[2], s[3]] };
    }

    pub fn eql(other: FourCC) -> bool {
        return _.bytes[0] == other.bytes[0]
            && _.bytes[1] == other.bytes[1]
            && _.bytes[2] == other.bytes[2]
            && _.bytes[3] == other.bytes[3];
    }

    pub fn asSlice() -> []const u8 {
        return _.bytes[0..4];
    }
}

/// Chromaticity coordinate `(x, y)` in CIE 1931 xy × 50000 for `MdcvBox`.
pub struct ChromaticityPoint {
    pub x: u16,
    pub y: u16,

    pub static fn new(x: u16, y: u16) -> ChromaticityPoint {
        return ChromaticityPoint { x: x, y: y };
    }

    pub fn eql(other: ChromaticityPoint) -> bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// File Type box (`ftyp`).
pub struct FtypBox {
    pub major_brand: FourCC,
    pub minor_version: u32,
    pub compatible_brands: [2]FourCC,
    pub compatible_brands_len: usize,

    pub static fn avifDefault() -> FtypBox {
        return FtypBox {
            major_brand: FourCC.fromStr("avif"),
            minor_version: 0,
            compatible_brands: [FourCC.fromStr("mif1"), FourCC.fromStr("miaf")],
            compatible_brands_len: 2,
        };
    }

    pub fn byteLen() -> usize {
        return BASIC_BOX_SIZE + 4 + 4 + 4 * _.compatible_brands_len;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), ['f', 't', 'y', 'p']);
        mut_b.push(_.major_brand.bytes[0..4]);
        mut_b.writeU32(_.minor_version);
        let mut_i: usize = 0;
        while (mut_i < _.compatible_brands_len) {
            mut_b.push(_.compatible_brands[mut_i].bytes[0..4]);
            mut_i += 1;
        }
    }
}

/// Handler Reference box (`hdlr`).
pub struct HdlrBox {
    pub static fn new() -> HdlrBox {
        return HdlrBox {};
    }

    pub fn byteLen() -> usize {
        return FULL_BOX_SIZE + 4 + 4 + 13;
    }

    pub fn writeTo(w: *Writer) {
        // Classic MacOS / QuickTime handler box format required by ISO-BMFF/HEIF.
        let mut_b = w.fullBox(_.byteLen(), ['h', 'd', 'l', 'r'], 0);
        mut_b.writeU32(0); // old MacOS file type handler
        mut_b.push("pict"); // MacOS QuickTime subtype
        mut_b.writeU32(0); // Firefox 92 wants all 0 here
        mut_b.writeU32(0); // Reserved
        mut_b.writeU32(0); // Reserved
        mut_b.writeU8(0); // Pascal string for component name
    }
}

/// Primary Item box (`pitm`).
pub struct PitmBox {
    pub item_id: u16,

    pub static fn new(item_id: u16) -> PitmBox {
        return PitmBox { item_id: item_id };
    }

    pub fn byteLen() -> usize {
        return FULL_BOX_SIZE + 2;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['p', 'i', 't', 'm'], 0);
        mut_b.writeU16(_.item_id);
    }
}

/// Item Info Entry box (`infe`).
pub struct InfeBox {
    pub id: u16,
    pub typ: FourCC,
    pub name: []const u8,

    pub static fn default() -> InfeBox {
        return InfeBox {
            id: 0,
            typ: FourCC.fromBytes(0, 0, 0, 0),
            name: "",
        };
    }

    pub static fn new(id: u16, typ: FourCC, name: []const u8) -> InfeBox {
        return InfeBox { id: id, typ: typ, name: name };
    }

    pub fn byteLen() -> usize {
        return FULL_BOX_SIZE + 2 + 2 + 4 + _.name.len + 1;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['i', 'n', 'f', 'e'], 2);
        mut_b.writeU16(_.id);
        mut_b.writeU16(0);
        mut_b.push(_.typ.bytes[0..4]);
        mut_b.push(_.name);
        mut_b.writeU8(0);
    }
}

/// Item Info box (`iinf`), holding up to 3 `InfeBox` entries.
pub struct IinfBox {
    pub items: [3]InfeBox,
    pub items_len: usize,

    pub static fn new() -> IinfBox {
        return IinfBox {
            items: [InfeBox.default(), InfeBox.default(), InfeBox.default()],
            items_len: 0,
        };
    }

    pub fn push(*_, item: InfeBox) -> bool {
        if (_.items_len >= 3) { return false; }
        _.items[_.items_len] = item;
        _.items_len += 1;
        return true;
    }

    pub fn byteLen() -> usize {
        let mut_sum: usize = FULL_BOX_SIZE + 2;
        let mut_i: usize = 0;
        while (mut_i < _.items_len) {
            mut_sum += _.items[mut_i].byteLen();
            mut_i += 1;
        }
        return mut_sum;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['i', 'i', 'n', 'f'], 0);
        mut_b.writeU16(@as(u16, @intCast(_.items_len)));
        let mut_i: usize = 0;
        while (mut_i < _.items_len) {
            _.items[mut_i].writeTo(&mut_b);
            mut_i += 1;
        }
    }
}

/// Auxiliary Type Property box (`auxC`).
pub struct AuxCBox {
    pub urn: []const u8,

    pub static fn default() -> AuxCBox {
        return AuxCBox { urn: "" };
    }

    pub static fn new(urn: []const u8) -> AuxCBox {
        return AuxCBox { urn: urn };
    }

    pub fn byteLen() -> usize {
        return FULL_BOX_SIZE + _.urn.len + 1;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['a', 'u', 'x', 'C'], 0);
        mut_b.push(_.urn);
        mut_b.writeU8(0);
    }
}

/// Pixel Information Property box (`pixi`).
pub struct PixiBox {
    pub depth: u8,
    pub channels: u8,

    pub static fn default() -> PixiBox {
        return PixiBox { depth: 8, channels: 3 };
    }

    pub static fn new(depth: u8, channels: u8) -> PixiBox {
        return PixiBox { depth: depth, channels: channels };
    }

    pub fn byteLen() -> usize {
        return FULL_BOX_SIZE + 1 + @as(usize, _.channels);
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['p', 'i', 'x', 'i'], 0);
        mut_b.writeU8(_.channels);
        let mut_i: u8 = 0;
        while (mut_i < _.channels) {
            mut_b.writeU8(_.depth);
            mut_i += 1;
        }
    }
}

/// Image Spatial Extents Property box (`ispe`).
pub struct IspeBox {
    pub width: u32,
    pub height: u32,

    pub static fn default() -> IspeBox {
        return IspeBox { width: 0, height: 0 };
    }

    pub static fn new(width: u32, height: u32) -> IspeBox {
        return IspeBox { width: width, height: height };
    }

    pub fn byteLen() -> usize {
        return FULL_BOX_SIZE + 4 + 4;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['i', 's', 'p', 'e'], 0);
        mut_b.writeU32(_.width);
        mut_b.writeU32(_.height);
    }
}

/// ColourInformationBox (`colr`, `nclx`).
pub struct ColrBox {
    pub color_primaries: ColorPrimaries,
    pub transfer_characteristics: TransferCharacteristics,
    pub matrix_coefficients: MatrixCoefficients,
    pub full_range_flag: bool,

    pub static fn default() -> ColrBox {
        return ColrBox {
            color_primaries: ColorPrimaries.Bt709,
            transfer_characteristics: TransferCharacteristics.Srgb,
            matrix_coefficients: MatrixCoefficients.Bt601,
            full_range_flag: true,
        };
    }

    pub fn eql(other: ColrBox) -> bool {
        return _.color_primaries == other.color_primaries
            && _.transfer_characteristics == other.transfer_characteristics
            && _.matrix_coefficients == other.matrix_coefficients
            && _.full_range_flag == other.full_range_flag;
    }

    pub fn byteLen() -> usize {
        return BASIC_BOX_SIZE + 4 + 2 + 2 + 2 + 1;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), ['c', 'o', 'l', 'r']);
        mut_b.push("nclx");
        mut_b.writeU16(colorPrimariesToU16(_.color_primaries));
        mut_b.writeU16(transferCharacteristicsToU16(_.transfer_characteristics));
        mut_b.writeU16(matrixCoefficientsToU16(_.matrix_coefficients));
        mut_b.writeU8(if (_.full_range_flag) { 0x80 } else { 0 });
    }
}

/// Content Light Level Information box (`clli`), per ISOBMFF § 12.1.5 / CEA-861.3.
pub struct ClliBox {
    pub max_content_light_level: u16,
    pub max_pic_average_light_level: u16,

    pub static fn default() -> ClliBox {
        return ClliBox {
            max_content_light_level: 0,
            max_pic_average_light_level: 0,
        };
    }

    pub static fn new(max_cll: u16, max_fall: u16) -> ClliBox {
        return ClliBox {
            max_content_light_level: max_cll,
            max_pic_average_light_level: max_fall,
        };
    }

    pub fn eql(other: ClliBox) -> bool {
        return _.max_content_light_level == other.max_content_light_level
            && _.max_pic_average_light_level == other.max_pic_average_light_level;
    }

    pub fn byteLen() -> usize {
        return BASIC_BOX_SIZE + 4;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), ['c', 'l', 'l', 'i']);
        mut_b.writeU16(_.max_content_light_level);
        mut_b.writeU16(_.max_pic_average_light_level);
    }
}

/// Mastering Display Colour Volume box (`mdcv`), per ISOBMFF § 12.1.5 / SMPTE ST 2086.
pub struct MdcvBox {
    /// Display primaries `[green, blue, red]` in CIE 1931 xy × 50000.
    pub primaries: [3]ChromaticityPoint,
    /// White point in CIE 1931 xy × 50000 (e.g. D65 = (15635, 16450)).
    pub white_point: ChromaticityPoint,
    /// Maximum luminance in cd/m² × 10000.
    pub max_luminance: u32,
    /// Minimum luminance in cd/m² × 10000.
    pub min_luminance: u32,

    pub static fn default() -> MdcvBox {
        let zero = ChromaticityPoint.new(0, 0);
        return MdcvBox {
            primaries: [zero, zero, zero],
            white_point: zero,
            max_luminance: 0,
            min_luminance: 0,
        };
    }

    pub static fn new(
        primaries: [3]ChromaticityPoint,
        white_point: ChromaticityPoint,
        max_luminance: u32,
        min_luminance: u32,
    ) -> MdcvBox {
        return MdcvBox {
            primaries: primaries,
            white_point: white_point,
            max_luminance: max_luminance,
            min_luminance: min_luminance,
        };
    }

    pub fn eql(other: MdcvBox) -> bool {
        return _.primaries[0].eql(other.primaries[0])
            && _.primaries[1].eql(other.primaries[1])
            && _.primaries[2].eql(other.primaries[2])
            && _.white_point.eql(other.white_point)
            && _.max_luminance == other.max_luminance
            && _.min_luminance == other.min_luminance;
    }

    pub fn byteLen() -> usize {
        return BASIC_BOX_SIZE + 24;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), ['m', 'd', 'c', 'v']);
        let mut_i: usize = 0;
        while (mut_i < 3) {
            mut_b.writeU16(_.primaries[mut_i].x);
            mut_b.writeU16(_.primaries[mut_i].y);
            mut_i += 1;
        }
        mut_b.writeU16(_.white_point.x);
        mut_b.writeU16(_.white_point.y);
        mut_b.writeU32(_.max_luminance);
        mut_b.writeU32(_.min_luminance);
    }
}

/// AV1 Codec Configuration Box (`av1C`).
pub struct Av1CBox {
    pub seq_profile: u8,
    pub seq_level_idx_0: u8,
    pub seq_tier_0: bool,
    pub high_bitdepth: bool,
    pub twelve_bit: bool,
    pub monochrome: bool,
    pub chroma_subsampling_x: bool,
    pub chroma_subsampling_y: bool,
    pub chroma_sample_position: u8,

    pub static fn default() -> Av1CBox {
        return Av1CBox {
            seq_profile: 0,
            seq_level_idx_0: 31,
            seq_tier_0: false,
            high_bitdepth: false,
            twelve_bit: false,
            monochrome: false,
            chroma_subsampling_x: false,
            chroma_subsampling_y: false,
            chroma_sample_position: 0,
        };
    }

    pub fn byteLen() -> usize {
        return BASIC_BOX_SIZE + 4;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), ['a', 'v', '1', 'C']);
        let b_tier: u8 = if (_.seq_tier_0) { 1 << 7 } else { 0 };
        let b_hbd: u8 = if (_.high_bitdepth) { 1 << 6 } else { 0 };
        let b_12: u8 = if (_.twelve_bit) { 1 << 5 } else { 0 };
        let b_mono: u8 = if (_.monochrome) { 1 << 4 } else { 0 };
        let b_cx: u8 = if (_.chroma_subsampling_x) { 1 << 3 } else { 0 };
        let b_cy: u8 = if (_.chroma_subsampling_y) { 1 << 2 } else { 0 };
        let flags1: u8 = b_tier | b_hbd | b_12 | b_mono | b_cx | b_cy | _.chroma_sample_position;
        let payload: [4]u8 = [
            0x81,
            (_.seq_profile << 5) | _.seq_level_idx_0,
            flags1,
            0,
        ];
        mut_b.push(payload[0..4]);
    }
}

/// Discriminant for `IpcoProp`.
pub enum IpcoPropKind {
    Av1C,
    Pixi,
    Ispe,
    AuxC,
    Colr,
    Clli,
    Mdcv,
}

/// Item property entry inside `IpcoBox`.
pub struct IpcoProp {
    pub kind: IpcoPropKind,
    pub av1c: Av1CBox,
    pub pixi: PixiBox,
    pub ispe: IspeBox,
    pub auxc: AuxCBox,
    pub colr: ColrBox,
    pub clli: ClliBox,
    pub mdcv: MdcvBox,

    pub static fn default() -> IpcoProp {
        return IpcoProp {
            kind: IpcoPropKind.Ispe,
            av1c: Av1CBox.default(),
            pixi: PixiBox.default(),
            ispe: IspeBox.default(),
            auxc: AuxCBox.default(),
            colr: ColrBox.default(),
            clli: ClliBox.default(),
            mdcv: MdcvBox.default(),
        };
    }

    pub static fn fromAv1C(b: Av1CBox) -> IpcoProp {
        let mut_p = IpcoProp.default();
        mut_p.kind = IpcoPropKind.Av1C;
        mut_p.av1c = b;
        return mut_p;
    }

    pub static fn fromPixi(b: PixiBox) -> IpcoProp {
        let mut_p = IpcoProp.default();
        mut_p.kind = IpcoPropKind.Pixi;
        mut_p.pixi = b;
        return mut_p;
    }

    pub static fn fromIspe(b: IspeBox) -> IpcoProp {
        let mut_p = IpcoProp.default();
        mut_p.kind = IpcoPropKind.Ispe;
        mut_p.ispe = b;
        return mut_p;
    }

    pub static fn fromAuxC(b: AuxCBox) -> IpcoProp {
        let mut_p = IpcoProp.default();
        mut_p.kind = IpcoPropKind.AuxC;
        mut_p.auxc = b;
        return mut_p;
    }

    pub static fn fromColr(b: ColrBox) -> IpcoProp {
        let mut_p = IpcoProp.default();
        mut_p.kind = IpcoPropKind.Colr;
        mut_p.colr = b;
        return mut_p;
    }

    pub static fn fromClli(b: ClliBox) -> IpcoProp {
        let mut_p = IpcoProp.default();
        mut_p.kind = IpcoPropKind.Clli;
        mut_p.clli = b;
        return mut_p;
    }

    pub static fn fromMdcv(b: MdcvBox) -> IpcoProp {
        let mut_p = IpcoProp.default();
        mut_p.kind = IpcoPropKind.Mdcv;
        mut_p.mdcv = b;
        return mut_p;
    }

    pub fn byteLen() -> usize {
        if (_.kind == IpcoPropKind.Av1C) { return _.av1c.byteLen(); }
        if (_.kind == IpcoPropKind.Pixi) { return _.pixi.byteLen(); }
        if (_.kind == IpcoPropKind.Ispe) { return _.ispe.byteLen(); }
        if (_.kind == IpcoPropKind.AuxC) { return _.auxc.byteLen(); }
        if (_.kind == IpcoPropKind.Colr) { return _.colr.byteLen(); }
        if (_.kind == IpcoPropKind.Clli) { return _.clli.byteLen(); }
        return _.mdcv.byteLen();
    }

    pub fn writeTo(w: *Writer) {
        if (_.kind == IpcoPropKind.Av1C) { _.av1c.writeTo(w); return; }
        if (_.kind == IpcoPropKind.Pixi) { _.pixi.writeTo(w); return; }
        if (_.kind == IpcoPropKind.Ispe) { _.ispe.writeTo(w); return; }
        if (_.kind == IpcoPropKind.AuxC) { _.auxc.writeTo(w); return; }
        if (_.kind == IpcoPropKind.Colr) { _.colr.writeTo(w); return; }
        if (_.kind == IpcoPropKind.Clli) { _.clli.writeTo(w); return; }
        _.mdcv.writeTo(w);
    }
}

/// Item Property Container box (`ipco`), holding up to 9 properties.
pub struct IpcoBox {
    pub props: [9]IpcoProp,
    pub props_len: usize,

    pub static fn new() -> IpcoBox {
        let d = IpcoProp.default();
        return IpcoBox {
            props: [d, d, d, d, d, d, d, d, d],
            props_len: 0,
        };
    }

    /// Push a property and return its 1-based property index, or `null` if full.
    pub fn push(*_, prop: IpcoProp) -> u8? {
        if (_.props_len >= 9) { return null; }
        _.props[_.props_len] = prop;
        _.props_len += 1;
        return @as(u8, @intCast(_.props_len));
    }

    /// Find the `IspeBox` property if present.
    pub fn findIspe() -> IspeBox? {
        let mut_i: usize = 0;
        while (mut_i < _.props_len) {
            if (_.props[mut_i].kind == IpcoPropKind.Ispe) {
                return _.props[mut_i].ispe;
            }
            mut_i += 1;
        }
        return null;
    }

    pub fn byteLen() -> usize {
        let mut_sum: usize = BASIC_BOX_SIZE;
        let mut_i: usize = 0;
        while (mut_i < _.props_len) {
            mut_sum += _.props[mut_i].byteLen();
            mut_i += 1;
        }
        return mut_sum;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), ['i', 'p', 'c', 'o']);
        let mut_i: usize = 0;
        while (mut_i < _.props_len) {
            _.props[mut_i].writeTo(&mut_b);
            mut_i += 1;
        }
    }
}

/// Property-to-image association entry inside `IpmaBox`.
pub struct IpmaEntry {
    pub item_id: u16,
    pub prop_ids: [7]u8,
    pub prop_ids_len: usize,

    pub static fn default() -> IpmaEntry {
        return IpmaEntry {
            item_id: 0,
            prop_ids: [0, 0, 0, 0, 0, 0, 0],
            prop_ids_len: 0,
        };
    }

    pub static fn new(item_id: u16) -> IpmaEntry {
        return IpmaEntry {
            item_id: item_id,
            prop_ids: [0, 0, 0, 0, 0, 0, 0],
            prop_ids_len: 0,
        };
    }

    pub fn push(*_, prop_id: u8) -> bool {
        if (_.prop_ids_len >= 7) { return false; }
        _.prop_ids[_.prop_ids_len] = prop_id;
        _.prop_ids_len += 1;
        return true;
    }
}

/// Item Property Association box (`ipma`).
pub struct IpmaBox {
    pub entries: [2]IpmaEntry,
    pub entries_len: usize,

    pub static fn new() -> IpmaBox {
        return IpmaBox {
            entries: [IpmaEntry.default(), IpmaEntry.default()],
            entries_len: 0,
        };
    }

    pub fn push(*_, entry: IpmaEntry) -> bool {
        if (_.entries_len >= 2) { return false; }
        _.entries[_.entries_len] = entry;
        _.entries_len += 1;
        return true;
    }

    pub fn byteLen() -> usize {
        let mut_sum: usize = FULL_BOX_SIZE + 4;
        let mut_i: usize = 0;
        while (mut_i < _.entries_len) {
            mut_sum += 2 + 1 + _.entries[mut_i].prop_ids_len;
            mut_i += 1;
        }
        return mut_sum;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['i', 'p', 'm', 'a'], 0);
        mut_b.writeU32(@as(u32, @intCast(_.entries_len)));
        let mut_i: usize = 0;
        while (mut_i < _.entries_len) {
            let entry = _.entries[mut_i];
            mut_b.writeU16(entry.item_id);
            mut_b.writeU8(@as(u8, @intCast(entry.prop_ids_len)));
            let mut_j: usize = 0;
            while (mut_j < entry.prop_ids_len) {
                mut_b.writeU8(entry.prop_ids[mut_j]);
                mut_j += 1;
            }
            mut_i += 1;
        }
    }
}

/// Item Properties + Associations box (`iprp`).
pub struct IprpBox {
    pub ipco: IpcoBox,
    pub ipma: IpmaBox,

    pub fn byteLen() -> usize {
        return BASIC_BOX_SIZE + _.ipco.byteLen() + _.ipma.byteLen();
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), ['i', 'p', 'r', 'p']);
        _.ipco.writeTo(&mut_b);
        _.ipma.writeTo(&mut_b);
    }
}

/// Item Reference Entry box (`auxl`, `prem`, `cdsc`).
pub struct IrefEntryBox {
    pub from_id: u16,
    pub to_id: u16,
    pub typ: FourCC,

    pub static fn default() -> IrefEntryBox {
        return IrefEntryBox {
            from_id: 0,
            to_id: 0,
            typ: FourCC.fromBytes(0, 0, 0, 0),
        };
    }

    pub static fn new(from_id: u16, to_id: u16, typ: FourCC) -> IrefEntryBox {
        return IrefEntryBox { from_id: from_id, to_id: to_id, typ: typ };
    }

    pub fn byteLen() -> usize {
        return BASIC_BOX_SIZE + 2 + 2 + 2;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.basicBox(_.byteLen(), _.typ.bytes);
        mut_b.writeU16(_.from_id);
        mut_b.writeU16(1);
        mut_b.writeU16(_.to_id);
    }
}

/// Item Reference box (`iref`), holding up to 3 entries.
pub struct IrefBox {
    pub entries: [3]IrefEntryBox,
    pub entries_len: usize,

    pub static fn new() -> IrefBox {
        let d = IrefEntryBox.default();
        return IrefBox {
            entries: [d, d, d],
            entries_len: 0,
        };
    }

    pub fn push(*_, entry: IrefEntryBox) -> bool {
        if (_.entries_len >= 3) { return false; }
        _.entries[_.entries_len] = entry;
        _.entries_len += 1;
        return true;
    }

    pub fn isEmpty() -> bool {
        return _.entries_len == 0;
    }

    pub fn byteLen() -> usize {
        let mut_sum: usize = FULL_BOX_SIZE;
        let mut_i: usize = 0;
        while (mut_i < _.entries_len) {
            mut_sum += _.entries[mut_i].byteLen();
            mut_i += 1;
        }
        return mut_sum;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['i', 'r', 'e', 'f'], 0);
        let mut_i: usize = 0;
        while (mut_i < _.entries_len) {
            _.entries[mut_i].writeTo(&mut_b);
            mut_i += 1;
        }
    }
}

/// Auxiliary item box (`auxl`).
pub struct AuxlBox {
    pub static fn new() -> AuxlBox {
        return AuxlBox {};
    }

    pub fn byteLen() -> usize {
        return FULL_BOX_SIZE;
    }

    pub fn writeTo(w: *Writer) {
        * = w.fullBox(_.byteLen(), ['a', 'u', 'x', 'l'], 0);
    }
}

/// Single extent inside an `IlocItem`.
pub struct IlocExtent {
    pub data: []const u8,

    pub static fn empty() -> IlocExtent {
        return IlocExtent { data: "" };
    }

    pub static fn new(data: []const u8) -> IlocExtent {
        return IlocExtent { data: data };
    }
}

/// Item entry inside `IlocBox`, holding up to 2 extents.
pub struct IlocItem {
    pub id: u16,
    pub extents: [2]IlocExtent,
    pub extents_len: usize,

    pub static fn default() -> IlocItem {
        return IlocItem {
            id: 0,
            extents: [IlocExtent.empty(), IlocExtent.empty()],
            extents_len: 0,
        };
    }

    pub static fn single(id: u16, data: []const u8) -> IlocItem {
        return IlocItem {
            id: id,
            extents: [IlocExtent.new(data), IlocExtent.empty()],
            extents_len: 1,
        };
    }

    pub static fn pair(id: u16, first: []const u8, second: []const u8) -> IlocItem {
        return IlocItem {
            id: id,
            extents: [IlocExtent.new(first), IlocExtent.new(second)],
            extents_len: 2,
        };
    }
}

/// Item Location box (`iloc`), holding up to 3 items.
pub struct IlocBox {
    pub absolute_offset_start: u32?,
    pub items: [3]IlocItem,
    pub items_len: usize,

    pub static fn new() -> IlocBox {
        let d = IlocItem.default();
        return IlocBox {
            absolute_offset_start: null,
            items: [d, d, d],
            items_len: 0,
        };
    }

    pub fn push(*_, item: IlocItem) -> bool {
        if (_.items_len >= 3) { return false; }
        _.items[_.items_len] = item;
        _.items_len += 1;
        return true;
    }

    pub fn byteLen() -> usize {
        let mut_sum: usize = FULL_BOX_SIZE + 1 + 1 + 2;
        let mut_i: usize = 0;
        while (mut_i < _.items_len) {
            mut_sum += 2 + 2 + 0 + 2 + _.items[mut_i].extents_len * 8;
            mut_i += 1;
        }
        return mut_sum;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['i', 'l', 'o', 'c'], 0);
        let sizes: [2]u8 = [(4 << 4) | 4, 0];
        mut_b.push(sizes[0..2]);
        mut_b.writeU16(@as(u16, @intCast(_.items_len)));

        let mut_next_start: u32 = _.absolute_offset_start ?? 0xFFFFFFFF;
        let mut_i: usize = 0;
        while (mut_i < _.items_len) {
            let item = _.items[mut_i];
            mut_b.writeU16(item.id);
            mut_b.writeU16(0);
            mut_b.writeU16(@as(u16, @intCast(item.extents_len)));
            let mut_j: usize = 0;
            while (mut_j < item.extents_len) {
                let ex_len = @as(u32, @intCast(item.extents[mut_j].data.len));
                mut_b.writeU32(mut_next_start);
                mut_next_start += ex_len;
                mut_b.writeU32(ex_len);
                mut_j += 1;
            }
            mut_i += 1;
        }
    }
}

/// Metadata container box (`meta`).
pub struct MetaBox {
    pub hdlr: HdlrBox,
    pub iloc: IlocBox,
    pub iinf: IinfBox,
    pub pitm: PitmBox,
    pub iprp: IprpBox,
    pub iref: IrefBox,

    pub fn byteLen() -> usize {
        let iref_len: usize = if (!_.iref.isEmpty()) { _.iref.byteLen() } else { 0 };
        return FULL_BOX_SIZE
            + _.hdlr.byteLen()
            + _.pitm.byteLen()
            + _.iloc.byteLen()
            + _.iinf.byteLen()
            + _.iprp.byteLen()
            + iref_len;
    }

    pub fn writeTo(w: *Writer) {
        let mut_b = w.fullBox(_.byteLen(), ['m', 'e', 't', 'a'], 0);
        _.hdlr.writeTo(&mut_b);
        _.pitm.writeTo(&mut_b);
        _.iloc.writeTo(&mut_b);
        _.iinf.writeTo(&mut_b);
        if (!_.iref.isEmpty()) {
            _.iref.writeTo(&mut_b);
        }
        _.iprp.writeTo(&mut_b);
    }
}

/// Media Data box (`mdat`).
pub struct MdatBox {
    pub static fn new() -> MdatBox {
        return MdatBox {};
    }

    pub fn byteLen(chunks: IlocBox) -> usize {
        let mut_sum: usize = BASIC_BOX_SIZE;
        let mut_i: usize = 0;
        while (mut_i < chunks.items_len) {
            let item = chunks.items[mut_i];
            let mut_j: usize = 0;
            while (mut_j < item.extents_len) {
                mut_sum += item.extents[mut_j].data.len;
                mut_j += 1;
            }
            mut_i += 1;
        }
        return mut_sum;
    }

    pub fn writeTo(w: *Writer, chunks: IlocBox) {
        let mut_b = w.basicBox(_.byteLen(chunks), ['m', 'd', 'a', 't']);
        let mut_i: usize = 0;
        while (mut_i < chunks.items_len) {
            let item = chunks.items[mut_i];
            let mut_j: usize = 0;
            while (mut_j < item.extents_len) {
                mut_b.push(item.extents[mut_j].data);
                mut_j += 1;
            }
            mut_i += 1;
        }
    }
}

/// Top-level AVIF file container (`ftyp` + `meta` + `mdat`).
pub struct AvifFile {
    pub ftyp: FtypBox,
    pub meta: MetaBox,
    pub mdat: MdatBox,

    /// Offset where primary payload data starts inside `mdat` (used by `iloc`).
    pub fn mdatPayloadStartOffset() -> u32 {
        return @as(u32, @intCast(_.ftyp.byteLen() + _.meta.byteLen() + BASIC_BOX_SIZE));
    }

    /// Populate `iloc.absolute_offset_start` before serialization.
    pub fn fixIlocPositions(*_) {
        let off = _.mdatPayloadStartOffset();
        _.meta.iloc.absolute_offset_start = if (off > 0) { off } else { null };
    }

    /// Total serialized byte size of the complete AVIF file.
    pub fn fileSize() -> usize {
        return _.ftyp.byteLen() + _.meta.byteLen() + _.mdat.byteLen(_.meta.iloc);
    }

    /// Serialize `ftyp` and `meta` header boxes into `out`.
    pub fn writeHeader(*_, out: *CpVec<u8>) -> AvifError {
        let ispe_opt = _.meta.iprp.ipco.findIspe();
        if (ispe_opt == null) {
            return AvifError.invalidInput("missing width/height");
        }
        let ispe = ispe_opt.?;
        if (ispe.width == 0 || ispe.height == 0) {
            return AvifError.invalidInput("missing width/height");
        }

        _.fixIlocPositions();

        let mut_w = Writer.new(out);
        _.ftyp.writeTo(&mut_w);
        _.meta.writeTo(&mut_w);
        return AvifError.ok();
    }

    /// Serialize the complete AVIF file (`ftyp` + `meta` + `mdat`) into `out`.
    pub fn writeToVec(*_, out: *CpVec<u8>) -> AvifError {
        let expected_size = _.fileSize();
        let initial_len = out.len;
        let hdr_err = _.writeHeader(out);
        if (hdr_err.isErr()) { return hdr_err; }

        let mut_w = Writer.new(out);
        _.mdat.writeTo(&mut_w, _.meta.iloc);
        let written = out.len - initial_len;
        if (written != expected_size) {
            return AvifError.lengthMismatch("written size did not match expected fileSize");
        }
        return AvifError.ok();
    }
}
