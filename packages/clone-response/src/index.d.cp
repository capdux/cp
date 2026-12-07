// Type definitions for CP

import { Response, HeaderInput, ResponseOptions } from "../../responselike/src/index.cp";
export fn cloneResponse(allocator: std.mem.Allocator, response: &Response): !Response;
