// packages/bon/src/builder_state.cp — Builder field state tracking (IsSet / IsUnset / Set / Unset)
// Ported 1:1 from crates.io/bon@3.10.3 (src/builder_state.rs & src/__/mod.rs)

import { CpVec } from "cap:collections";

/// State of an individual builder member slot.
pub enum MemberState {
    Unset,
    Set,
}

/// Marker representing a member that has been set at least once.
pub struct SetMarker {
    pub name: string;

    pub static fn of(name: string): SetMarker {
        return SetMarker { name: name };
    }

    pub fn isSet(): bool {
        return true;
    }

    pub fn isUnset(): bool {
        return false;
    }
}

/// Marker representing a member that has not been set yet.
pub struct UnsetMarker {
    pub name: string;

    pub static fn of(name: string): UnsetMarker {
        return UnsetMarker { name: name };
    }

    pub fn isSet(): bool {
        return false;
    }

    pub fn isUnset(): bool {
        return true;
    }
}

/// Trait implemented by builder member state markers indicating the member is set.
pub trait IsSet {
    fn isSet(): bool;
}

/// Trait implemented by builder member state markers indicating the member is unset.
pub trait IsUnset {
    fn isUnset(): bool;
}

impl IsSet for SetMarker {
    fn isSet(): bool {
        return true;
    }
}

impl IsUnset for UnsetMarker {
    fn isUnset(): bool {
        return true;
    }
}

/// Metadata and runtime state for a single builder member.
pub struct BuilderMember {
    pub name: string;
    pub required: bool;
    pub overwritable: bool;
    pub state: MemberState;
    pub set_count: usize;
    pub default_value: string;
    pub value: string;

    pub static fn requiredMember(name: string): BuilderMember {
        return BuilderMember {
            name: name,
            required: true,
            overwritable: false,
            state: MemberState.Unset,
            set_count: 0,
            default_value: "",
            value: "",
        };
    }

    pub static fn optionalMember(name: string, default_value: string): BuilderMember {
        return BuilderMember {
            name: name,
            required: false,
            overwritable: false,
            state: MemberState.Unset,
            set_count: 0,
            default_value: default_value,
            value: default_value,
        };
    }

    pub fn isSet(): bool {
        return _.state == MemberState.Set;
    }

    pub fn isUnset(): bool {
        return _.state == MemberState.Unset;
    }

    pub fn resolvedValue(): string {
        if (_.state == MemberState.Set) {
            return _.value;
        }
        return _.default_value;
    }
}

/// Runtime builder state machine enforcing bon's IsSet / IsUnset / overwritable invariants.
pub struct BuilderState {
    pub builder_name: string;
    pub members: CpVec<BuilderMember>;

    pub static fn new(builder_name: string): BuilderState {
        return BuilderState {
            builder_name: builder_name,
            members: CpVec<BuilderMember>.new(),
        };
    }

    pub fn deinit(*_) {
        _.members.deinit();
    }

    pub fn addRequired(*_, name: string) {
        _.members.push(BuilderMember.requiredMember(name));
    }

    pub fn addOptional(*_, name: string, default_value: string) {
        _.members.push(BuilderMember.optionalMember(name, default_value));
    }

    pub fn setOverwritable(*_, name: string, allow: bool): bool {
        let i: usize = 0;
        while (i < _.members.len) {
            if (_.members.data[i].name == name) {
                _.members.data[i].overwritable = allow;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn findIndex(name: string): usize? {
        let i: usize = 0;
        while (i < _.members.len) {
            if (_.members.data[i].name == name) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn isMemberSet(name: string): bool {
        if (i := _.findIndex(name)) {
            return _.members.data[i].isSet();
        }
        return false;
    }

    pub fn isMemberUnset(name: string): bool {
        if (i := _.findIndex(name)) {
            return _.members.data[i].isUnset();
        }
        return true;
    }

    pub fn setMember(*_, name: string, value: string): i32 {
        // Returns: 0 = ok, -1 = unknown member, -2 = already set (not overwritable)
        if (i := _.findIndex(name)) {
            if (_.members.data[i].isSet() && !_.members.data[i].overwritable) {
                return -2;
            }
            _.members.data[i].value = value;
            _.members.data[i].state = MemberState.Set;
            _.members.data[i].set_count += 1;
            return 0;
        }
        return -1;
    }

    pub fn getValue(name: string): string? {
        if (i := _.findIndex(name)) {
            return _.members.data[i].resolvedValue();
        }
        return null;
    }

    pub fn missingRequiredCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.members.len) {
            if (_.members.data[i].required && _.members.data[i].isUnset()) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn isComplete(): bool {
        return _.missingRequiredCount() == 0;
    }
}
