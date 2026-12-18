// Origin: Losslessly ported from `lib/agent/skills.cp` into `@agent/skillSandbox`
// Zero-allocation fixed-pool Skill / Plugin registry, capability/tag Top-K matcher (`matchTopK`),
// deterministic topological dependency resolver, and per-skill concurrency admission (`tryAcquire`/`release`).

/// Sentinel value indicating an unused dependency slot on `SkillDescriptor`.
pub const SKILL_NO_DEP: u32 = 0xFFFFFFFF;

/// Lifecycle status of a registered agent skill or plugin.
pub enum SkillStatus {
    Active,
    Disabled,
    Deprecated,
}

/// Fixed-layout descriptor for a registered agent skill/plugin.
pub struct SkillDescriptor {
    pub id: u32 = 0,
    pub name: string = "",
    pub version: u32 = 1,
    pub capability_mask: u64 = 0,
    pub priority: i32 = 0,
    pub cost_units: u32 = 0,
    pub max_concurrency: u32 = 0,
    pub in_flight: u32 = 0,
    pub tag_hash_0: u64 = 0,
    pub tag_hash_1: u64 = 0,
    pub tag_hash_2: u64 = 0,
    pub dep_0: u32 = SKILL_NO_DEP,
    pub dep_1: u32 = SKILL_NO_DEP,
    pub dep_2: u32 = SKILL_NO_DEP,
    pub dep_3: u32 = SKILL_NO_DEP,
    pub status: SkillStatus = SkillStatus.Active,
    pub occupied: bool = false,
}

/// Query criteria for capability, tag, cost, and concurrency-aware skill matching.
pub struct SkillQuery {
    pub required_caps: u64 = 0,
    pub preferred_caps: u64 = 0,
    pub required_tag_hash: u64 = 0,
    pub max_cost_units: u32 = 0,
    pub require_available_slot: bool = false,
    pub include_deprecated: bool = false,
}

/// Ranked candidate result emitted by `SkillRegistry.matchTopK`.
pub struct SkillMatch {
    pub skill_id: u32 = 0,
    pub slot_index: usize = 0,
    pub score: i64 = 0,
}

/// Aggregate health and utilization snapshot of a `SkillRegistry`.
pub struct SkillRegistryStats {
    pub total_registered: usize = 0,
    pub active_count: usize = 0,
    pub disabled_count: usize = 0,
    pub deprecated_count: usize = 0,
    pub total_in_flight: u64 = 0,
}

// ============================================================================
// Internal Helpers & Public Tag Hash Utility
// ============================================================================

