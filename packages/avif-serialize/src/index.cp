// Source: crates.io/avif-serialize@0.8.9 (https://github.com/kornelski/avif-serialize, BSD-3-Clause) | Upstream LOC: 1461 -> CP LOC: 1427 (97.7%)
const std = @import("std");
import { CpVec } from "cap:collections";
import { ColorPrimaries, TransferCharacteristics, MatrixCoefficients } from "./constants.cp";
import { AvifError, AvifErrorKind, Writer } from "./writer.cp";
import {
    FourCC, ChromaticityPoint, FtypBox, HdlrBox, PitmBox, InfeBox, IinfBox,
    AuxCBox, PixiBox, IspeBox, ColrBox, ClliBox, MdcvBox, Av1CBox, IpcoProp,
    IpcoBox, IpmaEntry, IpmaBox, IprpBox, IrefEntryBox, IrefBox, IlocExtent,
    IlocItem, IlocBox, MetaBox, MdatBox, AvifFile,
} from "./boxes.cp";

export {
    ColorPrimaries, TransferCharacteristics, MatrixCoefficients,
    colorPrimariesToU16, transferCharacteristicsToU16, matrixCoefficientsToU16,
} from "./constants.cp";
export { OOM, AvifErrorKind, AvifError, Writer } from "./writer.cp";
export {
    BASIC_BOX_SIZE, FULL_BOX_SIZE, FourCC, ChromaticityPoint, FtypBox, HdlrBox,
    PitmBox, InfeBox, IinfBox, AuxCBox, PixiBox, IspeBox, ColrBox, ClliBox,
    MdcvBox, Av1CBox, IpcoPropKind, IpcoProp, IpcoBox, IpmaEntry, IpmaBox,
    IprpBox, IrefEntryBox, IrefBox, AuxlBox, IlocExtent, IlocItem, IlocBox,
    MetaBox, MdatBox, AvifFile,
} from "./boxes.cp";

pub const EXIF_TIFF_OFFSET_ZERO: [4]u8 = [0, 0, 0, 0];

pub struct AvifFileResult { pub ok: bool, pub file: AvifFile, pub err: AvifError }
pub struct AvifVecResult { pub ok: bool, pub data: CpVec<u8>, pub err: AvifError }

pub struct Aviffy {
    pub premultiplied_alpha: bool,
    pub colr: ColrBox,
    pub clli: ClliBox?,
    pub mdcv: MdcvBox?,
    pub min_seq_profile: u8,
    pub chroma_subsampling_x: bool,
    pub chroma_subsampling_y: bool,
    pub monochrome: bool,
    pub width: u32,
    pub height: u32,
    pub bit_depth: u8,
    pub exif: CpVec<u8>,
    pub has_exif: bool,

    pub static fn new() -> Aviffy {
        return Aviffy{
            premultiplied_alpha: false, colr: ColrBox.default(), clli: null, mdcv: null,
            min_seq_profile: 1, chroma_subsampling_x: false, chroma_subsampling_y: false,
            monochrome: false, width: 0, height: 0, bit_depth: 0, exif: CpVec<u8>.new(), has_exif: false,
        };
    }

    pub fn deinit(*_) { _.exif.deinit(); }
    pub fn setMatrixCoefficients(*_, mc: MatrixCoefficients) -> *Aviffy { _.colr.matrix_coefficients = mc; return _; }
    pub fn setTransferCharacteristics(*_, tc: TransferCharacteristics) -> *Aviffy { _.colr.transfer_characteristics = tc; return _; }
    pub fn setColorPrimaries(*_, cp: ColorPrimaries) -> *Aviffy { _.colr.color_primaries = cp; return _; }
    pub fn setFullColorRange(*_, full_range: bool) -> *Aviffy { _.colr.full_range_flag = full_range; return _; }
    pub fn setContentLightLevel(*_, max_cll: u16, max_fall: u16) -> *Aviffy { _.clli = ClliBox.new(max_cll, max_fall); return _; }
    pub fn setMasteringDisplay(*_, primaries: [3]ChromaticityPoint, white_point: ChromaticityPoint, max_luminance: u32, min_luminance: u32) -> *Aviffy {
        _.mdcv = MdcvBox.new(primaries, white_point, max_luminance, min_luminance);
        return _;
    }
    pub fn setChromaSubsampling(*_, sub_x: bool, sub_y: bool) -> *Aviffy { _.chroma_subsampling_x = sub_x; _.chroma_subsampling_y = sub_y; return _; }
    pub fn setMonochrome(*_, is_mono: bool) -> *Aviffy { _.monochrome = is_mono; return _; }
    pub fn setExif(*_, exif_bytes: []const u8) -> *Aviffy {
        _.exif.clear();
        let mut_i: usize = 0;
        while (mut_i < exif_bytes.len) { _.exif.push(exif_bytes[mut_i]); mut_i += 1; }
        _.has_exif = true;
        return _;
    }
    pub fn setSeqProfile(*_, seq_profile: u8) -> *Aviffy { _.min_seq_profile = seq_profile; return _; }
    pub fn setWidth(*_, w: u32) -> *Aviffy { _.width = w; return _; }
    pub fn setHeight(*_, h: u32) -> *Aviffy { _.height = h; return _; }
    pub fn setBitDepth(*_, depth: u8) -> *Aviffy { _.bit_depth = depth; return _; }
    pub fn setPremultipliedAlpha(*_, is_premultiplied: bool) -> *Aviffy { _.premultiplied_alpha = is_premultiplied; return _; }

