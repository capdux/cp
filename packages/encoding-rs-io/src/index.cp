// Source: crates.io/encoding_rs_io@0.1.8 (https://github.com/BurntSushi/encoding_rs_io, MIT OR Apache-2.0) | Upstream LOC: 822 -> CP LOC: 864 (105.1%)
//
// Streaming transcoding to UTF-8 via `DecodeReaderBytes` and `DecodeReaderBytesBuilder`,
// with BOM sniffing, BOM stripping, BOM override, UTF-8 passthru, and tiny-buffer support.

const std = @import("std");
import {
    CoderResult,
    TranscodeStep,
    Encoding,
    Decoder,
    BomMatch,
    UTF_8,
    UTF_16LE,
    UTF_16BE,
    WINDOWS_1252,
} from "./decoder.cp";
import {
    TINY_BUFFER_SIZE,
    TinyTranscoder,
    TinyTranscodeCounts,
    PossibleBom,
    BomPeeker,
    SliceReader,
    readFull,
} from "./util.cp";

export {
    CoderResult,
    TranscodeStep,
    Encoding,
    Decoder,
    BomMatch,
    UTF_8,
    UTF_16LE,
    UTF_16BE,
    WINDOWS_1252,
} from "./decoder.cp";

export {
    TINY_BUFFER_SIZE,
    TinyTranscoder,
    TinyTranscodeCounts,
    PossibleBom,
    BomPeeker,
    SliceReader,
    readFull,
} from "./util.cp";

pub const DecodeReaderError = error{
    BufferTooSmall,
    OutOfMemory,
};

pub const DEFAULT_BUFFER_SIZE: usize = 8 * 1024;

/// Builder for constructing a byte-oriented streaming transcoder to UTF-8.
pub struct DecodeReaderBytesBuilder {
    enc: Encoding? = null,
    utf8_passthru_flag: bool = false,
    bom_override_flag: bool = false,
    strip_bom_flag: bool = false,
    bom_sniffing_flag: bool = true,

    /// Create a new decoder builder with default configuration:
    /// no explicit encoding, BOM sniffing enabled, BOM not stripped, UTF-8 passthru off.
    pub static fn new(): DecodeReaderBytesBuilder {
        return DecodeReaderBytesBuilder{};
    }

    /// Set an explicit encoding. Disables BOM sniffing unless `bomOverride(true)` is set.
    pub fn encoding(*_, enc: Encoding?): *DecodeReaderBytesBuilder {
        _.enc = enc;
        return _;
    }

    /// Enable UTF-8 passthru even when a UTF-8 BOM is observed.
    pub fn utf8Passthru(*_, yes: bool): *DecodeReaderBytesBuilder {
        _.utf8_passthru_flag = yes;
        return _;
    }

    /// Always strip a BOM if one is found at the beginning of the stream.
    pub fn stripBom(*_, yes: bool): *DecodeReaderBytesBuilder {
        _.strip_bom_flag = yes;
        return _;
    }

    /// Give highest precedence to the BOM if one is found, even when an explicit encoding is set.
    pub fn bomOverride(*_, yes: bool): *DecodeReaderBytesBuilder {
        _.bom_override_flag = yes;
        return _;
    }

    /// Enable or disable BOM sniffing (enabled by default).
    pub fn bomSniffing(*_, yes: bool): *DecodeReaderBytesBuilder {
        _.bom_sniffing_flag = yes;
        return _;
    }

    /// Build a `DecodeReaderBytes` with a newly allocated 8 KiB internal buffer.
    pub fn build(comptime R: type, alloc: std.mem.Allocator, rdr: R): !DecodeReaderBytes(R) {
        const buf = alloc.alloc(u8, DEFAULT_BUFFER_SIZE)?;
        return _.buildWithBuffer(R, alloc, rdr, buf, true);
    }

    /// Build a `DecodeReaderBytes` reusing a caller-provided buffer (must be >= 4 bytes).
    pub fn buildWithBuffer(
        comptime R: type,
        alloc: std.mem.Allocator?,
        rdr: R,
        buffer: []u8,
        owns_buf: bool,
    ): DecodeReaderError!DecodeReaderBytes(R) {
        if (buffer.len < 4) {
            return error.BufferTooSmall;
        }
        const decoder_opt: Decoder? = if (e := _.enc) e.newDecoderWithBomRemoval() else null;
        const has_detected = !_.bom_sniffing_flag or (!_.bom_override_flag and decoder_opt != null);
        const peeker = if (_.strip_bom_flag) BomPeeker(R).withoutBom(rdr) else BomPeeker(R).withBom(rdr);

        return DecodeReaderBytes(R){
            .rdr = peeker,
            .decoder = decoder_opt,
            .tiny = TinyTranscoder.new(),
            .utf8_passthru = _.utf8_passthru_flag,
            .buf = buffer,
            .owns_buf = owns_buf,
            .alloc = alloc,
            .pos = 0,
            .buflen = 0,
            .has_detected = has_detected,
            .exhausted = false,
        };
    }
}

