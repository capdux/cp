// Forward `sval::SvalValue` / `sval::Token` streams to `serde::Serializer` events.
// Ported 1:1 from crates.io/sval_serde@2.22.0 src/to_serialize.rs.

import {
    SvalError,
    SvalErrorKind,
    SvalResult,
    svalOk,
    svalErr,
    Tag,
    RUST_OPTION_NONE,
    RUST_OPTION_SOME,
    RUST_UNIT,
    NUMBER,
    Label,
    Index,
    TokenKind,
    Token,
    TokenBuf,
    StreamCaps,
    tokenBufStream,
    SvalValue,
    stream as svalStream,
} from "../../sval/src/index.cp";
import { bytesEq } from "cap:bin";
import { isAscii } from "cap:ascii";

const std = @import("std");

/// Error kind raised during `sval -> serde` serialization.
pub enum SerializeErrorKind {
    None,
    SvalError,
    UnexpectedToken,
    UnsupportedBuffering,
    UnbalancedContainer,
    InvalidNumber,
    Custom,
}

/// Error returned when serializing an `sval` value through `serde`.
pub struct SerializeError {
    pub kind: SerializeErrorKind,
    pub message: []const u8,

    pub static fn ok(): SerializeError { return SerializeError { kind: SerializeErrorKind.None, message: "" }; }
    pub static fn make(kind: SerializeErrorKind, msg: []const u8): SerializeError { return SerializeError { kind: kind, message: msg }; }
    pub static fn custom(msg: []const u8): SerializeError { return SerializeError { kind: SerializeErrorKind.Custom, message: msg }; }
    pub fn isOk(): bool { return _.kind == SerializeErrorKind.None; }
}

/// Discriminant for every event emitted to a `serde::Serializer`.
pub enum SerdeEventKind {
    Bool, I8, I16, I32, I64, I128, U8, U16, U32, U64, U128, F32, F64, Char, Str, Bytes,
    None, SomeBegin, SomeEnd, Unit, UnitStruct, UnitVariant,
    NewtypeStructBegin, NewtypeStructEnd, NewtypeVariantBegin, NewtypeVariantEnd,
    SeqBegin, SeqEnd, TupleBegin, TupleEnd, TupleStructBegin, TupleStructEnd, TupleVariantBegin, TupleVariantEnd,
    MapBegin, MapKeyBegin, MapValueBegin, MapEnd,
    StructBegin, StructField, StructEnd, StructVariantBegin, StructVariantField, StructVariantEnd,
}

/// A single Serde serialization event corresponding to a `serde::Serializer` call.
pub struct SerdeEvent {
    pub kind: SerdeEventKind,
    pub bool_val: bool,
    pub i128_val: i128,
    pub u128_val: u128,
    pub f32_val: f32,
    pub f64_val: f64,
    pub char_val: u21,
    pub str_val: []const u8,
    pub bytes_val: []const u8,
    pub name: []const u8,
    pub variant: []const u8,
    pub variant_index: u32,
    pub field_name: []const u8,
    pub len_hint: usize?,

    pub static fn empty(kind: SerdeEventKind): SerdeEvent {
        return SerdeEvent {
            kind: kind,
            bool_val: false,
            i128_val: 0,
            u128_val: 0,
            f32_val: 0.0,
            f64_val: 0.0,
            char_val: 0,
            str_val: "",
            bytes_val: "",
            name: "",
            variant: "",
            variant_index: 0,
            field_name: "",
            len_hint: null,
        };
    }

