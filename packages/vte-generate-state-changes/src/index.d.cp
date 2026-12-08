// Type definitions for CP

export fn pack(state: u8, action: u8): u8;
export fn unpackState(entry: u8): u8;
export fn unpackAction(entry: u8): u8;
export class StateChangeRule {
    origin_state: u8,
    byte_start: u8,
    byte_end: u8,
    target_state: u8,
    target_action: u8,
    fn single(origin: u8, byte: u8, target_state: u8, target_action: u8): StateChangeRule;
    fn range(origin: u8, start: u8, end: u8, target_state: u8, target_action: u8): StateChangeRule;
}

export fn emptyTable(): StateTable;
export fn applyRule(table: &mut StateTable, rule: StateChangeRule): !void;
export fn generateStateChanges(rules: &[]StateChangeRule): !StateTable;
export fn parseByteLiteral(raw: &[]u8): !u8;
export fn parseRuleLine(line: &[]u8): !StateChangeRule;
export fn parseStateChangesDsl(dsl: &[]u8): !StateTable;
export fn lookup(table: &StateTable, state: u8, byte: u8): u8;
