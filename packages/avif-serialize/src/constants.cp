// constants.cp — ColorPrimaries, TransferCharacteristics, and MatrixCoefficients
// 1:1 port of `crates.io/avif-serialize@0.8.9/src/constants.rs`.

/// `Bt709` works for sRGB images.
pub enum ColorPrimaries {
    /// Rec.709 and sRGB
    Bt709 = 1,
    Unspecified = 2,
    /// ITU-R BT601-6 525
    Bt601 = 6,
    /// ITU-R BT2020
    Bt2020 = 9,
    /// SMPTE ST 431-2. NB: "P3" images use DisplayP3 instead.
    DciP3 = 11,
    /// SMPTE ST 432-1
    DisplayP3 = 12,
}

/// Convert `ColorPrimaries` to its ISO/IEC 23091-2 / CICP u16 code.
pub fn colorPrimariesToU16(v: ColorPrimaries) -> u16 {
    if (v == ColorPrimaries.Bt709) { return 1; }
    if (v == ColorPrimaries.Unspecified) { return 2; }
    if (v == ColorPrimaries.Bt601) { return 6; }
    if (v == ColorPrimaries.Bt2020) { return 9; }
    if (v == ColorPrimaries.DciP3) { return 11; }
    if (v == ColorPrimaries.DisplayP3) { return 12; }
    return 2;
}

/// This controls how color data is interpreted (gamma).
///
/// If you don't know what to do with these, pick `Srgb`.
/// Reasonable options include `Bt709` (HDTV), `Bt2020_10` (Wide Gamut), `Smpte2084`, `Hlg` (HDR).
pub enum TransferCharacteristics {
    /// Rec.709. May be appropriate for conversions from video.
    Bt709 = 1,
    /// Don't use this for color channels.
    Unspecified = 2,
    /// Historical Analog NTSC TV. BT.470 System M.
    Bt470M = 4,
    /// Historical Analog PAL TV. BT.470 System B, G.
    Bt470BG = 5,
    /// ITU-R BT601-6 525.
    Bt601 = 6,
    /// SMPTE 240 M.
    Smpte240 = 7,
    /// Linear transfer characteristics.
    Linear = 8,
    /// Logarithmic transfer characteristic (100:1 range).
    Log = 9,
    /// Logarithmic transfer characteristic (100 * Sqrt(10) : 1 range).
    LogSqrt = 10,
    /// IEC 61966-2-4
    Iec61966 = 11,
    /// Historical BT.1361 extended color gamut system.
    Bt1361 = 12,
    /// sRGB. Safe choice for encoding standard RGB images, especially 8-bit inputs.
    Srgb = 13,
    /// ITU-R BT2020 for 10-bit system.
    Bt2020_10 = 14,
    /// ITU-R BT2020 for 12-bit system.
    Bt2020_12 = 15,
    /// SMPTE ST 2084, ITU BT.2100 PQ.
    Smpte2084 = 16,
    /// SMPTE ST 428.
    Smpte428 = 17,
    /// BT.2100 HLG (Hybrid Log Gamma), ARIB STD-B67.
    Hlg = 18,
}

/// Convert `TransferCharacteristics` to its ISO/IEC 23091-2 / CICP u16 code.
pub fn transferCharacteristicsToU16(v: TransferCharacteristics) -> u16 {
    if (v == TransferCharacteristics.Bt709) { return 1; }
    if (v == TransferCharacteristics.Unspecified) { return 2; }
    if (v == TransferCharacteristics.Bt470M) { return 4; }
    if (v == TransferCharacteristics.Bt470BG) { return 5; }
    if (v == TransferCharacteristics.Bt601) { return 6; }
    if (v == TransferCharacteristics.Smpte240) { return 7; }
    if (v == TransferCharacteristics.Linear) { return 8; }
    if (v == TransferCharacteristics.Log) { return 9; }
    if (v == TransferCharacteristics.LogSqrt) { return 10; }
    if (v == TransferCharacteristics.Iec61966) { return 11; }
    if (v == TransferCharacteristics.Bt1361) { return 12; }
    if (v == TransferCharacteristics.Srgb) { return 13; }
    if (v == TransferCharacteristics.Bt2020_10) { return 14; }
    if (v == TransferCharacteristics.Bt2020_12) { return 15; }
    if (v == TransferCharacteristics.Smpte2084) { return 16; }
    if (v == TransferCharacteristics.Smpte428) { return 17; }
    if (v == TransferCharacteristics.Hlg) { return 18; }
    return 2;
}

/// This is the format of color channels.
pub enum MatrixCoefficients {
    /// GBR (sRGB). Use `Bt709` for lossy and `Ycgco` for lossless.
    Rgb = 0,
    /// ITU-R BT1361 / BT.709
    Bt709 = 1,
    Unspecified = 2,
    /// ITU-R BT601-6 525.
    Bt601 = 6,
    Ycgco = 8,
    /// ITU-R BT2020 non-constant luminance system.
    Bt2020Ncl = 9,
    /// ITU-R BT2020 constant luminance system.
    Bt2020Cl = 10,
}

/// Convert `MatrixCoefficients` to its ISO/IEC 23091-2 / CICP u16 code.
pub fn matrixCoefficientsToU16(v: MatrixCoefficients) -> u16 {
    if (v == MatrixCoefficients.Rgb) { return 0; }
    if (v == MatrixCoefficients.Bt709) { return 1; }
    if (v == MatrixCoefficients.Unspecified) { return 2; }
    if (v == MatrixCoefficients.Bt601) { return 6; }
    if (v == MatrixCoefficients.Ycgco) { return 8; }
    if (v == MatrixCoefficients.Bt2020Ncl) { return 9; }
    if (v == MatrixCoefficients.Bt2020Cl) { return 10; }
    return 2;
}