    pub static fn makeBool(v: bool): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.Bool); ev.bool_val = v; return ev; }
    pub static fn makeI8(v: i8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.I8); ev.i128_val = @as(i128, v); return ev; }
    pub static fn makeI16(v: i16): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.I16); ev.i128_val = @as(i128, v); return ev; }
    pub static fn makeI32(v: i32): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.I32); ev.i128_val = @as(i128, v); return ev; }
    pub static fn makeI64(v: i64): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.I64); ev.i128_val = @as(i128, v); return ev; }
    pub static fn makeI128(v: i128): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.I128); ev.i128_val = v; return ev; }
    pub static fn makeU8(v: u8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.U8); ev.u128_val = @as(u128, v); return ev; }
    pub static fn makeU16(v: u16): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.U16); ev.u128_val = @as(u128, v); return ev; }
    pub static fn makeU32(v: u32): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.U32); ev.u128_val = @as(u128, v); return ev; }
    pub static fn makeU64(v: u64): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.U64); ev.u128_val = @as(u128, v); return ev; }
    pub static fn makeU128(v: u128): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.U128); ev.u128_val = v; return ev; }
    pub static fn makeF32(v: f32): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.F32); ev.f32_val = v; return ev; }
    pub static fn makeF64(v: f64): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.F64); ev.f64_val = v; return ev; }
    pub static fn makeChar(c: u21): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.Char); ev.char_val = c; return ev; }
    pub static fn makeStr(s: []const u8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.Str); ev.str_val = s; return ev; }
    pub static fn makeBytes(b: []const u8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.Bytes); ev.bytes_val = b; return ev; }
    pub static fn makeNone(): SerdeEvent { return SerdeEvent.empty(SerdeEventKind.None); }
    pub static fn makeUnit(): SerdeEvent { return SerdeEvent.empty(SerdeEventKind.Unit); }
    pub static fn makeUnitStruct(name: []const u8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.UnitStruct); ev.name = name; return ev; }
    pub static fn makeUnitVariant(name: []const u8, idx: u32, variant: []const u8): SerdeEvent {
        let ev = SerdeEvent.empty(SerdeEventKind.UnitVariant);
        ev.name = name;
        ev.variant_index = idx;
        ev.variant = variant;
        return ev;
    }
    pub static fn makeNewtypeStructBegin(name: []const u8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.NewtypeStructBegin); ev.name = name; return ev; }
    pub static fn makeNewtypeVariantBegin(name: []const u8, idx: u32, variant: []const u8): SerdeEvent {
        let ev = SerdeEvent.empty(SerdeEventKind.NewtypeVariantBegin);
        ev.name = name;
        ev.variant_index = idx;
        ev.variant = variant;
        return ev;
    }
    pub static fn makeSeqBegin(len_hint: usize?): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.SeqBegin); ev.len_hint = len_hint; return ev; }
    pub static fn makeTupleBegin(len_hint: usize?): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.TupleBegin); ev.len_hint = len_hint; return ev; }
    pub static fn makeTupleStructBegin(name: []const u8, len_hint: usize?): SerdeEvent {
        let ev = SerdeEvent.empty(SerdeEventKind.TupleStructBegin);
        ev.name = name;
        ev.len_hint = len_hint;
        return ev;
    }
    pub static fn makeTupleVariantBegin(name: []const u8, idx: u32, variant: []const u8, len_hint: usize?): SerdeEvent {
        let ev = SerdeEvent.empty(SerdeEventKind.TupleVariantBegin);
        ev.name = name;
        ev.variant_index = idx;
        ev.variant = variant;
        ev.len_hint = len_hint;
        return ev;
    }
    pub static fn makeMapBegin(len_hint: usize?): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.MapBegin); ev.len_hint = len_hint; return ev; }
    pub static fn makeStructBegin(name: []const u8, len_hint: usize?): SerdeEvent {
        let ev = SerdeEvent.empty(SerdeEventKind.StructBegin);
        ev.name = name;
        ev.len_hint = len_hint;
        return ev;
    }
    pub static fn makeStructField(field_name: []const u8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.StructField); ev.field_name = field_name; return ev; }
    pub static fn makeStructVariantBegin(name: []const u8, idx: u32, variant: []const u8, len_hint: usize?): SerdeEvent {
        let ev = SerdeEvent.empty(SerdeEventKind.StructVariantBegin);
        ev.name = name;
        ev.variant_index = idx;
        ev.variant = variant;
        ev.len_hint = len_hint;
        return ev;
    }
    pub static fn makeStructVariantField(field_name: []const u8): SerdeEvent { let ev = SerdeEvent.empty(SerdeEventKind.StructVariantField); ev.field_name = field_name; return ev; }
}

