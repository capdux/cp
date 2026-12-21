// High-level FTP Client, passive mode transfer strategies, and upload/download orchestration.
import { trim } from "cap:ascii";
const std = @import("std");
import { FTPResponse, FtpErrorKind, positiveCompletion, positiveIntermediate, positivePreliminary } from "./control.cp";
import { FTPContext, MockFtpTransport, StringEncoding } from "./context.cp";
import { FileInfo, FtpDateTime } from "./file_info.cp";
import { parseList, ParsedList, parseMLSxDate } from "./parse_list.cp";
import { parsePasvResponse, parseEpsvResponse, ipIsPrivateV4Address, hostsMatch, joinRemotePath, isSafePathName } from "./net_utils.cp";
import { ProgressTracker, ProgressType, ProgressCallback, StringWriter, TransferWatchdog } from "./progress.cp";

pub enum SecureMode {
    None,
    Explicit,
    Implicit,
}

pub enum UploadCommand {
    Stor,
    Appe,
}

pub struct AccessOptions {
    host: []const u8 = "localhost",
    port: u16 = 21,
    user: []const u8 = "anonymous",
    password: []const u8 = "guest",
    secure: SecureMode = SecureMode.None,
}

pub struct ClientOptions {
    allow_separate_transfer_host: bool = false,
    max_listing_bytes: usize = 16 * 1024 * 1024,
}

pub struct UploadOptions {
    local_start: usize = 0,
    local_end_inclusive: usize? = null,
}

pub enum TransferStrategy {
    Epsv,
    Pasv,
    PasvForceControlHost,
}

/// Prepare a data connection using EPSV (IPv6 / RFC 2428).
pub fn enterPassiveModeIPv6(ftp: *FTPContext): !FTPResponse {
    let res = try ftp.request("EPSV", false);
    errdefer res.deinit();
    const port = try parseEpsvResponse(res.message);
    const addr = ftp.remoteAddress();
    try ftp.openData(addr.remote_address, port);
    return res;
}

/// Prepare a data connection using PASV (IPv4).
pub fn enterPassiveModeIPv4(ftp: *FTPContext, allow_separate_host: bool): !FTPResponse {
    let res = try ftp.request("PASV", false);
    errdefer res.deinit();
    const ep = try parsePasvResponse(res.message);
    const addr = ftp.remoteAddress();
    let target_host = ep.hostSlice();

    // If PASV returned a private IPv4 address while control host is non-private, fall back to control host.
    if (ipIsPrivateV4Address(target_host) and !ipIsPrivateV4Address(addr.remote_address)) {
        target_host = addr.remote_address;
    } else if (!allow_separate_host and !hostsMatch(target_host, addr.remote_address)) {
        return FtpErrorKind.FtpHostMismatch;
    }

    try ftp.openData(target_host, ep.port);
    return res;
}

/// Prepare a data connection using PASV, strictly forcing the control host IP to prevent bounce issues.
pub fn enterPassiveModeIPv4ForceControlHostIP(ftp: *FTPContext): !FTPResponse {
    return enterPassiveModeIPv4(ftp, false);
}

pub struct Client {
    allocator: std.mem.Allocator,
    ftp: FTPContext,
    progress_tracker: ProgressTracker,
    watchdog: TransferWatchdog,
    options: ClientOptions,
    strategy: TransferStrategy = TransferStrategy.Epsv,
    prefer_mlsd: bool = true,
    features_cached: std.ArrayListUnmanaged([]u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator, timeout_ms: u64): Client {
        return Client{
            .allocator = allocator,
            .ftp = FTPContext.init(allocator, timeout_ms),
            .progress_tracker = ProgressTracker.init(),
            .watchdog = TransferWatchdog.init(timeout_ms),
            .options = ClientOptions{},
        };
    }

    pub static fn initWithOptions(allocator: std.mem.Allocator, timeout_ms: u64, opts: ClientOptions): Client {
        return Client{
            .allocator = allocator,
            .ftp = FTPContext.init(allocator, timeout_ms),
            .progress_tracker = ProgressTracker.init(),
            .watchdog = TransferWatchdog.init(timeout_ms),
            .options = opts,
        };
    }

    pub fn deinit(*_) {
        _.clearFeatures();
        _.features_cached.deinit(_.allocator);
        _.ftp.deinit();
    }

    fn clearFeatures(*_) {
        for (f of _.features_cached.items) unsafe { _.allocator.free(f); }
        _.features_cached.clearRetainingCapacity();
    }

    pub fn attachTransport(*_, tr: *MockFtpTransport) {
        _.ftp.attachTransport(tr);
    }

    pub fn isClosed(): bool {
        return _.ftp.isClosed();
    }

