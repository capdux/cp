// Standalone Verification Suite for @agent/eval Dual-Track Evolution Engine
// Covers:
//   1. PrivTrack Prj->User & Prj->Org promotion with evidence/confidence thresholds
//   2. PrivTrack Zero-Trust boundary: cross-tenant, cross-user & unauthorized RBAC Member rejection
//   3. PubEvalTrack deterministic PII + commercial pricing/quote + API key + IP + customer redaction
//      (verifying ZERO leaked phone/email/price/API-key/ID/IP/customer + hard-block on unredacted text)
//   4. PubEvalTrack live Pareto gate via same-package `harnessCompiler.cp` (approving Pareto-improving
//      candidate & rejecting regressed / budget-exceeding candidate + full audit trail & report)
//   5. std.heap.DebugAllocator 0-byte leak verification across all tests.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    EvalCaseOutcome,
    ParetoGateConfig,
    DualTrackConfig,
    DualTrackError,
    EvolutionTrack,
    EvolutionScopeLayer,
    FeedbackKind,
    EvolutionRole,
    EvolutionDecisionStatus,
    EvolutionFeedbackInput,
    PrivApprovalRequest,
    PubEvalSubmission,
    DualTrackEvolutionEngine,
    redactForPublicEval,
    scanSensitivePatterns,
    deinitProposalList,
    evolutionScopeLayerName,
    parseEvolutionScopeLayer,
} from "../../packages/@agent/eval/src/index.cp";

