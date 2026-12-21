// packages/nodemailer/src/ical_builder.cp
// RFC 5545 iCalendar (VCALENDAR / VEVENT) builder & 75-octet content line
// folder for Nodemailer `icalEvent` attachments.

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const IcalMethod = enum(u8) {
    PUBLISH = 0,
    REQUEST = 1,
    REPLY = 2,
    CANCEL = 3,

    pub fn toString(): []const u8 {
        return switch (_) {
            .PUBLISH => "PUBLISH",
            .REQUEST => "REQUEST",
            .REPLY => "REPLY",
            .CANCEL => "CANCEL",
        };
    }
};

pub const IcalAttendee = struct {
    name: []const u8 = "",
    email: []const u8,
    role: []const u8 = "REQ-PARTICIPANT",
    rsvp: bool = true,
};

pub const IcalEventSpec = struct {
    uid: []const u8,
    method: IcalMethod = .REQUEST,
    dtstamp: []const u8,
    dtstart: []const u8,
    dtend: []const u8,
    summary: []const u8,
    description: ([]const u8)? = null,
    location: ([]const u8)? = null,
    organizer_name: ([]const u8)? = null,
    organizer_email: ([]const u8)? = null,
    attendees: []const IcalAttendee = &.{},
    prodid: []const u8 = "-//Nodemailer CP//Calendar//EN",
    sequence: u32 = 0,
};

/// Escape RFC 5545 TEXT property characters (`\`, `;`, `,`, newline).
pub fn escapeIcalText(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of input) {
        if (c == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (c == ';') {
            try out.appendSlice(alloc, "\\;");
        } else if (c == ',') {
            try out.appendSlice(alloc, "\\,");
        } else if (c == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (c == '\r') {
            // skip CR
        } else {
            try out.append(alloc, c);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Fold a single RFC 5545 content line at 75 octets with CRLF + single space.
pub fn foldIcalLine(alloc: std.mem.Allocator, line: []const u8): ![]u8 {
    if (line.len <= 75) return try unsafe { alloc.dupe(u8, line) };
    let out = OwnedBytes.init(alloc);
    let pos: usize = 0;
    let limit: usize = 75;
    while (pos < line.len) {
        if (pos > 0) {
            try out.appendSlice("\r\n ");
            limit = 74;
        }
        const end = @min(pos + limit, line.len);
        try out.appendSlice(line[pos..end]);
        pos = end;
    }
    return try out.toOwnedSlice();
}

fn appendFoldedProp(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prop_line: []const u8): !void {
    const folded = try foldIcalLine(alloc, prop_line);
    defer { unsafe { alloc.free(folded); } }
    try out.appendSlice(alloc, folded);
    try out.appendSlice(alloc, "\r\n");
}

pub fn buildIcalendar(alloc: std.mem.Allocator, spec: IcalEventSpec): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "BEGIN:VCALENDAR\r\n");
    try out.appendSlice(alloc, "VERSION:2.0\r\n");

    let line = OwnedBytes.init(alloc);

    try line.appendSlice("PRODID:");
    try line.appendSlice(spec.prodid);
    try appendFoldedProp(alloc, &out, line.items);

    line.clearRetainingCapacity();
    try line.appendSlice("METHOD:");
    try line.appendSlice(spec.method.toString());
    try appendFoldedProp(alloc, &out, line.items);

    try out.appendSlice(alloc, "BEGIN:VEVENT\r\n");

    line.clearRetainingCapacity();
    try line.appendSlice("UID:");
    try line.appendSlice(spec.uid);
    try appendFoldedProp(alloc, &out, line.items);

    line.clearRetainingCapacity();
    try line.appendSlice("DTSTAMP:");
    try line.appendSlice(spec.dtstamp);
    try appendFoldedProp(alloc, &out, line.items);

    line.clearRetainingCapacity();
    try line.appendSlice("DTSTART:");
    try line.appendSlice(spec.dtstart);
    try appendFoldedProp(alloc, &out, line.items);

    line.clearRetainingCapacity();
    try line.appendSlice("DTEND:");
    try line.appendSlice(spec.dtend);
    try appendFoldedProp(alloc, &out, line.items);

    const esc_sum = try escapeIcalText(alloc, spec.summary);
    defer { unsafe { alloc.free(esc_sum); } }
    line.clearRetainingCapacity();
    try line.appendSlice("SUMMARY:");
    try line.appendSlice(esc_sum);
    try appendFoldedProp(alloc, &out, line.items);

    if (desc := spec.description) {
        const esc_desc = try escapeIcalText(alloc, desc);
        defer { unsafe { alloc.free(esc_desc); } }
        line.clearRetainingCapacity();
        try line.appendSlice("DESCRIPTION:");
        try line.appendSlice(esc_desc);
        try appendFoldedProp(alloc, &out, line.items);
    }

    if (loc := spec.location) {
        const esc_loc = try escapeIcalText(alloc, loc);
        defer { unsafe { alloc.free(esc_loc); } }
        line.clearRetainingCapacity();
        try line.appendSlice("LOCATION:");
        try line.appendSlice(esc_loc);
        try appendFoldedProp(alloc, &out, line.items);
    }

    if (org_email := spec.organizer_email) {
        line.clearRetainingCapacity();
        try line.appendSlice("ORGANIZER");
        if (oname := spec.organizer_name) {
            try line.appendSlice(";CN=\"");
            try line.appendSlice(oname);
            try line.appendByte('"');
        }
        try line.appendSlice(":mailto:");
        try line.appendSlice(org_email);
        try appendFoldedProp(alloc, &out, line.items);
    }

    for (att of spec.attendees) {
        line.clearRetainingCapacity();
        try line.appendSlice("ATTENDEE;ROLE=");
        try line.appendSlice(att.role);
        if (att.rsvp) try line.appendSlice(";RSVP=TRUE");
        if (att.name.len > 0) {
            try line.appendSlice(";CN=\"");
            try line.appendSlice(att.name);
            try line.appendByte('"');
        }
        try line.appendSlice(":mailto:");
        try line.appendSlice(att.email);
        try appendFoldedProp(alloc, &out, line.items);
    }

    let sbuf: [32]u8 = undefined;
    const seq_line = std.fmt.bufPrint(&sbuf, "SEQUENCE:{d}\r\n", .{spec.sequence}) catch "SEQUENCE:0\r\n";
    try out.appendSlice(alloc, seq_line);

    try out.appendSlice(alloc, "END:VEVENT\r\n");
    try out.appendSlice(alloc, "END:VCALENDAR\r\n");
    return try out.toOwnedSlice(alloc);
}
