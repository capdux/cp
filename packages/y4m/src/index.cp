// Source: crates.io/y4m@0.8.0 (https://github.com/image-rs/y4m.git, MIT) | Upstream LOC: 675 -> CP LOC: 733 (108.6%)

//! # YUV4MPEG2 (.y4m) Encoder/Decoder
//!
//! Pure CP 1:1 port of `crates.io/y4m@0.8.0` supporting all 14 standard
//! colorspaces (8/10/12-bit mono, 4:2:0, 4:2:2, 4:4:4), aspect ratios,
//! vendor extensions, frame parameters, and configurable memory limits.

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const MAX_PARAMS_SIZE: usize = 1024;
pub const FILE_MAGICK: []const u8 = "YUV4MPEG2 ";
pub const FRAME_MAGICK: []const u8 = "FRAME";
pub const TERMINATOR: u8 = 0x0A;
pub const FIELD_SEP: u8 = ' ';
pub const RATIO_SEP: u8 = ':';

/// Granular parse error variants mirroring upstream `y4m::ParseError`.
pub enum ParseError {
    /// Error reading y4m header.
    InvalidY4M,
    /// Error parsing integer field.
    Int,
    /// Error parsing UTF-8 field.
    Utf8,
    /// General parsing error.
    General,

    /// Human-readable description matching Rust `fmt::Display for ParseError`.
    pub fn description() -> []const u8 {
        return switch (_) {
            .InvalidY4M => "Error parsing y4m header",
            .Int => "Error parsing Int",
            .Utf8 => "Error parsing UTF8",
            .General => "General parsing error",
        };
    }
}

/// Both encoding and decoding errors mirroring upstream `y4m::Error`.
pub const Y4mError = error{
    /// End of the file / stream.
    EOF,
    /// Bad input parameters provided.
    BadInput,
    /// Unknown colorspace (possibly unimplemented).
    UnknownColorspace,
    /// Invalid Y4M file or frame magic header.
    InvalidY4M,
    /// Error parsing integer parameter.
    ParseInt,
    /// Error parsing UTF-8 parameter.
    ParseUtf8,
    /// General header/parameter parse error.
    ParseGeneral,
    /// Error while reading/writing the stream.
    IoError,
    /// Out of memory (limits exceeded or allocator failure).
    OutOfMemory,
};
pub const Error = Y4mError;

/// Returns a human-readable description for a `y4m.Error`.
pub fn errorDescription(e: Error) -> []const u8 {
    return switch (e) {
        Error.EOF => "End of file",
        Error.BadInput => "Bad input parameters provided",
        Error.UnknownColorspace => "Unknown colorspace",
        Error.InvalidY4M => ParseError.InvalidY4M.description(),
        Error.ParseInt => ParseError.Int.description(),
        Error.ParseUtf8 => ParseError.Utf8.description(),
        Error.ParseGeneral => ParseError.General.description(),
        Error.IoError => "I/O error",
        Error.OutOfMemory => "Out of memory (limits exceeded)",
    };
}

/// Byte-slice streaming cursor providing `readUntil` and `readExact` semantics.
pub struct ByteReader {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8) -> ByteReader {
        return ByteReader {
            data: data,
            pos: 0,
        };
    }

    /// Reads bytes one by one into `buf` until `ch` is encountered (not stored in result length).
    /// Returns `Error.EOF` if end of input is reached before `ch`, or `Error.ParseGeneral`
    /// if `buf` is exhausted before `ch`.
    pub fn readUntil(*_, ch: u8, buf: []u8) -> Y4mError!usize {
        let collected: usize = 0;
        while (collected < buf.len) {
            if (_.pos >= _.data.len) {
                return Error.EOF;
            }
            const b = _.data[_.pos];
            _.pos += 1;
            if (b == ch) {
                return collected;
            }
            buf[collected] = b;
            collected += 1;
        }
        return Error.ParseGeneral;
    }

    /// Reads exactly `dst.len` bytes into `dst`, returning `Error.EOF` on short input.
    pub fn readExact(*_, dst: []u8) -> Y4mError!void {
        if (_.data.len - _.pos < dst.len) {
            return Error.EOF;
        }
        @memcpy(dst, _.data[_.pos .. _.pos + dst.len]);
        _.pos += dst.len;
    }

    /// Remaining unread byte count.
    pub fn remaining() -> usize {
        return _.data.len - _.pos;
    }
}