/// Callback signature for receiving `SerdeEvent` values from `ToSerialize` / `serialize`.
pub type EmitSerdeEventFn = fn (ctx: *anyopaque, event: SerdeEvent): SerializeError;

/// Dynamic `serde::Serializer` sink wrapping a callback + opaque context pointer.
pub struct DynSerdeSerializer {
    pub ctx: *anyopaque,
    pub emit_fn: EmitSerdeEventFn,
    pub allow_buffering: bool,

    pub static fn init(ctx: *anyopaque, emit_fn: EmitSerdeEventFn): DynSerdeSerializer {
        return DynSerdeSerializer { ctx: ctx, emit_fn: emit_fn, allow_buffering: true };
    }

    pub static fn initNoBuffering(ctx: *anyopaque, emit_fn: EmitSerdeEventFn): DynSerdeSerializer {
        return DynSerdeSerializer { ctx: ctx, emit_fn: emit_fn, allow_buffering: false };
    }

    pub fn emit(event: SerdeEvent): SerializeError {
        return _.emit_fn(_.ctx, event);
    }
}

/// Owned event log that records all emitted `SerdeEvent` items (and copies buffered strings/bytes).
pub struct SerdeEventLog {
    pub allocator: std.mem.Allocator,
    pub events: std.ArrayListUnmanaged(SerdeEvent),
    pub owned_slices: std.ArrayListUnmanaged([]u8),

    pub static fn init(allocator: std.mem.Allocator): SerdeEventLog {
        return SerdeEventLog {
            allocator: allocator,
            events: std.ArrayListUnmanaged(SerdeEvent).empty,
            owned_slices: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        for (s of _.owned_slices.items) {
            unsafe { _.allocator.free(s); }
        }
        _.owned_slices.deinit(_.allocator);
        _.events.deinit(_.allocator);
    }

    pub fn clear(*_) {
        for (s of _.owned_slices.items) {
            unsafe { _.allocator.free(s); }
        }
        _.owned_slices.clearRetainingCapacity();
        _.events.clearRetainingCapacity();
    }

    pub fn len(): usize { return _.events.items.len; }
    pub fn items(): []const SerdeEvent { return _.events.items; }

    pub fn push(*_, ev: SerdeEvent): SerializeError {
        let str_copy: []const u8 = ev.str_val;
        if (ev.str_val.len > 0) {
            const dup = unsafe { _.allocator.dupe(u8, ev.str_val) } catch {
                return SerializeError.custom("out of memory duplicating str_val");
            };
            _.owned_slices.append(_.allocator, dup) catch {
                unsafe { _.allocator.free(dup); }
                return SerializeError.custom("out of memory recording str_val");
            };
            str_copy = dup;
        }
        let bytes_copy: []const u8 = ev.bytes_val;
        if (ev.bytes_val.len > 0) {
            const dup = unsafe { _.allocator.dupe(u8, ev.bytes_val) } catch {
                return SerializeError.custom("out of memory duplicating bytes_val");
            };
            _.owned_slices.append(_.allocator, dup) catch {
                unsafe { _.allocator.free(dup); }
                return SerializeError.custom("out of memory recording bytes_val");
            };
            bytes_copy = dup;
        }
        const copy = SerdeEvent {
            kind: ev.kind,
            bool_val: ev.bool_val,
            i128_val: ev.i128_val,
            u128_val: ev.u128_val,
            f32_val: ev.f32_val,
            f64_val: ev.f64_val,
            char_val: ev.char_val,
            str_val: str_copy,
            bytes_val: bytes_copy,
            name: ev.name,
            variant: ev.variant,
            variant_index: ev.variant_index,
            field_name: ev.field_name,
            len_hint: ev.len_hint,
        };
        _.events.append(_.allocator, copy) catch {
            return SerializeError.custom("out of memory appending serde event");
        };
        return SerializeError.ok();
    }

    pub fn asSerializer(*_): DynSerdeSerializer {
        return DynSerdeSerializer.init(unsafe { @ptrCast(_) }, eventLogEmitFn);
    }
}

fn eventLogEmitFn(ctx: *anyopaque, event: SerdeEvent): SerializeError {
    let log: *SerdeEventLog = unsafe { @ptrCast(@alignCast(ctx)) };
    return log.push(event);
}

enum FrameKind {
    Seq, Map, Tuple, TupleStruct, TupleVariant,
    Struct, StructVariant, Enum, OptionSome, NewtypeStruct, NewtypeVariant,
}

struct Frame {
    pub kind: FrameKind,
    pub enum_name: []const u8,
    pub variant_name: []const u8,
    pub variant_index: u32,
    pub active_variant: bool,
    pub is_number: bool,