    pub fn makeBoxes(color_av1_data: []const u8, alpha_av1_data: ([]const u8)?, w: u32, h: u32, depth_bits: u8) -> AvifFileResult {
        if (depth_bits != 8 && depth_bits != 10 && depth_bits != 12) {
            return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("depth must be 8/10/12") };
        }

        let mut_image_items = IinfBox.new();
        let mut_iloc = IlocBox.new();
        let mut_ipma_box = IpmaBox.new();
        let mut_iref = IrefBox.new();
        let mut_ipco = IpcoBox.new();

        const color_image_id: u16 = 1;
        const alpha_image_id: u16 = 2;
        const exif_id: u16 = 3;
        const ESSENTIAL_BIT: u8 = 0x80;

        * = mut_image_items.push(InfeBox.new(color_image_id, FourCC.fromStr("av01"), ""));

        let ispe_prop = mut_ipco.push(IpcoProp.fromIspe(IspeBox.new(w, h))) ?? {
            return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
        };

        let min_prof: u8 = if (depth_bits >= 12) { 2 } else { 0 };
        let seq_prof: u8 = if (_.min_seq_profile > min_prof) { _.min_seq_profile } else { min_prof };
        let av1c_color_prop = mut_ipco.push(IpcoProp.fromAv1C(Av1CBox{
            seq_profile: seq_prof, seq_level_idx_0: 31, seq_tier_0: false,
            high_bitdepth: depth_bits >= 10, twelve_bit: depth_bits >= 12,
            monochrome: _.monochrome, chroma_subsampling_x: _.chroma_subsampling_x,
            chroma_subsampling_y: _.chroma_subsampling_y, chroma_sample_position: 0,
        })) ?? {
            return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
        };

        let pixi_3 = mut_ipco.push(IpcoProp.fromPixi(PixiBox.new(depth_bits, 3))) ?? {
            return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
        };

        let mut_ipma = IpmaEntry.new(color_image_id);
        * = mut_ipma.push(ispe_prop);
        * = mut_ipma.push(av1c_color_prop | ESSENTIAL_BIT);
        * = mut_ipma.push(pixi_3);

        if (!_.colr.eql(ColrBox.default())) {
            let colr_opt = mut_ipco.push(IpcoProp.fromColr(_.colr)) ?? {
                return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
            };
            * = mut_ipma.push(colr_opt);
        }
        if (_.clli != null) {
            let clli_opt = mut_ipco.push(IpcoProp.fromClli(_.clli.?)) ?? {
                return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
            };
            * = mut_ipma.push(clli_opt);
        }
        if (_.mdcv != null) {
            let mdcv_opt = mut_ipco.push(IpcoProp.fromMdcv(_.mdcv.?)) ?? {
                return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
            };
            * = mut_ipma.push(mdcv_opt);
        }
        * = mut_ipma_box.push(mut_ipma);

        if (_.has_exif) {
            * = mut_image_items.push(InfeBox.new(exif_id, FourCC.fromStr("Exif"), ""));
            * = mut_iloc.push(exifIlocItem(exif_id, _.exif.asSlice()));
            * = mut_iref.push(IrefEntryBox.new(exif_id, color_image_id, FourCC.fromStr("cdsc")));
        }

        if (alpha_av1_data != null) {
            * = mut_image_items.push(InfeBox.new(alpha_image_id, FourCC.fromStr("av01"), ""));
            * = mut_iref.push(IrefEntryBox.new(alpha_image_id, color_image_id, FourCC.fromStr("auxl")));
            if (_.premultiplied_alpha) {
                * = mut_iref.push(IrefEntryBox.new(color_image_id, alpha_image_id, FourCC.fromStr("prem")));
            }
            let av1c_alpha_prop = mut_ipco.push(IpcoProp.fromAv1C(Av1CBox{
                seq_profile: if (depth_bits >= 12) { 2 } else { 0 }, seq_level_idx_0: 31, seq_tier_0: false,
                high_bitdepth: depth_bits >= 10, twelve_bit: depth_bits >= 12,
                monochrome: true, chroma_subsampling_x: true, chroma_subsampling_y: true, chroma_sample_position: 0,
            })) ?? {
                return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
            };
            let pixi_1 = mut_ipco.push(IpcoProp.fromPixi(PixiBox.new(depth_bits, 1))) ?? {
                return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
            };
            let auxc_prop = mut_ipco.push(IpcoProp.fromAuxC(AuxCBox.new("urn:mpeg:mpegB:cicp:systems:auxiliary:alpha"))) ?? {
                return AvifFileResult{ ok: false, file: emptyAvifFile(), err: AvifError.invalidInput("ipco overflow") };
            };
            let mut_alpha_ipma = IpmaEntry.new(alpha_image_id);
            * = mut_alpha_ipma.push(ispe_prop);
            * = mut_alpha_ipma.push(av1c_alpha_prop | ESSENTIAL_BIT);
            * = mut_alpha_ipma.push(auxc_prop);
            * = mut_alpha_ipma.push(pixi_1);
            * = mut_ipma_box.push(mut_alpha_ipma);
            * = mut_iloc.push(IlocItem.single(alpha_image_id, alpha_av1_data.?));
        }

