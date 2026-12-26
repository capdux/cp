// Origin: /data/dev/capcode/_ref/opentui (56d3791, anomalyco/opentui, MIT)
// @cap/opentui — Safe Strict-RAII Incremental Markdown Renderer (`ot_markdown_*`)
// Pure Safe Strict-RAII wrapper module.

import * as sys from "./_sys.cp";
import * as bridge from "./_bridge.cp";
import { OtError, OtHandle, OtContext, OtBytes, OtList, checkStatus } from "./context.cp";
import { OtSceneNode } from "./scene.cp";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const MD_CONCEAL: u32 = sys.OT_MD_CONCEAL;
pub const MD_HYPERLINKS: u32 = sys.OT_MD_HYPERLINKS;
pub const MD_MATH: u32 = sys.OT_MD_MATH;
pub const MD_HOOK: u32 = sys.OT_MD_HOOK;

pub const MD_PARAGRAPH: u32 = sys.OT_MD_PARAGRAPH;
pub const MD_HEADING: u32 = sys.OT_MD_HEADING;
pub const MD_CODE: u32 = sys.OT_MD_CODE;
pub const MD_HTML: u32 = sys.OT_MD_HTML;
pub const MD_RULE: u32 = sys.OT_MD_RULE;
pub const MD_TABLE: u32 = sys.OT_MD_TABLE;
pub const MD_TABLE_ROW: u32 = sys.OT_MD_TABLE_ROW;
pub const MD_TABLE_CELL: u32 = sys.OT_MD_TABLE_CELL;
pub const MD_QUOTE: u32 = sys.OT_MD_QUOTE;
pub const MD_LIST: u32 = sys.OT_MD_LIST;
pub const MD_ITEM: u32 = sys.OT_MD_ITEM;

pub const MD_BLOCK_CLOSED: u32 = sys.OT_MD_BLOCK_CLOSED;
pub const MD_BLOCK_FENCED: u32 = sys.OT_MD_BLOCK_FENCED;
pub const MD_BLOCK_OPEN: u32 = sys.OT_MD_BLOCK_OPEN;
pub const MD_SPAN_CODE: u32 = sys.OT_MD_SPAN_CODE;
pub const MD_SPAN_MATH: u32 = sys.OT_MD_SPAN_MATH;

pub type OtMarkdownResult = sys.ot_markdown_result;
pub type OtMarkdownBlock = sys.ot_markdown_block;
pub type OtStyledTextChunk = sys.ot_styled_text_chunk;

/// RAII container holding a rendered Markdown leaf's display text, styled chunks, span tags & URLs.
pub struct OtMarkdownLeaf {
    pub bytes: OwnedBytes;
    pub chunks: ManagedVec<OtStyledTextChunk>;
    pub spans: ManagedVec<u32>;
    pub urls: OwnedBytes;

    pub fn text(): []const u8 {
        return _.bytes.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.bytes.deinit();
        _.chunks.deinit();
        _.spans.deinit();
        _.urls.deinit();
    }
}

/// Safe RAII wrapper over an incremental CommonMark/GFM Markdown document (`ot_markdown_*`).
pub struct OtMarkdown {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(context: OtContext, flags: u32, syntax_style: OtHandle?): OtMarkdown ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let opts: sys.ot_markdown_options = .{
            struct_size: @sizeOf(sys.ot_markdown_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            flags: flags,
            source_byte_limit: 0,
            syntax_style: syntax_style ?? .{},
            hook_filter_byte_count: 0,
            reserved: 0,
        };
        let h: OtHandle = .{};
        checkStatus(bridge.markdownCreate(context.raw, opts, &h))?;
        return OtMarkdown{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn setOptions(*_, flags: u32, syntax_style: OtHandle?): OtMarkdownResult ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let opts: sys.ot_markdown_options = .{
            struct_size: @sizeOf(sys.ot_markdown_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            flags: flags,
            source_byte_limit: 0,
            syntax_style: syntax_style ?? .{},
            hook_filter_byte_count: 0,
            reserved: 0,
        };
        let res: OtMarkdownResult = .{};
        checkStatus(bridge.markdownSetOptions(_.context_raw, _.handle, opts, &res))?;
        return res;
    }

    pub fn append(*_, chunk: []const u8): OtMarkdownResult ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let res: OtMarkdownResult = .{};
        checkStatus(bridge.markdownAppend(_.context_raw, _.handle, chunk, &res))?;
        return res;
    }

