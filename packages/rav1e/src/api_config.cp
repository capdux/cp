// packages/rav1e/src/api_config.cp — AV1 EncoderConfig, SpeedSettings, ColorDescription, Rational, FrameType & EncoderStatus

const std = @import("std");

pub const RAV1E_VERSION: []const u8 = "0.8.1";

pub enum ChromaSampling {
    Cs420,
    Cs422,
    Cs444,
    Cs400,
}

pub enum ChromaSamplePosition {
    Unknown,
    Vertical,
    Colocated,
}

pub enum PixelRange {
    Limited,
    Full,
}

pub enum Tune {
    Psnr,
    Psychovisual,
}

pub enum FrameType {
    Key,
    Inter,
    IntraOnly,
    Switch,
}

pub enum EncoderStatus {
    Success,
    NeedMoreData,
    EnoughData,
    LimitReached,
    Encoded,
    Failure,
    NotReady,
}

pub enum ColorPrimaries {
    BT709,
    Unspecified,
    BT470M,
    BT470BG,
    BT601,
    SMPTE240,
    GenericFilm,
    BT2020,
    XYZ,
    SMPTE431,
    SMPTE432,
    EBU3213,
}

pub enum TransferCharacteristics {
    BT1886,
    Unspecified,
    BT470M,
    BT470BG,
    BT601,
    SMPTE240,
    Linear,
    Log100,
    Log100Sqrt10,
    IEC61966,
    BT1361,
    SRGB,
    BT2020_10Bit,
    BT2020_12Bit,
    SMPTE2084,
    SMPTE428,
    HLG,
}

pub enum MatrixCoefficients {
    Identity,
    BT709,
    Unspecified,
    FCC,
    BT470BG,
    BT601,
    SMPTE240,
    YCgCo,
    BT2020NCL,
    BT2020CL,
    SMPTE2085,
    ChromatNCL,
    ChromatCL,
    ICtCp,
}

pub struct Rational {
    pub num: u64;
    pub den: u64;

    pub static fn new(num: u64, den: u64): Rational {
        return Rational { num: num, den: if (den == 0) 1 else den };
    }
    pub fn asF64(): f64 {
        return @as(f64, @floatFromInt(_.num)) / @as(f64, @floatFromInt(_.den));
    }
}

pub struct ColorDescription {
    pub color_primaries: ColorPrimaries;
    pub transfer_characteristics: TransferCharacteristics;
    pub matrix_coefficients: MatrixCoefficients;

    pub static fn bt709(): ColorDescription {
        return ColorDescription {
            color_primaries: ColorPrimaries.BT709,
            transfer_characteristics: TransferCharacteristics.BT1886,
            matrix_coefficients: MatrixCoefficients.BT709,
        };
    }
}

pub struct SpeedSettings {
    pub preset: u8;
    pub min_block_size: usize;
    pub multiref: bool;
    pub fast_deblock: bool;
    pub rdo_lookahead_frames: usize;
    pub cdef: bool;
    pub lrf: bool;
    pub partition_range_min: usize;
    pub partition_range_max: usize;

    pub static fn fromPreset(speed: u8): SpeedSettings {
        let s = if (speed > 10) 10 else speed;
        return SpeedSettings {
            preset: s,
            min_block_size: if (s >= 9) 16 else if (s >= 6) 8 else 4,
            multiref: s <= 7,
            fast_deblock: s >= 8,
            rdo_lookahead_frames: if (s >= 9) 10 else if (s >= 6) 20 else 40,
            cdef: s <= 9,
            lrf: s <= 8,
            partition_range_min: if (s >= 9) 16 else 4,
            partition_range_max: 64,
        };
    }
}

pub struct EncoderConfig {
    pub width: usize;
    pub height: usize;
    pub bit_depth: usize;
    pub chroma_sampling: ChromaSampling;
    pub chroma_sample_position: ChromaSamplePosition;
    pub pixel_range: PixelRange;
    pub color_description: ColorDescription;
    pub time_base: Rational;
    pub min_key_frame_interval: u64;
    pub max_key_frame_interval: u64;
    pub low_latency: bool;
    pub quantizer: usize;
    pub min_quantizer: u8;
    pub bitrate: i32;
    pub tune: Tune;
    pub tile_cols: usize;
    pub tile_rows: usize;
    pub speed_settings: SpeedSettings;
    pub threads: usize;

    pub static fn defaultConfig(): EncoderConfig {
        return EncoderConfig {
            width: 640,
            height: 480,
            bit_depth: 8,
            chroma_sampling: ChromaSampling.Cs420,
            chroma_sample_position: ChromaSamplePosition.Unknown,
            pixel_range: PixelRange.Limited,
            color_description: ColorDescription.bt709(),
            time_base: Rational.new(1, 30),
            min_key_frame_interval: 12,
            max_key_frame_interval: 240,
            low_latency: false,
            quantizer: 100,
            min_quantizer: 0,
            bitrate: 0,
            tune: Tune.Psychovisual,
            tile_cols: 1,
            tile_rows: 1,
            speed_settings: SpeedSettings.fromPreset(6),
            threads: 1,
        };
    }

    pub fn withSpeedPreset(*_, preset: u8): *EncoderConfig {
        _.speed_settings = SpeedSettings.fromPreset(preset);
        return _;
    }

    pub fn validate(): bool {
        if (_.width < 16 || _.height < 16) { return false; }
        if (_.bit_depth != 8 && _.bit_depth != 10 && _.bit_depth != 12) { return false; }
        if (_.quantizer > 255) { return false; }
        return true;
    }
}