/// Parses an ASCII unsigned decimal integer from `buf` after validating UTF-8.
fn parseBytes(buf: []const u8) -> Y4mError!usize {
    if (!std.unicode.utf8ValidateSlice(buf)) {
        return Error.ParseUtf8;
    }
    if (buf.len == 0) {
        return Error.ParseInt;
    }
    return std.fmt.parseInt(usize, buf, 10) catch return Error.ParseInt;
}

/// A wrapper around an owned byte slice ensuring validity as a Y4M vendor extension (`X...`).
pub struct VendorExtensionString {
    allocator: std.mem.Allocator,
    bytes: []u8,

    /// Create a new vendor extension string.
    ///
    /// For example, `"COLORRANGE=FULL"` sets full-range YUV interpretation.
    /// The argument must not contain a space (`' '`) character, otherwise
    /// `Error.BadInput` is returned.
    pub static fn new(allocator: std.mem.Allocator, val: []const u8) -> Y4mError!VendorExtensionString {
        if (std.mem.indexOfScalar(u8, val, FIELD_SEP) != null) {
            return Error.BadInput;
        }
        const copy = unsafe { allocator.dupe(u8, val) } catch return Error.OutOfMemory;
        return VendorExtensionString {
            allocator: allocator,
            bytes: copy,
        };
    }

    /// Get the vendor extension byte slice.
    pub fn value() -> []const u8 {
        return _.bytes;
    }

    /// Free the owned byte slice.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.bytes); }
        _.bytes = &.{};
    }
}

/// Simple ratio structure (`num:den`) for framerate and pixel aspect ratio.
pub struct Ratio {
    /// Numerator.
    pub num: usize,
    /// Denominator.
    pub den: usize,

    /// Create a new ratio.
    pub static fn new(num: usize, den: usize) -> Ratio {
        return Ratio { num: num, den: den };
    }

    /// Parse a ratio from a byte slice formatted as `"num:den"`.
    pub static fn parse(val: []const u8) -> Y4mError!Ratio {
        const colon = std.mem.indexOfScalar(u8, val, RATIO_SEP) orelse return Error.ParseGeneral;
        const num = try parseBytes(val[0..colon]);
        const den = try parseBytes(val[colon + 1 ..]);
        return Ratio.new(num, den);
    }

    /// Equality comparison between two ratios.
    pub fn eql(other: Ratio) -> bool {
        return _.num == other.num and _.den == other.den;
    }

    /// Formats the ratio as `"num:den"` into an owned string.
    pub fn toString(allocator: std.mem.Allocator) -> Y4mError![]u8 {
        return std.fmt.allocPrint(allocator, "{d}:{d}", .{ _.num, _.den }) catch return Error.OutOfMemory;
    }
}

/// Colorspace (color model / pixel format).
///
/// Mirrors upstream `y4m::Colorspace` covering 8-, 10-, and 12-bit monochrome,
/// 4:2:0 (coincident, JPEG, PAL-DV, MPEG-2), 4:2:2, and 4:4:4 planar formats.
pub enum Colorspace {
    /// Grayscale only, 8-bit.
    Cmono,
    /// Grayscale only, 12-bit.
    Cmono12,
    /// 4:2:0 with coincident chroma planes, 8-bit.
    C420,
    /// 4:2:0 with coincident chroma planes, 10-bit.
    C420p10,
    /// 4:2:0 with coincident chroma planes, 12-bit.
    C420p12,
    /// 4:2:0 with biaxially-displaced chroma planes, 8-bit.
    C420jpeg,
    /// 4:2:0 with vertically-displaced chroma planes, 8-bit.
    C420paldv,
    /// Found in some files. Same as `C420`.
    C420mpeg2,
    /// 4:2:2, 8-bit.
    C422,
    /// 4:2:2, 10-bit.
    C422p10,
    /// 4:2:2, 12-bit.
    C422p12,
    /// 4:4:4, 8-bit.
    C444,
    /// 4:4:4, 10-bit.
    C444p10,
    /// 4:4:4, 12-bit.
    C444p12,

