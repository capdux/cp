// HTTP request methods (RFC 7231, RFC 5789, WebDAV, IANA HTTP Method Registry).
// Ported 1:1 from crates.io/http-types@2.12.0 src/method.rs.

const std = @import("std");

/// HTTP request methods as registered in the IANA HTTP Method Registry.
pub enum Method {
    /// RFC 3744, Section 8.1
    Acl,
    /// RFC 3253, Section 12.6
    BaselineControl,
    /// RFC 5842, Section 4
    Bind,
    /// RFC 3253, Section 4.4
    Checkin,
    /// RFC 3253, Section 4.3
    Checkout,
    /// RFC 7231, Section 4.3.6
    Connect,
    /// RFC 4918, Section 9.8
    Copy,
    /// RFC 7231, Section 4.3.5
    Delete,
    /// RFC 7231, Section 4.3.1
    Get,
    /// RFC 7231, Section 4.3.2
    Head,
    /// RFC 3253, Section 8.2
    Label,
    /// RFC 2068, Section 19.6.1.2
    Link,
    /// RFC 4918, Section 9.10
    Lock,
    /// RFC 3253, Section 11.2
    Merge,
    /// RFC 3253, Section 13.5
    MkActivity,
    /// RFC 4791, Section 5.3.1
    MkCalendar,
    /// RFC 4918, Section 9.3
    MkCol,
    /// RFC 4437, Section 6
    MkRedirectRef,
    /// RFC 3253, Section 6.3
    MkWorkspace,
    /// RFC 4918, Section 9.9
    Move,
    /// RFC 7231, Section 4.3.7
    Options,
    /// RFC 3648, Section 7
    OrderPatch,
    /// RFC 5789, Section 2
    Patch,
    /// RFC 7231, Section 4.3.3
    Post,
    /// RFC 7540, Section 3.5
    Pri,
    /// RFC 4918, Section 9.1
    PropFind,
    /// RFC 4918, Section 9.2
    PropPatch,
    /// RFC 7231, Section 4.3.4
    Put,
    /// RFC 5842, Section 6
    Rebind,
    /// RFC 3253, Section 3.6
    Report,
    /// RFC 5323, Section 2
    Search,
    /// RFC 7231, Section 4.3.8
    Trace,
    /// RFC 5842, Section 5
    Unbind,
    /// RFC 3253, Section 4.5
    Uncheckout,
    /// RFC 2068, Section 19.6.1.3
    Unlink,
    /// RFC 4918, Section 9.11
    Unlock,
    /// RFC 3253, Section 7.1
    Update,
    /// RFC 4437, Section 7
    UpdateRedirectRef,
    /// RFC 3253, Section 3.5
    VersionControl,

    /// Return the canonical uppercase ASCII token for this HTTP method.
    pub fn asStr(): []const u8 {
        switch (_) {
            Method.Acl => return "ACL",
            Method.BaselineControl => return "BASELINE-CONTROL",
            Method.Bind => return "BIND",
            Method.Checkin => return "CHECKIN",
            Method.Checkout => return "CHECKOUT",
            Method.Connect => return "CONNECT",
            Method.Copy => return "COPY",
            Method.Delete => return "DELETE",
            Method.Get => return "GET",
            Method.Head => return "HEAD",
            Method.Label => return "LABEL",
            Method.Link => return "LINK",
            Method.Lock => return "LOCK",
            Method.Merge => return "MERGE",
            Method.MkActivity => return "MKACTIVITY",
            Method.MkCalendar => return "MKCALENDAR",
            Method.MkCol => return "MKCOL",
            Method.MkRedirectRef => return "MKREDIRECTREF",
            Method.MkWorkspace => return "MKWORKSPACE",
            Method.Move => return "MOVE",
            Method.Options => return "OPTIONS",
            Method.OrderPatch => return "ORDERPATCH",
            Method.Patch => return "PATCH",
            Method.Post => return "POST",
            Method.Pri => return "PRI",
            Method.PropFind => return "PROPFIND",
            Method.PropPatch => return "PROPPATCH",
            Method.Put => return "PUT",
            Method.Rebind => return "REBIND",
            Method.Report => return "REPORT",
            Method.Search => return "SEARCH",
            Method.Trace => return "TRACE",
            Method.Unbind => return "UNBIND",
            Method.Uncheckout => return "UNCHECKOUT",
            Method.Unlink => return "UNLINK",
            Method.Unlock => return "UNLOCK",
            Method.Update => return "UPDATE",
            Method.UpdateRedirectRef => return "UPDATEREDIRECTREF",
            Method.VersionControl => return "VERSION-CONTROL",
        }
    }

