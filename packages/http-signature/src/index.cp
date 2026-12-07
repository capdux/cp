// Source: npm/http-signature@1.4.0 (https://github.com/TritonDataCenter/node-http-signature, MIT) | Upstream LOC: 1096 -> CP LOC: 1067 (97.4%)
export {
    HEADER_AUTH,
    HEADER_SIG,
    HashAlgo,
    KeyAlgo,
    AlgorithmSpec,
    HttpSignatureError,
    isHashAlgo,
    isPkAlgo,
    validateAlgorithm,
    HeaderEntry,
    HttpRequest,
    formatRfc1123,
    parseRfc1123,
    sshKeyFingerprint,
} from "./utils.cp";

export {
    ParseOptions,
    SignatureParams,
    ParsedSignature,
    parseRequest,
    parseRequest as parse,
} from "./parser.cp";

export {
    AuthzParams,
    formatAuthz,
    signHmacBase64,
    SignerOptions,
    RequestSigner,
    createSigner,
    SignOptions,
    signRequest,
    signRequest as sign,
} from "./signer.cp";

export {
    verifyHMAC,
    verifySignature,
    verifySignature as verify,
} from "./verify.cp";