    /// Return the bit depth per sample (8, 10, or 12).
    pub fn getBitDepth() -> usize {
        return switch (_) {
            .Cmono, .C420, .C422, .C444, .C420jpeg, .C420paldv, .C420mpeg2 => 8,
            .C420p10, .C422p10, .C444p10 => 10,
            .Cmono12, .C420p12, .C422p12, .C444p12 => 12,
        };
    }

    /// Return the number of bytes in a sample (1 for <= 8-bit, 2 for > 8-bit).
    pub fn getBytesPerSample() -> usize {
        if (_.getBitDepth() <= 8) {
            return 1;
        }
        return 2;
    }

    /// Returns the Y4M header tag string (e.g. `"C420"`, `"C444p10"`).
    pub fn headerTag() -> []const u8 {
        return switch (_) {
            .Cmono => "Cmono",
            .Cmono12 => "Cmono12",
            .C420 => "C420",
            .C420p10 => "C420p10",
            .C420p12 => "C420p12",
            .C420jpeg => "C420jpeg",
            .C420paldv => "C420paldv",
            .C420mpeg2 => "C420mpeg2",
            .C422 => "C422",
            .C422p10 => "C422p10",
            .C422p12 => "C422p12",
            .C444 => "C444",
            .C444p10 => "C444p10",
            .C444p12 => "C444p12",
        };
    }

    /// Parses the parameter value after `'C'` in a Y4M header.
    pub static fn fromParamValue(val: []const u8) -> Y4mError!Colorspace {
        if (std.mem.eql(u8, val, "mono")) return Colorspace.Cmono;
        if (std.mem.eql(u8, val, "mono12")) return Colorspace.Cmono12;
        if (std.mem.eql(u8, val, "420")) return Colorspace.C420;
        if (std.mem.eql(u8, val, "420p10")) return Colorspace.C420p10;
        if (std.mem.eql(u8, val, "420p12")) return Colorspace.C420p12;
        if (std.mem.eql(u8, val, "422")) return Colorspace.C422;
        if (std.mem.eql(u8, val, "422p10")) return Colorspace.C422p10;
        if (std.mem.eql(u8, val, "422p12")) return Colorspace.C422p12;
        if (std.mem.eql(u8, val, "444")) return Colorspace.C444;
        if (std.mem.eql(u8, val, "444p10")) return Colorspace.C444p10;
        if (std.mem.eql(u8, val, "444p12")) return Colorspace.C444p12;
        if (std.mem.eql(u8, val, "420jpeg")) return Colorspace.C420jpeg;
        if (std.mem.eql(u8, val, "420paldv")) return Colorspace.C420paldv;
        if (std.mem.eql(u8, val, "420mpeg2")) return Colorspace.C420mpeg2;
        return Error.UnknownColorspace;
    }
}

/// Byte sizes for the Y, U, and V planes of a frame.
pub struct PlaneSizes {
    pub y_len: usize,
    pub u_len: usize,
    pub v_len: usize,

    pub fn total() -> usize {
        return _.y_len + _.u_len + _.v_len;
    }
}

