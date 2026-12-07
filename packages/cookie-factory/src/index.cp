// Source: crates.io/cookie-factory@0.3.3 (https://github.com/rust-bakery/cookie-factory, MIT) | Upstream LOC: 2262 -> CP LOC: 1879 (83.1%)
// Nom-inspired composable binary serialization library.
//
// Serializers are built from small primitives (`combinator.slice`, `combinator.string`,
// `bytes.beU16`, `bytes.leU32`, etc.) and composed with `sequence.pair`, `sequence.tuple`,
// `multi.all`, `multi.separatedList`, `multi.manyRef`, and `combinator.backToTheBuffer`.

import * as io_compat from "./io_compat.cp";
import * as internal from "./internal.cp";
import * as async_bufwriter from "./async_bufwriter.cp";
import * as bytes from "./bytes.cp";
import * as combinator from "./combinator.cp";
import * as multi from "./multi.cp";
import * as sequence from "./sequence.cp";
import * as gen_legacy from "./gen.cp";

pub {
    io_compat,
    internal,
    async_bufwriter,
    bytes,
    combinator,
    multi,
    sequence,
    gen_legacy,
};

pub const GenError = io_compat.GenError;
pub const GenErrorDetail = io_compat.GenErrorDetail;
pub const SeekFrom = io_compat.SeekFrom;
pub const SliceWriter = io_compat.SliceWriter;
pub const Cursor = io_compat.Cursor;
pub const VecWriter = io_compat.VecWriter;
pub const AsyncBufWriter = async_bufwriter.AsyncBufWriter;
pub const WriteContext = internal.WriteContext;
pub const GenOutput = internal.GenOutput;
pub const gen = internal.gen;
pub const genSimple = internal.genSimple;
pub const genSliceBuf = internal.genSliceBuf;
pub const genAlloc = internal.genAlloc;
