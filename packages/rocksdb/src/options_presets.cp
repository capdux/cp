// packages/rocksdb/src/options_presets.cp — RocksDB Workload Profiles, INI Options Parser & Option Catalog

const std = @import("std");
import { Options } from "./options_db.cp";
import { DBCompressionType, DBCompactionStyle, DBRecoveryMode } from "./options_types.cp";

pub enum WorkloadProfile {
    Default,
    PointLookupHeavy,
    WriteHeavyUniversal,
    TimeSeriesFifo,
    BulkLoad,
    LowMemoryEmbedded,
    HighDurabilitySync,
}

pub fn optionsForProfile(profile: WorkloadProfile): Options {
    let o = Options.init();
    o.createIfMissing(true);
    switch (profile) {
        WorkloadProfile.Default => {},
        WorkloadProfile.PointLookupHeavy => {
            o.optimizeForPointLookup(256);
            o.setCompressionType(DBCompressionType.Lz4);
            o.setOptimizeFiltersForHits(true);
        },
        WorkloadProfile.WriteHeavyUniversal => {
            o.optimizeUniversalStyleCompaction(256 * 1024 * 1024);
            o.setEnablePipelinedWrite(true);
            o.setCompressionType(DBCompressionType.Lz4);
        },
        WorkloadProfile.TimeSeriesFifo => {
            o.setCompactionStyle(DBCompactionStyle.Fifo);
            o.setCompressionType(DBCompressionType.Zstd);
        },
        WorkloadProfile.BulkLoad => {
            o.prepareForBulkLoad();
            o.setCompressionType(DBCompressionType.None);
        },
        WorkloadProfile.LowMemoryEmbedded => {
            o.setWriteBufferSize(4 * 1024 * 1024);
            o.setMaxWriteBufferNumber(2);
            o.setMaxOpenFiles(64);
            o.setMaxBackgroundJobs(1);
        },
        WorkloadProfile.HighDurabilitySync => {
            o.setUseFsync(true);
            o.setParanoidChecks(true);
            o.setWalRecoveryMode(DBRecoveryMode.AbsoluteConsistency);
        },
    }
    return o;
}

pub fn applyOptionsIni(opts: *Options, ini_text: []const u8): usize {
    let applied: usize = 0;
    let pos: usize = 0;
    while (pos < ini_text.len) {
        let line_start = pos;
        while (pos < ini_text.len && ini_text[pos] != '\n') { pos += 1; }
        let line = std.mem.trim(u8, ini_text[line_start..pos], " \t\r");
        if (pos < ini_text.len) { pos += 1; }
        if (line.len == 0 || line[0] == '#' || line[0] == '[') { continue; }
        if (eq_idx := std.mem.indexOfScalar(u8, line, '=')) {
            let k = std.mem.trim(u8, line[0..eq_idx], " \t");
            let v = std.mem.trim(u8, line[eq_idx + 1..line.len], " \t");
            if (opts.setOptionByName(k, v)) { applied += 1; }
        }
    }
    return applied;
}