    pub static fn make(kind: FrameKind, enum_name: []const u8): Frame {
        return Frame {
            kind: kind,
            enum_name: enum_name,
            variant_name: "",
            variant_index: 0,
            active_variant: false,
            is_number: false,
        };
    }
}

/// Stateful converter implementing `sval_serde::to_serialize` over flat `sval::Token` streams.
pub struct SvalToSerdeConverter {
    pub allocator: std.mem.Allocator,
    pub ser: DynSerdeSerializer,
    pub frames: std.ArrayListUnmanaged(Frame),
    pub text_buf: std.ArrayListUnmanaged(u8),
    pub bin_buf: std.ArrayListUnmanaged(u8),
    pub in_text: bool,
    pub text_frags: usize,
    pub in_binary: bool,
    pub bin_frags: usize,
    pub in_number: bool,

    pub static fn init(allocator: std.mem.Allocator, ser: DynSerdeSerializer): SvalToSerdeConverter {
        return SvalToSerdeConverter {
            allocator: allocator,
            ser: ser,
            frames: std.ArrayListUnmanaged(Frame).empty,
            text_buf: std.ArrayListUnmanaged(u8).empty,
            bin_buf: std.ArrayListUnmanaged(u8).empty,
            in_text: false,
            text_frags: 0,
            in_binary: false,
            bin_frags: 0,
            in_number: false,
        };
    }

    pub fn deinit(*_) {
        _.frames.deinit(_.allocator);
        _.text_buf.deinit(_.allocator);
        _.bin_buf.deinit(_.allocator);
    }

    fn topFrame(): Frame? {
        if (_.frames.items.len == 0) return null;
        return _.frames.items[_.frames.items.len - 1];
    }

    fn topFramePtr(*_): (*Frame)? {
        if (_.frames.items.len == 0) return null;
        return &_.frames.items[_.frames.items.len - 1];
    }

    fn pushFrame(*_, frame: Frame): SerializeError {
        _.frames.append(_.allocator, frame) catch {
            return SerializeError.custom("out of memory pushing frame");
        };
        return SerializeError.ok();
    }

    fn popFrame(*_): Frame? {
        if (_.frames.items.len == 0) return null;
        return _.frames.pop();
    }

    fn tokenVariantIndex(tok: Token): u32 {
        if (tok.index_val == null) return 0;
        if (v := tok.index_val.?.toI64()) {
            if (v < 0) return 0;
            return @truncate(@as(u64, @intCast(v)));
        }
        return 0;
    }

