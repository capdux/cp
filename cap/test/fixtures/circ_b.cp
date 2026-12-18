import { NodeA } from "./circ_a.cp";

export class NodeB {
    tag: i32;
    a: (*NodeA)?;

    fn get_tag(): i32 {
        return _.tag;
    }

    fn attach_a(*_, target: *NodeA) {
        _.a = target;
    }
}
