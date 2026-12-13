// packages/rocksdb/src/stats_report.cp — RocksDB Statistics & PerfContext Report Formatters & Telemetry Aggregators

const std = @import("std");
import { Statistics, Ticker, Histogram, HistogramData, TICKER_COUNT, HISTOGRAM_COUNT, tickerToString, histogramToString } from "./statistics.cp";
import { PerfContext, PerfMetric, PERF_METRIC_COUNT, perfMetricName, MemoryUsageStats } from "./properties_perf.cp";
import { DB } from "./db.cp";

pub struct CacheStatsSummary {
    pub total_hits: u64;
    pub total_misses: u64;
    pub data_hits: u64;
    pub data_misses: u64;
    pub index_hits: u64;
    pub index_misses: u64;
    pub filter_hits: u64;
    pub filter_misses: u64;

    pub static fn fromStats(s: Statistics): CacheStatsSummary {
        return CacheStatsSummary {
            total_hits: s.getTickerCount(Ticker.BlockCacheHit),
            total_misses: s.getTickerCount(Ticker.BlockCacheMiss),
            data_hits: s.getTickerCount(Ticker.BlockCacheDataHit),
            data_misses: s.getTickerCount(Ticker.BlockCacheDataMiss),
            index_hits: s.getTickerCount(Ticker.BlockCacheIndexHit),
            index_misses: s.getTickerCount(Ticker.BlockCacheIndexMiss),
            filter_hits: s.getTickerCount(Ticker.BlockCacheFilterHit),
            filter_misses: s.getTickerCount(Ticker.BlockCacheFilterMiss),
        };
    }

    pub fn hitRatio(): f64 {
        let tot = _.total_hits + _.total_misses;
        if (tot == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.total_hits)) / @as(f64, @floatFromInt(tot));
    }
}

pub struct IoStatsSummary {
    pub bytes_written: u64;
    pub bytes_read: u64;
    pub keys_written: u64;
    pub keys_read: u64;
    pub keys_updated: u64;
    pub flush_write_bytes: u64;
    pub compact_read_bytes: u64;
    pub compact_write_bytes: u64;

    pub static fn fromStats(s: Statistics): IoStatsSummary {
        return IoStatsSummary {
            bytes_written: s.getTickerCount(Ticker.BytesWritten),
            bytes_read: s.getTickerCount(Ticker.BytesRead),
            keys_written: s.getTickerCount(Ticker.NumberKeysWritten),
            keys_read: s.getTickerCount(Ticker.NumberKeysRead),
            keys_updated: s.getTickerCount(Ticker.NumberKeysUpdated),
            flush_write_bytes: s.getTickerCount(Ticker.FlushWriteBytes),
            compact_read_bytes: s.getTickerCount(Ticker.CompactReadBytes),
            compact_write_bytes: s.getTickerCount(Ticker.CompactWriteBytes),
        };
    }

    pub fn writeAmplification(): f64 {
        if (_.bytes_written == 0) { return 1.0; }
        return @as(f64, @floatFromInt(_.bytes_written + _.flush_write_bytes + _.compact_write_bytes)) / @as(f64, @floatFromInt(_.bytes_written));
    }
}

pub fn formatDbSummary(db: *DB, out_buf: []u8): usize {
    let io = IoStatsSummary.fromStats(db.stats);
    let mem = db.getMemoryUsage();
    let slice = std.fmt.bufPrint(out_buf, "RocksDB[{s}] seq={d} cfs={d} keys_written={d} keys_read={d} mem_bytes={d}", .{ db.path(), db.latestSequenceNumber(), db.cf_count, io.keys_written, io.keys_read, mem.totalBytes() }) catch return 0;
    return slice.len;
}

pub fn formatHistogramSummary(h: Histogram, data: HistogramData, out_buf: []u8): usize {
    let slice = std.fmt.bufPrint(out_buf, "{s}: count={d} sum={d} min={d:.2} avg={d:.2} p95={d:.2} p99={d:.2} max={d:.2}", .{ histogramToString(h), data.count(), data.sum(), data.min(), data.average(), data.p95(), data.p99(), data.max() }) catch return 0;
    return slice.len;
}

pub fn countActiveTickers(s: Statistics): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < TICKER_COUNT) {
        if (s.tickers[i] > 0) { c += 1; }
        i += 1;
    }
    return c;
}

pub fn countActiveHistograms(s: Statistics): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < HISTOGRAM_COUNT) {
        if (s.histograms[i].count_val > 0) { c += 1; }
        i += 1;
    }
    return c;
}
