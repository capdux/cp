// Source: cp/lib/bm25/bm25.cp (Okapi BM25 Inverted Index & Phrase Search)
const std = @import("std");
import { ManagedVec, ManagedStringMap, ManagedAutoMap } from "cap:col";
import { TokenizerConfig, tokenizeTerms, freeTerms, lowercaseTerm } from "./bm25Tokenizer.cp";

pub const Bm25Error = error {
    InvalidConfig,
    OutOfMemory,
};

pub struct Bm25Config {
    k1: f64 = 1.2,
    b: f64 = 0.75,
    tokenizer: TokenizerConfig = TokenizerConfig{},
}

pub struct Posting {
    doc_id: u64,
    tf: u32,
    positions: []u32,
}

pub struct Bm25Hit {
    doc_id: u64,
    score: f64,
}

fn hitLessThan(_: void, a: Bm25Hit, b: Bm25Hit): bool {
    if (a.score > b.score) {
        return true;
    }
    if (a.score < b.score) {
        return false;
    }
    return a.doc_id < b.doc_id;
}

pub fn sortAndTruncateHits(alloc: std.mem.Allocator, list: *ManagedVec<Bm25Hit>, top_k: usize): ![]Bm25Hit {
    std.mem.sort(Bm25Hit, list.items, {}, hitLessThan);
    const keep = if (top_k < list.items.len) top_k else list.items.len;
    const out = unsafe { alloc.alloc(Bm25Hit, keep) } catch return error.OutOfMemory;
    if (keep > 0) {
        @memcpy(out, list.items[0..keep]);
    }
    return out;
}

