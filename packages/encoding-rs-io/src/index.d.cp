// Type definitions for CP

import { CoderResult, TranscodeStep, Encoding, Decoder, BomMatch, UTF_8, UTF_16LE, UTF_16BE, WINDOWS_1252 } from "./decoder.cp";
import { TINY_BUFFER_SIZE, TinyTranscoder, TinyTranscodeCounts, PossibleBom, BomPeeker, SliceReader, readFull } from "./util.cp";
export class DecodeReaderBytesBuilder {
    enc: Encoding?,
    utf8_passthru_flag: bool,
    bom_override_flag: bool,
    strip_bom_flag: bool,
    bom_sniffing_flag: bool,
    fn new(): DecodeReaderBytesBuilder;
    fn encoding(_: auto, enc: Encoding?): &mut DecodeReaderBytesBuilder;
    fn utf8Passthru(_: auto, yes: bool): &mut DecodeReaderBytesBuilder;
    fn stripBom(_: auto, yes: bool): &mut DecodeReaderBytesBuilder;
    fn bomOverride(_: auto, yes: bool): &mut DecodeReaderBytesBuilder;
    fn bomSniffing(_: auto, yes: bool): &mut DecodeReaderBytesBuilder;
    fn build(comptime R: type, alloc: std.mem.Allocator, rdr: R): !DecodeReaderBytes(R);
    fn buildWithBuffer(comptime R: type, alloc: std.mem.Allocator?, rdr: R, buffer: []u8, owns_buf: bool): DecodeReaderBytes(R) ! DecodeReaderError;
}

export fn DecodeReaderBytes(comptime R: type): type;
