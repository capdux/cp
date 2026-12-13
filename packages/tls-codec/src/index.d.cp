// Type definitions for CP

export union TlsError {
    EncodingError: &[]u8,
    InvalidVectorLength: void,
    InvalidWriteLength: &[]u8,
    InvalidInput: void,
    DecodingError: &[]u8,
    EndOfStream: void,
    TrailingData: void,
    UnknownValue: u64,
    LibraryError: void,
    fn eql(other: TlsError): bool;
}

export fn formatTlsError(err: TlsError): &[]u8;
export union UsizeResult {
    ok: usize,
    err: TlsError,
}

export union U8Result {
    ok: u8,
    err: TlsError,
}

export union U16Result {
    ok: u16,
    err: TlsError,
}

export union U32Result {
    ok: u32,
    err: TlsError,
}

export union U64Result {
    ok: u64,
    err: TlsError,
}

export union U24Result {
    ok: U24,
    err: TlsError,
}

export union BytesResult {
    ok: std.ArrayList(u8),
    err: TlsError,
}

export fn DecodedPair(comptime T: type): type;
export fn TlsResult(comptime T: type): type;
export fn TlsBytesResult(comptime T: type): type;
export fn lenAdd(a: usize, b: usize): usize;
export fn checkedLenAdd(a: usize, b: usize): UsizeResult;
export fn checkedCapacity(len: usize): UsizeResult;
export fn checkedAllocLen(a: usize, b: usize): UsizeResult;
export class ByteReader {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): ByteReader;
    fn remaining(): usize;
    fn rest(): &[]u8;
    fn isEmpty(): bool;
    fn readByte(_: auto): U8Result;
    fn readExact(_: auto, dst: []u8): TlsError?;
    fn takeSubReader(_: auto, max_len: usize): ByteReader;
}

export fn readBytesBounded(alloc: std.mem.Allocator, reader: &mut ByteReader, len: usize): BytesResult;
export fn zeroizeBytes(slice: []u8);
export fn appendHexDebug(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), data: &[]u8): !void;
export class U24 {
    bytes: [3]u8,
    fn fromBeBytes(b: [3]u8): U24;
    fn toBeBytes(): [3]u8;
    fn toUsize(): usize;
    fn tryFromUsize(value: usize): U24Result;
    fn eql(other: U24): bool;
    fn tlsSerializedLen(): usize;
    fn tlsSerialize(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8)): UsizeResult;
    fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult;
    fn tlsDeserialize(reader: &mut ByteReader): U24Result;
    fn tlsDeserializeBytes(bytes: &[]u8): TlsBytesResult(U24);
    fn tlsDeserializeExact(bytes: &[]u8): U24Result;
}

export class VarIntPrefix {
    value: usize,
    len: usize,
}

export class VlenReadResult {
    length: usize,
    len_len: usize,
}

export fn calculateValue(byte: u8): TlsResult(VarIntPrefix);
export fn checkMinLen(val: u64, encoded_len: usize, enforce_minimal: bool): TlsError?;
export class TlsVarInt {
    raw: u64,
    fn tryNew(val: u64): TlsResult(TlsVarInt);
    fn tryFromU64(val: u64): TlsResult(TlsVarInt);
    fn value(): u64;
    fn eql(other: TlsVarInt): bool;
    fn bytesLen(): usize;
    fn tlsSerializedLen(): usize;
    fn writeBytes(buf: []u8): UsizeResult;
    fn tlsSerialize(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8)): UsizeResult;
    fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult;
    fn tlsDeserialize(reader: &mut ByteReader): TlsResult(TlsVarInt);
    fn tlsDeserializeWithMode(reader: &mut ByteReader, enforce_minimal: bool): TlsResult(TlsVarInt);
    fn tlsDeserializeBytes(bytes: &[]u8): TlsBytesResult(TlsVarInt);
    fn tlsDeserializeBytesWithMode(bytes: &[]u8, enforce_minimal: bool): TlsBytesResult(TlsVarInt);
    fn tlsDeserializeExact(bytes: &[]u8): TlsResult(TlsVarInt);
}

export class ContentLength {
    inner: TlsVarInt,
    fn new(val: TlsVarInt): TlsResult(ContentLength);
    fn newMls(val: TlsVarInt): TlsResult(ContentLength);
    fn fromUsize(val: usize): TlsResult(ContentLength);
    fn tlsSerializedLen(): usize;
}