    /// Feed a single `sval::Token` and emit the corresponding `serde::Serializer` events.
    pub fn processToken(*_, tok: Token): SerializeError {
        switch (tok.kind) {
            TokenKind.Null => return _.ser.emit(SerdeEvent.makeNone()),
            TokenKind.Bool => return _.ser.emit(SerdeEvent.makeBool(tok.bool_val)),
            TokenKind.U8 => return _.ser.emit(SerdeEvent.makeU8(@truncate(tok.u128_val))),
            TokenKind.U16 => return _.ser.emit(SerdeEvent.makeU16(@truncate(tok.u128_val))),
            TokenKind.U32 => return _.ser.emit(SerdeEvent.makeU32(@truncate(tok.u128_val))),
            TokenKind.U64 => return _.ser.emit(SerdeEvent.makeU64(@truncate(tok.u128_val))),
            TokenKind.U128 => return _.ser.emit(SerdeEvent.makeU128(tok.u128_val)),
            TokenKind.I8 => return _.ser.emit(SerdeEvent.makeI8(@truncate(tok.i128_val))),
            TokenKind.I16 => return _.ser.emit(SerdeEvent.makeI16(@truncate(tok.i128_val))),
            TokenKind.I32 => return _.ser.emit(SerdeEvent.makeI32(@truncate(tok.i128_val))),
            TokenKind.I64 => return _.ser.emit(SerdeEvent.makeI64(@truncate(tok.i128_val))),
            TokenKind.I128 => return _.ser.emit(SerdeEvent.makeI128(tok.i128_val)),
            TokenKind.F32 => return _.ser.emit(SerdeEvent.makeF32(tok.f32_val)),
            TokenKind.F64 => return _.ser.emit(SerdeEvent.makeF64(tok.f64_val)),
            TokenKind.TextBegin => {
                _.in_text = true;
                _.text_frags = 0;
                _.text_buf.clearRetainingCapacity();
                return SerializeError.ok();
            },
            TokenKind.TextFragment, TokenKind.TextFragmentComputed => {
                if (!_.in_text) {
                    return SerializeError.make(SerializeErrorKind.UnexpectedToken, "text fragment outside text_begin");
                }
                _.text_frags += 1;
                if (_.text_frags > 1 and !_.ser.allow_buffering) {
                    return SerializeError.make(SerializeErrorKind.UnsupportedBuffering, "multi-fragment text requires buffering");
                }
                _.text_buf.appendSlice(_.allocator, tok.text_val) catch {
                    return SerializeError.custom("out of memory buffering text fragment");
                };
                return SerializeError.ok();
            },
            TokenKind.TextEnd => {
                _.in_text = false;
                if (_.in_number) {
                    return _.emitParsedNumber(_.text_buf.items);
                }
                return _.ser.emit(SerdeEvent.makeStr(_.text_buf.items));
            },
            TokenKind.BinaryBegin => {
                _.in_binary = true;
                _.bin_frags = 0;
                _.bin_buf.clearRetainingCapacity();
                return SerializeError.ok();
            },
            TokenKind.BinaryFragment, TokenKind.BinaryFragmentComputed => {
                if (!_.in_binary) {
                    return SerializeError.make(SerializeErrorKind.UnexpectedToken, "binary fragment outside binary_begin");
                }
                _.bin_frags += 1;
                if (_.bin_frags > 1 and !_.ser.allow_buffering) {
                    return SerializeError.make(SerializeErrorKind.UnsupportedBuffering, "multi-fragment binary requires buffering");
                }
                _.bin_buf.appendSlice(_.allocator, tok.bytes_val) catch {
                    return SerializeError.custom("out of memory buffering binary fragment");
                };
                return SerializeError.ok();
            },
            TokenKind.BinaryEnd => {
                _.in_binary = false;
                return _.ser.emit(SerdeEvent.makeBytes(_.bin_buf.items));
            },
            TokenKind.Tag => {
                if (tok.tag_val != null) {
                    const t = tok.tag_val.?;
                    if (t.eql(RUST_OPTION_NONE)) return _.ser.emit(SerdeEvent.makeNone());
                    if (t.eql(RUST_UNIT)) {
                        if (top := _.topFramePtr()) {
                            if (top.kind == FrameKind.Enum and !top.active_variant) {
                                const vname = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                                const vidx = _.tokenVariantIndex(tok);
                                top.active_variant = true;
                                return _.ser.emit(SerdeEvent.makeUnitVariant(top.enum_name, vidx, vname));
                            }
                        }
                        if (tok.label_val != null) {
                            return _.ser.emit(SerdeEvent.makeUnitStruct(tok.label_val.?.asStr()));
                        }
                        return _.ser.emit(SerdeEvent.makeUnit());
                    }
                }
                if (top := _.topFramePtr()) {
                    if (top.kind == FrameKind.Enum and !top.active_variant) {
                        const vname = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                        const vidx = _.tokenVariantIndex(tok);
                        top.active_variant = true;
                        return _.ser.emit(SerdeEvent.makeUnitVariant(top.enum_name, vidx, vname));
                    }
                }
                if (tok.label_val != null) {
                    return _.ser.emit(SerdeEvent.makeUnitStruct(tok.label_val.?.asStr()));
                }
                return _.ser.emit(SerdeEvent.makeUnit());
            },
            TokenKind.TagHint => return SerializeError.ok(),
            TokenKind.TaggedBegin => {
                if (tok.tag_val != null) {
                    const t = tok.tag_val.?;
                    if (t.eql(RUST_OPTION_SOME)) {
                        const err = _.pushFrame(Frame.make(FrameKind.OptionSome, ""));
                        if (!err.isOk()) return err;
                        return _.ser.emit(SerdeEvent.empty(SerdeEventKind.SomeBegin));
                    }
                    if (t.eql(NUMBER)) {
                        _.in_number = true;
                        let nf = Frame.make(FrameKind.NewtypeStruct, "");
                        nf.is_number = true;
                        return _.pushFrame(nf);
                    }
                }
                if (top := _.topFramePtr()) {
                    if (top.kind == FrameKind.Enum and !top.active_variant) {
                        const vname = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                        const vidx = _.tokenVariantIndex(tok);
                        top.active_variant = true;
                        let nv = Frame.make(FrameKind.NewtypeVariant, top.enum_name);
                        nv.variant_name = vname;
                        nv.variant_index = vidx;
                        nv.active_variant = true;
                        const err = _.pushFrame(nv);
                        if (!err.isOk()) return err;
                        return _.ser.emit(SerdeEvent.makeNewtypeVariantBegin(top.enum_name, vidx, vname));
                    }
                }
                if (tok.label_val != null) {
                    const name = tok.label_val.?.asStr();
                    const err = _.pushFrame(Frame.make(FrameKind.NewtypeStruct, name));
                    if (!err.isOk()) return err;
                    return _.ser.emit(SerdeEvent.makeNewtypeStructBegin(name));
                }
                return _.pushFrame(Frame.make(FrameKind.NewtypeStruct, ""));
            },
            TokenKind.TaggedEnd => {
                const f = _.popFrame();
                if (f == null) return SerializeError.make(SerializeErrorKind.UnbalancedContainer, "unmatched tagged_end");
                const frame = f.?;
                if (frame.is_number) {
                    _.in_number = false;
                    return SerializeError.ok();
                }
                if (frame.kind == FrameKind.OptionSome) return _.ser.emit(SerdeEvent.empty(SerdeEventKind.SomeEnd));
                if (frame.kind == FrameKind.NewtypeVariant) return _.ser.emit(SerdeEvent.empty(SerdeEventKind.NewtypeVariantEnd));
                if (frame.enum_name.len > 0) return _.ser.emit(SerdeEvent.empty(SerdeEventKind.NewtypeStructEnd));
                return SerializeError.ok();
            },
            TokenKind.SeqBegin => {
                const err = _.pushFrame(Frame.make(FrameKind.Seq, ""));
                if (!err.isOk()) return err;
                return _.ser.emit(SerdeEvent.makeSeqBegin(tok.num_entries));
            },
            TokenKind.SeqValueBegin, TokenKind.SeqValueEnd => return SerializeError.ok(),
            TokenKind.SeqEnd => {
                * = _.popFrame();
                return _.ser.emit(SerdeEvent.empty(SerdeEventKind.SeqEnd));
            },
            TokenKind.MapBegin => {
                const err = _.pushFrame(Frame.make(FrameKind.Map, ""));
                if (!err.isOk()) return err;
                return _.ser.emit(SerdeEvent.makeMapBegin(tok.num_entries));
            },
            TokenKind.MapKeyBegin => return _.ser.emit(SerdeEvent.empty(SerdeEventKind.MapKeyBegin)),
            TokenKind.MapKeyEnd, TokenKind.MapValueEnd => return SerializeError.ok(),
            TokenKind.MapValueBegin => return _.ser.emit(SerdeEvent.empty(SerdeEventKind.MapValueBegin)),
            TokenKind.MapEnd => {
                * = _.popFrame();
                return _.ser.emit(SerdeEvent.empty(SerdeEventKind.MapEnd));
            },
            TokenKind.EnumBegin => {
                const ename = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                return _.pushFrame(Frame.make(FrameKind.Enum, ename));
            },
            TokenKind.EnumEnd => {
                if (_.popFrame() == null) return SerializeError.make(SerializeErrorKind.UnbalancedContainer, "unmatched enum_end");
                return SerializeError.ok();
            },
            TokenKind.TupleBegin => {
                if (top := _.topFramePtr()) {
                    if (top.kind == FrameKind.Enum and !top.active_variant) {
                        const vname = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                        const vidx = _.tokenVariantIndex(tok);
                        top.active_variant = true;
                        let tv = Frame.make(FrameKind.TupleVariant, top.enum_name);
                        tv.variant_name = vname;
                        tv.variant_index = vidx;
                        tv.active_variant = true;
                        const err = _.pushFrame(tv);
                        if (!err.isOk()) return err;
                        return _.ser.emit(SerdeEvent.makeTupleVariantBegin(top.enum_name, vidx, vname, tok.num_entries));
                    }
                }
                if (tok.label_val != null) {
                    const name = tok.label_val.?.asStr();
                    const err = _.pushFrame(Frame.make(FrameKind.TupleStruct, name));
                    if (!err.isOk()) return err;
                    return _.ser.emit(SerdeEvent.makeTupleStructBegin(name, tok.num_entries));
                }
                const err = _.pushFrame(Frame.make(FrameKind.Tuple, ""));
                if (!err.isOk()) return err;
                return _.ser.emit(SerdeEvent.makeTupleBegin(tok.num_entries));
            },
            TokenKind.TupleValueBegin, TokenKind.TupleValueEnd => return SerializeError.ok(),
            TokenKind.TupleEnd => {
                const f = _.popFrame();
                if (f == null) return SerializeError.make(SerializeErrorKind.UnbalancedContainer, "unmatched tuple_end");
                if (f.?.kind == FrameKind.TupleVariant) return _.ser.emit(SerdeEvent.empty(SerdeEventKind.TupleVariantEnd));
                if (f.?.kind == FrameKind.TupleStruct) return _.ser.emit(SerdeEvent.empty(SerdeEventKind.TupleStructEnd));
                return _.ser.emit(SerdeEvent.empty(SerdeEventKind.TupleEnd));
            },
            TokenKind.RecordBegin, TokenKind.RecordTupleBegin => {
                if (top := _.topFramePtr()) {
                    if (top.kind == FrameKind.Enum and !top.active_variant) {
                        const vname = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                        const vidx = _.tokenVariantIndex(tok);
                        top.active_variant = true;
                        let sv = Frame.make(FrameKind.StructVariant, top.enum_name);
                        sv.variant_name = vname;
                        sv.variant_index = vidx;
                        sv.active_variant = true;
                        const err = _.pushFrame(sv);
                        if (!err.isOk()) return err;
                        return _.ser.emit(SerdeEvent.makeStructVariantBegin(top.enum_name, vidx, vname, tok.num_entries));
                    }
                }
                const name = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                const err = _.pushFrame(Frame.make(FrameKind.Struct, name));
                if (!err.isOk()) return err;
                return _.ser.emit(SerdeEvent.makeStructBegin(name, tok.num_entries));
            },
            TokenKind.RecordValueBegin, TokenKind.RecordTupleValueBegin => {
                const fname = if (tok.label_val != null) tok.label_val.?.asStr() else "";
                if (top := _.topFrame()) {
                    if (top.kind == FrameKind.StructVariant) {
                        return _.ser.emit(SerdeEvent.makeStructVariantField(fname));
                    }
                }
                return _.ser.emit(SerdeEvent.makeStructField(fname));
            },
            TokenKind.RecordValueEnd, TokenKind.RecordTupleValueEnd => return SerializeError.ok(),
            TokenKind.RecordEnd, TokenKind.RecordTupleEnd => {
                const f = _.popFrame();
                if (f == null) return SerializeError.make(SerializeErrorKind.UnbalancedContainer, "unmatched record_end");
                if (f.?.kind == FrameKind.StructVariant) return _.ser.emit(SerdeEvent.empty(SerdeEventKind.StructVariantEnd));
                return _.ser.emit(SerdeEvent.empty(SerdeEventKind.StructEnd));
            },
        }
    }

