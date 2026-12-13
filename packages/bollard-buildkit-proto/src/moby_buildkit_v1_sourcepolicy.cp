// Protobuf & gRPC definitions for `moby.buildkit.v1.sourcepolicy`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.buildkit.v1.sourcepolicy.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_BUILDKIT_V1_SOURCEPOLICY: []const u8 = "moby.buildkit.v1.sourcepolicy";

/// PolicyAction defines the action to take when a source is matched
pub enum SourcePolicyPolicyAction {
    Allow,
    Deny,
    Convert,

    pub static fn default(): SourcePolicyPolicyAction {
        return SourcePolicyPolicyAction.Allow;
    }

    pub fn toI32(): i32 {
        switch (_) {
            SourcePolicyPolicyAction.Allow => return 0,
            SourcePolicyPolicyAction.Deny => return 1,
            SourcePolicyPolicyAction.Convert => return 2,
        }
    }

    pub static fn fromI32(val: i32): SourcePolicyPolicyAction? {
        switch (val) {
            0 => return SourcePolicyPolicyAction.Allow,
            1 => return SourcePolicyPolicyAction.Deny,
            2 => return SourcePolicyPolicyAction.Convert,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            SourcePolicyPolicyAction.Allow => return "Allow",
            SourcePolicyPolicyAction.Deny => return "Deny",
            SourcePolicyPolicyAction.Convert => return "Convert",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// AttrMatch defines the condition to match a source attribute
pub enum SourcePolicyAttrMatch {
    Equal,
    Notequal,
    Matches,

    pub static fn default(): SourcePolicyAttrMatch {
        return SourcePolicyAttrMatch.Equal;
    }

    pub fn toI32(): i32 {
        switch (_) {
            SourcePolicyAttrMatch.Equal => return 0,
            SourcePolicyAttrMatch.Notequal => return 1,
            SourcePolicyAttrMatch.Matches => return 2,
        }
    }

    pub static fn fromI32(val: i32): SourcePolicyAttrMatch? {
        switch (val) {
            0 => return SourcePolicyAttrMatch.Equal,
            1 => return SourcePolicyAttrMatch.Notequal,
            2 => return SourcePolicyAttrMatch.Matches,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            SourcePolicyAttrMatch.Equal => return "Equal",
            SourcePolicyAttrMatch.Notequal => return "Notequal",
            SourcePolicyAttrMatch.Matches => return "Matches",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// Match type is used to determine how a rule source is matched
pub enum SourcePolicyMatchType {
    Wildcard,
    Exact,
    Regex,

    pub static fn default(): SourcePolicyMatchType {
        return SourcePolicyMatchType.Wildcard;
    }

    pub fn toI32(): i32 {
        switch (_) {
            SourcePolicyMatchType.Wildcard => return 0,
            SourcePolicyMatchType.Exact => return 1,
            SourcePolicyMatchType.Regex => return 2,
        }
    }

    pub static fn fromI32(val: i32): SourcePolicyMatchType? {
        switch (val) {
            0 => return SourcePolicyMatchType.Wildcard,
            1 => return SourcePolicyMatchType.Exact,
            2 => return SourcePolicyMatchType.Regex,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            SourcePolicyMatchType.Wildcard => return "Wildcard",
            SourcePolicyMatchType.Exact => return "Exact",
            SourcePolicyMatchType.Regex => return "Regex",
        }
    }
}

/// Rule defines the action(s) to take when a source is matched
pub struct SourcePolicyRule {
    pub action: i32;
    pub selector: ([]const u8)?;
    pub updates: ([]const u8)?;

    pub static fn default(): SourcePolicyRule {
        return SourcePolicyRule{
            .action = 0,
            .selector = null,
            .updates = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.sourcepolicy.Rule";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.action);
        return try w.toOwnedSlice(alloc);
    }
}

/// Update contains updates to the matched build step after rule is applied
pub struct SourcePolicyUpdate {
    pub identifier: []const u8;
    pub attrs: []const ProtoKeyValue;

    pub static fn default(): SourcePolicyUpdate {
        return SourcePolicyUpdate{
            .identifier = "",
            .attrs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.sourcepolicy.Update";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.identifier);
        return try w.toOwnedSlice(alloc);
    }
}

/// Selector identifies a source to match a policy to
pub struct SourcePolicySelector {
    pub identifier: []const u8;
    /// MatchType is the type of match to perform on the source identifier
    pub match_type: i32;
    pub constraints: []const []const u8;

    pub static fn default(): SourcePolicySelector {
        return SourcePolicySelector{
            .identifier = "",
            .match_type = 0,
            .constraints = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.sourcepolicy.Selector";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.identifier);
        try w.writeInt32Field(alloc, 2, _.match_type);
        return try w.toOwnedSlice(alloc);
    }
}

/// AttrConstraint defines a constraint on a source attribute
pub struct SourcePolicyAttrConstraint {
    pub key: []const u8;
    pub value: []const u8;
    pub condition: i32;

    pub static fn default(): SourcePolicyAttrConstraint {
        return SourcePolicyAttrConstraint{
            .key = "",
            .value = "",
            .condition = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.sourcepolicy.AttrConstraint";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.key);
        try w.writeStringField(alloc, 2, _.value);
        try w.writeInt32Field(alloc, 3, _.condition);
        return try w.toOwnedSlice(alloc);
    }
}

/// Policy is the list of rules the policy engine will perform
pub struct SourcePolicyPolicy {
    /// Currently 1
    pub version: i64;
    pub rules: []const []const u8;

    pub static fn default(): SourcePolicyPolicy {
        return SourcePolicyPolicy{
            .version = 0,
            .rules = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.sourcepolicy.Policy";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.version);
        return try w.toOwnedSlice(alloc);
    }
}

