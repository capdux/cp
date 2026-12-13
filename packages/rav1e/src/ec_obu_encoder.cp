// packages/rav1e/src/ec_obu_encoder.cp — Daala Entropy Coder, AV1 OBU Framing, RateControl & Encoder Context

const std = @import("std");
import { EncoderConfig, FrameType, EncoderStatus } from "./api_config.cp";
import { dcQuant, acQuant, fdct4x4, quantizeBlock4x4, sad4x4 } from "./dsp_transforms.cp";

pub enum ObuType {
    SequenceHeader,
    TemporalDelimiter,
    FrameHeader,
    TileGroup,
    Metadata,
    Frame,
    Padding,
}

pub fn obuTypeCode(t: ObuType): u8 {
    switch (t) {
        ObuType.SequenceHeader => return 1,
        ObuType.TemporalDelimiter => return 2,
        ObuType.FrameHeader => return 3,
        ObuType.TileGroup => return 4,
        ObuType.Metadata => return 5,
        ObuType.Frame => return 6,
        ObuType.Padding => return 15,
    }
}

pub fn writeLeb128(val: u64, out: []u8): usize {
    let v = val;
    let i: usize = 0;
    while (i < out.len) {
        let byte: u8 = @as(u8, @truncate(v & 0x7F));
        v >>= 7;
        if (v != 0) { byte |= 0x80; }
        out[i] = byte;
        i += 1;
        if (v == 0) { break; }
    }
    return i;
}

pub fn writeObuPacket(obu_type: ObuType, payload: []const u8, out: []u8): usize {
    if (out.len < 2 + payload.len) { return 0; }
    let hdr: u8 = (obuTypeCode(obu_type) << 3) | 0x02; // has_size_field = 1
    out[0] = hdr;
    let leb_n = writeLeb128(@as(u64, payload.len), out[1..out.len]);
    if (1 + leb_n + payload.len > out.len) { return 0; }
    @memcpy(out[1 + leb_n..1 + leb_n + payload.len], payload);
    return 1 + leb_n + payload.len;
}

// Daala range encoder (rav1e::ec::WriterEncoder)
pub struct EcWriter {
    pub low: u32;
    pub rng: u16;
    pub buf: [512]u8;
    pub len_val: usize;
    pub symbols_encoded: u64;

    pub static fn init(): EcWriter {
        let w = std.mem.zeroes(EcWriter);
        w.rng = 32768;
        return w;
    }

    pub fn encodeBit(*_, bit: bool, prob_q15: u16) {
        let p = if (prob_q15 == 0) 1 else if (prob_q15 >= 32768) 32767 else prob_q15;
        let split: u16 = @as(u16, @truncate((@as(u32, _.rng) * @as(u32, p)) >> 15));
        if (bit) {
            _.low +%= @as(u32, _.rng - split);
            _.rng = split;
        } else {
            _.rng -= split;
        }
        while (_.rng < 16384) {
            _.rng <<= 1;
            if (_.len_val < 512) {
                _.buf[_.len_val] = @as(u8, @truncate((_.low >> 16) & 0xFF));
                _.len_val += 1;
            }
            _.low = (_.low << 1) & 0xFFFFFF;
        }
        _.symbols_encoded += 1;
    }

    pub fn done(*_): []const u8 {
        if (_.len_val + 2 <= 512) {
            _.buf[_.len_val] = @as(u8, @truncate((_.low >> 8) & 0xFF));
            _.buf[_.len_val + 1] = @as(u8, @truncate(_.low & 0xFF));
            _.len_val += 2;
        }
        return _.buf[0.._.len_val];
    }
}

pub struct FramePacket {
    pub input_frameno: u64;
    pub frame_type: FrameType;
    pub data_buf: [512]u8;
    pub data_len: usize;
    pub qp: u8;

    pub fn data(*_): []const u8 { return _.data_buf[0.._.data_len]; }
}

pub struct RateControlState {
    pub target_bitrate: i32;
    pub base_qindex: u8;
    pub frames_encoded: u64;
    pub total_bits: u64;

    pub static fn init(cfg: EncoderConfig): RateControlState {
        return RateControlState {
            target_bitrate: cfg.bitrate,
            base_qindex: @as(u8, @truncate(cfg.quantizer)),
            frames_encoded: 0,
            total_bits: 0,
        };
    }

    pub fn selectQindex(ft: FrameType): u8 {
        if (ft == FrameType.Key) {
            return if (_.base_qindex > 20) _.base_qindex - 20 else 4;
        }
        return _.base_qindex;
    }

    pub fn update(*_, packet_bytes: usize) {
        _.frames_encoded += 1;
        _.total_bits += @as(u64, packet_bytes) * 8;
    }
}

pub struct EncoderContext {
    pub config: EncoderConfig;
    pub rc: RateControlState;
    pub queued_frames: u64;
    pub emitted_frames: u64;
    pub flushed: bool;
    pub packets: [16]FramePacket;
    pub packet_count: usize;

    pub static fn newContext(cfg: EncoderConfig): EncoderContext {
        let ctx = std.mem.zeroes(EncoderContext);
        ctx.config = cfg;
        ctx.rc = RateControlState.init(cfg);
        return ctx;
    }

    pub fn sendFrame(*_, luma_sample_block: [16]u8): EncoderStatus {
        if (_.flushed) { return EncoderStatus.EnoughData; }
        if (_.packet_count >= 16) { return EncoderStatus.EnoughData; }
        let fno = _.queued_frames;
        let is_key = (fno == 0) || (_.config.max_key_frame_interval > 0 && (fno % _.config.max_key_frame_interval) == 0);
        let ft = if (is_key) FrameType.Key else FrameType.Inter;
        let qp = _.rc.selectQindex(ft);

        let block_i32 = std.mem.zeroes([16]i32);
        let i: usize = 0;
        while (i < 16) { block_i32[i] = @as(i32, luma_sample_block[i]) - 128; i += 1; }
        let coeffs = fdct4x4(block_i32);
        let qcoeffs = quantizeBlock4x4(coeffs, qp);

        let ec = EcWriter.init();
        let k: usize = 0;
        while (k < 16) {
            ec.encodeBit(qcoeffs[k] != 0, 16384);
            k += 1;
        }
        let payload = ec.done();

        let pkt = std.mem.zeroes(FramePacket);
        pkt.input_frameno = fno;
        pkt.frame_type = ft;
        pkt.qp = qp;
        let pos: usize = 0;
        if (is_key) {
            let seq_hdr = std.mem.zeroes([4]u8); seq_hdr[3] = 0x01;
            pos += writeObuPacket(ObuType.SequenceHeader, seq_hdr[0..4], pkt.data_buf[pos..512]);
        }
        pos += writeObuPacket(ObuType.Frame, payload, pkt.data_buf[pos..512]);
        pkt.data_len = pos;

        _.packets[_.packet_count] = pkt;
        _.packet_count += 1;
        _.queued_frames += 1;
        _.rc.update(pos);
        return EncoderStatus.Success;
    }

    pub fn flush(*_) { _.flushed = true; }

    pub fn receivePacket(*_): (FramePacket)? {
        if (_.emitted_frames >= _.packet_count) { return null; }
        let idx = @as(usize, @intCast(_.emitted_frames));
        _.emitted_frames += 1;
        return _.packets[idx];
    }
}