    fn emitParsedNumber(*_, raw: []const u8): SerializeError {
        if (raw.len == 0 or !isAscii(raw)) {
            return SerializeError.make(SerializeErrorKind.InvalidNumber, "invalid number text");
        }
        const has_dot_or_exp = std.mem.indexOfAny(u8, raw, ".eE") != null;
        if (!has_dot_or_exp) {
            if (raw[0] == '-') {
                const pi64: i64? = std.fmt.parseInt(i64, raw, 10) catch null;
                if (v := pi64) return _.ser.emit(SerdeEvent.makeI64(v));
                const pi128: i128? = std.fmt.parseInt(i128, raw, 10) catch null;
                if (v := pi128) return _.ser.emit(SerdeEvent.makeI128(v));
            } else {
                const pu64: u64? = std.fmt.parseInt(u64, raw, 10) catch null;
                if (v := pu64) return _.ser.emit(SerdeEvent.makeU64(v));
                const pu128: u128? = std.fmt.parseInt(u128, raw, 10) catch null;
                if (v := pu128) return _.ser.emit(SerdeEvent.makeU128(v));
            }
        }
        const pf64: f64? = std.fmt.parseFloat(f64, raw) catch null;
        if (f := pf64) return _.ser.emit(SerdeEvent.makeF64(f));
        return _.ser.emit(SerdeEvent.makeStr(raw));
    }
}

/// Wrapper around any `sval::SvalValue` that forwards it through a `DynSerdeSerializer` (`sval_serde::ToSerialize`).
pub struct ToSerialize {
    pub value: SvalValue,

