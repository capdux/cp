// Tests for fast-chemail (crates.io/fast_chemail@0.9.6)
const std = @import("std");
import { test, expect } from "cap:test";
import { AsciiError } from "ascii-utils";
import {
    MAX_LOCAL_PART,
    MAX_DOMAIN_PART,
    MAX_LABEL,
    ParseError,
    isValidEmail,
    parseEmail,
    is_valid_email,
    parse_email,
} from "fast-chemail";

test("fast-chemail: valid email addresses", () => {
    expect(isValidEmail("user@example.com")).toBe(true);
    expect(is_valid_email("first.last+tag_1@sub-domain.example.co.uk")).toBe(true);
    expect(isValidEmail("a!#$%&'*+-/=?^_`{|}~@123.456")).toBe(true);
    expect(parseEmail("simple@domain.org") == null).toBe(true);
});

test("fast-chemail: structural and character errors", () => {
    expect(parseEmail("@example.com").?.eql(ParseError.NoLocalPart)).toBe(true);
    expect(parseEmail("user@").?.eql(ParseError.NoDomainPart)).toBe(true);
    expect(parseEmail("user.example.com").?.eql(ParseError.NoSignAt)).toBe(true);
    expect(parseEmail("a@b@example.com").?.eql(ParseError.TooAt)).toBe(true);

    expect(parseEmail(".user@example.com").?.eql(ParseError.LocalStartPeriod)).toBe(true);
    expect(parseEmail("user.@example.com").?.eql(ParseError.LocalEndPeriod)).toBe(true);
    expect(parseEmail("us..er@example.com").?.eql(ParseError.ConsecutivePeriod)).toBe(true);
    expect(parseEmail("us er@example.com").?.eql(ParseError.WrongCharLocal(' '))).toBe(true);

    expect(parseEmail("user@.example.com").?.eql(ParseError.DomainStartPeriod)).toBe(true);
    expect(parseEmail("user@example.com.").?.eql(ParseError.DomainEndPeriod)).toBe(true);
    expect(parseEmail("user@localhost").?.eql(ParseError.NoPeriodDomain)).toBe(true);
    expect(parseEmail("user@ex..ample.com").?.eql(ParseError.ConsecutivePeriod)).toBe(true);
    expect(parseEmail("user@ex_ample.com").?.eql(ParseError.WrongCharDomain('_'))).toBe(true);
    expect(parseEmail("user@-example.com").?.eql(ParseError.WrongStartLabel('-'))).toBe(true);
    expect(parseEmail("user@example-.com").?.eql(ParseError.WrongEndLabel('-'))).toBe(true);

    // Control and non-ASCII characters
    const ctrl = parse_email("us\ner@example.com");
    expect(ctrl != null).toBe(true);
    expect(ctrl.?.eql(ParseError.Ascii(AsciiError.ControlChar(3)))).toBe(true);

    const non_ascii = parseEmail("caf\xC3\xA9@example.com");
    expect(non_ascii != null).toBe(true);
    expect(non_ascii.?.eql(ParseError.Ascii(AsciiError.NonAscii(0x00E9)))).toBe(true);
});

test("fast-chemail: RFC 5321 length limits and Display formatting", () => {
    const alloc = std.testing.allocator;

    let local_ok: [MAX_LOCAL_PART]u8 = undefined;
    @memset(&local_ok, 'a');
    let label_ok: [MAX_LABEL]u8 = undefined;
    @memset(&label_ok, 'x');

    // Exact boundary: 64-byte local + '@' + 63.63.63.63 (255 bytes domain)
    const ok_email = try std.fmt.allocPrint(alloc, "{s}@{s}.{s}.{s}.{s}", .{
        local_ok[0..], label_ok[0..], label_ok[0..], label_ok[0..], label_ok[0..],
    });
    defer alloc.free(ok_email);
    expect(ok_email.len == MAX_LOCAL_PART + 1 + MAX_DOMAIN_PART).toBe(true);
    expect(parseEmail(ok_email) == null).toBe(true);

    // Local too long (65)
    const local_err = try std.fmt.allocPrint(alloc, "a{s}@example.com", .{local_ok[0..]});
    defer alloc.free(local_err);
    expect(parseEmail(local_err).?.eql(ParseError.LocalTooLong)).toBe(true);

    // Domain too long (256)
    const domain_err = try std.fmt.allocPrint(alloc, "a@{s}.{s}.{s}.{s}z", .{
        label_ok[0..], label_ok[0..], label_ok[0..], label_ok[0..],
    });
    defer alloc.free(domain_err);
    expect(parseEmail(domain_err).?.eql(ParseError.DomainTooLong)).toBe(true);

    // Label too long (64)
    const label_err = try std.fmt.allocPrint(alloc, "a@{s}x.com", .{label_ok[0..]});
    defer alloc.free(label_err);
    expect(parseEmail(label_err).?.eql(ParseError.LabelTooLong)).toBe(true);

    // Display formatting
    const formatted = try ParseError.WrongCharDomain('_').format(alloc);
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "invalid email address: character not valid in domain part (_)")).toBe(true);
});
