// Type definitions for CP

import { SupertestError, HttpMethod, HeaderEntry, RequestData, ResponseData, AppHandler, AssertionFailure, statusText } from "./types.cp";
import { CookieOptions, ParsedCookie, parseSetCookie, signCookieValue, unsignCookieValue, CookieJar, CookieRuleKind, CookieRule, CookieAssertion } from "./cookies.cp";
import { CustomAssertFn, ExpectationKind, Expectation, Test } from "./test_builder.cp";
import { SupertestOptions, Supertest, TestAgent, request, agent } from "./agent.cp";