/// Streaming `read`-based transcoder to UTF-8 backed by `Decoder` and `BomPeeker`.
pub fn DecodeReaderBytes(comptime R: type): type {
    return struct {
        const Self = @This();
        rdr: BomPeeker(R),
        decoder: Decoder?,
        tiny: TinyTranscoder,
        utf8_passthru: bool,
        buf: []u8,
        owns_buf: bool,
        alloc: std.mem.Allocator?,
        pos: usize,
        buflen: usize,
        has_detected: bool,
        exhausted: bool,

        /// Create a new transcoder with default settings (BOM sniffing, 8 KiB buffer).
        pub static fn new(alloc: std.mem.Allocator, rdr: R): !Self {
            let b = DecodeReaderBytesBuilder.new();
            return b.build(R, alloc, rdr);
        }

        pub fn deinit(*_) {
            if (_.owns_buf) {
                if (a := _.alloc) {
                    a.free(_.buf);
                }
            }
        }

        /// Read transcoded UTF-8 bytes into `dst`. Returns 0 on EOF.
        pub fn read(*_, dst: []u8): !usize {
            _.detect()?;
            if (_.decoder == null) {
                return _.rdr.read(dst);
            }
            return _.transcode(dst);
        }

        /// Convenience helper: read the entire transcoded stream into an owned byte slice.
        pub fn readToEnd(*_, alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(alloc);
            let chunk: [1024]u8 = undefined;
            while (true) {
                const n = _.read(&chunk)?;
                if (n == 0) break;
                out.appendSlice(alloc, chunk[0..n])?;
            }
            return out.toOwnedSlice(alloc);
        }

        /// Return the active decoder encoding if one has been selected/detected.
        pub fn activeEncoding(): Encoding? {
            if (d := _.decoder) {
                return d.encoding();
            }
            return null;
        }

        fn transcode(*_, dst: []u8): !usize {
            if (_.exhausted or dst.len == 0) {
                return 0;
            }
            const nwrite = _.tiny.read(dst);
            if (nwrite > 0) {
                return nwrite;
            }
            if (_.pos >= _.buflen) {
                _.fill()?;
            }
            if (dst.len < 4) {
                return _.tinyTranscode(dst);
            }
            while (true) {
                const dec_ptr = &_.decoder.?;
                const step = dec_ptr.decodeToUtf8(_.buf[_.pos.._.buflen], dst, false);
                _.pos += step.bytes_read;
                if (step.bytes_written > 0) {
                    return step.bytes_written;
                }
                _.fill()?;
                if (_.buflen == 0) {
                    const final_step = dec_ptr.decodeToUtf8("", dst, true);
                    return final_step.bytes_written;
                }
            }
        }

        fn tinyTranscode(*_, dst: []u8): !usize {
            std.debug.assert(dst.len < 4);
            while (true) {
                const dec_ptr = &_.decoder.?;
                const counts = _.tiny.transcode(dec_ptr, _.buf[_.pos.._.buflen], false);
                _.pos += counts.bytes_read;
                if (counts.bytes_written > 0) {
                    return _.tiny.read(dst);
                }
                _.fill()?;
                if (_.buflen == 0) {
                    * = _.tiny.transcode(dec_ptr, "", true);
                    return _.tiny.read(dst);
                }
            }
        }

        fn detect(*_): !void {
            if (_.has_detected) return;
            _.has_detected = true;
            const bom = _.rdr.peekBom()?;
            if (enc := bom.encoding()) {
                if (enc == UTF_8 and _.utf8_passthru) {
                    return;
                }
                _.decoder = enc.newDecoderWithBomRemoval();
            }
        }

        fn fill(*_): !void {
            if (_.pos < _.buflen) {
                std.debug.assert(_.buflen < _.buf.len);
                const rem = _.buflen - _.pos;
                let k: usize = 0;
                while (k < rem) {
                    _.buf[k] = _.buf[_.pos + k];
                    k += 1;
                }
                _.buflen = rem;
            } else {
                _.buflen = 0;
            }
            _.pos = 0;
            const n = _.rdr.read(_.buf[_.buflen..])?;
            _.buflen += n;
            if (_.buflen == 0) {
                _.exhausted = true;
            }
        }
    };
}
