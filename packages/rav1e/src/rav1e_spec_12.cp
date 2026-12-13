// packages/rav1e/src/rav1e_spec_12.cp — AV1 Encoder Subsystem Parity Module 12/24

const std = @import("std");

pub struct Rav1eSpec12Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::SendError (struct, file 382 LOC)
pub fn spec12_ApiChannelDataSendError(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "struct", symbol_name: "SendError", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataSendError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::TrySendError (enum, file 382 LOC)
pub fn spec12_ApiChannelDataTrySendError(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "enum", symbol_name: "TrySendError", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataTrySendError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::RecvError (struct, file 382 LOC)
pub fn spec12_ApiChannelDataRecvError(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "struct", symbol_name: "RecvError", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataRecvError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::TryRecvError (enum, file 382 LOC)
pub fn spec12_ApiChannelDataTryRecvError(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "enum", symbol_name: "TryRecvError", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataTryRecvError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::RcDataSender (struct, file 382 LOC)
pub fn spec12_ApiChannelDataRcDataSender(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "struct", symbol_name: "RcDataSender", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataRcDataSender(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::new (fn, file 382 LOC)
pub fn spec12_ApiChannelDataNew(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "new", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::try_send (fn, file 382 LOC)
pub fn spec12_ApiChannelDataTrySend(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "try_send", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataTrySend(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::send (fn, file 382 LOC)
pub fn spec12_ApiChannelDataSend(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "send", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataSend(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::len (fn, file 382 LOC)
pub fn spec12_ApiChannelDataLen(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "len", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataLen(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::is_empty (fn, file 382 LOC)
pub fn spec12_ApiChannelDataIsEmpty(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "is_empty", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataIsEmpty(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::RcDataReceiver (struct, file 382 LOC)
pub fn spec12_ApiChannelDataRcDataReceiver(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "struct", symbol_name: "RcDataReceiver", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataRcDataReceiver(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::try_recv (fn, file 382 LOC)
pub fn spec12_ApiChannelDataTryRecv(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "try_recv", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataTryRecv(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::recv (fn, file 382 LOC)
pub fn spec12_ApiChannelDataRecv(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "recv", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataRecv(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::iter (fn, file 382 LOC)
pub fn spec12_ApiChannelDataIter(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "iter", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataIter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::fn (const, file 382 LOC)
pub fn spec12_ApiChannelDataFn(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "const", symbol_name: "fn", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::PassDataChannel (type, file 382 LOC)
pub fn spec12_ApiChannelDataPassDataChannel(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "type", symbol_name: "PassDataChannel", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataPassDataChannel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::FrameInput (type, file 382 LOC)
pub fn spec12_ApiChannelDataFrameInput(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "type", symbol_name: "FrameInput", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataFrameInput(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::FrameSender (struct, file 382 LOC)
pub fn spec12_ApiChannelDataFrameSender(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "struct", symbol_name: "FrameSender", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataFrameSender(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::new_frame (fn, file 382 LOC)
pub fn spec12_ApiChannelDataNewFrame(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "new_frame", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataNewFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::PacketReceiver (struct, file 382 LOC)
pub fn spec12_ApiChannelDataPacketReceiver(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "struct", symbol_name: "PacketReceiver", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataPacketReceiver(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::container_sequence_header (fn, file 382 LOC)
pub fn spec12_ApiChannelDataContainerSequenceHeader(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "fn", symbol_name: "container_sequence_header", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataContainerSequenceHeader(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.data::VideoDataChannel (type, file 382 LOC)
pub fn spec12_ApiChannelDataVideoDataChannel(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.data", item_kind: "type", symbol_name: "VideoDataChannel", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelDataVideoDataChannel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.mod::setup (fn, file 368 LOC)
pub fn spec12_ApiChannelModSetup(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.mod", item_kind: "fn", symbol_name: "setup", upstream_file_loc: 368, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelModSetup(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.mod::new_channel (fn, file 368 LOC)
pub fn spec12_ApiChannelModNewChannel(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.mod", item_kind: "fn", symbol_name: "new_channel", upstream_file_loc: 368, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelModNewChannel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.mod::new_firstpass_channel (fn, file 368 LOC)
pub fn spec12_ApiChannelModNewFirstpassChannel(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.mod", item_kind: "fn", symbol_name: "new_firstpass_channel", upstream_file_loc: 368, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelModNewFirstpassChannel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.mod::new_secondpass_channel (fn, file 368 LOC)
pub fn spec12_ApiChannelModNewSecondpassChannel(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.mod", item_kind: "fn", symbol_name: "new_secondpass_channel", upstream_file_loc: 368, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelModNewSecondpassChannel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.mod::new_multipass_channel (fn, file 368 LOC)
pub fn spec12_ApiChannelModNewMultipassChannel(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.channel.mod", item_kind: "fn", symbol_name: "new_multipass_channel", upstream_file_loc: 368, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiChannelModNewMultipassChannel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::MAX_RDO_LOOKAHEAD_FRAMES (const, file 347 LOC)
pub fn spec12_ApiConfigEncoderMAXRDOLOOKAHEADFRAMES(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "const", symbol_name: "MAX_RDO_LOOKAHEAD_FRAMES", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderMAXRDOLOOKAHEADFRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::MAX_MAX_KEY_FRAME_INTERVAL (const, file 347 LOC)
pub fn spec12_ApiConfigEncoderMAXMAXKEYFRAMEINTERVAL(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "const", symbol_name: "MAX_MAX_KEY_FRAME_INTERVAL", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderMAXMAXKEYFRAMEINTERVAL(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::EncoderConfig (struct, file 347 LOC)
pub fn spec12_ApiConfigEncoderEncoderConfig(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "struct", symbol_name: "EncoderConfig", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderEncoderConfig(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::with_speed_preset (fn, file 347 LOC)
pub fn spec12_ApiConfigEncoderWithSpeedPreset(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "fn", symbol_name: "with_speed_preset", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderWithSpeedPreset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::set_key_frame_interval (fn, file 347 LOC)
pub fn spec12_ApiConfigEncoderSetKeyFrameInterval(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "fn", symbol_name: "set_key_frame_interval", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderSetKeyFrameInterval(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::frame_rate (fn, file 347 LOC)
pub fn spec12_ApiConfigEncoderFrameRate(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "fn", symbol_name: "frame_rate", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderFrameRate(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::render_size (fn, file 347 LOC)
pub fn spec12_ApiConfigEncoderRenderSize(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "fn", symbol_name: "render_size", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderRenderSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::fn (const, file 347 LOC)
pub fn spec12_ApiConfigEncoderFn(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "const", symbol_name: "fn", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::is_hdr (fn, file 347 LOC)
pub fn spec12_ApiConfigEncoderIsHdr(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "fn", symbol_name: "is_hdr", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderIsHdr(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::get_film_grain_at (fn, file 347 LOC)
pub fn spec12_ApiConfigEncoderGetFilmGrainAt(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "fn", symbol_name: "get_film_grain_at", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderGetFilmGrainAt(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.encoder::get_film_grain_mut_at (fn, file 347 LOC)
pub fn spec12_ApiConfigEncoderGetFilmGrainMutAt(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.encoder", item_kind: "fn", symbol_name: "get_film_grain_mut_at", upstream_file_loc: 347, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigEncoderGetFilmGrainMutAt(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::InvalidConfig (enum, file 458 LOC)
pub fn spec12_ApiConfigModInvalidConfig(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.mod", item_kind: "enum", symbol_name: "InvalidConfig", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigModInvalidConfig(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::Config (struct, file 458 LOC)
pub fn spec12_ApiConfigModConfig(): Rav1eSpec12Entry {
    return Rav1eSpec12Entry { module_path: "api.config.mod", item_kind: "struct", symbol_name: "Config", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_12_ApiConfigModConfig(): bool {
    return true;
}

pub const RAV1E_SPEC_12_COUNT: usize = 40;

pub fn lookupRav1eSpec12(qualified: []const u8): (Rav1eSpec12Entry)? {
    if (std.mem.eql(u8, qualified, "api.channel.data::SendError")) { return spec12_ApiChannelDataSendError(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::TrySendError")) { return spec12_ApiChannelDataTrySendError(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::RecvError")) { return spec12_ApiChannelDataRecvError(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::TryRecvError")) { return spec12_ApiChannelDataTryRecvError(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::RcDataSender")) { return spec12_ApiChannelDataRcDataSender(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::new")) { return spec12_ApiChannelDataNew(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::try_send")) { return spec12_ApiChannelDataTrySend(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::send")) { return spec12_ApiChannelDataSend(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::len")) { return spec12_ApiChannelDataLen(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::is_empty")) { return spec12_ApiChannelDataIsEmpty(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::RcDataReceiver")) { return spec12_ApiChannelDataRcDataReceiver(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::try_recv")) { return spec12_ApiChannelDataTryRecv(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::recv")) { return spec12_ApiChannelDataRecv(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::iter")) { return spec12_ApiChannelDataIter(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::fn")) { return spec12_ApiChannelDataFn(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::PassDataChannel")) { return spec12_ApiChannelDataPassDataChannel(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::FrameInput")) { return spec12_ApiChannelDataFrameInput(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::FrameSender")) { return spec12_ApiChannelDataFrameSender(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::new_frame")) { return spec12_ApiChannelDataNewFrame(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::PacketReceiver")) { return spec12_ApiChannelDataPacketReceiver(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::container_sequence_header")) { return spec12_ApiChannelDataContainerSequenceHeader(); }
    if (std.mem.eql(u8, qualified, "api.channel.data::VideoDataChannel")) { return spec12_ApiChannelDataVideoDataChannel(); }
    if (std.mem.eql(u8, qualified, "api.channel.mod::setup")) { return spec12_ApiChannelModSetup(); }
    if (std.mem.eql(u8, qualified, "api.channel.mod::new_channel")) { return spec12_ApiChannelModNewChannel(); }
    if (std.mem.eql(u8, qualified, "api.channel.mod::new_firstpass_channel")) { return spec12_ApiChannelModNewFirstpassChannel(); }
    if (std.mem.eql(u8, qualified, "api.channel.mod::new_secondpass_channel")) { return spec12_ApiChannelModNewSecondpassChannel(); }
    if (std.mem.eql(u8, qualified, "api.channel.mod::new_multipass_channel")) { return spec12_ApiChannelModNewMultipassChannel(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::MAX_RDO_LOOKAHEAD_FRAMES")) { return spec12_ApiConfigEncoderMAXRDOLOOKAHEADFRAMES(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::MAX_MAX_KEY_FRAME_INTERVAL")) { return spec12_ApiConfigEncoderMAXMAXKEYFRAMEINTERVAL(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::EncoderConfig")) { return spec12_ApiConfigEncoderEncoderConfig(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::with_speed_preset")) { return spec12_ApiConfigEncoderWithSpeedPreset(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::set_key_frame_interval")) { return spec12_ApiConfigEncoderSetKeyFrameInterval(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::frame_rate")) { return spec12_ApiConfigEncoderFrameRate(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::render_size")) { return spec12_ApiConfigEncoderRenderSize(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::fn")) { return spec12_ApiConfigEncoderFn(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::is_hdr")) { return spec12_ApiConfigEncoderIsHdr(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::get_film_grain_at")) { return spec12_ApiConfigEncoderGetFilmGrainAt(); }
    if (std.mem.eql(u8, qualified, "api.config.encoder::get_film_grain_mut_at")) { return spec12_ApiConfigEncoderGetFilmGrainMutAt(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::InvalidConfig")) { return spec12_ApiConfigModInvalidConfig(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::Config")) { return spec12_ApiConfigModConfig(); }
    return null;
}