/// Computes the byte lengths of the Y, U, and V planes for given dimensions and colorspace.
pub fn getPlaneSizes(width: usize, height: usize, colorspace: Colorspace) -> PlaneSizes {
    const bps = colorspace.getBytesPerSample();
    const y_plane_size = width * height * bps;
    const c420_chroma_size = ((width + 1) / 2) * ((height + 1) / 2) * bps;
    const c422_chroma_size = ((width + 1) / 2) * height * bps;

    return switch (colorspace) {
        .Cmono, .Cmono12 => PlaneSizes { y_len: y_plane_size, u_len: 0, v_len: 0 },
        .C420, .C420p10, .C420p12, .C420jpeg, .C420paldv, .C420mpeg2 => PlaneSizes {
            y_len: y_plane_size,
            u_len: c420_chroma_size,
            v_len: c420_chroma_size,
        },
        .C422, .C422p10, .C422p12 => PlaneSizes {
            y_len: y_plane_size,
            u_len: c422_chroma_size,
            v_len: c422_chroma_size,
        },
        .C444, .C444p10, .C444p12 => PlaneSizes {
            y_len: y_plane_size,
            u_len: y_plane_size,
            v_len: y_plane_size,
        },
    };
}

/// Limits on the resources `Decoder` is allowed to use.
pub struct Limits {
    /// Maximum allowed size of frame buffer, default is 1 GiB.
    pub bytes: usize,

    pub static fn defaultLimits() -> Limits {
        return Limits {
            bytes: 1024 * 1024 * 1024,
        };
    }
}

/// A single decoded or encodable YUV4MPEG2 frame.
pub struct Frame {
    planes: [3][]const u8,
    raw_params: ([]const u8)?,
    owned_params: ([]u8)?,
    allocator: std.mem.Allocator?,

    /// Create a new frame with borrowed plane slices and optional borrowed parameters.
    /// No heap allocations are made.
    pub static fn new(planes: [3][]const u8, raw_params: ([]const u8)?) -> Frame {
        return Frame {
            planes: planes,
            raw_params: raw_params,
            owned_params: null,
            allocator: null,
        };
    }

    /// Create a new frame owning a heap-allocated copy of `raw_params`.
    pub static fn newOwnedParams(
        allocator: std.mem.Allocator,
        planes: [3][]const u8,
        owned_params: ([]u8)?,
    ) -> Frame {
        let view: ([]const u8)? = null;
        if (p := owned_params) {
            view = p;
        }
        return Frame {
            planes: planes,
            raw_params: view,
            owned_params: owned_params,
            allocator: allocator,
        };
    }

    /// Create a new frame from data in 16-bit sample format.
    pub static fn fromU16(planes: [3][]const u16, raw_params: ([]const u8)?) -> Frame {
        const b0 = std.mem.sliceAsBytes(planes[0]);
        const b1 = std.mem.sliceAsBytes(planes[1]);
        const b2 = std.mem.sliceAsBytes(planes[2]);
        const byte_planes: [3][]const u8 = [b0, b1, b2];
        return Frame.new(byte_planes, raw_params);
    }

    /// Return Y (first) plane.
    pub fn getYPlane() -> []const u8 {
        return _.planes[0];
    }

    /// Return U (second) plane. Empty in case of grayscale.
    pub fn getUPlane() -> []const u8 {
        return _.planes[1];
    }

    /// Return V (third) plane. Empty in case of grayscale.
    pub fn getVPlane() -> []const u8 {
        return _.planes[2];
    }

    /// Return frame raw parameters if any.
    pub fn getRawParams() -> ([]const u8)? {
        return _.raw_params;
    }

    /// Releases any owned frame parameter buffer. Safe to call even for borrowed frames.
    pub fn deinit(*_) {
        if (owned := _.owned_params) {
            if (alloc := _.allocator) {
                unsafe { alloc.free(owned); }
            }
            _.owned_params = null;
            _.raw_params = null;
        }
    }
}

/// YUV4MPEG2 decoder reading from a `ByteReader`.
pub struct Decoder {
    allocator: std.mem.Allocator,
    reader: ByteReader,
    params_buf: [MAX_PARAMS_SIZE]u8,
    frame_buf: []u8,
    raw_params: []u8,
    width: usize,
    height: usize,
    framerate: Ratio,
    pixel_aspect: Ratio,
    colorspace: Colorspace,
    y_len: usize,
    u_len: usize,