fn containsPosition(positions: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = positions.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (positions[mid] == target) {
            return true;
        }
        if (positions[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

fn findPosting(postings: []const Posting, doc_id: u64): Posting? {
    for (p of postings) {
        if (p.doc_id == doc_id) {
            return p;
        }
    }
    return null;
}

pub struct Bm25Index {
    alloc: std.mem.Allocator,
    config: Bm25Config,
    postings: ManagedStringMap<ManagedVec<Posting> >,
    doc_lengths: ManagedAutoMap<u64, u32>,
    doc_terms: ManagedAutoMap<u64, ManagedVec<[]u8> >,
    total_tokens: u64,

    pub static fn init(alloc: std.mem.Allocator, config: Bm25Config): !Bm25Index {
        if (config.k1 < 0.0 or config.b < 0.0 or config.b > 1.0) {
            return Bm25Error.InvalidConfig;
        }
        return Bm25Index{
            .alloc = alloc,
            .config = config,
            .postings = ManagedStringMap<ManagedVec<Posting> >.init(alloc),
            .doc_lengths = ManagedAutoMap<u64, u32>.init(alloc),
            .doc_terms = ManagedAutoMap<u64, ManagedVec<[]u8> >.init(alloc),
            .total_tokens = 0,
        };
    }

    pub fn deinit(*_) {
        let p_slot: usize = 0;
        while (p_slot < _.postings.slotCount()) : (p_slot += 1) {
            if (!_.postings.isOccupied(p_slot)) continue;
            const vp = _.postings.valuePtrAt(p_slot);
            for (p of vp.items) {
                unsafe { _.alloc.free(p.positions); }
            }
            vp.deinit();
        }
        _.postings.deinit();

        let dt_slot: usize = 0;
        while (dt_slot < _.doc_terms.slotCount()) : (dt_slot += 1) {
            if (!_.doc_terms.isOccupied(dt_slot)) continue;
            const vp = _.doc_terms.valuePtrAt(dt_slot);
            for (t of vp.items) {
                unsafe { _.alloc.free(t); }
            }
            vp.deinit();
        }
        _.doc_terms.deinit();
        _.doc_lengths.deinit();
    }

    pub fn docCount(): usize {
        return _.doc_lengths.count();
    }

    pub fn avgDocLen(): f64 {
        const count = _.doc_lengths.count();
        if (count == 0) {
            return 0.0;
        }
        return @as(f64, @floatFromInt(_.total_tokens)) / @as(f64, @floatFromInt(count));
    }

    pub fn removeDocument(*_, doc_id: u64): bool {
        const dl_opt = _.doc_lengths.get(doc_id);
        if (dl_opt == null) {
            return false;
        }
        const dl = dl_opt.?;
        _.total_tokens -= @as(u64, @intCast(dl));
        * = _.doc_lengths.remove(doc_id);

        if (term_list := _.doc_terms.getPtr(doc_id)) {
            for (term of term_list.items) {
                if (plist := _.postings.getPtr(term)) {
                    let idx: usize = 0;
                    while (idx < plist.items.len) {
                        if (plist.items[idx].doc_id == doc_id) {
                            unsafe { _.alloc.free(plist.items[idx].positions); }
                            * = plist.swapRemove(idx);
                            break;
                        }
                        idx += 1;
                    }
                    if (plist.items.len == 0) {
                        if (removed := _.postings.fetchRemove(term)) {
                            let val = removed;
                            val.deinit();
                        }
                    }
                }
                unsafe { _.alloc.free(term); }
            }
            term_list.deinit();
            * = _.doc_terms.remove(doc_id);
        }
        return true;
    }

    pub fn addDocument(*_, doc_id: u64, text: []const u8): !void {
        if (_.doc_lengths.contains(doc_id)) {
            * = _.removeDocument(doc_id);
        }

        const terms = try tokenizeTerms(_.alloc, text, _.config.tokenizer);
        defer freeTerms(_.alloc, terms);

        const doc_len: u32 = @as(u32, @intCast(terms.len));
        _.doc_lengths.put(doc_id, doc_len) catch return error.OutOfMemory;
        _.total_tokens += @as(u64, @intCast(doc_len));

        let term_pos = ManagedStringMap<ManagedVec<u32> >.init(_.alloc);
        defer {
            let slot: usize = 0;
            while (slot < term_pos.slotCount()) : (slot += 1) {
                if (!term_pos.isOccupied(slot)) continue;
                term_pos.valuePtrAt(slot).deinit();
            }
            term_pos.deinit();
        }

        let pos: usize = 0;
        for (term of terms) {
            if (vp := term_pos.getPtr(term)) {
                vp.push(@as(u32, @intCast(pos))) catch return error.OutOfMemory;
            } else {
                let vec = ManagedVec<u32>.init(_.alloc);
                vec.push(@as(u32, @intCast(pos))) catch {
                    vec.deinit();
                    return error.OutOfMemory;
                };
                term_pos.put(term, vec) catch {
                    vec.deinit();
                    return error.OutOfMemory;
                };
            }
            pos += 1;
        }

        let doc_term_list = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            for (t of doc_term_list.items) {
                unsafe { _.alloc.free(t); }
            }
            doc_term_list.deinit();
        }

        let slot: usize = 0;
        while (slot < term_pos.slotCount()) : (slot += 1) {
            if (!term_pos.isOccupied(slot)) continue;
            const term = term_pos.keyAt(slot);
            const vp = term_pos.valuePtrAt(slot);
            const pos_slice = unsafe { _.alloc.alloc(u32, vp.len) } catch return error.OutOfMemory;
            if (vp.len > 0) {
                @memcpy(pos_slice, vp.items);
            }
            const tf: u32 = @as(u32, @intCast(pos_slice.len));

            const posting = Posting{
                .doc_id = doc_id,
                .tf = tf,
                .positions = pos_slice,
            };

            if (plist := _.postings.getPtr(term)) {
                plist.push(posting) catch {
                    unsafe { _.alloc.free(pos_slice); }
                    return error.OutOfMemory;
                };
            } else {
                let new_plist = ManagedVec<Posting>.init(_.alloc);
                new_plist.push(posting) catch {
                    unsafe { _.alloc.free(pos_slice); }
                    new_plist.deinit();
                    return error.OutOfMemory;
                };
                _.postings.put(term, new_plist) catch {
                    unsafe { _.alloc.free(pos_slice); }
                    new_plist.deinit();
                    return error.OutOfMemory;
                };
            }

            const dt_copy = unsafe { _.alloc.dupe(u8, term) } catch return error.OutOfMemory;
            doc_term_list.push(dt_copy) catch {
                unsafe { _.alloc.free(dt_copy); }
                return error.OutOfMemory;
            };
        }

        _.doc_terms.put(doc_id, doc_term_list) catch return error.OutOfMemory;
    }

    fn computeIdf(df_usize: usize): f64 {
        const n = @as(f64, @floatFromInt(_.doc_lengths.count()));
        const df = @as(f64, @floatFromInt(df_usize));
        return @log((n - df + 0.5) / (df + 0.5) + 1.0);
    }

    fn bm25TermScore(idf: f64, tf_u32: u32, dl_u32: u32, avgdl: f64): f64 {
        if (avgdl <= 0.0) {
            return 0.0;
        }
        const tf = @as(f64, @floatFromInt(tf_u32));
        const dl = @as(f64, @floatFromInt(dl_u32));
        const k1 = _.config.k1;
        const b = _.config.b;
        const denom = tf + k1 * (1.0 - b + b * dl / avgdl);
        if (denom <= 0.0) {
            return 0.0;
        }
        return idf * (tf * (k1 + 1.0)) / denom;
    }

    pub fn search(alloc: std.mem.Allocator, query: []const u8, top_k: usize): ![]Bm25Hit {
        if (top_k == 0 or _.doc_lengths.count() == 0) {
            return unsafe { alloc.alloc(Bm25Hit, 0) } catch return error.OutOfMemory;
        }

        const q_terms = try tokenizeTerms(alloc, query, _.config.tokenizer);
        defer freeTerms(alloc, q_terms);

        if (q_terms.len == 0) {
            return unsafe { alloc.alloc(Bm25Hit, 0) } catch return error.OutOfMemory;
        }

        const avgdl = _.avgDocLen();
        let scores = ManagedAutoMap<u64, f64>.init(alloc);
        defer scores.deinit();

        for (qt of q_terms) {
            if (plist := _.postings.get(qt)) {
                const idf = _.computeIdf(plist.items.len);
                for (posting of plist.items) {
                    const dl = _.doc_lengths.get(posting.doc_id) orelse continue;
                    const s = _.bm25TermScore(idf, posting.tf, dl, avgdl);
                    if (sp := scores.getPtr(posting.doc_id)) {
                        sp.* += s;
                    } else {
                        scores.put(posting.doc_id, s) catch return error.OutOfMemory;
                    }
                }
            }
        }

        let hits = ManagedVec<Bm25Hit>.init(alloc);
        defer hits.deinit();

        let slot: usize = 0;
        while (slot < scores.slotCount()) : (slot += 1) {
            if (!scores.isOccupied(slot)) continue;
            hits.push(Bm25Hit{
                .doc_id = scores.keyAt(slot),
                .score = scores.valueAt(slot),
            }) catch return error.OutOfMemory;
        }

        return sortAndTruncateHits(alloc, &hits, top_k);
    }

    pub fn searchPhrase(alloc: std.mem.Allocator, phrase_terms: []const []const u8, top_k: usize): ![]Bm25Hit {
        if (phrase_terms.len == 0 or top_k == 0 or _.doc_lengths.count() == 0) {
            return unsafe { alloc.alloc(Bm25Hit, 0) } catch return error.OutOfMemory;
        }

        let norm_terms = unsafe { alloc.alloc([]u8, phrase_terms.len) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < built) {
                unsafe { alloc.free(norm_terms[j]); }
                j += 1;
            }
            unsafe { alloc.free(norm_terms); }
        }
        let idx: usize = 0;
        for (raw of phrase_terms) {
            norm_terms[idx] = try lowercaseTerm(alloc, raw, _.config.tokenizer.lowercase);
            built += 1;
            idx += 1;
        }
        defer {
            for (nt of norm_terms) {
                unsafe { alloc.free(nt); }
            }
            unsafe { alloc.free(norm_terms); }
        }

        const first_plist = _.postings.get(norm_terms[0]) orelse {
            return unsafe { alloc.alloc(Bm25Hit, 0) } catch return error.OutOfMemory;
        };

        let idf_sum: f64 = 0.0;
        for (nt of norm_terms) {
            const plist = _.postings.get(nt) orelse {
                return unsafe { alloc.alloc(Bm25Hit, 0) } catch return error.OutOfMemory;
            };
            idf_sum += _.computeIdf(plist.items.len);
        }

        const avgdl = _.avgDocLen();
        let hits = ManagedVec<Bm25Hit>.init(alloc);
        defer hits.deinit();

        for (p0 of first_plist.items) {
            let match_count: u32 = 0;
            for (start_pos of p0.positions) {
                let all_match = true;
                let offset: usize = 1;
                while (offset < norm_terms.len) {
                    const next_plist = _.postings.get(norm_terms[offset]).?;
                    const next_p = findPosting(next_plist.items, p0.doc_id);
                    if (next_p == null) {
                        all_match = false;
                        break;
                    }
                    const target_pos = start_pos + @as(u32, @intCast(offset));
                    if (!containsPosition(next_p.?.positions, target_pos)) {
                        all_match = false;
                        break;
                    }
                    offset += 1;
                }
                if (all_match) {
                    match_count += 1;
                }
            }

            if (match_count > 0) {
                const dl = _.doc_lengths.get(p0.doc_id) orelse continue;
                const score = _.bm25TermScore(idf_sum, match_count, dl, avgdl);
                hits.push(Bm25Hit{
                    .doc_id = p0.doc_id,
                    .score = score,
                }) catch return error.OutOfMemory;
            }
        }

        return sortAndTruncateHits(alloc, &hits, top_k);
    }
}