    /// Parse an HTTP method string (exact uppercase per RFC 7231) into a `Method`.
    pub static fn fromStr(s: []const u8): Method? {
        if (std.mem.eql(u8, s, "GET")) return Method.Get;
        if (std.mem.eql(u8, s, "POST")) return Method.Post;
        if (std.mem.eql(u8, s, "PUT")) return Method.Put;
        if (std.mem.eql(u8, s, "DELETE")) return Method.Delete;
        if (std.mem.eql(u8, s, "HEAD")) return Method.Head;
        if (std.mem.eql(u8, s, "OPTIONS")) return Method.Options;
        if (std.mem.eql(u8, s, "PATCH")) return Method.Patch;
        if (std.mem.eql(u8, s, "CONNECT")) return Method.Connect;
        if (std.mem.eql(u8, s, "TRACE")) return Method.Trace;
        if (std.mem.eql(u8, s, "ACL")) return Method.Acl;
        if (std.mem.eql(u8, s, "BASELINE-CONTROL")) return Method.BaselineControl;
        if (std.mem.eql(u8, s, "BIND")) return Method.Bind;
        if (std.mem.eql(u8, s, "CHECKIN")) return Method.Checkin;
        if (std.mem.eql(u8, s, "CHECKOUT")) return Method.Checkout;
        if (std.mem.eql(u8, s, "COPY")) return Method.Copy;
        if (std.mem.eql(u8, s, "LABEL")) return Method.Label;
        if (std.mem.eql(u8, s, "LINK")) return Method.Link;
        if (std.mem.eql(u8, s, "LOCK")) return Method.Lock;
        if (std.mem.eql(u8, s, "MERGE")) return Method.Merge;
        if (std.mem.eql(u8, s, "MKACTIVITY")) return Method.MkActivity;
        if (std.mem.eql(u8, s, "MKCALENDAR")) return Method.MkCalendar;
        if (std.mem.eql(u8, s, "MKCOL")) return Method.MkCol;
        if (std.mem.eql(u8, s, "MKREDIRECTREF")) return Method.MkRedirectRef;
        if (std.mem.eql(u8, s, "MKWORKSPACE")) return Method.MkWorkspace;
        if (std.mem.eql(u8, s, "MOVE")) return Method.Move;
        if (std.mem.eql(u8, s, "ORDERPATCH")) return Method.OrderPatch;
        if (std.mem.eql(u8, s, "PRI")) return Method.Pri;
        if (std.mem.eql(u8, s, "PROPFIND")) return Method.PropFind;
        if (std.mem.eql(u8, s, "PROPPATCH")) return Method.PropPatch;
        if (std.mem.eql(u8, s, "REBIND")) return Method.Rebind;
        if (std.mem.eql(u8, s, "REPORT")) return Method.Report;
        if (std.mem.eql(u8, s, "SEARCH")) return Method.Search;
        if (std.mem.eql(u8, s, "UNBIND")) return Method.Unbind;
        if (std.mem.eql(u8, s, "UNCHECKOUT")) return Method.Uncheckout;
        if (std.mem.eql(u8, s, "UNLINK")) return Method.Unlink;
        if (std.mem.eql(u8, s, "UNLOCK")) return Method.Unlock;
        if (std.mem.eql(u8, s, "UPDATE")) return Method.Update;
        if (std.mem.eql(u8, s, "UPDATEREDIRECTREF")) return Method.UpdateRedirectRef;
        if (std.mem.eql(u8, s, "VERSION-CONTROL")) return Method.VersionControl;
        return null;
    }

    /// Returns `true` if the method is safe (read-only) per RFC 7231 Section 4.2.1.
    pub fn isSafe(): bool {
        switch (_) {
            Method.Get,
            Method.Head,
            Method.Options,
            Method.Trace,
            Method.Pri,
            Method.PropFind,
            Method.Report,
            Method.Search => return true,
            else => return false,
        }
    }

    /// Returns `true` if the method is idempotent per RFC 7231 Section 4.2.2.
    pub fn isIdempotent(): bool {
        if (_.isSafe()) return true;
        switch (_) {
            Method.Put,
            Method.Delete,
            Method.Acl,
            Method.BaselineControl,
            Method.Bind,
            Method.Checkin,
            Method.Checkout,
            Method.Copy,
            Method.Label,
            Method.Link,
            Method.Merge,
            Method.MkActivity,
            Method.MkCalendar,
            Method.MkCol,
            Method.MkRedirectRef,
            Method.MkWorkspace,
            Method.Move,
            Method.OrderPatch,
            Method.PropPatch,
            Method.Rebind,
            Method.Unbind,
            Method.Uncheckout,
            Method.Unlink,
            Method.Unlock,
            Method.Update,
            Method.UpdateRedirectRef,
            Method.VersionControl => return true,
            else => return false,
        }
    }

    /// Returns `true` if responses to this method are cacheable per RFC 7231 Section 4.2.3.
    pub fn isCacheable(): bool {
        switch (_) {
            Method.Get, Method.Head, Method.Post => return true,
            else => return false,
        }
    }

    /// Returns `true` if this method typically carries a request payload body.
    pub fn hasRequestBody(): bool {
        switch (_) {
            Method.Post, Method.Put, Method.Patch, Method.PropFind, Method.PropPatch, Method.Report, Method.Search => return true,
            else => return false,
        }
    }
}

/// Complete array of all 39 registered HTTP methods.
pub const ALL_METHODS: [39]Method = [
    Method.Acl,
    Method.BaselineControl,
    Method.Bind,
    Method.Checkin,
    Method.Checkout,
    Method.Connect,
    Method.Copy,
    Method.Delete,
    Method.Get,
    Method.Head,
    Method.Label,
    Method.Link,
    Method.Lock,
    Method.Merge,
    Method.MkActivity,
    Method.MkCalendar,
    Method.MkCol,
    Method.MkRedirectRef,
    Method.MkWorkspace,
    Method.Move,
    Method.Options,
    Method.OrderPatch,
    Method.Patch,
    Method.Post,
    Method.Pri,
    Method.PropFind,
    Method.PropPatch,
    Method.Put,
    Method.Rebind,
    Method.Report,
    Method.Search,
    Method.Trace,
    Method.Unbind,
    Method.Uncheckout,
    Method.Unlink,
    Method.Unlock,
    Method.Update,
    Method.UpdateRedirectRef,
    Method.VersionControl,
];
