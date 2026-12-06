// Type definitions for CP

import { Vec } from "cap:collections";
import { ColorPrimaries, TransferCharacteristics, MatrixCoefficients } from "./constants.cp";
import { AvifError, AvifErrorKind, Writer } from "./writer.cp";
import { FourCC, ChromaticityPoint, FtypBox, HdlrBox, PitmBox, InfeBox, IinfBox, AuxCBox, PixiBox, IspeBox, ColrBox, ClliBox, MdcvBox, Av1CBox, IpcoProp, IpcoBox, IpmaEntry, IpmaBox, IprpBox, IrefEntryBox, IrefBox, IlocExtent, IlocItem, IlocBox, MetaBox, MdatBox, AvifFile } from "./boxes.cp";
export class AvifFileResult {
    ok: bool,
    file: AvifFile,
    err: AvifError,
}

export class AvifVecResult {
    ok: bool,
    data: []u8,
    err: AvifError,
}

export class Aviffy {
    premultiplied_alpha: bool,
    colr: ColrBox,
    clli: ClliBox?,
    mdcv: MdcvBox?,
    min_seq_profile: u8,
    chroma_subsampling_x: bool,
    chroma_subsampling_y: bool,
    monochrome: bool,
    width: u32,
    height: u32,
    bit_depth: u8,
    exif: []u8,
    has_exif: bool,
    fn new(): Aviffy;
    fn deinit(_: auto);
    fn setMatrixCoefficients(_: auto, mc: MatrixCoefficients): &mut Aviffy;
    fn setTransferCharacteristics(_: auto, tc: TransferCharacteristics): &mut Aviffy;
    fn setColorPrimaries(_: auto, cp: ColorPrimaries): &mut Aviffy;
    fn setFullColorRange(_: auto, full_range: bool): &mut Aviffy;
    fn setContentLightLevel(_: auto, max_cll: u16, max_fall: u16): &mut Aviffy;
    fn setMasteringDisplay(_: auto, primaries: [3]ChromaticityPoint, white_point: ChromaticityPoint, max_luminance: u32, min_luminance: u32): &mut Aviffy;
    fn setChromaSubsampling(_: auto, sub_x: bool, sub_y: bool): &mut Aviffy;
    fn setMonochrome(_: auto, is_mono: bool): &mut Aviffy;
    fn setExif(_: auto, exif_bytes: &[]u8): &mut Aviffy;
    fn setSeqProfile(_: auto, seq_profile: u8): &mut Aviffy;
    fn setWidth(_: auto, w: u32): &mut Aviffy;
    fn setHeight(_: auto, h: u32): &mut Aviffy;
    fn setBitDepth(_: auto, depth: u8): &mut Aviffy;
    fn setPremultipliedAlpha(_: auto, is_premultiplied: bool): &mut Aviffy;
    fn makeBoxes(color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, w: u32, h: u32, depth_bits: u8): AvifFileResult;
    fn writeTo(out: &mut []u8, color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, w: u32, h: u32, depth_bits: u8): AvifError;
    fn writeSlice(out: &mut []u8, color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?): AvifError;
    fn toVec(color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, w: u32, h: u32, depth_bits: u8): AvifVecResult;
}

export fn exifIlocItem(exif_id: u16, exif: &[]u8): IlocItem;
export fn looksLikeHeifExifItem(exif: &[]u8): bool;
export fn looksLikeTiffHeader(data: &[]u8): bool;
export fn serialize(out: &mut []u8, color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifError;
export fn serializeToVec(color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifVecResult;
export fn emptyAvifFile(): AvifFile;