    pub fn close(*_) {
        _.ftp.close();
        _.progress_tracker.stop();
        _.watchdog.stop();
    }

    pub fn trackProgress(*_, cb: ProgressCallback?, ctx: usize) {
        _.progress_tracker.reportTo(cb, ctx);
    }

    /// Connect, optionally upgrade to TLS, login, and set binary transfer mode.
    pub fn access(*_, opts: AccessOptions): !FTPResponse {
        if (opts.secure == SecureMode.Implicit) {
            try _.ftp.openControl(opts.host, opts.port);
            try _.ftp.upgradeToTLS();
            let welcome = try _.ftp.readResponse();
            welcome.deinit();
        } else {
            let welcome = try _.connect(opts.host, opts.port);
            welcome.deinit();
            if (opts.secure == SecureMode.Explicit) {
                try _.useTLS();
            }
        }
        let login_res = try _.login(opts.user, opts.password);
        errdefer login_res.deinit();
        try _.useDefaultSettings();
        return login_res;
    }

    /// Connect to an FTP server and read the initial 220 welcome message.
    pub fn connect(*_, host: []const u8, port: u16): !FTPResponse {
        try _.ftp.openControl(host, port);
        let res = try _.ftp.readResponse();
        if (!positiveCompletion(res.code)) {
            res.deinit();
            return FtpErrorKind.FtpProtocolError;
        }
        return res;
    }

    /// Upgrade an existing plain FTP connection to explicit FTPS (AUTH TLS).
    pub fn useTLS(*_): !void {
        let auth_res = try _.ftp.request("AUTH TLS", false);
        auth_res.deinit();
        try _.ftp.upgradeToTLS();
        let pbsz = try _.ftp.request("PBSZ 0", false);
        pbsz.deinit();
        let prot = try _.ftp.request("PROT P", false);
        prot.deinit();
    }

    /// Authenticate with USER and optional PASS commands.
    pub fn login(*_, user: []const u8, password: []const u8): !FTPResponse {
        const user_cmd = try std.fmt.allocPrint(_.allocator, "USER {s}", .{user});
        defer { unsafe { _.allocator.free(user_cmd); } }
        let res = try _.ftp.request(user_cmd, false);
        if (positiveIntermediate(res.code)) {
            res.deinit();
            const pass_cmd = try std.fmt.allocPrint(_.allocator, "PASS {s}", .{password});
            defer { unsafe { _.allocator.free(pass_cmd); } }
            return _.ftp.request(pass_cmd, false);
        }
        return res;
    }

    /// Configure binary transfer mode (TYPE I) and UTF-8 if supported.
    pub fn useDefaultSettings(*_): !void {
        let type_res = try _.ftp.request("TYPE I", false);
        type_res.deinit();
        if (_.ftp.encoding == StringEncoding.Utf8) {
            let opts_res = try _.ftp.request("OPTS UTF8 ON", true);
            opts_res.deinit();
        }
    }

    /// Send an arbitrary FTP command and fail on 4xx/5xx responses.
    pub fn send(*_, command: []const u8): !FTPResponse {
        return _.ftp.request(command, false);
    }

    /// Send an arbitrary FTP command and return the response regardless of status code.
    pub fn sendIgnoringError(*_, command: []const u8): !FTPResponse {
        return _.ftp.request(command, true);
    }

    /// Query server features via FEAT.
    pub fn features(*_): ![]const []u8 {
        _.clearFeatures();
        let res = try _.ftp.request("FEAT", true);
        defer res.deinit();
        if (positiveCompletion(res.code)) {
            _.features_cached = try FTPContext.parseFeatures(_.allocator, res.message);
        }
        return _.features_cached.items;
    }

    /// Check if a specific feature name is supported (case-insensitive prefix match).
    pub fn hasFeature(name: []const u8): bool {
        for (f of _.features_cached.items) {
            if (f.len >= name.len and std.ascii.eqlIgnoreCase(f[0..name.len], name)) {
                return true;
            }
        }
        return false;
    }

    /// Get the current working directory (PWD).
    pub fn pwd(*_): ![]u8 {
        let res = try _.ftp.request("PWD", false);
        defer res.deinit();
        return FTPContext.extractQuotedPath(_.allocator, res.message);
    }

    /// Change working directory (CWD).
    pub fn cd(*_, path: []const u8): !FTPResponse {
        const cmd = try std.fmt.allocPrint(_.allocator, "CWD {s}", .{path});
        defer { unsafe { _.allocator.free(cmd); } }
        return _.ftp.request(cmd, false);
    }

    /// Move to parent working directory (CDUP).
    pub fn cdup(*_): !FTPResponse {
        return _.ftp.request("CDUP", false);
    }

