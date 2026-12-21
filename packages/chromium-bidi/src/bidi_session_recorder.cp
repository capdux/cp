// packages/chromium-bidi/src/bidi_session_recorder.cp
// WebDriver BiDi & CDP protocol session transcript recorder and JSONL exporter (`src/utils/log.js`).

const std = @import("std");
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Direction of a recorded protocol message.
pub enum TranscriptDirection {
    BidiRecv = 0,
    BidiSend = 1,
    CdpSend = 2,
    CdpRecv = 3,
}

pub fn directionStr(d: TranscriptDirection): string {
    return switch (d) {
        TranscriptDirection.BidiRecv => "bidi:RECV",
        TranscriptDirection.BidiSend => "bidi:SEND",
        TranscriptDirection.CdpSend => "cdp:SEND",
        TranscriptDirection.CdpRecv => "cdp:RECV",
    };
}

/// Single recorded protocol transcript entry.
pub struct TranscriptRecord {
    pub seq: u64 = 0;
    pub timestampMs: u64 = 0;
    pub direction: TranscriptDirection = TranscriptDirection.BidiRecv;
    pub method: string = "";
    pub payload: string = "";
}

/// Bounded ring-buffer protocol transcript recorder for debugging BiDi <-> CDP exchanges.
pub struct SessionTranscriptRecorder {
    pub records: std.ArrayListUnmanaged(TranscriptRecord);
    pub maxRecords: usize;
    pub nextSeq: u64;
    pub enabled: bool;

    pub static fn init(maxRecords: usize, enabled: bool): SessionTranscriptRecorder {
        return SessionTranscriptRecorder{
            records: .empty,
            maxRecords: if (maxRecords > 0) maxRecords else 1000,
            nextSeq: 1,
            enabled: enabled,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
    }

    pub fn record(*_, alloc: std.mem.Allocator, dir: TranscriptDirection, method: string, payload: string, nowMs: u64): void! {
        if (!_.enabled) return;
        if (_.records.items.len >= _.maxRecords) {
            * = _.records.orderedRemove(0);
        }
        const seq = _.nextSeq;
        _.nextSeq += 1;
        try _.records.append(alloc, TranscriptRecord{
            seq: seq,
            timestampMs: nowMs,
            direction: dir,
            method: method,
            payload: payload,
        });
    }

    pub fn countByDirection(dir: TranscriptDirection): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (_.records.items[i].direction == dir) cnt += 1;
            i += 1;
        }
        return cnt;
    }

    /// Export all recorded entries as newline-delimited JSON (JSONL).
    pub fn exportJsonl(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.records.items.len) {
            const r = _.records.items[i];
            const head = try std.fmt.allocPrint(alloc, "{{\"seq\":{d},\"ts\":{d},\"dir\":\"{s}\",\"method\":", .{ r.seq, r.timestampMs, directionStr(r.direction) });
            defer { unsafe { alloc.free(head); } }
            try out.appendSlice(alloc, head);
            try appendJsonQuoted(alloc, &out, r.method);
            try out.appendSlice(alloc, "}\n");
            i += 1;
        }
        return out.toOwnedSlice(alloc);
    }
}
