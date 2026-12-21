// Pseudo-authenticator flow for pre-generated plain access tokens

const std = @import("std");
import { TokenInfo } from "./types.cp";

/// Flow for the AccessTokenAuthenticator: always returns the pre-supplied access token.
pub struct AccessTokenFlow {
    access_token: []u8 = [],

    static fn init(alloc: std.mem.Allocator, access_token: []const u8): AccessTokenFlow! {
        return AccessTokenFlow{
            access_token: unsafe { alloc.dupe(u8, access_token) }?,
        };
    }

    /// Returns a TokenInfo containing only the configured access token with no expiry.
    fn token(alloc: std.mem.Allocator, scopes: []const ([]const u8)): TokenInfo! {
        * = scopes;
        return TokenInfo.init(alloc, _.access_token, null, null, null);
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.access_token.len > 0) {
            unsafe { alloc.free(_.access_token); }
            _.access_token = [];
        }
    }
}