export fn vlenReadLength(reader: &mut ByteReader): TlsResult(VlenReadResult);
export fn vlenWriteLength(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8), content_length: usize): UsizeResult;
export fn u8SerializedLen(): usize;
export fn serializeU8(alloc: std.mem.Allocator, value: u8, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn serializeU8Bytes(alloc: std.mem.Allocator, value: u8): BytesResult;
export fn deserializeU8(reader: &mut ByteReader): U8Result;
export fn deserializeU8Bytes(bytes: &[]u8): TlsBytesResult(u8);
export fn u16SerializedLen(): usize;
export fn serializeU16(alloc: std.mem.Allocator, value: u16, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn serializeU16Bytes(alloc: std.mem.Allocator, value: u16): BytesResult;
export fn deserializeU16(reader: &mut ByteReader): U16Result;
export fn deserializeU16Bytes(bytes: &[]u8): TlsBytesResult(u16);
export fn u32SerializedLen(): usize;
export fn serializeU32(alloc: std.mem.Allocator, value: u32, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn serializeU32Bytes(alloc: std.mem.Allocator, value: u32): BytesResult;
export fn deserializeU32(reader: &mut ByteReader): U32Result;
export fn deserializeU32Bytes(bytes: &[]u8): TlsBytesResult(u32);
export fn u64SerializedLen(): usize;
export fn serializeU64(alloc: std.mem.Allocator, value: u64, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn serializeU64Bytes(alloc: std.mem.Allocator, value: u64): BytesResult;
export fn deserializeU64(reader: &mut ByteReader): U64Result;
export fn deserializeU64Bytes(bytes: &[]u8): TlsBytesResult(u64);
export fn arraySerializedLen(comptime LEN: usize): usize;
export fn serializeArray(comptime LEN: usize, alloc: std.mem.Allocator, arr: [LEN]u8, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn serializeArrayBytes(comptime LEN: usize, alloc: std.mem.Allocator, arr: [LEN]u8): BytesResult;
export fn deserializeArray(comptime LEN: usize, reader: &mut ByteReader): TlsResult([LEN]u8);
export fn deserializeArrayBytes(comptime LEN: usize, bytes: &[]u8): TlsBytesResult([LEN]u8);
export fn optionSerializedLen(comptime T: type, value: T?, elem_len: (T) => usize): usize;
export fn serializeOption(comptime T: type, alloc: std.mem.Allocator, value: T?, writer: &mut std.ArrayList(u8), elem_ser: (std.mem.Allocator, T, &mut std.ArrayList(u8)) => UsizeResult): UsizeResult;
export fn deserializeOption(comptime T: type, reader: &mut ByteReader, elem_deser: (&mut ByteReader) => TlsResult(T)): TlsResult(T?);
export fn deserializeOptionBytes(comptime T: type, bytes: &[]u8, elem_deser: (&[]u8) => TlsBytesResult(T)): TlsBytesResult(T?);
export fn stringSerializedLen(s: &[]u8): usize;
export fn serializeString(alloc: std.mem.Allocator, s: &[]u8, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn serializeStringBytes(alloc: std.mem.Allocator, s: &[]u8): BytesResult;
export fn deserializeString(alloc: std.mem.Allocator, reader: &mut ByteReader): BytesResult;
export fn deserializeStringBytes(alloc: std.mem.Allocator, bytes: &[]u8): TlsBytesResult(std.ArrayList(u8));
export fn deserializeStringExact(alloc: std.mem.Allocator, bytes: &[]u8): BytesResult;
export fn vlBytesSerializedLen(bytes: &[]u8): usize;
export fn vlSerializeSliceTo(alloc: std.mem.Allocator, bytes: &[]u8, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn vlSerializeSliceBytes(alloc: std.mem.Allocator, bytes: &[]u8): BytesResult;
export class VLBytes {
    vec: std.ArrayList(u8),
    fn new(vec: std.ArrayList(u8)): VLBytes;
    fn fromSlice(alloc: std.mem.Allocator, slice: &[]u8): !VLBytes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, alloc: std.mem.Allocator, value: u8): !void;
    fn pop(_: auto): u8?;
    fn zeroize(_: auto);
    fn intoVec(_: auto): std.ArrayList(u8);
    fn eql(other: VLBytes): bool;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn tlsSerializedLen(): usize;
    fn tlsSerialize(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8)): UsizeResult;
    fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult;
    fn tlsDeserialize(alloc: std.mem.Allocator, reader: &mut ByteReader): TlsResult(VLBytes);
    fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: &[]u8): TlsBytesResult(VLBytes);
    fn tlsDeserializeExact(alloc: std.mem.Allocator, bytes: &[]u8): TlsResult(VLBytes);
}

export class VLByteVec {
    vec: std.ArrayList(u8),
    fn new(vec: std.ArrayList(u8)): VLByteVec;
    fn fromSlice(alloc: std.mem.Allocator, slice: &[]u8): !VLByteVec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, alloc: std.mem.Allocator, value: u8): !void;
    fn pop(_: auto): u8?;
    fn zeroize(_: auto);
    fn intoVec(_: auto): std.ArrayList(u8);
    fn eql(other: VLByteVec): bool;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn tlsSerializedLen(): usize;
    fn tlsSerialize(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8)): UsizeResult;
    fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult;
    fn tlsDeserialize(alloc: std.mem.Allocator, reader: &mut ByteReader): TlsResult(VLByteVec);
    fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: &[]u8): TlsBytesResult(VLByteVec);
    fn tlsDeserializeExact(alloc: std.mem.Allocator, bytes: &[]u8): TlsResult(VLByteVec);
}

export class VLByteSlice {
    bytes: &[]u8,
    fn new(slice: &[]u8): VLByteSlice;
    fn asSlice(): &[]u8;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn tlsSerializedLen(): usize;
    fn tlsSerialize(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8)): UsizeResult;
    fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult;
}

