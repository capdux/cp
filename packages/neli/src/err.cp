// Error message (NLMSG_ERROR) & Extended ACK (NLMSGERR_ATTR_*) codec
// (mirrors neli/src/err.rs).
const std = @import("std");
import { NLMSG_HDRLEN, NlmF, NlmsgerrAttr } from "./consts_nl.cp";
import { AttrList } from "./attr.cp";
import { Buffer, ByteReader, NeliErr } from "./types.cp";

/// Parsed Extended ACK TLVs appended to `NLMSG_ERROR` when `NLM_F_ACK_TLVS` is set.
pub struct ExtAckInfo {
    allocator: std.mem.Allocator;
    msg: ([]u8)?;
    offset: u32?;
    cookie: ([]u8)?;
    miss_type: u32?;
    miss_nest: u32?;

    pub static fn empty(allocator: std.mem.Allocator): ExtAckInfo {
        return .{
            .allocator = allocator,
            .msg = null,
            .offset = null,
            .cookie = null,
            .miss_type = null,
            .miss_nest = null,
        };
    }

    pub fn deinit(*_) {
        if (m := _.msg) {
            unsafe { _.allocator.free(m); }
            _.msg = null;
        }
        if (c := _.cookie) {
            unsafe { _.allocator.free(c); }
            _.cookie = null;
        }
    }

    pub fn message(): ([]const u8)? {
        return _.msg;
    }

    pub static fn parse(allocator: std.mem.Allocator, tlv_bytes: []const u8): ExtAckInfo! {
        let info = ExtAckInfo.empty(allocator);
        errdefer info.deinit();

        let attrs = try AttrList.parseAll(allocator, tlv_bytes);
        defer attrs.deinit();

        if (s := attrs.getString(NlmsgerrAttr.MSG)) {
            info.msg = try unsafe { allocator.dupe(u8, s) };
        }
        if (off := try attrs.getU32(NlmsgerrAttr.OFFS)) {
            info.offset = off;
        }
        if (c_attr := attrs.find(NlmsgerrAttr.COOKIE)) {
            info.cookie = try unsafe { allocator.dupe(u8, c_attr.payloadBytes()) };
        }
        if (mt := try attrs.getU32(NlmsgerrAttr.MISS_TYPE)) {
            info.miss_type = mt;
        }
        if (mn := try attrs.getU32(NlmsgerrAttr.MISS_NEST)) {
            info.miss_nest = mn;
        }
        return info;
    }
}

/// Netlink `nlmsgerr` payload (`error: i32` + echoed original `nlmsghdr` + optional extack TLVs).
pub struct Nlmsgerr {
    allocator: std.mem.Allocator;
    error_code: i32; // 0 = ACK, negative = -errno
    orig_header_bytes: Buffer;
    ext_ack: ExtAckInfo;

    pub static fn initAck(allocator: std.mem.Allocator, orig_hdr: []const u8): Nlmsgerr! {
        return .{
            .allocator = allocator,
            .error_code = 0,
            .orig_header_bytes = try Buffer.fromSlice(allocator, orig_hdr),
            .ext_ack = ExtAckInfo.empty(allocator),
        };
    }

    pub static fn initError(allocator: std.mem.Allocator, err_code: i32, orig_hdr: []const u8): Nlmsgerr! {
        return .{
            .allocator = allocator,
            .error_code = err_code,
            .orig_header_bytes = try Buffer.fromSlice(allocator, orig_hdr),
            .ext_ack = ExtAckInfo.empty(allocator),
        };
    }

    pub fn deinit(*_) {
        _.orig_header_bytes.deinit();
        _.ext_ack.deinit();
    }

    pub fn isAck(): bool {
        return _.error_code == 0;
    }

    pub fn rawErrno(): i32 {
        return if (_.error_code < 0) -_.error_code else _.error_code;
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendI32Le(_.error_code);
        try dst.appendSlice(_.orig_header_bytes.asSlice());
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8, nl_flags: u16): Nlmsgerr! {
        let reader = ByteReader.init(payload);
        const code = try reader.readI32Le();
        const capped = (nl_flags & NlmF.CAPPED) != 0;
        const has_tlvs = (nl_flags & NlmF.ACK_TLVS) != 0;

        let hdr_len = reader.remaining();
        if (capped || has_tlvs) {
            hdr_len = @min(NLMSG_HDRLEN, reader.remaining());
        }
        const orig = try reader.readBytes(hdr_len);
        let orig_buf = try Buffer.fromSlice(allocator, orig);
        errdefer orig_buf.deinit();

        let ext = ExtAckInfo.empty(allocator);
        errdefer ext.deinit();
        if (has_tlvs && reader.remaining() > 0) {
            ext.deinit();
            ext = try ExtAckInfo.parse(allocator, reader.remainingSlice());
        }

        return .{
            .allocator = allocator,
            .error_code = code,
            .orig_header_bytes = orig_buf,
            .ext_ack = ext,
        };
    }
}

/// Diagnostic error record combining error kind and human-readable message.
pub struct DiagnosticError {
    err: NeliErr;
    errno_val: i32? = null;
    detail: []const u8 = "";

    pub static fn init(e: NeliErr, detail: []const u8): DiagnosticError {
        return .{ .err = e, .errno_val = null, .detail = detail };
    }

    pub static fn fromKernelError(code: i32, detail: []const u8): DiagnosticError {
        return .{ .err = NeliErr.KernelError, .errno_val = code, .detail = detail };
    }
}
