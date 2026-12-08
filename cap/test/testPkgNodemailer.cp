// cap/test/testPkgNodemailer.cp — Comprehensive tests for nodemailer@10.6.4 package
import {
    version,
    detectMimeType,
    detectExtension,
    mimeTypeTableCount,
    lookupMimeByExtension,
    extensionTableCount,
    lookupWellKnown,
    wellKnownCount,
    ErrorCode,
    classifySmtpReplyCode,
    NodemailerError,
    punycodeEncode,
    punycodeDecode,
    punycodeToASCII,
    punycodeToUnicode,
    qpEncodeAndWrap,
    qpDecode,
    base64EncodeAndWrap,
    base64Decode,
    parseAddresses,
    formatAddress,
    validateEmailAddress,
    encodeMimeWord,
    decodeMimeWords,
    parseHeaderValue,
    buildHeaderValue,
    MimeNode,
    DkimSigner,
    verifyMessageBodyHash,
    parseDkimDnsRecord,
    SmtpConnection,
    buildAuthPlainCommand,
    buildAuthXoauth2Command,
    dotStuffSmtpData,
    extractServerMessageId,
    SmtpPool,
    SmtpTransport,
    JsonTransport,
    StreamTransport,
    SendmailTransport,
    SesTransport,
    XOAuth2Client,
    CookieStore,
    MailComposer,
    Mailer,
    createTransport,
    createTestAccount,
    parseConnectionUrl,
    parseDataUri,
    formatRfc2822Date,
    AuthLoginMachine,
    buildRcptToWithDsn,
    buildBdatCommand,
    buildProxyV1Header,
    parseRawMimePart,
    splitMultipartBody,
    parseHttpResponse,
    parseOAuth2TokenJson,
    normalizeEmailAddress,
    extractUniqueRecipients,
    MailMessage,
    SmtpLoopbackServer,
    buildIcalendar,
    sortMxRecords,
    MxRecord,
    parseSpfRecord,
    parseDmarcRecord,
    domainsAligned,
    parseDsnReport,
    decodeEmailText,
    htmlToPlainText,
    extractCidReferences,
    md4Digest,
    validateMessageHeaders,
    parseReceivedHeader,
    MboxArchive,
    normalizeThreadSubject,
    EmailTemplate,
    TemplateVar,
    auditMailOptions,
    DomainThrottleTable,
} from "nodemailer";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) {
        std.debug.print("ASSERTION FAILED in testPkgNodemailer\n", .{});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    try runTests();
}