    /// Create a new decoder instance with default 1 GiB limits.
    pub static fn new(allocator: std.mem.Allocator, data: []const u8) -> Y4mError!Decoder {
        return Decoder.newWithLimits(allocator, data, Limits.defaultLimits());
    }

    /// Create a new decoder instance with custom resource limits.
    pub static fn newWithLimits(allocator: std.mem.Allocator, data: []const u8, limits: Limits) -> Y4mError!Decoder {
        let reader = ByteReader.init(data);
        let params_buf: [MAX_PARAMS_SIZE]u8 = undefined;
        @memset(&params_buf, 0);
        const end_params_pos = try reader.readUntil(TERMINATOR, &params_buf);
        if (end_params_pos < FILE_MAGICK.len or !std.mem.startsWith(u8, params_buf[0..end_params_pos], FILE_MAGICK)) {
            return Error.InvalidY4M;
        }

        const raw_params = unsafe { allocator.dupe(u8, params_buf[FILE_MAGICK.len..end_params_pos]) } catch {
            return Error.OutOfMemory;
        };
        errdefer { unsafe { allocator.free(raw_params); } }

        let width: usize = 0;
        let height: usize = 0;
        // Framerate is required per spec, but default to 25:1 per ffmpeg / upstream behavior.
        let framerate = Ratio.new(25, 1);
        let pixel_aspect = Ratio.new(1, 1);
        let colorspace: Colorspace? = null;

        let it = std.mem.splitScalar(u8, raw_params, FIELD_SEP);
        while (param := it.next()) {
            if (param.len == 0) {
                continue;
            }
            const name = param[0];
            const val = param[1..];
            switch (name) {
                'W' => width = try parseBytes(val),
                'H' => height = try parseBytes(val),
                'F' => framerate = try Ratio.parse(val),
                'A' => pixel_aspect = try Ratio.parse(val),
                'C' => colorspace = try Colorspace.fromParamValue(val),
                else => {},
            }
        }

        const resolved_cs = colorspace orelse Colorspace.C420;
        if (width == 0 or height == 0) {
            return Error.ParseGeneral;
        }

        const sizes = getPlaneSizes(width, height, resolved_cs);
        const frame_size = sizes.total();
        if (frame_size > limits.bytes) {
            return Error.OutOfMemory;
        }

        const frame_buf = unsafe { allocator.alloc(u8, frame_size) } catch return Error.OutOfMemory;
        @memset(frame_buf, 0);

        return Decoder {
            allocator: allocator,
            reader: reader,
            params_buf: params_buf,
            frame_buf: frame_buf,
            raw_params: raw_params,
            width: width,
            height: height,
            framerate: framerate,
            pixel_aspect: pixel_aspect,
            colorspace: resolved_cs,
            y_len: sizes.y_len,
            u_len: sizes.u_len,
        };
    }

    /// Read the next frame. End of input is indicated by `Error.EOF`.
    /// The returned `Frame` borrows planes from this `Decoder`'s internal frame buffer
    /// (valid until the next `readFrame()` call) and owns any frame parameters (call `frame.deinit()`).
    pub fn readFrame(*_) -> Y4mError!Frame {
        const end_params_pos = try _.reader.readUntil(TERMINATOR, &_.params_buf);
        if (end_params_pos < FRAME_MAGICK.len or !std.mem.startsWith(u8, _.params_buf[0..end_params_pos], FRAME_MAGICK)) {
            return Error.InvalidY4M;
        }
        const start_params_pos = FRAME_MAGICK.len;
        let owned_params: ([]u8)? = null;
        if (end_params_pos - start_params_pos > 0) {
            if (_.params_buf[start_params_pos] != FIELD_SEP) {
                return Error.InvalidY4M;
            }
            owned_params = unsafe { _.allocator.dupe(u8, _.params_buf[start_params_pos + 1 .. end_params_pos]) } catch {
                return Error.OutOfMemory;
            };
        }
        errdefer {
            if (p := owned_params) unsafe { _.allocator.free(p); }
        }

        try _.reader.readExact(_.frame_buf);

        const y_plane = _.frame_buf[0.._.y_len];
        const u_plane = _.frame_buf[_.y_len .. _.y_len + _.u_len];
        const v_plane = _.frame_buf[_.y_len + _.u_len ..];
        const planes: [3][]const u8 = [y_plane, u_plane, v_plane];
        return Frame.newOwnedParams(_.allocator, planes, owned_params);
    }