    pub fn set(*_, content: []const u8): OtMarkdownResult ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let res: OtMarkdownResult = .{};
        checkStatus(bridge.markdownSet(_.context_raw, _.handle, content, &res))?;
        return res;
    }

    pub fn finish(*_): OtMarkdownResult ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let res: OtMarkdownResult = .{};
        checkStatus(bridge.markdownFinish(_.context_raw, _.handle, &res))?;
        return res;
    }

    pub fn getSource(alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out = OwnedBytes.init(alloc);
        checkStatus(bridge.markdownGetSourceCopy(_.context_raw, _.handle, &out))?;
        return OtBytes{ inner: move out };
    }

    pub fn readChanges(*_, alloc: std.mem.Allocator): OtList<OtMarkdownBlock> ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]OtMarkdownBlock = undefined;
        checkStatus(bridge.markdownReadChanges(_.context_raw, _.handle, empty[0..], &count))?;
        let out = ManagedVec<OtMarkdownBlock>.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.markdownReadChanges(_.context_raw, _.handle, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtList<OtMarkdownBlock>{ inner: move out };
    }

    pub fn readBlockSource(alloc: std.mem.Allocator, block_index: u32): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.markdownReadSource(_.context_raw, _.handle, block_index, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.markdownReadSource(_.context_raw, _.handle, block_index, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn readLeaf(alloc: std.mem.Allocator, block_index: u32): OtMarkdownLeaf ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let byte_count: u32 = 0;
        let chunk_count: u32 = 0;
        let url_count: u32 = 0;
        let empty_u8: [0]u8 = undefined;
        let empty_chunks: [0]OtStyledTextChunk = undefined;
        let empty_spans: [0]u32 = undefined;
        checkStatus(bridge.markdownReadLeaf(
            _.context_raw,
            _.handle,
            block_index,
            empty_u8[0..],
            &byte_count,
            empty_chunks[0..],
            empty_spans[0..],
            &chunk_count,
            empty_u8[0..],
            &url_count
        ))?;

        let out_bytes = OwnedBytes.init(alloc);
        let out_chunks = ManagedVec<OtStyledTextChunk>.init(alloc);
        let out_spans = ManagedVec<u32>.init(alloc);
        let out_urls = OwnedBytes.init(alloc);

        if (byte_count > 0) out_bytes.reserve(byte_count as usize) catch return OtError.OutOfMemory;
        if (chunk_count > 0) {
            out_chunks.reserve(chunk_count as usize) catch return OtError.OutOfMemory;
            out_spans.reserve(chunk_count as usize) catch return OtError.OutOfMemory;
        }
        if (url_count > 0) out_urls.reserve(url_count as usize) catch return OtError.OutOfMemory;

        let got_bytes: u32 = 0;
        let got_chunks: u32 = 0;
        let got_urls: u32 = 0;
        const b_slice = if (byte_count > 0) out_bytes.buf[0..byte_count as usize] else empty_u8[0..];
        const c_slice = if (chunk_count > 0) out_chunks.buf[0..chunk_count as usize] else empty_chunks[0..];
        const s_slice = if (chunk_count > 0) out_spans.buf[0..chunk_count as usize] else empty_spans[0..];
        const u_slice = if (url_count > 0) out_urls.buf[0..url_count as usize] else empty_u8[0..];

        checkStatus(bridge.markdownReadLeaf(
            _.context_raw,
            _.handle,
            block_index,
            b_slice,
            &got_bytes,
            c_slice,
            s_slice,
            &got_chunks,
            u_slice,
            &got_urls
        ))?;

        if (got_bytes > 0) {
            out_bytes.len = got_bytes as usize;
            out_bytes.items = out_bytes.buf[0..out_bytes.len];
        }
        if (got_chunks > 0) {
            out_chunks.len = got_chunks as usize;
            out_chunks.items = out_chunks.buf[0..out_chunks.len];
            out_spans.len = got_chunks as usize;
            out_spans.items = out_spans.buf[0..out_spans.len];
        }
        if (got_urls > 0) {
            out_urls.len = got_urls as usize;
            out_urls.items = out_urls.buf[0..out_urls.len];
        }

        return OtMarkdownLeaf{
            bytes: move out_bytes,
            chunks: move out_chunks,
            spans: move out_spans,
            urls: move out_urls,
        };
    }

    pub fn bind(*_, block_index: u32, text_node: OtSceneNode): void ! OtError {
        if (!_.alive || !text_node.alive) return OtError.NotAlive;
        checkStatus(bridge.markdownBind(_.context_raw, _.handle, block_index, text_node.handle))?;
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.markdownDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}
