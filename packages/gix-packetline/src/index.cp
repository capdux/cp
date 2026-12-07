// Source: crates.io/gix-packetline@0.24.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2050 -> CP LOC: 1795 (87.6%)
//
// Git pkt-line wire protocol encoder, decoder, sideband demultiplexer, and streaming peekable iterator.
// Ported from Rust `gix-packetline` v0.24.2 (`src/lib.rs`, `src/decode.rs`, `src/encode.rs`,
// `src/read.rs`, `src/blocking_io/{encode,read,sidebands,write}.rs`).

export {
    U16_HEX_BYTES,
    MAX_DATA_LEN,
    MAX_LINE_LEN,
    FLUSH_LINE,
    DELIMITER_LINE,
    RESPONSE_END_LINE,
    ERR_PREFIX,
    PacketLineError,
    Channel,
    ErrorRef,
    TextRef,
    BandRef,
    PacketLineRef,
    PacketLineOwned,
} from "./types.cp";

export {
    Stream,
    PacketLineOrWantedSize,
    hexPrefix,
    toDataLine,
    streaming,
    allAtOnce,
    allAtOnce as decode,
    countLines,
    decodeAll,
    SliceDecoder,
} from "./decode.cp";

export {
    u16ToHex,
    ByteBufferWriter,
    FixedBufferWriter,
    responseEndToWrite,
    delimToWrite,
    flushToWrite,
    errorToWrite,
    writeError,
    bandToWrite,
    writeBand,
    dataToWrite,
    writePacketLine,
    textToWrite,
    writeText,
    flushToBuf,
    delimToBuf,
    responseEndToBuf,
    dataToBuf,
    textToBuf,
    errorToBuf,
    bandToBuf,
    packetLineToBuf,
} from "./encode.cp";

export {
    Writer,
    ByteWriter,
} from "./writer.cp";

export {
    ProgressAction,
    ErrLineMessage,
    SliceReader,
    StreamingPeekableIter,
    SliceStreamingIter,
} from "./reader.cp";

export {
    ProgressCallback,
    WithSidebands,
    SidebandCollector,
} from "./sidebands.cp";