        * = mut_iloc.push(IlocItem.single(color_image_id, color_av1_data));

        return AvifFileResult{
            ok: true,
            file: AvifFile{
                ftyp: FtypBox.avifDefault(),
                meta: MetaBox{
                    hdlr: HdlrBox.new(), iinf: mut_image_items, pitm: PitmBox.new(color_image_id),
                    iloc: mut_iloc, iprp: IprpBox{ ipco: mut_ipco, ipma: mut_ipma_box }, iref: mut_iref,
                },
                mdat: MdatBox.new(),
            },
            err: AvifError.ok(),
        };
    }

    pub fn writeTo(out: *CpVec<u8>, color_av1_data: []const u8, alpha_av1_data: ([]const u8)?, w: u32, h: u32, depth_bits: u8) -> AvifError {
        let mut_res = _.makeBoxes(color_av1_data, alpha_av1_data, w, h, depth_bits);
        if (!mut_res.ok) { return mut_res.err; }
        return mut_res.file.writeToVec(out);
    }

    pub fn writeSlice(out: *CpVec<u8>, color_av1_data: []const u8, alpha_av1_data: ([]const u8)?) -> AvifError {
        return _.writeTo(out, color_av1_data, alpha_av1_data, _.width, _.height, _.bit_depth);
    }

    pub fn toVec(color_av1_data: []const u8, alpha_av1_data: ([]const u8)?, w: u32, h: u32, depth_bits: u8) -> AvifVecResult {
        let mut_out = CpVec<u8>.new();
        let err = _.writeTo(&mut_out, color_av1_data, alpha_av1_data, w, h, depth_bits);
        if (err.isErr()) {
            mut_out.deinit();
            return AvifVecResult{ ok: false, data: CpVec<u8>.new(), err: err };
        }
        return AvifVecResult{ ok: true, data: mut_out, err: AvifError.ok() };
    }
}

pub fn exifIlocItem(exif_id: u16, exif: []const u8) -> IlocItem {
    if (looksLikeHeifExifItem(exif)) { return IlocItem.single(exif_id, exif); }
    return IlocItem.pair(exif_id, EXIF_TIFF_OFFSET_ZERO[0..4], exif);
}

pub fn looksLikeHeifExifItem(exif: []const u8) -> bool {
    if (exif.len < 4) { return false; }
    let tiff_start_u64: u64 = 4 + @as(u64, std.mem.readInt(u32, exif[0..4], .big));
    if (tiff_start_u64 > @as(u64, @intCast(exif.len))) { return false; }
    return looksLikeTiffHeader(exif[@as(usize, @intCast(tiff_start_u64))..exif.len]);
}

pub fn looksLikeTiffHeader(data: []const u8) -> bool {
    if (data.len < 4) { return false; }
    return (data[0] == 'I' && data[1] == 'I' && data[2] == 0x2A && data[3] == 0x00)
        || (data[0] == 'M' && data[1] == 'M' && data[2] == 0x00 && data[3] == 0x2A);
}

pub fn serialize(out: *CpVec<u8>, color_av1_data: []const u8, alpha_av1_data: ([]const u8)?, width: u32, height: u32, depth_bits: u8) -> AvifError {
    let mut_av = Aviffy.new();
    defer mut_av.deinit();
    * = mut_av.setWidth(width);
    * = mut_av.setHeight(height);
    * = mut_av.setBitDepth(depth_bits);
    return mut_av.writeSlice(out, color_av1_data, alpha_av1_data);
}

pub fn serializeToVec(color_av1_data: []const u8, alpha_av1_data: ([]const u8)?, width: u32, height: u32, depth_bits: u8) -> AvifVecResult {
    let mut_av = Aviffy.new();
    defer mut_av.deinit();
    return mut_av.toVec(color_av1_data, alpha_av1_data, width, height, depth_bits);
}

fn emptyAvifFile() -> AvifFile {
    return AvifFile{
        ftyp: FtypBox.avifDefault(),
        meta: MetaBox{
            hdlr: HdlrBox.new(), iinf: IinfBox.new(), pitm: PitmBox.new(1),
            iloc: IlocBox.new(), iprp: IprpBox{ ipco: IpcoBox.new(), ipma: IpmaBox.new() }, iref: IrefBox.new(),
        },
        mdat: MdatBox.new(),
    };
}