fn has(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn main()! {
    test("1. PrivTrack: Prj->User & Prj->Org promotion + cross-tenant/unauthorized RBAC rejection (0-leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let engine = DualTrackEvolutionEngine.init(alloc, DualTrackConfig.defaults()) catch unreachable;
            defer engine.deinit();

            // User alice records same rule across 3 distinct projects in tenant_a / org_alpha
            let r1 = engine.recordFeedback(EvolutionFeedbackInput {
                tenant_id: "tenant_a",
                org_id: "org_alpha",
                user_id: "u_alice",
                project_id: "pcb_rev1",
                app_id: "capeda",
                dom_id: "electronics",
                proposed_action: "place_0201",
                rule_candidate: "Prefer 0402 minimum passive package on 4-layer IPC-2221 boards",
                feedback: .Edited,
                confidence_bps: 8800,
                allow_pub_eval: false,
                created_at_ms: 1000,
            }) catch unreachable;
            defer r1.deinit();

            // Private-only event MUST NOT create any PubEvalTrack proposal
            expect_eq(r1.pubEvalProposalId().len, 0);

            let r2 = engine.recordFeedback(EvolutionFeedbackInput {
                tenant_id: "tenant_a",
                org_id: "org_alpha",
                user_id: "u_alice",
                project_id: "pcb_rev2",
                app_id: "capeda",
                dom_id: "electronics",
                rule_candidate: "Prefer 0402 minimum passive package on 4-layer IPC-2221 boards",
                feedback: .Applied,
                confidence_bps: 9000,
                allow_pub_eval: false,
                created_at_ms: 1001,
            }) catch unreachable;
            defer r2.deinit();

            // Before 3rd project, Prj->User must be rejected due to threshold (< 3 projects)
            let early_usr = engine.approvePrivPromotion(PrivApprovalRequest {
                proposal_id: r1.privUserProposalId(),
                target_layer: .User,
                approver_tenant_id: "tenant_a",
                approver_org_id: "org_alpha",
                approver_user_id: "u_alice",
                approver_role: .Member,
                decided_at_ms: 1005,
            }) catch unreachable;
            defer early_usr.deinit();
            expect_eq(early_usr.approved, false);
            expect_eq(early_usr.status, EvolutionDecisionStatus.RejectedThreshold);

            // 3rd project by alice + 2nd user bob in same org_alpha
            let r3 = engine.recordFeedback(EvolutionFeedbackInput {
                tenant_id: "tenant_a",
                org_id: "org_alpha",
                user_id: "u_alice",
                project_id: "pcb_rev3",
                app_id: "capeda",
                dom_id: "electronics",
                rule_candidate: "Prefer 0402 minimum passive package on 4-layer IPC-2221 boards",
                feedback: .Applied,
                confidence_bps: 9200,
                allow_pub_eval: false,
                created_at_ms: 1002,
            }) catch unreachable;
            defer r3.deinit();

            let r4 = engine.recordFeedback(EvolutionFeedbackInput {
                tenant_id: "tenant_a",
                org_id: "org_alpha",
                user_id: "u_bob",
                project_id: "pcb_rev4",
                app_id: "capeda",
                dom_id: "electronics",
                rule_candidate: "Prefer 0402 minimum passive package on 4-layer IPC-2221 boards",
                feedback: .Applied,
                confidence_bps: 9100,
                allow_pub_eval: false,
                created_at_ms: 1003,
            }) catch unreachable;
            defer r4.deinit();

            // Ready lists respect strict tenant/org/user boundaries
            let alice_ready = engine.listReadyPrivUserProposals(alloc, "tenant_a", "org_alpha", "u_alice") catch unreachable;
            defer deinitProposalList(*alice_ready);
            expect_eq(alice_ready.items.len, 1);
            expect_eq(alice_ready.items[0].distinct_projects, 3);

            let outsider_ready = engine.listReadyPrivUserProposals(alloc, "tenant_b", "org_alpha", "u_alice") catch unreachable;
            defer deinitProposalList(*outsider_ready);
            expect_eq(outsider_ready.items.len, 0);

            // Cross-user hijack attempt on alice's Prj->User proposal MUST be rejected
            let hijack = engine.approvePrivPromotion(PrivApprovalRequest {
                proposal_id: r1.privUserProposalId(),
                target_layer: .User,
                approver_tenant_id: "tenant_a",
                approver_org_id: "org_alpha",
                approver_user_id: "u_bob",
                approver_role: .Admin,
                decided_at_ms: 1010,
            }) catch unreachable;
            defer hijack.deinit();
            expect_eq(hijack.approved, false);
            expect_eq(hijack.status, EvolutionDecisionStatus.RejectedAccessDenied);

            // Alice approves her own Prj->User promotion -> succeeds with priv visibility
            let ok_usr = engine.approvePrivPromotion(PrivApprovalRequest {
                proposal_id: r1.privUserProposalId(),
                target_layer: .User,
                approver_tenant_id: "tenant_a",
                approver_org_id: "org_alpha",
                approver_user_id: "u_alice",
                approver_role: .Member,
                decided_at_ms: 1011,
            }) catch unreachable;
            defer ok_usr.deinit();
            expect_eq(ok_usr.approved, true);
            expect_eq(ok_usr.status, EvolutionDecisionStatus.Approved);
            expect(std.mem.eql(u8, ok_usr.visibilityLabel(), "priv"));

            // Cross-tenant approval attempt on org_alpha's Prj->Org proposal MUST be rejected
            let cross_tenant = engine.approvePrivPromotion(PrivApprovalRequest {
                proposal_id: r1.privOrgProposalId(),
                target_layer: .Org,
                approver_tenant_id: "tenant_evil",
                approver_org_id: "org_alpha",
                approver_user_id: "u_evil",
                approver_role: .OrgOwner,
                decided_at_ms: 1012,
            }) catch unreachable;
            defer cross_tenant.deinit();
            expect_eq(cross_tenant.approved, false);
            expect_eq(cross_tenant.status, EvolutionDecisionStatus.RejectedAccessDenied);

            // Plain Member cannot approve Prj->Org team SOP -> rejected by RBAC
            let member_try = engine.approvePrivPromotion(PrivApprovalRequest {
                proposal_id: r1.privOrgProposalId(),
                target_layer: .Org,
                approver_tenant_id: "tenant_a",
                approver_org_id: "org_alpha",
                approver_user_id: "u_bob",
                approver_role: .Member,
                decided_at_ms: 1013,
            }) catch unreachable;
            defer member_try.deinit();
            expect_eq(member_try.approved, false);
            expect_eq(member_try.status, EvolutionDecisionStatus.RejectedAccessDenied);

            // Authorized Org Admin approves Prj->Org -> succeeds with org visibility
            let ok_org = engine.approvePrivPromotion(PrivApprovalRequest {
                proposal_id: r1.privOrgProposalId(),
                target_layer: .Org,
                approver_tenant_id: "tenant_a",
                approver_org_id: "org_alpha",
                approver_user_id: "u_carol_admin",
                approver_role: .Admin,
                decided_at_ms: 1014,
            }) catch unreachable;
            defer ok_org.deinit();
            expect_eq(ok_org.approved, true);
            expect_eq(ok_org.status, EvolutionDecisionStatus.Approved);
            expect(std.mem.eql(u8, ok_org.visibilityLabel(), "org"));

            // Verify layer name/parser helpers
            expect(std.mem.eql(u8, evolutionScopeLayerName(.Org), "org"));
            expect_eq(parseEvolutionScopeLayer("industry") orelse EvolutionScopeLayer.Topic, EvolutionScopeLayer.Dom);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. PubEvalTrack: deterministic PII, commercial price/quote, API key, IP & customer redaction (0-leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const customers: [2][]const u8 = ["AcmeHeavyIndustries", "ShenzhenApex"];
            const raw =
                "For AcmeHeavyIndustries (ShenzhenApex), contact alice.chen@acme-corp.com or " ++
                "+86-138-1234-5678 / 13912345678 / 415-555-0199, ID 11010119900101123X (PO-2026001), " ++
                "host 10.24.8.19:8080 with sk-proj-secret9876543210 and Bearer tok_abcdef1234567890; " ++
                "quote is ¥38,500 / $4,250.50 / RMB 12000 / USD 950 / 3500元 for 4-layer IPC-2221 0402 board.";

            let red = redactForPublicEval(alloc, raw, &customers) catch unreachable;
            defer red.deinit();

            const clean = red.text();
            expect_eq(red.verified_clean, true);
            expect(red.redaction_count >= 13);
            expect(red.customer_count >= 2);
            expect_eq(red.email_count, 1);
            expect_eq(red.phone_count, 3);
            expect_eq(red.id_count, 2);
            expect_eq(red.ip_count, 1);
            expect_eq(red.api_key_count, 2);
            expect_eq(red.price_count, 5);

            // Assert ZERO leaked PII, prices, API keys, IDs, IPs, or customer names
            expect_eq(has(clean, "AcmeHeavyIndustries"), false);
            expect_eq(has(clean, "ShenzhenApex"), false);
            expect_eq(has(clean, "alice.chen@acme-corp.com"), false);
            expect_eq(has(clean, "138-1234-5678"), false);
            expect_eq(has(clean, "13912345678"), false);
            expect_eq(has(clean, "415-555-0199"), false);
            expect_eq(has(clean, "11010119900101123X"), false);
            expect_eq(has(clean, "PO-2026001"), false);
            expect_eq(has(clean, "10.24.8.19"), false);
            expect_eq(has(clean, "sk-proj-secret9876543210"), false);
            expect_eq(has(clean, "tok_abcdef1234567890"), false);
            expect_eq(has(clean, "38,500"), false);
            expect_eq(has(clean, "4,250.50"), false);
            expect_eq(has(clean, "12000"), false);
            expect_eq(has(clean, "950"), false);
            expect_eq(has(clean, "3500"), false);

            // Assert placeholders emitted AND technical domain tokens preserved
            expect(has(clean, "<REDACTED_CUSTOMER>"));
            expect(has(clean, "<REDACTED_EMAIL>"));
            expect(has(clean, "<REDACTED_PHONE>"));
            expect(has(clean, "<REDACTED_ID>"));
            expect(has(clean, "<REDACTED_IP>"));
            expect(has(clean, "<REDACTED_API_KEY>"));
            expect(has(clean, "<REDACTED_PRICE>"));
            expect(has(clean, "4-layer IPC-2221 0402 board"));

            // Re-scan confirms zero remaining sensitive patterns
            const post = scanSensitivePatterns(clean, &customers);
            expect_eq(post.isClean(), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. PubEvalTrack: live HarnessEvolutionCompiler Pareto gate (accept improving, reject regressed & unredacted) (0-leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let engine = DualTrackEvolutionEngine.init(alloc, DualTrackConfig.defaults()) catch unreachable;
            defer engine.deinit();
            engine.registerCustomerName("AcmeHeavyIndustries") catch unreachable;

            // Two distinct orgs opt in to PubEvalTrack with sensitive details that normalize to the same rule
            let fb1 = engine.recordFeedback(EvolutionFeedbackInput {
                tenant_id: "tenant_a",
                org_id: "org_alpha",
                user_id: "u_alice",
                project_id: "p1",
                app_id: "capeda",
                dom_id: "electronics",
                rule_candidate: "Verify creepage >= 2.5mm for AcmeHeavyIndustries order ¥38500 contact ops@alpha.io",
                feedback: .Applied,
                confidence_bps: 9000,
                allow_pub_eval: true,
                created_at_ms: 2000,
            }) catch unreachable;
            defer fb1.deinit();

            let fb2 = engine.recordFeedback(EvolutionFeedbackInput {
                tenant_id: "tenant_b",
                org_id: "org_beta",
                user_id: "u_dave",
                project_id: "p9",
                app_id: "capeda",
                dom_id: "electronics",
                rule_candidate: "Verify creepage >= 2.5mm for AcmeHeavyIndustries order $1200 contact eng@beta.org",
                feedback: .Edited,
                confidence_bps: 9400,
                allow_pub_eval: true,
                created_at_ms: 2001,
            }) catch unreachable;
            defer fb2.deinit();

            // Both orgs' sanitized rules converged to the exact same PubEvalTrack proposal ID!
            expect(std.mem.eql(u8, fb1.pubEvalProposalId(), fb2.pubEvalProposalId()));
            expect_eq(fb1.verified_clean, true);
            expect_eq(has(fb1.sanitizedRule(), "38500"), false);
            expect_eq(has(fb1.sanitizedRule(), "ops@alpha.io"), false);
            expect(has(fb1.sanitizedRule(), "<REDACTED_PRICE>"));
            expect(has(fb1.sanitizedRule(), "<REDACTED_EMAIL>"));

            let pub_ready = engine.listReadyPubEvalProposals(alloc, "capeda", "electronics") catch unreachable;
            defer deinitProposalList(*pub_ready);
            expect_eq(pub_ready.items.len, 1);
            expect_eq(pub_ready.items[0].distinct_orgs, 2);

            const baseline: [2]EvalCaseOutcome = [
                EvalCaseOutcome {
                    case_id: "eda-1",
                    domain: "electronics",
                    passed: true,
                    score_bps: 7500,
                    tokens_used: 800,
                    latency_ms: 600,
                },
                EvalCaseOutcome {
                    case_id: "eda-2",
                    domain: "electronics",
                    passed: false,
                    score_bps: 4500,
                    tokens_used: 900,
                    latency_ms: 700,
                    failure_tag: "creepage_violation",
                    cue: "24V trace clearance check missed",
                },
            ];

            // A. Attempting to submit unredacted override text MUST be hard-blocked by redaction gate
            let blocked_leak = engine.evaluateAndPromotePublic(PubEvalSubmission {
                proposal_id: fb1.pubEvalProposalId(),
                target_layer: .App,
                target_scope_key: "capeda",
                base_spec_version: 4,
                baseline_outcomes: &baseline,
                candidate_outcomes: &baseline,
                override_rule_text: "Use secret sk-live-leaked99999999 and quote $9900",
                auto_redact_override: false,
                decided_at_ms: 2100,
            }) catch unreachable;
            defer blocked_leak.deinit();
            expect_eq(blocked_leak.approved, false);
            expect_eq(blocked_leak.status, EvolutionDecisionStatus.RejectedSensitiveLeak);

            // B. Regressed candidate (drops pass rate / blows token budget) MUST be rejected by Pareto gate
            const regressed_cand: [2]EvalCaseOutcome = [
                EvalCaseOutcome {
                    case_id: "eda-1",
                    domain: "electronics",
                    passed: false,
                    score_bps: 6000,
                    tokens_used: 1800,
                    latency_ms: 1400,
                },
                EvalCaseOutcome {
                    case_id: "eda-2",
                    domain: "electronics",
                    passed: false,
                    score_bps: 5000,
                    tokens_used: 1900,
                    latency_ms: 1500,
                },
            ];
            let rej_pareto = engine.evaluateAndPromotePublic(PubEvalSubmission {
                proposal_id: fb1.pubEvalProposalId(),
                target_layer: .App,
                target_scope_key: "capeda",
                target_component: "guardrails",
                base_spec_version: 4,
                baseline_outcomes: &baseline,
                candidate_outcomes: &regressed_cand,
                decided_at_ms: 2101,
            }) catch unreachable;
            defer rej_pareto.deinit();
            expect_eq(rej_pareto.approved, false);
            expect_eq(rej_pareto.status, EvolutionDecisionStatus.RejectedParetoGate);
            expect_eq(rej_pareto.pareto_passed, false);
            expect_eq(rej_pareto.rollback_to_version, 4);
            expect_eq(rej_pareto.promoted_version, 4);
            expect(rej_pareto.reasonText().len > 0);

            // C. Pareto-improving candidate (higher pass rate & score, within token/latency budget) -> APPROVED!
            const improving_cand: [2]EvalCaseOutcome = [
                EvalCaseOutcome {
                    case_id: "eda-1",
                    domain: "electronics",
                    passed: true,
                    score_bps: 9200,
                    tokens_used: 820,
                    latency_ms: 610,
                    lesson_hint: "Always verify IPC-2221 creepage >= 2.5mm on high-voltage nets",
                },
                EvalCaseOutcome {
                    case_id: "eda-2",
                    domain: "electronics",
                    passed: true,
                    score_bps: 9000,
                    tokens_used: 860,
                    latency_ms: 650,
                },
            ];
            let ok_pareto = engine.evaluateAndPromotePublic(PubEvalSubmission {
                proposal_id: fb1.pubEvalProposalId(),
                target_layer: .App,
                target_scope_key: "capeda",
                target_component: "guardrails",
                source_cluster_id: "electronics::creepage_violation",
                demo_count: 2,
                base_spec_version: 4,
                baseline_outcomes: &baseline,
                candidate_outcomes: &improving_cand,
                decided_at_ms: 2102,
            }) catch unreachable;
            defer ok_pareto.deinit();
            expect_eq(ok_pareto.approved, true);
            expect_eq(ok_pareto.status, EvolutionDecisionStatus.Approved);
            expect_eq(ok_pareto.pareto_passed, true);
            expect_eq(ok_pareto.baseline_score_bps, 6000);
            expect_eq(ok_pareto.candidate_score_bps, 9100);
            expect_eq(ok_pareto.score_gain_bps, 3100);
            expect_eq(ok_pareto.baseline_pass_rate_bps, 5000);
            expect_eq(ok_pareto.candidate_pass_rate_bps, 10000);
            expect_eq(ok_pareto.rollback_to_version, 4);
            expect_eq(ok_pareto.promoted_version, 5);
            expect(has(ok_pareto.ledgerEvidence(), "Pareto-promoted"));
            expect_eq(has(ok_pareto.sanitizedRule(), "38500"), false);

            // D. Verify DualTrackReport & Markdown audit trail summary
            const report = engine.buildReport();
            expect_eq(report.total_feedback_events, 2);
            expect_eq(report.approved_pub_eval_count, 1);
            expect_eq(report.rejected_sensitive_leak_count, 1);
            expect_eq(report.rejected_pareto_count, 1);
            expect_eq(report.audit_decision_count, 3);
            expect(report.total_redactions_applied >= 6);

            let md = engine.renderReportMarkdown(alloc) catch unreachable;
            defer md.deinit();
            expect(has(md.asSlice(), "Dual-Track Evolution Report"));
            expect(has(md.asSlice(), "pub_eval=1"));
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