    /// Return file width.
    pub fn getWidth() -> usize {
        return _.width;
    }

    /// Return file height.
    pub fn getHeight() -> usize {
        return _.height;
    }

    /// Return file framerate.
    pub fn getFramerate() -> Ratio {
        return _.framerate;
    }

    /// Return file pixel aspect ratio.
    pub fn getPixelAspect() -> Ratio {
        return _.pixel_aspect;
    }

    /// Return file colorspace (defaults to `C420` if omitted in header).
    pub fn getColorspace() -> Colorspace {
        return _.colorspace;
    }

    /// Return file raw header parameters (excluding `YUV4MPEG2 ` prefix).
    pub fn getRawParams() -> []const u8 {
        return _.raw_params;
    }

    /// Return the bit depth per sample.
    pub fn getBitDepth() -> usize {
        return _.colorspace.getBitDepth();
    }

    /// Return the number of bytes in a sample.
    pub fn getBytesPerSample() -> usize {
        return _.colorspace.getBytesPerSample();
    }

    /// Frees internal buffers owned by this `Decoder`.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.frame_buf); }
        unsafe { _.allocator.free(_.raw_params); }
    }
}

/// YUV4MPEG2 encoder writing into an owned growable byte buffer.
pub struct Encoder {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    y_len: usize,
    u_len: usize,
    v_len: usize,

    /// Write next frame to the output stream.
    pub fn writeFrame(*_, frame: *const Frame) -> Y4mError!void {
        if (frame.getYPlane().len != _.y_len or
            frame.getUPlane().len != _.u_len or
            frame.getVPlane().len != _.v_len)
        {
            return Error.BadInput;
        }
        _.buf.appendSlice(_.allocator, FRAME_MAGICK) catch return Error.OutOfMemory;
        if (params := frame.getRawParams()) {
            _.buf.append(_.allocator, FIELD_SEP) catch return Error.OutOfMemory;
            _.buf.appendSlice(_.allocator, params) catch return Error.OutOfMemory;
        }
        _.buf.append(_.allocator, TERMINATOR) catch return Error.OutOfMemory;
        _.buf.appendSlice(_.allocator, frame.getYPlane()) catch return Error.OutOfMemory;
        _.buf.appendSlice(_.allocator, frame.getUPlane()) catch return Error.OutOfMemory;
        _.buf.appendSlice(_.allocator, frame.getVPlane()) catch return Error.OutOfMemory;
    }

    /// Returns a read-only view of all encoded Y4M bytes written so far.
    pub fn bytes() -> []const u8 {
        return _.buf.items;
    }

    /// Transfers ownership of the encoded Y4M byte slice to the caller.
    pub fn toOwnedSlice(*_) -> Y4mError![]u8 {
        return _.buf.toOwnedSlice(_.allocator) catch return Error.OutOfMemory;
    }

    /// Frees the internal output buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }
}

/// Encoder builder allowing Y4M file header parameters to be configured fluently.
pub struct EncoderBuilder {
    allocator: std.mem.Allocator,
    width: usize,
    height: usize,
    framerate: Ratio,
    pixel_aspect: Ratio,
    colorspace: Colorspace,
    vendor_extensions: std.ArrayListUnmanaged([]u8),

