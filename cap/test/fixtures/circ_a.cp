import { NodeB } from "./circ_b.cp";

export class NodeA {
    id: i32;
    b: (*NodeB)?;

    fn get_id(): i32 {
        return _.id;
    }

    fn attach_b(*_, target: *NodeB) {
        _.b = target;
    }
}
