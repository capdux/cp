// Fragment accumulators and OwnedTokenBuf for sval.
// Provides heap-owned token cloning, text/binary fragment assembly, and display helpers.

import { SvalResult, SvalError, svalOk } from "./result.cp";
import { Tag } from "./tags.cp";
import { Label, Index } from "./data.cp";
import { Token, TokenKind } from "./token.cp";
import { DynStream, StreamCaps } from "./stream.cp";

const std = @import("std");

/// Accumulates UTF-8 text fragments streamed between `text_begin` and `text_end`.
pub struct TextAccumulator {
    pub buf: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,
    pub active: bool,
    pub finished: bool,

    pub static fn init(allocator: std.mem.Allocator): TextAccumulator {
        return TextAccumulator {
            buf: std.ArrayList(u8).empty,
            allocator: allocator,
            active: false,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
        _.active = false;
        _.finished = false;
    }

    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn begin(*_, hint: usize?): SvalResult {
        _.reset();
        if (hint != null) {
            _.buf.ensureTotalCapacity(_.allocator, hint.?) catch {
                return SvalResult.fail(SvalError.bufferOverflow());
            };
        }
        _.active = true;
        return svalOk();
    }

    pub fn pushFragment(*_, fragment: []const u8): SvalResult {
        if (!_.active) {
            return SvalResult.fail(SvalError.invalidState("text fragment received while inactive"));
        }
        _.buf.appendSlice(_.allocator, fragment) catch {
            return SvalResult.fail(SvalError.bufferOverflow());
        };
        return svalOk();
    }

    pub fn end(*_): SvalResult {
        if (!_.active) {
            return SvalResult.fail(SvalError.invalidState("text end received while inactive"));
        }
        _.active = false;
        _.finished = true;
        return svalOk();
    }
}

/// Accumulates binary byte fragments streamed between `binary_begin` and `binary_end`.
pub struct BinaryAccumulator {
    pub buf: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,
    pub active: bool,
    pub finished: bool,

    pub static fn init(allocator: std.mem.Allocator): BinaryAccumulator {
        return BinaryAccumulator {
            buf: std.ArrayList(u8).empty,
            allocator: allocator,
            active: false,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
        _.active = false;
        _.finished = false;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn begin(*_, hint: usize?): SvalResult {
        _.reset();
        if (hint != null) {
            _.buf.ensureTotalCapacity(_.allocator, hint.?) catch {
                return SvalResult.fail(SvalError.bufferOverflow());
            };
        }
        _.active = true;
        return svalOk();
    }

    pub fn pushFragment(*_, fragment: []const u8): SvalResult {
        if (!_.active) {
            return SvalResult.fail(SvalError.invalidState("binary fragment received while inactive"));
        }
        _.buf.appendSlice(_.allocator, fragment) catch {
            return SvalResult.fail(SvalError.bufferOverflow());
        };
        return svalOk();
    }

    pub fn end(*_): SvalResult {
        if (!_.active) {
            return SvalResult.fail(SvalError.invalidState("binary end received while inactive"));
        }
        _.active = false;
        _.finished = true;
        return svalOk();
    }
}

/// Heap-owning token buffer that deep-copies computed text/binary/label slices
/// so the recorded stream safely outlives the source value.
pub struct OwnedTokenBuf {
    pub tokens: std.ArrayList(Token),
    pub arena_slices: std.ArrayList([]u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): OwnedTokenBuf {
        return OwnedTokenBuf {
            tokens: std.ArrayList(Token).empty,
            arena_slices: std.ArrayList([]u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.arena_slices.items.len) {
            unsafe { _.allocator.free(_.arena_slices.items[i]); }
            i += 1;
        }
        _.arena_slices.deinit(_.allocator);
        _.tokens.deinit(_.allocator);
    }

    fn dupeBytes(*_, src: []const u8): ([]const u8)? {
        if (src.len == 0) return "";
        const copy = unsafe { _.allocator.dupe(u8, src) } catch {
            return null;
        };
        _.arena_slices.append(_.allocator, copy) catch {
            unsafe { _.allocator.free(copy); }
            return null;
        };
        return copy;
    }

    pub fn pushOwned(*_, tok_in: Token): SvalResult {
        let new_text = tok_in.text_val;
        if (new_text.len > 0) {
            const dup = _.dupeBytes(new_text);
            if (dup == null) return SvalResult.fail(SvalError.bufferOverflow());
            new_text = dup.?;
        }
        let new_bytes = tok_in.bytes_val;
        if (new_bytes.len > 0) {
            const dup = _.dupeBytes(new_bytes);
            if (dup == null) return SvalResult.fail(SvalError.bufferOverflow());
            new_bytes = dup.?;
        }
        let new_label = tok_in.label_val;
        if (new_label != null) {
            const lbl = new_label.?;
            if (!lbl.is_static && lbl.value.len > 0) {
                const dup = _.dupeBytes(lbl.value);
                if (dup == null) return SvalResult.fail(SvalError.bufferOverflow());
                new_label = Label {
                    value: dup.?,
                    is_static: false,
                    tag_hint: lbl.tag_hint,
                };
            }
        }
        const tok = Token {
            kind: tok_in.kind,
            bool_val: tok_in.bool_val,
            u128_val: tok_in.u128_val,
            i128_val: tok_in.i128_val,
            f64_val: tok_in.f64_val,
            f32_val: tok_in.f32_val,
            text_val: new_text,
            bytes_val: new_bytes,
            num_entries: tok_in.num_entries,
            tag_val: tok_in.tag_val,
            label_val: new_label,
            index_val: tok_in.index_val,
        };
        _.tokens.append(_.allocator, tok) catch {
            return SvalResult.fail(SvalError.bufferOverflow());
        };
        return svalOk();
    }

    pub fn asSlice(): []const Token {
        return _.tokens.items;
    }

    pub fn len(): usize {
        return _.tokens.items.len;
    }

    pub fn asStream(*_): DynStream {
        return DynStream.init(unsafe { @ptrCast(_) }, ownedTokenBufEmit, StreamCaps.full());
    }

    pub fn replayTo(dst: *DynStream): SvalResult {
        return dst.replayTokens(_.tokens.items);
    }
}

fn ownedTokenBufEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let buf: *OwnedTokenBuf = unsafe { @ptrCast(@alignCast(ctx)) };
    return buf.pushOwned(tok);
}

/// Stream a sequence of display text fragments (`sval::stream_display_fragments`).
pub fn streamDisplayFragments(s: *DynStream, fragments: []const []const u8): SvalResult {
    const r1 = s.textBegin(null);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < fragments.len) {
        const r2 = s.textFragmentComputed(fragments[i]);
        if (!r2.ok) return r2;
        i += 1;
    }
    return s.textEnd();
}

/// Stream a single display string (`sval::stream_display`).
pub fn streamDisplay(s: *DynStream, text: []const u8): SvalResult {
    const r1 = s.textBegin(text.len);
    if (!r1.ok) return r1;
    const r2 = s.textFragmentComputed(text);
    if (!r2.ok) return r2;
    return s.textEnd();
}