export class SecretVLBytes {
    inner: VLBytes,
    fn new(vec: std.ArrayList(u8)): SecretVLBytes;
    fn fromSlice(alloc: std.mem.Allocator, slice: &[]u8): !SecretVLBytes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn zeroize(_: auto);
    fn asSlice(): &[]u8;
    fn push(_: auto, alloc: std.mem.Allocator, value: u8): !void;
    fn pop(_: auto): u8?;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn tlsSerializedLen(): usize;
    fn tlsSerialize(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8)): UsizeResult;
    fn tlsDeserialize(alloc: std.mem.Allocator, reader: &mut ByteReader): TlsResult(SecretVLBytes);
    fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: &[]u8): TlsBytesResult(SecretVLBytes);
}

export class SecretVLByteVec {
    inner: VLByteVec,
    fn new(vec: std.ArrayList(u8)): SecretVLByteVec;
    fn fromSlice(alloc: std.mem.Allocator, slice: &[]u8): !SecretVLByteVec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn zeroize(_: auto);
    fn asSlice(): &[]u8;
    fn push(_: auto, alloc: std.mem.Allocator, value: u8): !void;
    fn pop(_: auto): u8?;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn tlsSerializedLen(): usize;
    fn tlsSerialize(alloc: std.mem.Allocator, writer: &mut std.ArrayList(u8)): UsizeResult;
    fn tlsDeserialize(alloc: std.mem.Allocator, reader: &mut ByteReader): TlsResult(SecretVLByteVec);
    fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: &[]u8): TlsBytesResult(SecretVLByteVec);
}

export fn writeFixedLenPrefix(alloc: std.mem.Allocator, len_bytes: usize, payload_len: usize, writer: &mut std.ArrayList(u8)): UsizeResult;
export fn readFixedLenPrefix(len_bytes: usize, reader: &mut ByteReader): UsizeResult;
export fn readFixedLenPrefixBytes(len_bytes: usize, bytes: &[]u8): TlsBytesResult(usize);
export fn TlsByteVec(comptime LEN_BYTES: usize): type;
export fn TlsByteSlice(comptime LEN_BYTES: usize): type;
export fn TlsVecImpl(comptime T: type, comptime LEN_BYTES: usize, comptime SECRET: bool): type;
export fn TlsSliceImpl(comptime T: type, comptime LEN_BYTES: usize): type;
export fn TlsVecU8(comptime T: type): type;
export fn TlsVecU16(comptime T: type): type;
export fn TlsVecU24(comptime T: type): type;
export fn TlsVecU32(comptime T: type): type;
export fn SecretTlsVecU8(comptime T: type): type;
export fn SecretTlsVecU16(comptime T: type): type;
export fn SecretTlsVecU24(comptime T: type): type;
export fn SecretTlsVecU32(comptime T: type): type;
export fn TlsSliceU8(comptime T: type): type;
export fn TlsSliceU16(comptime T: type): type;
export fn TlsSliceU24(comptime T: type): type;
export fn TlsSliceU32(comptime T: type): type;
export fn vlenSliceSerializedLen(comptime T: type, items: &[]T, elem_len: (T) => usize): usize;
export fn vlenSerializeSlice(comptime T: type, alloc: std.mem.Allocator, items: &[]T, writer: &mut std.ArrayList(u8), elem_len: (T) => usize, elem_ser: (std.mem.Allocator, T, &mut std.ArrayList(u8)) => UsizeResult): UsizeResult;
export fn vlenDeserializeVec(comptime T: type, alloc: std.mem.Allocator, reader: &mut ByteReader, elem_deser: (&mut ByteReader) => TlsResult(T)): TlsResult(std.ArrayList(T));
