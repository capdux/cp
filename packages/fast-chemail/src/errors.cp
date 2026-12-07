// Error definitions for email address validation (crates.io/fast_chemail/src/errors.rs).

const std = @import("std");
import { AsciiError } from "ascii-utils";

const MSG_ERR: []const u8 = "invalid email address";

/// Detailed validation failure returned by `parseEmail`.
pub enum ParseError {
    NoLocalPart,
    NoDomainPart,
    NoSignAt,

    TooAt,
    LocalTooLong,
    DomainTooLong,
    LabelTooLong,

    LocalStartPeriod,
    LocalEndPeriod,
    DomainStartPeriod,
    DomainEndPeriod,
    ConsecutivePeriod,
    NoPeriodDomain,

    Ascii(AsciiError),
    WrongCharLocal(u8),
    WrongCharDomain(u8),
    WrongStartLabel(u8),
    WrongEndLabel(u8),

    /// Returns a human-readable description matching upstream `Error::description()`.
    pub fn description(): []const u8 {
        return switch (_) {
            .NoLocalPart => "no local part",
            .NoDomainPart => "no domain part",
            .NoSignAt => "no at sign (@)",

            .TooAt => "wrong number of at sign (@)",
            .LocalTooLong => "the local part has more than 64 characters",
            .DomainTooLong => "the domain part has more than 255 characters",
            .LabelTooLong => "a domain label has more than 63 characters",

            .LocalStartPeriod => "the local part starts with a period",
            .LocalEndPeriod => "the local part ends with a period",
            .DomainStartPeriod => "the domain part starts with a period",
            .DomainEndPeriod => "the domain part ends with a period",
            .ConsecutivePeriod => "appear two or more consecutive periods",
            .NoPeriodDomain => "no period at domain part",

            .Ascii => |err| err.description(),
            .WrongCharLocal => "character not valid in local part",
            .WrongCharDomain => "character not valid in domain part",
            .WrongStartLabel => "character not valid at start of domain label",
            .WrongEndLabel => "character not valid at end of domain label",
        };
    }

    /// Structural equality check between two `ParseError` values.
    pub fn eql(other: ParseError): bool {
        if (std.meta.activeTag(_) != std.meta.activeTag(other)) {
            return false;
        }
        return switch (_) {
            .Ascii => |a| switch (other) {
                .Ascii => |b| a.eql(b),
                else => false,
            },
            .WrongCharLocal => |a| switch (other) {
                .WrongCharLocal => |b| a == b,
                else => false,
            },
            .WrongCharDomain => |a| switch (other) {
                .WrongCharDomain => |b| a == b,
                else => false,
            },
            .WrongStartLabel => |a| switch (other) {
                .WrongStartLabel => |b| a == b,
                else => false,
            },
            .WrongEndLabel => |a| switch (other) {
                .WrongEndLabel => |b| a == b,
                else => false,
            },
            else => true,
        };
    }

    /// Formats the error matching upstream `fmt::Display`.
    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .WrongCharLocal => |ch| try std.fmt.allocPrint(alloc, "{s}: {s} ({c})", .{ MSG_ERR, _.description(), ch }),
            .WrongCharDomain => |ch| try std.fmt.allocPrint(alloc, "{s}: {s} ({c})", .{ MSG_ERR, _.description(), ch }),
            .WrongStartLabel => |ch| try std.fmt.allocPrint(alloc, "{s}: {s} ({c})", .{ MSG_ERR, _.description(), ch }),
            .WrongEndLabel => |ch| try std.fmt.allocPrint(alloc, "{s}: {s} ({c})", .{ MSG_ERR, _.description(), ch }),
            else => try std.fmt.allocPrint(alloc, "{s}: {s}", .{ MSG_ERR, _.description() }),
        };
    }
}