fn strEquals(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

fn popcount64(x: u64): u32 {
    let v = x;
    let c: u32 = 0;
    while (v != 0) {
        v &= (v - 1);
        c += 1;
    }
    return c;
}

fn getDepAt(s: SkillDescriptor, idx: usize): u32 {
    if (idx == 0) return s.dep_0;
    if (idx == 1) return s.dep_1;
    if (idx == 2) return s.dep_2;
    return s.dep_3;
}

fn hasDepId(s: SkillDescriptor, dep_id: u32): bool {
    if (dep_id == SKILL_NO_DEP) {
        return false;
    }
    return s.dep_0 == dep_id || s.dep_1 == dep_id || s.dep_2 == dep_id || s.dep_3 == dep_id;
}

/// Computes a deterministic 64-bit FNV-1a hash for a skill tag (ASCII case-insensitive).
/// Returns `0` for empty tag; guarantees a non-zero hash for non-empty tags.
pub fn skillTagHash(tag: string): u64 {
    if (tag.len == 0) {
        return 0;
    }
    let h: u64 = ((0xcbf29ce4 as u64) << 32) | (0x84222325 as u64);
    let i: usize = 0;
    while (i < tag.len) : (i += 1) {
        let b = tag[i];
        if (b >= 'A' && b <= 'Z') {
            b += 32;
        }
        h = (h ^ (b as u64)) *% 1099511628211;
    }
    if (h == 0) {
        return 1;
    }
    return h;
}

// ============================================================================
// Public SkillRegistry
// ============================================================================

/// Zero-allocation fixed-pool Skill / Plugin registry, capability matcher, and dependency resolver.
pub struct SkillRegistry {
    pub slots: *[]SkillDescriptor,

    pub static fn init(slots: *[]SkillDescriptor): SkillRegistry {
        let i: usize = 0;
        while (i < slots.len) : (i += 1) {
            slots[i].occupied = false;
            slots[i].in_flight = 0;
        }
        return SkillRegistry{
            slots: slots,
        };
    }

    fn findSlotById(skill_id: u32): usize? {
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            if (_.slots[i].occupied && _.slots[i].id == skill_id) {
                return i;
            }
        }
        return null;
    }

    fn findSlotByName(name: string): usize? {
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            if (_.slots[i].occupied && strEquals(_.slots[i].name, name)) {
                return i;
            }
        }
        return null;
    }

    pub fn register(*_, desc: SkillDescriptor): usize? {
        if (desc.name.len == 0 || desc.id == SKILL_NO_DEP) {
            return null;
        }
        if (_.findSlotById(desc.id) != null || _.findSlotByName(desc.name) != null) {
            return null;
        }

        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            if (!_.slots[i].occupied) {
                _.slots[i] = SkillDescriptor{
                    id: desc.id,
                    name: desc.name,
                    version: desc.version,
                    capability_mask: desc.capability_mask,
                    priority: desc.priority,
                    cost_units: desc.cost_units,
                    max_concurrency: desc.max_concurrency,
                    in_flight: 0,
                    tag_hash_0: desc.tag_hash_0,
                    tag_hash_1: desc.tag_hash_1,
                    tag_hash_2: desc.tag_hash_2,
                    dep_0: desc.dep_0,
                    dep_1: desc.dep_1,
                    dep_2: desc.dep_2,
                    dep_3: desc.dep_3,
                    status: desc.status,
                    occupied: true,
                };
                return i;
            }
        }
        return null;
    }

    pub fn unregister(*_, skill_id: u32): bool {
        if (idx := _.findSlotById(skill_id)) {
            if (_.slots[idx].in_flight > 0) {
                return false;
            }
            _.slots[idx].occupied = false;
            return true;
        }
        return false;
    }

    pub fn setStatus(*_, skill_id: u32, status: SkillStatus): bool {
        if (idx := _.findSlotById(skill_id)) {
            _.slots[idx].status = status;
            return true;
        }
        return false;
    }

    pub fn enable(*_, skill_id: u32): bool {
        return _.setStatus(skill_id, SkillStatus.Active);
    }

    pub fn disable(*_, skill_id: u32): bool {
        return _.setStatus(skill_id, SkillStatus.Disabled);
    }

    pub fn findById(skill_id: u32): SkillDescriptor? {
        if (idx := _.findSlotById(skill_id)) {
            return _.slots[idx];
        }
        return null;
    }

    pub fn findByName(name: string): SkillDescriptor? {
        if (idx := _.findSlotByName(name)) {
            return _.slots[idx];
        }
        return null;
    }

    pub fn tryAcquire(*_, skill_id: u32): bool {
        if (idx := _.findSlotById(skill_id)) {
            if (_.slots[idx].status == SkillStatus.Disabled) {
                return false;
            }
            const cap_limit = _.slots[idx].max_concurrency;
            if (cap_limit > 0 && _.slots[idx].in_flight >= cap_limit) {
                return false;
            }
            _.slots[idx].in_flight += 1;
            return true;
        }
        return false;
    }

    pub fn release(*_, skill_id: u32): bool {
        if (idx := _.findSlotById(skill_id)) {
            if (_.slots[idx].in_flight == 0) {
                return false;
            }
            _.slots[idx].in_flight -= 1;
            return true;
        }
        return false;
    }

    pub fn matchTopK(query: SkillQuery, out_matches: *[]SkillMatch, top_k: usize): usize {
        const limit: usize = if (top_k < out_matches.len) top_k else out_matches.len;
        if (limit == 0) {
            return 0;
        }

        let count: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            const s = _.slots[i];
            if (!s.occupied) {
                continue;
            }
            if (s.status == SkillStatus.Disabled) {
                continue;
            }
            if (s.status == SkillStatus.Deprecated && !query.include_deprecated) {
                continue;
            }
            if ((s.capability_mask & query.required_caps) != query.required_caps) {
                continue;
            }
            if (query.required_tag_hash != 0) {
                const tag_hit = s.tag_hash_0 == query.required_tag_hash ||
                    s.tag_hash_1 == query.required_tag_hash ||
                    s.tag_hash_2 == query.required_tag_hash;
                if (!tag_hit) {
                    continue;
                }
            }
            if (query.max_cost_units > 0 && s.cost_units > query.max_cost_units) {
                continue;
            }
            if (query.require_available_slot && s.max_concurrency > 0 && s.in_flight >= s.max_concurrency) {
                continue;
            }

            const pref_hits = popcount64(s.capability_mask & query.preferred_caps) as i64;
            const dep_pen: i64 = if (s.status == SkillStatus.Deprecated) 500 else 0;
            const score: i64 = pref_hits * 1000 + (s.priority as i64) * 10 - (s.cost_units as i64) - dep_pen;
            const cand = SkillMatch{
                skill_id: s.id,
                slot_index: i,
                score: score,
            };

            let pos: usize = count;
            if (count < limit) {
                count += 1;
            } else {
                const last = out_matches[limit - 1];
                const better = cand.score > last.score || (cand.score == last.score && cand.skill_id < last.skill_id);
                if (!better) {
                    continue;
                }
                pos = limit - 1;
            }

            while (pos > 0) {
                const prev = out_matches[pos - 1];
                const ahead = cand.score > prev.score || (cand.score == prev.score && cand.skill_id < prev.skill_id);
                if (ahead) {
                    out_matches[pos] = prev;
                    pos -= 1;
                } else {
                    break;
                }
            }
            out_matches[pos] = cand;
        }

        return count;
    }

    pub fn resolveActivationOrder(
        include_disabled: bool,
        out_order: *[]u32,
        indeg_s: *[]u32,
        done_flags_s: *[]usize,
    ): usize? {
        const cap_slots = _.slots.len;
        if (indeg_s.len < cap_slots || done_flags_s.len < cap_slots) {
            return null;
        }

        let participant_count: usize = 0;
        let i: usize = 0;
        while (i < cap_slots) : (i += 1) {
            const s = _.slots[i];
            const active = s.occupied && (include_disabled || s.status != SkillStatus.Disabled);
            indeg_s[i] = 0;
            done_flags_s[i] = if (active) 0 else 2;
            if (active) {
                participant_count += 1;
            }
        }

        if (participant_count > out_order.len) {
            return null;
        }
        if (participant_count == 0) {
            return 0;
        }

        i = 0;
        while (i < cap_slots) : (i += 1) {
            if (done_flags_s[i] != 0) {
                continue;
            }
            const s = _.slots[i];
            let d: usize = 0;
            while (d < 4) : (d += 1) {
                const dep_id = getDepAt(s, d);
                if (dep_id == SKILL_NO_DEP) {
                    continue;
                }
                if (dep_id == s.id) {
                    return null;
                }
                let dup: bool = false;
                let prev_d: usize = 0;
                while (prev_d < d) : (prev_d += 1) {
                    if (getDepAt(s, prev_d) == dep_id) {
                        dup = true;
                        break;
                    }
                }
                if (dup) {
                    continue;
                }

                if (dep_slot := _.findSlotById(dep_id)) {
                    if (done_flags_s[dep_slot] != 0) {
                        return null;
                    }
                    indeg_s[i] += 1;
                } else {
                    return null;
                }
            }
        }

        let emitted: usize = 0;
        while (emitted < participant_count) {
            let best_slot: usize = 0;
            let best_id: u32 = SKILL_NO_DEP;
            let found: bool = false;

            let s_idx: usize = 0;
            while (s_idx < cap_slots) : (s_idx += 1) {
                if (done_flags_s[s_idx] == 0 && indeg_s[s_idx] == 0) {
                    const sid = _.slots[s_idx].id;
                    if (!found || sid < best_id) {
                        found = true;
                        best_slot = s_idx;
                        best_id = sid;
                    }
                }
            }

            if (!found) {
                return null;
            }

            done_flags_s[best_slot] = 1;
            out_order[emitted] = best_id;
            emitted += 1;

            let u_idx: usize = 0;
            while (u_idx < cap_slots) : (u_idx += 1) {
                if (done_flags_s[u_idx] == 0 && hasDepId(_.slots[u_idx], best_id)) {
                    if (indeg_s[u_idx] > 0) {
                        indeg_s[u_idx] -= 1;
                    }
                }
            }
        }

        return emitted;
    }

    pub fn stats(): SkillRegistryStats {
        let st = SkillRegistryStats{};
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            const s = _.slots[i];
            if (!s.occupied) {
                continue;
            }
            st.total_registered += 1;
            st.total_in_flight += s.in_flight as u64;
            if (s.status == SkillStatus.Active) {
                st.active_count += 1;
            } else if (s.status == SkillStatus.Disabled) {
                st.disabled_count += 1;
            } else {
                st.deprecated_count += 1;
            }
        }
        return st;
    }
}