    /// Query file size in bytes (SIZE).
    pub fn size(*_, path: []const u8): !u64 {
        const cmd = try std.fmt.allocPrint(_.allocator, "SIZE {s}", .{path});
        defer { unsafe { _.allocator.free(cmd); } }
        let res = try _.ftp.request(cmd, false);
        defer res.deinit();
        const body = if (res.message.len > 4) trim(res.message[4..]) else "";
        return std.fmt.parseInt(u64, body, 10) catch return FtpErrorKind.FtpInvalidResponse;
    }

    /// Query last modification timestamp via MDTM (YYYYMMDDHHMMSS[.sss]).
    pub fn lastMod(*_, path: []const u8): !FtpDateTime {
        const cmd = try std.fmt.allocPrint(_.allocator, "MDTM {s}", .{path});
        defer { unsafe { _.allocator.free(cmd); } }
        let res = try _.ftp.request(cmd, false);
        defer res.deinit();
        const body = if (res.message.len > 4) trim(res.message[4..]) else "";
        return parseMLSxDate(body) orelse return FtpErrorKind.FtpInvalidResponse;
    }

    /// Rename a remote file or directory (RNFR + RNTO).
    pub fn rename(*_, src_path: []const u8, dest_path: []const u8): !FTPResponse {
        const rnfr = try std.fmt.allocPrint(_.allocator, "RNFR {s}", .{src_path});
        defer { unsafe { _.allocator.free(rnfr); } }
        let r1 = try _.ftp.request(rnfr, false);
        r1.deinit();

        const rnto = try std.fmt.allocPrint(_.allocator, "RNTO {s}", .{dest_path});
        defer { unsafe { _.allocator.free(rnto); } }
        return _.ftp.request(rnto, false);
    }

    /// Delete a remote file (DELE).
    pub fn remove(*_, path: []const u8, ignore_not_found: bool): !FTPResponse {
        const cmd = try std.fmt.allocPrint(_.allocator, "DELE {s}", .{path});
        defer { unsafe { _.allocator.free(cmd); } }
        let res = try _.ftp.request(cmd, ignore_not_found);
        return res;
    }

    /// Remove an empty remote directory (RMD).
    pub fn removeEmptyDir(*_, path: []const u8): !FTPResponse {
        const cmd = try std.fmt.allocPrint(_.allocator, "RMD {s}", .{path});
        defer { unsafe { _.allocator.free(cmd); } }
        return _.ftp.request(cmd, false);
    }

    /// Ensure a nested directory path exists, creating missing segments with MKD.
    pub fn ensureDir(*_, remote_dir: []const u8): !void {
        if (remote_dir.len == 0) return;
        if (remote_dir[0] == '/') {
            let root_res = try _.cd("/");
            root_res.deinit();
        }
        let it = std.mem.splitScalar(u8, remote_dir, '/');
        while (part := it.next()) {
            if (part.len == 0) continue;
            let cd_res = try _.sendIgnoringError(try std.fmt.allocPrint(_.allocator, "CWD {s}", .{part}));
            const cd_ok = positiveCompletion(cd_res.code);
            cd_res.deinit();
            if (!cd_ok) {
                const mkd_cmd = try std.fmt.allocPrint(_.allocator, "MKD {s}", .{part});
                defer { unsafe { _.allocator.free(mkd_cmd); } }
                let mkd_res = try _.ftp.request(mkd_cmd, false);
                mkd_res.deinit();
                let cd2 = try _.cd(part);
                cd2.deinit();
            }
        }
    }

    /// Prepare data connection according to configured TransferStrategy.
    pub fn prepareDataConnection(*_): !FTPResponse {
        return switch (_.strategy) {
            TransferStrategy.Epsv => enterPassiveModeIPv6(&_.ftp),
            TransferStrategy.Pasv => enterPassiveModeIPv4(&_.ftp, _.options.allow_separate_transfer_host),
            TransferStrategy.PasvForceControlHost => enterPassiveModeIPv4ForceControlHostIP(&_.ftp),
        };
    }

    /// Retrieve and parse a remote directory listing using MLSD or LIST.
    pub fn list(*_, path: []const u8): !ParsedList {
        let pasv = try _.prepareDataConnection();
        pasv.deinit();

        const cmd_name = if (_.prefer_mlsd) "MLSD" else "LIST";
        const cmd = if (path.len > 0)
            try std.fmt.allocPrint(_.allocator, "{s} {s}", .{ cmd_name, path })
        else
            try unsafe { _.allocator.dupe(u8, cmd_name) };
        defer { unsafe { _.allocator.free(cmd); } }

        _.progress_tracker.start(if (path.len > 0) path else ".", ProgressType.List);
        defer _.progress_tracker.stop();

        try _.ftp.sendRaw(cmd);
        let pre = try _.ftp.readResponse();
        const pre_ok = positivePreliminary(pre.code) or positiveCompletion(pre.code);
        pre.deinit();
        if (!pre_ok) {
            _.ftp.closeData();
            return FtpErrorKind.FtpTransferFailed;
        }

        const tr = _.ftp.transport orelse return FtpErrorKind.FtpNotConnected;
        const raw = tr.readData();
        let writer = StringWriter.init(_.allocator, _.options.max_listing_bytes);
        defer writer.deinit();
        try writer.write(raw);
        _.progress_tracker.update(raw.len);
        _.ftp.closeData();

        let fin = try _.ftp.readResponse();
        const fin_ok = positiveCompletion(fin.code);
        fin.deinit();
        if (!fin_ok) return FtpErrorKind.FtpTransferFailed;

        return parseList(_.allocator, writer.text());
    }

