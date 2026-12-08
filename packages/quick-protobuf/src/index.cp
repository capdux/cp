// Source: crates.io/quick-protobuf@0.8.1 (https://github.com/tafia/quick-protobuf, MIT) | Upstream LOC: 1419 -> CP LOC: 1524 (107.4%)
//
// Fast, low-allocation Protocol Buffers wire-format reader, writer, and size calculator.
// 1:1 pure-CP port of crates.io/quick-protobuf@0.8.1 (errors, sizeofs, message, reader, writer).

export {
    PbErrorKind,
    PbErrorSet,
    PbError,
} from "./errors.cp";

export {
    WIRE_TYPE_VARINT,
    WIRE_TYPE_FIXED64,
    WIRE_TYPE_LENGTH_DELIMITED,
    WIRE_TYPE_START_GROUP,
    WIRE_TYPE_END_GROUP,
    WIRE_TYPE_FIXED32,
    makeTag,
    tagFieldNumber,
    tagWireType,
    zigzagEncode32,
    zigzagDecode32,
    zigzagEncode64,
    zigzagDecode64,
    sizeofVarint,
    sizeofLen,
    sizeofTag,
    sizeofInt32,
    sizeofInt64,
    sizeofUint32,
    sizeofUint64,
    sizeofSint32,
    sizeofSint64,
    sizeofBool,
    sizeofEnum,
    sizeofFixed32,
    sizeofFixed64,
    sizeofBytes,
    sizeofString,
} from "./sizeofs.cp";

export {
    MessageInfo,
    FieldHeader,
    UnknownValueKind,
    UnknownField,
    UnknownFields,
} from "./message.cp";

export {
    ReadMessageFn,
    ReadMapFieldFn,
    BytesReader,
    Reader,
    deserializeFromSlice,
} from "./reader.cp";

export {
    WriterBackendVTable,
    DynWriterBackend,
    BytesWriter,
    VecWriter,
    WriteMessageFn,
    GetSizeFn,
    Writer,
    serializeIntoVec,
    serializeIntoSlice,
} from "./writer.cp";