    pub static fn init(value: SvalValue): ToSerialize { return ToSerialize { value: value }; }
    pub fn serializeWith(allocator: std.mem.Allocator, ser: DynSerdeSerializer): SerializeError {
        return serialize(allocator, ser, _.value);
    }
}

/// Serialize any `sval::SvalValue` through a `DynSerdeSerializer` (`sval_serde::serialize`).
pub fn serialize(allocator: std.mem.Allocator, ser: DynSerdeSerializer, value: SvalValue): SerializeError {
    let tbuf = TokenBuf.init(allocator);
    defer tbuf.deinit();

    let s = tokenBufStream(&tbuf, StreamCaps.full());
    const sr = svalStream(&s, value);
    if (!sr.isOk()) return SerializeError.make(SerializeErrorKind.SvalError, "sval stream failed");
    return serializeTokens(allocator, ser, tbuf.asSlice());
}

/// Serialize a slice of `sval::Token` directly into a `DynSerdeSerializer`.
pub fn serializeTokens(allocator: std.mem.Allocator, ser: DynSerdeSerializer, tokens: []const Token): SerializeError {
    let conv = SvalToSerdeConverter.init(allocator, ser);
    defer conv.deinit();

    for (tok of tokens) {
        const err = conv.processToken(tok);
        if (!err.isOk()) return err;
    }
    if (conv.frames.items.len != 0) {
        return SerializeError.make(SerializeErrorKind.UnbalancedContainer, "unclosed container frame");
    }
    return SerializeError.ok();
}

/// Equality check for two `SerdeEvent` values.
pub fn serdeEventEql(a: SerdeEvent, b: SerdeEvent): bool {
    if (a.kind != b.kind or a.bool_val != b.bool_val) return false;
    if (a.i128_val != b.i128_val or a.u128_val != b.u128_val) return false;
    if (a.f32_val != b.f32_val or a.f64_val != b.f64_val or a.char_val != b.char_val) return false;
    if (!bytesEq(a.str_val, b.str_val) or !bytesEq(a.bytes_val, b.bytes_val)) return false;
    if (!bytesEq(a.name, b.name) or !bytesEq(a.variant, b.variant) or a.variant_index != b.variant_index) return false;
    if (!bytesEq(a.field_name, b.field_name)) return false;
    if (a.len_hint == null and b.len_hint != null) return false;
    if (a.len_hint != null and b.len_hint == null) return false;
    if (a.len_hint != null and b.len_hint != null and a.len_hint.? != b.len_hint.?) return false;
    return true;
}