    /// Upload bytes to a remote path using STOR or APPE.
    pub fn uploadBytes(*_, data: []const u8, remote_path: []const u8, cmd_kind: UploadCommand, opts: UploadOptions): !FTPResponse {
        const start = @min(opts.local_start, data.len);
        const end_excl = if (e := opts.local_end_inclusive)
            @min(e + 1, data.len)
        else
            data.len;
        const slice = if (start <= end_excl) data[start..end_excl] else data[0..0];

        let pasv = try _.prepareDataConnection();
        pasv.deinit();

        const verb = switch (cmd_kind) {
            UploadCommand.Stor => "STOR",
            UploadCommand.Appe => "APPE",
        };
        const cmd = try std.fmt.allocPrint(_.allocator, "{s} {s}", .{ verb, remote_path });
        defer { unsafe { _.allocator.free(cmd); } }

        _.progress_tracker.start(remote_path, ProgressType.Upload);
        defer _.progress_tracker.stop();

        try _.ftp.sendRaw(cmd);
        let pre = try _.ftp.readResponse();
        const pre_ok = positivePreliminary(pre.code) or positiveCompletion(pre.code);
        pre.deinit();
        if (!pre_ok) {
            _.ftp.closeData();
            return FtpErrorKind.FtpTransferFailed;
        }

        const tr = _.ftp.transport orelse return FtpErrorKind.FtpNotConnected;
        try tr.writeData(slice);
        _.progress_tracker.update(slice.len);
        _.ftp.closeData();

        let fin = try _.ftp.readResponse();
        if (!positiveCompletion(fin.code)) {
            fin.deinit();
            return FtpErrorKind.FtpTransferFailed;
        }
        return fin;
    }

    /// Download bytes from a remote path using RETR (optionally starting at `start_at` via REST).
    pub fn downloadBytes(*_, remote_path: []const u8, start_at: u64): ![]u8 {
        let pasv = try _.prepareDataConnection();
        pasv.deinit();

        if (start_at > 0) {
            const rest_cmd = try std.fmt.allocPrint(_.allocator, "REST {d}", .{start_at});
            defer { unsafe { _.allocator.free(rest_cmd); } }
            let rest_res = try _.ftp.request(rest_cmd, false);
            rest_res.deinit();
        }

        const cmd = try std.fmt.allocPrint(_.allocator, "RETR {s}", .{remote_path});
        defer { unsafe { _.allocator.free(cmd); } }

        _.progress_tracker.start(remote_path, ProgressType.Download);
        defer _.progress_tracker.stop();

        try _.ftp.sendRaw(cmd);
        let pre = try _.ftp.readResponse();
        const pre_ok = positivePreliminary(pre.code) or positiveCompletion(pre.code);
        pre.deinit();
        if (!pre_ok) {
            _.ftp.closeData();
            return FtpErrorKind.FtpTransferFailed;
        }

        const tr = _.ftp.transport orelse return FtpErrorKind.FtpNotConnected;
        const raw = tr.readData();
        const out = try unsafe { _.allocator.dupe(u8, raw) };
        errdefer { unsafe { _.allocator.free(out); } }
        _.progress_tracker.update(out.len);
        _.ftp.closeData();

        let fin = try _.ftp.readResponse();
        const fin_ok = positiveCompletion(fin.code);
        fin.deinit();
        if (!fin_ok) return FtpErrorKind.FtpTransferFailed;

        return out;
    }

    /// Validate that every filename in a directory listing is safe to materialize locally.
    pub static fn validateListingPaths(entries: []const FileInfo, windows_mode: bool): !void {
        for (entry of entries) {
            if (!isSafePathName(entry.name, windows_mode)) {
                return FtpErrorKind.FtpUnsafePath;
            }
        }
    }

    /// Helper to join remote directory and entry name.
    pub fn resolveRemotePath(base: []const u8, child: []const u8): ![]u8 {
        return joinRemotePath(_.allocator, base, child);
    }
}
