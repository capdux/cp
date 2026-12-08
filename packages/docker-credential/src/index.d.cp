// Type definitions for CP

import { Base64Variant, decodeAlloc } from "cap:base64";
import { exists, readFileSync } from "cap:fs";
import { isValidUtf8 } from "cap:utf8";
import { DockerConfig, readConfig } from "./config.cp";
import { HelperResponse, parseHelperResponse, fullHelperName, isIdentityTokenUsername } from "./helper.cp";
export fn errorMessage(e: CredentialRetrievalError): &[]u8;
export class UsernamePassword {
    username: []u8,
    password: []u8,
}

export union DockerCredential {
    identity_token: []u8,
    username_password: UsernamePassword,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: DockerCredential): bool;
}

export fn credentialFromHelperStdout(alloc: std.mem.Allocator, stdout_bytes: &[]u8): !DockerCredential;
export fn defaultHelperFallback(alloc: std.mem.Allocator, server: &[]u8, helper: &[]u8): !DockerCredential;
export fn configDir(alloc: std.mem.Allocator): !([]u8)?;
export fn decodeAuth(alloc: std.mem.Allocator, encoded_auth: &[]u8): !DockerCredential;
export fn extractCredential(alloc: std.mem.Allocator, conf: &DockerConfig, server: &[]u8, from_helper: HelperFn): !DockerCredential;
export fn getCredentialFromBytesWithHelper(alloc: std.mem.Allocator, json_bytes: &[]u8, server: &[]u8, from_helper: HelperFn): !DockerCredential;
export fn getCredentialFromBytes(alloc: std.mem.Allocator, json_bytes: &[]u8, server: &[]u8): !DockerCredential;
export fn getCredential(alloc: std.mem.Allocator, server: &[]u8): !DockerCredential;
export fn getPodmanCredential(alloc: std.mem.Allocator, server: &[]u8): !DockerCredential;
