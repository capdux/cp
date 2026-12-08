// Type definitions for CP

import { DEFAULT_HIGH_WATER_MARK, StreamError, StreamState, isStream, isEnding, isEnded, isFinishing, isFinished, isDisturbed, getStreamError, isErrored, isReadable, isWritable, AbortSignal, ChunkQueue } from "./state.cp";
import { ReadableOptions, WritableOptions, Readable, Writable, pipeReadableToWritable } from "./node_streams.cp";
import { DuplexOptions, Duplex, DuplexPair, TransformChunkFn, Transform, PassThrough, pipeline, finished } from "./duplex_transform.cp";
import { CountQueuingStrategy, ByteLengthQueuingStrategy, ReadResult, ReadableStreamDefaultController, ReadableStreamDefaultReader, ReadableStream, WritableStreamDefaultController, WritableStreamDefaultWriter, WritableStream, TransformStreamDefaultController, TransformStream } from "./web_streams.cp";
import { readableToWeb, readableFromWeb, writableToWeb, writableFromWeb, collectReadable, isReadableStreamErrored, isReadableStreamDisturbed, isWritableStreamErrored, addAbortSignalReadable, addAbortSignalWritable, pipeAllReadableStreams } from "./bridge.cp";
