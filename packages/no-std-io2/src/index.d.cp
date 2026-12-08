// Type definitions for CP

import { ErrorKind, ErrorReprKind, IoError, SizeResult, U64Result, UnitResult, ByteResult, SliceResult, SeekOrigin, SeekFrom, Initializer } from "./error.cp";
import { computeSeekPos, addSignedOffset, ReadCursor, MutCursor, VecCursor } from "./cursor.cp";
import { DEFAULT_BUF_SIZE, memchr, memrchr, isValidUtf8, copyCursorToVec, copyCursorToMut, copyWithBuf, copy, defaultReadExact, defaultReadToEnd, defaultReadToString, defaultWriteAll, writeDecimalU64, writeDecimalI64, writeHexU64 } from "./util.cp";
import { AnyReader, AnyWriter, AnySeeker, copyAny, BytesIter, ChainReader, TakeReader, EmptyReader, RepeatReader, SinkWriter, CountingReader, CountingWriter, TeeReader } from "./traits.cp";
import { BUFFERED_DEFAULT_CAP, IntoInnerError, IntoInnerResult, BufReader, SplitIter, LinesIter, BufWriter, LineWriter } from "./buffered.cp";
import { SliceReader, SliceWriter, VecWriter, RING_BUFFER_CAP, RingBufferIo, LimitedWriter, BroadcastWriter, ChunkedReader } from "./impls.cp";
import { BinU8Result, BinU16Result, BinU32Result, BinU64Result, BinF32Result, BinF64Result, readU8, writeU8, readU16Le, readU16Be, writeU16Le, writeU16Be, readU32Le, readU32Be, writeU32Le, writeU32Be, readU64Le, readU64Be, writeU64Le, writeU64Be, readF32Le, readF32Be, writeF32Le, writeF32Be, readF64Le, readF64Be, writeF64Le, writeF64Be, writeVarintU64, readVarintU64, writeLengthPrefixed, readLengthPrefixed, readCString } from "./binary.cp";
