// Tests for selfsigned (npm/selfsigned@5.5.0)
const std = @import("std");
import {
    CertificateField,
    AltName,
    ExtensionSpec,
    ClientCertOptions,
    GenerateOptions,
    toPositiveHex,
    getAlgorithmName,
    normalizeECCurve,
    convertAttributes,
    generate,
    createPkcs7,
    decodePemBody,
} from "../../packages/selfsigned/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Helper functions
    const pos1 = try toPositiveHex(alloc, "ff01ab");
    defer alloc.free(pos1);
    try std.testing.expectEqualStrings("7f01ab", pos1);

    const pos2 = try toPositiveHex(alloc, "5a12");
    defer alloc.free(pos2);
    try std.testing.expectEqualStrings("5a12", pos2);

    try std.testing.expectEqualStrings("SHA-256", getAlgorithmName("sha256"));
    try std.testing.expectEqualStrings("SHA-384", getAlgorithmName("sha384"));
    try std.testing.expectEqualStrings("SHA-512", getAlgorithmName("sha512"));
    try std.testing.expectEqualStrings("SHA-1", getAlgorithmName("sha1"));
    try std.testing.expectEqualStrings("P-256", normalizeECCurve("prime256v1"));
    try std.testing.expectEqualStrings("P-384", normalizeECCurve("secp384r1"));

    // 2. Attribute formatting
    const custom_attrs: [2]CertificateField = [
        CertificateField{ name: "commonName", value: "localhost" },
        CertificateField{ name: "organizationName", value: "CapTest" },
    ];
    const dn = try convertAttributes(alloc, &custom_attrs);
    defer alloc.free(dn);
    try std.testing.expectEqualStrings("CN=localhost, O=CapTest", dn);

    // 3. Default self-signed X.509 v3 certificate generation
    let cert = try generate(alloc, null, GenerateOptions{});
    defer cert.deinit(alloc);

    try std.testing.expect(std.mem.startsWith(u8, cert.private_pem, "-----BEGIN PRIVATE KEY-----\n"));
    try std.testing.expect(std.mem.endsWith(u8, cert.private_pem, "-----END PRIVATE KEY-----\n"));
    try std.testing.expect(std.mem.startsWith(u8, cert.public_pem, "-----BEGIN PUBLIC KEY-----\n"));
    try std.testing.expect(std.mem.startsWith(u8, cert.cert, "-----BEGIN CERTIFICATE-----\n"));
    try std.testing.expectEqual(@as(usize, 59), cert.fingerprint.len); // 20 bytes * 3 - 1
    try std.testing.expectEqualStrings("CN=example.org, C=US, ST=Virginia, L=Blacksburg, O=Test, OU=Test", cert.subject);

    // Verify certificate DER starts with ASN.1 SEQUENCE (0x30)
    const cert_der = try decodePemBody(alloc, cert.cert);
    defer alloc.free(cert_der);
    try std.testing.expectEqual(@as(u8, 0x30), cert_der[0]);

    // 4. PKCS#7 bundle creation
    const pkcs7 = try createPkcs7(alloc, cert.cert);
    defer alloc.free(pkcs7);
    try std.testing.expect(std.mem.startsWith(u8, pkcs7, "-----BEGIN PKCS7-----\n"));
    try std.testing.expect(std.mem.endsWith(u8, pkcs7, "-----END PKCS7-----\n"));

    // 5. Custom extensions + client certificate
    const alts: [2]AltName = [
        AltName{ alt_type: 2, value: "api.local" },
        AltName{ alt_type: 1, value: "admin@api.local" },
    ];
    const exts: [2]ExtensionSpec = [
        ExtensionSpec{ name: "basicConstraints", critical: true, cA: true },
        ExtensionSpec{ name: "subjectAltName", alt_names: &alts },
    ];
    let with_client = try generate(alloc, &custom_attrs, GenerateOptions{
        days: 30,
        extensions: &exts,
        client_certificate: ClientCertOptions{ enabled: true, cn: "Client Alice" },
    });
    defer with_client.deinit(alloc);
    try std.testing.expect(with_client.client_private != null);
    try std.testing.expect(with_client.client_public != null);
    try std.testing.expect(with_client.client_cert != null);
    try std.testing.expect(std.mem.startsWith(u8, with_client.client_cert.?, "-----BEGIN CERTIFICATE-----\n"));
}
