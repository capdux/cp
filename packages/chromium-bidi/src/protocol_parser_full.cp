// packages/chromium-bidi/src/protocol_parser_full.cp
// Pure-CP port of `src/protocol-parser/protocol-parser.js` & `BidiNoOpParser.js`:
// Domain-aware WebDriver BiDi command parser & validator across all 13 BiDi domains.

const std = @import("std");
import { BidiCommand, BidiException, ErrorCode, extractBidiDomain, extractBidiAction } from "./protocol_errors.cp";
import { isKnownBidiMethod } from "./protocol_schema.cp";
import { CddlSchemaRegistry } from "./cddl_validator.cp";
import { parseJsonRpcStringField } from "./bidi_tab_transport.cp";

/// Parser mode (`Strict` CDDL validation vs `NoOp` pass-through matching `BidiNoOpParser.js`).
pub enum BidiParserMode {
    Strict = 0,
    NoOp = 1,
}

/// Result of parsing & validating a BiDi command.
pub struct ParsedCommandCheck {
    pub valid: bool = true;
    pub domain: string = "";
    pub action: string = "";
    pub errorCode: ErrorCode = ErrorCode.UnknownError;
    pub errorMessage: string = "";
}

/// Full WebDriver BiDi protocol parser (`BidiParser` in `src/bidiTab/BidiParser.js`).
pub struct BidiProtocolParser {
    pub mode: BidiParserMode;
    pub registry: CddlSchemaRegistry;
    pub commandsValidated: u64;
    pub validationFailures: u64;

    pub static fn init(alloc: std.mem.Allocator, mode: BidiParserMode): BidiProtocolParser! {
        const reg = try CddlSchemaRegistry.initDefaults(alloc);
        return BidiProtocolParser{
            mode: mode,
            registry: reg,
            commandsValidated: 0,
            validationFailures: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.registry.deinit(alloc);
    }

    /// Validate a `BidiCommand` against known method catalog and CDDL schemas.
    pub fn validateCommand(*_, cmd: BidiCommand): ParsedCommandCheck {
        _.commandsValidated += 1;
        const dom = extractBidiDomain(cmd.method);
        const act = extractBidiAction(cmd.method);

        if (_.mode == BidiParserMode.NoOp) {
            return ParsedCommandCheck{ valid: true, domain: dom, action: act };
        }

        if (!isKnownBidiMethod(cmd.method)) {
            _.validationFailures += 1;
            return ParsedCommandCheck{
                valid: false,
                domain: dom,
                action: act,
                errorCode: ErrorCode.UnknownCommand,
                errorMessage: "Unknown WebDriver BiDi command method",
            };
        }

        const cddlRes = _.registry.validate(cmd.method, cmd.paramsJson);
        if (!cddlRes.valid) {
            _.validationFailures += 1;
            return ParsedCommandCheck{
                valid: false,
                domain: dom,
                action: act,
                errorCode: ErrorCode.InvalidArgument,
                errorMessage: cddlRes.reason,
            };
        }

        // Domain-specific semantic checks
        if (std.mem.eql(u8, cmd.method, "browsingContext.close") ||
            std.mem.eql(u8, cmd.method, "browsingContext.activate") ||
            std.mem.eql(u8, cmd.method, "browsingContext.reload") ||
            std.mem.eql(u8, cmd.method, "browsingContext.print")) {
            if (parseJsonRpcStringField(cmd.paramsJson, "context") == null) {
                _.validationFailures += 1;
                return ParsedCommandCheck{
                    valid: false,
                    domain: dom,
                    action: act,
                    errorCode: ErrorCode.InvalidArgument,
                    errorMessage: "Missing required string parameter 'context'",
                };
            }
        }

        if (std.mem.eql(u8, cmd.method, "network.continueRequest") ||
            std.mem.eql(u8, cmd.method, "network.failRequest") ||
            std.mem.eql(u8, cmd.method, "network.provideResponse")) {
            if (parseJsonRpcStringField(cmd.paramsJson, "request") == null) {
                _.validationFailures += 1;
                return ParsedCommandCheck{
                    valid: false,
                    domain: dom,
                    action: act,
                    errorCode: ErrorCode.InvalidArgument,
                    errorMessage: "Missing required string parameter 'request'",
                };
            }
        }

        return ParsedCommandCheck{ valid: true, domain: dom, action: act };
    }
}