fn runTests(): !void {
    let mem_arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer mem_arena.deinit();
    const alloc = mem_arena.allocator();

    assertTrue(std.mem.eql(u8, version, "10.6.4"));

    // 1. MIME tables & well-known SMTP services
    {
        assertTrue(mimeTypeTableCount() > 900);
        assertTrue(extensionTableCount() > 900);
        assertTrue(wellKnownCount() > 40);
        assertTrue(std.mem.eql(u8, detectMimeType("report.pdf"), "application/pdf"));
        assertTrue(std.mem.eql(u8, detectExtension("application/pdf"), "pdf"));
        assertTrue(std.mem.eql(u8, lookupMimeByExtension("png").?, "image/png"));

        const gmail = (try lookupWellKnown(alloc, "Gmail")).?;
        assertTrue(std.mem.eql(u8, gmail.host, "smtp.gmail.com"));
        const by_email = (try lookupWellKnown(alloc, "user@gmail.com")).?;
        assertTrue(std.mem.eql(u8, by_email.host, "smtp.gmail.com"));
    }

    // 2. Punycode, Quoted-Printable, Base64, RFC 2047, RFC 5322 Address Parser
    {
        const ascii_dom = try punycodeToASCII(alloc, "user@münchen.de");
        assertTrue(std.mem.eql(u8, ascii_dom, "user@xn--mnchen-3ya.de"));
        const back_uni = try punycodeToUnicode(alloc, ascii_dom);
        assertTrue(std.mem.eql(u8, back_uni, "user@münchen.de"));

        const qp = try qpEncodeAndWrap(alloc, "Hello café = 100%", 76);
        const qp_back = try qpDecode(alloc, qp);
        assertTrue(std.mem.eql(u8, qp_back, "Hello café = 100%"));

        const mw = try encodeMimeWord(alloc, "Héllo Wörld", .B, 52);
        const mw_dec = try decodeMimeWords(alloc, mw);
        assertTrue(std.mem.eql(u8, mw_dec, "Héllo Wörld"));

        let addrs = try parseAddresses(alloc, "\"Alice, Jr.\" <alice@example.com>, Team: bob@example.com, carol@example.com;", true);
        defer {
            for (*a of addrs.items) a.deinit(alloc);
            addrs.deinit(alloc);
        }
        assertTrue(addrs.items.len == 3);
        assertTrue(std.mem.eql(u8, addrs.items[0].address, "alice@example.com"));
        assertTrue(validateEmailAddress("alice@example.com"));
        assertTrue(!validateEmailAddress("bad email@example.com"));

        const norm_addr = try normalizeEmailAddress(alloc, "User@EXAMPLE.COM");
        assertTrue(std.mem.eql(u8, norm_addr, "User@example.com"));
    }

    // 3. MailComposer + MimeNode + DKIM signing & verification + Raw MIME parsing
    {
        let mailer = try createTransport(alloc, .{
            service: "Gmail",
            user: "sender@example.com",
            pass: "app-pass",
        });
        defer mailer.deinit();
        assertTrue(mailer.verify());

        try mailer.enableDkim(.{
            domainName: "example.com",
            keySelector: "s2026",
            privateKey: "super-secret-dkim-key",
        }, 1700000000);

        let info = try mailer.sendMail(.{
            sender: "Alice <alice@example.com>",
            to: "Bob <bob@example.com>",
            subject: "Welcome to CP Mail",
            text: "Hello Bob!",
            html: "<p>Hello <b>Bob</b>!</p>",
            priority: .high,
        });
        defer info.deinit(alloc);
        assertTrue(info.accepted_count == 1);
        const raw = info.raw_output.?;
        assertTrue(std.mem.indexOf(u8, raw, "DKIM-Signature:") != null);
        assertTrue(std.mem.indexOf(u8, raw, "multipart/alternative") != null);
        assertTrue(try verifyMessageBodyHash(alloc, raw));

        let parsed_mime = try parseRawMimePart(alloc, raw);
        defer parsed_mime.deinit(alloc);
        assertTrue(parsed_mime.boundary != null);
        let parts = try splitMultipartBody(alloc, parsed_mime.body, parsed_mime.boundary.?);
        defer {
            for (*p of parts.items) p.deinit(alloc);
            parts.deinit(alloc);
        }
        assertTrue(parts.items.len == 2);
    }

    // 4. SMTP Connection, Loopback Server, Pool, Extra Transports, XOAUTH2, URL & Data URI
    {
        let srv = SmtpLoopbackServer.init(alloc, .{});
        defer srv.deinit();
        const greet = try srv.greeting(alloc);
        assertTrue(std.mem.startsWith(u8, greet, "220 "));
        const ehlo_r = try srv.handleLine("EHLO client.local\r\n");
        assertTrue(std.mem.indexOf(u8, ehlo_r, "STARTTLS") != null);
        * = try srv.handleLine("MAIL FROM:<a@b.com>\r\n");
        * = try srv.handleLine("RCPT TO:<c@d.com>\r\n");
        const data_r = try srv.handleLine("DATA\r\n");
        assertTrue(std.mem.startsWith(u8, data_r, "354 "));
        * = try srv.handleLine("Subject: Hi\r\n");
        * = try srv.handleLine("\r\n");
        * = try srv.handleLine("..dotted line\r\n");
        const done_r = try srv.handleLine(".\r\n");
        assertTrue(std.mem.startsWith(u8, done_r, "250 "));
        assertTrue(srv.capturedCount() == 1);
        assertTrue(extractServerMessageId(done_r) != null);

        let pool = SmtpPool.init(alloc, .{ maxConnections: 2, maxMessages: 5, rateLimit: 10 });
        defer pool.deinit();
        const to_list: [1][]const u8 = ["bob@example.com"];
        * = try pool.enqueue("alice@example.com", to_list[0..], "Subject: Pool\r\n\r\nHi", 1000);
        assertTrue(try pool.processNext(1000));
        assertTrue(pool.total_sent == 1);

        let xoa = try XOAuth2Client.init(alloc, .{
            user: "u@gmail.com",
            accessToken: "ya29.token",
            expires_ms: 999999,
            serviceClient: "svc@proj.iam.gserviceaccount.com",
            privateKey: "key123",
        });
        defer xoa.deinit();
        const sasl = try xoa.getSaslToken(1000);
        assertTrue(sasl.len > 10);
        const jwt = try xoa.buildJwtAssertion(1700000000);
        assertTrue(std.mem.indexOfScalar(u8, jwt, '.') != null);

        let url = try parseConnectionUrl(alloc, "smtps://alice:pass%21@smtp.example.com:465/?pool=true&requireTLS=true");
        defer url.deinit(alloc);
        assertTrue(url.secure and url.pool and url.require_tls and url.port == 465);
        assertTrue(std.mem.eql(u8, url.pass.?, "pass!"));

        let duri = try parseDataUri(alloc, "data:text/plain;base64,SGVsbG8=");
        defer duri.deinit(alloc);
        assertTrue(std.mem.eql(u8, duri.data, "Hello"));

        const dt = try formatRfc2822Date(alloc, 0);
        assertTrue(std.mem.eql(u8, dt, "Thu, 01 Jan 1970 00:00:00 +0000"));
    }

    // 5. iCal, DNS MX/SPF/DMARC, DSN bounce, Charset, HTML->Text, MD4, MBOX, Templates, Diagnostics
    {
        const ics = try buildIcalendar(alloc, .{
            uid: "evt-1@example.com",
            dtstamp: "20261208T100000Z",
            dtstart: "20261209T100000Z",
            dtend: "20261209T110000Z",
            summary: "Launch Review",
        });
        assertTrue(std.mem.indexOf(u8, ics, "BEGIN:VCALENDAR") != null);

        let mxs: [3]MxRecord = [
            .{ priority: 30, exchange: "mx3.example.com" },
            .{ priority: 10, exchange: "mx1.example.com" },
            .{ priority: 20, exchange: "mx2.example.com" },
        ];
        sortMxRecords(mxs[0..]);
        assertTrue(mxs[0].priority == 10 and mxs[2].priority == 30);

        let spf = try parseSpfRecord(alloc, "v=spf1 include:_spf.google.com ip4:192.0.2.0/24 ~all");
        defer spf.deinit(alloc);
        assertTrue(spf.mechanisms.items.len == 2 and spf.all_qualifier.? == .softfail);

        let dmarc = try parseDmarcRecord(alloc, "v=DMARC1; p=reject; adkim=r; pct=100");
        defer dmarc.deinit(alloc);
        assertTrue(dmarc.policy == .reject and domainsAligned("mail.example.com", "example.com", .relaxed));

        let dsn = try parseDsnReport(alloc, "Reporting-MTA: dns; mx.example.com\r\n\r\nFinal-Recipient: rfc822; nope@example.com\r\nAction: failed\r\nStatus: 5.1.1\r\n");
        defer dsn.deinit(alloc);
        assertTrue(dsn.recipients.items.len == 1 and dsn.recipients.items[0].category == .invalid_recipient);

        const win1252: [1]u8 = [0x80]; // Euro sign in Windows-1252
        const utf8_euro = try decodeEmailText(alloc, win1252[0..], "windows-1252");
        assertTrue(std.mem.eql(u8, utf8_euro, "\xE2\x82\xAC"));

        const plain = try htmlToPlainText(alloc, "<h1>Hi &amp; Welcome</h1><p>Line 2</p><img src=\"cid:logo1\">");
        assertTrue(std.mem.indexOf(u8, plain, "Hi & Welcome") != null);
        let cids = try extractCidReferences(alloc, "<img src=\"cid:logo1\">");
        defer {
            for (c of cids.items) alloc.free(c);
            cids.deinit(alloc);
        }
        assertTrue(cids.items.len == 1 and std.mem.eql(u8, cids.items[0], "logo1"));

        // RFC 1320 MD4("") = 31d6cfe0d16ae931b73c59d7e0c089c0
        const md4_empty = try md4Digest(alloc, "");
        assertTrue(md4_empty[0] == 0x31 and md4_empty[1] == 0xD6 and md4_empty[15] == 0xC0);

        let mbox = MboxArchive.init(alloc);
        defer mbox.deinit();
        try mbox.appendMessage("alice@example.com", "Mon Jan 1 00:00:00 2026", "Subject: Test\n\nFrom here on.");
        const mbox_raw = try mbox.serialize(alloc);
        let mbox2 = try MboxArchive.parse(alloc, mbox_raw);
        defer mbox2.deinit();
        assertTrue(mbox2.count() == 1);
        assertTrue(std.mem.eql(u8, normalizeThreadSubject("Re: Fwd: Hello"), "Hello"));

        let tmpl = try EmailTemplate.init(alloc, "Hi {{name}}", "Hello {{name}}", "<p>Hello {{name}}{{#if vip}} ★{{/if}}</p>");
        defer tmpl.deinit();
        const tvars: [2]TemplateVar = [ .{ key: "name", value: "A&B" }, .{ key: "vip", value: "true" } ];
        let rend = try tmpl.renderFor("a@b.com", tvars[0..]);
        defer rend.deinit(alloc);
        assertTrue(std.mem.eql(u8, rend.html_body, "<p>Hello A&amp;B ★</p>"));

        let audit = try auditMailOptions(alloc, .{ sender: "a@b.com", to: "c@d.com", html: "<p>hi</p>" });
        defer audit.deinit();
        assertTrue(audit.isDeliverable() and audit.warningCount() >= 1);

        let throt = DomainThrottleTable.init(alloc, 2, 60000);
        defer throt.deinit();
        assertTrue(try throt.tryConsume("u@gmail.com", 1000));
        assertTrue(try throt.tryConsume("v@gmail.com", 1000));
        assertTrue(!(try throt.tryConsume("w@gmail.com", 1000)));
    }

    std.debug.print("PASS testPkgNodemailer\n", .{});
}