    /// Create a new encoder builder.
    pub static fn new(allocator: std.mem.Allocator, width: usize, height: usize, framerate: Ratio) -> EncoderBuilder {
        return EncoderBuilder {
            allocator: allocator,
            width: width,
            height: height,
            framerate: framerate,
            pixel_aspect: Ratio.new(1, 1),
            colorspace: Colorspace.C420,
            vendor_extensions: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    /// Specify file colorspace.
    pub fn withColorspace(*_, colorspace: Colorspace) -> *EncoderBuilder {
        _.colorspace = colorspace;
        return _;
    }

    /// Specify file pixel aspect ratio.
    pub fn withPixelAspect(*_, pixel_aspect: Ratio) -> *EncoderBuilder {
        _.pixel_aspect = pixel_aspect;
        return _;
    }

    /// Append a validated vendor extension (`X<value>`). Transfers ownership of `x_option`.
    pub fn appendVendorExtension(*_, x_option: VendorExtensionString) -> Y4mError!*EncoderBuilder {
        _.vendor_extensions.append(_.allocator, x_option.bytes) catch {
            unsafe { _.allocator.free(x_option.bytes); }
            return Error.OutOfMemory;
        };
        return _;
    }

    /// Write the Y4M header and return an initialized `Encoder`.
    /// Frees the builder's temporary vendor extension list upon completion.
    pub fn writeHeader(*_) -> Y4mError!Encoder {
        defer _.deinit();
        let buf = OwnedBytes.init(_.allocator);

        buf.appendSlice(FILE_MAGICK) catch return Error.OutOfMemory;
        const header_core = std.fmt.allocPrint(
            _.allocator,
            "W{d} H{d} F{d}:{d}",
            .{ _.width, _.height, _.framerate.num, _.framerate.den },
        ) catch return Error.OutOfMemory;
        defer { unsafe { _.allocator.free(header_core); } }
        buf.appendSlice(header_core) catch return Error.OutOfMemory;

        if (_.pixel_aspect.num != 1 or _.pixel_aspect.den != 1) {
            const aspect_str = std.fmt.allocPrint(
                _.allocator,
                " A{d}:{d}",
                .{ _.pixel_aspect.num, _.pixel_aspect.den },
            ) catch return Error.OutOfMemory;
            defer { unsafe { _.allocator.free(aspect_str); } }
            buf.appendSlice(aspect_str) catch return Error.OutOfMemory;
        }

        for (ext of _.vendor_extensions.items) {
            buf.appendSlice(" X") catch return Error.OutOfMemory;
            buf.appendSlice(ext) catch return Error.OutOfMemory;
        }

        buf.appendByte(FIELD_SEP) catch return Error.OutOfMemory;
        buf.appendSlice(_.colorspace.headerTag()) catch return Error.OutOfMemory;
        buf.appendByte(TERMINATOR) catch return Error.OutOfMemory;

        const sizes = getPlaneSizes(_.width, _.height, _.colorspace);
        return Encoder {
            allocator: _.allocator,
            buf: buf,
            y_len: sizes.y_len,
            u_len: sizes.u_len,
            v_len: sizes.v_len,
        };
    }

    /// Frees any unconsumed vendor extension buffers.
    pub fn deinit(*_) {
        for (ext of _.vendor_extensions.items) {
            unsafe { _.allocator.free(ext); }
        }
        _.vendor_extensions.deinit(_.allocator);
    }
}

/// Create a new decoder instance. Alias for `Decoder.new`.
pub fn decode(allocator: std.mem.Allocator, data: []const u8) -> Y4mError!Decoder {
    return Decoder.new(allocator, data);
}

/// Create a new encoder builder. Alias for `EncoderBuilder.new`.
pub fn encode(allocator: std.mem.Allocator, width: usize, height: usize, framerate: Ratio) -> EncoderBuilder {
    return EncoderBuilder.new(allocator, width, height, framerate);
}
