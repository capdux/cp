// Fault/diagnostic error descriptors mirroring `derive_getters::faultmsg`.

const std = @import("std");

pub const DeriveGettersError = error{
    NotNamedStructUnnamed,
    NotNamedStructEnum,
    NotNamedStructUnion,
    NotNamedStructUnit,
    UnnamedField,
    UnitStruct,
    InnerAttribute,
    EmptyAttribute,
    NoGrouping,
    NonParensGrouping,
    EmptyGrouping,
    TokensFollowSkip,
    TokensFollowCopy,
    TokensFollowNewName,
    InvalidAttribute,
    BotchedDocComment,
    OutOfMemory,
};

pub enum StructIs {
    Unnamed,
    Enum,
    Union,
    Unit,

    pub fn display(): []const u8 {
        return switch (_) {
            .Unnamed => "an unnamed struct",
            .Enum => "an enum",
            .Union => "a union",
            .Unit => "a unit struct",
        };
    }
}

pub enum ProblemKind {
    NotNamedStruct,
    UnnamedField,
    UnitStruct,
    InnerAttribute,
    EmptyAttribute,
    NoGrouping,
    NonParensGrouping,
    EmptyGrouping,
    TokensFollowSkip,
    TokensFollowCopy,
    TokensFollowNewName,
    InvalidAttribute,
    BotchedDocComment,
}

pub struct Problem {
    pub kind: ProblemKind,
    pub struct_is: StructIs?,

    pub static fn notNamedStruct(is_kind: StructIs): Problem {
        return .{ .kind = .NotNamedStruct, .struct_is = is_kind };
    }

    pub static fn simple(kind: ProblemKind): Problem {
        return .{ .kind = kind, .struct_is = null };
    }

    pub fn toError(): DeriveGettersError {
        return switch (_.kind) {
            .NotNamedStruct => switch (_.struct_is orelse .Enum) {
                .Unnamed => DeriveGettersError.NotNamedStructUnnamed,
                .Enum => DeriveGettersError.NotNamedStructEnum,
                .Union => DeriveGettersError.NotNamedStructUnion,
                .Unit => DeriveGettersError.NotNamedStructUnit,
            },
            .UnnamedField => DeriveGettersError.UnnamedField,
            .UnitStruct => DeriveGettersError.UnitStruct,
            .InnerAttribute => DeriveGettersError.InnerAttribute,
            .EmptyAttribute => DeriveGettersError.EmptyAttribute,
            .NoGrouping => DeriveGettersError.NoGrouping,
            .NonParensGrouping => DeriveGettersError.NonParensGrouping,
            .EmptyGrouping => DeriveGettersError.EmptyGrouping,
            .TokensFollowSkip => DeriveGettersError.TokensFollowSkip,
            .TokensFollowCopy => DeriveGettersError.TokensFollowCopy,
            .TokensFollowNewName => DeriveGettersError.TokensFollowNewName,
            .InvalidAttribute => DeriveGettersError.InvalidAttribute,
            .BotchedDocComment => DeriveGettersError.BotchedDocComment,
        };
    }

    pub fn formatMessage(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .NotNamedStruct => std.fmt.allocPrint(
                allocator,
                "type must be a named struct, not {s}",
                .{( _.struct_is orelse .Enum ).display()},
            ),
            .UnnamedField => unsafe { allocator.dupe(u8, "struct fields must be named") },
            .UnitStruct => unsafe { allocator.dupe(u8, "unit struct has nothing to dissolve") },
            .InnerAttribute => unsafe { allocator.dupe(u8, "attribute is an outer not inner attribute") },
            .EmptyAttribute => unsafe { allocator.dupe(u8, "attribute has no tokens") },
            .NoGrouping => unsafe { allocator.dupe(u8, "attribute tokens must be grouped") },
            .NonParensGrouping => unsafe { allocator.dupe(u8, "attribute tokens must be within parenthesis") },
            .EmptyGrouping => unsafe { allocator.dupe(u8, "no attribute tokens within parenthesis grouping") },
            .TokensFollowSkip => unsafe { allocator.dupe(u8, "tokens are not meant to follow skip attribute") },
            .TokensFollowCopy => unsafe { allocator.dupe(u8, "tokens are not meant to follow copy attribute") },
            .TokensFollowNewName => unsafe { allocator.dupe(u8, "no further tokens must follow new name") },
            .InvalidAttribute => unsafe { allocator.dupe(u8, "invalid attribute") },
            .BotchedDocComment => unsafe { allocator.dupe(u8, "Doc comment is botched") },
        };
    }
}
